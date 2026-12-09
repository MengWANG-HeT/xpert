/**
 * @file rule_zero_heap.cpp
 * @brief Q5 probe: the rule engine allocates nothing and decides the same way twice.
 *
 * `rule.hpp` and the README's own one-line description both say the rule engine allocates
 * nothing and decides the same way twice.
 * A sentence like that is a claim, and until now nothing measured it.
 *
 * This program is the measurement, not a demo. It is compiled on its own, the object is
 * handed to `nm`, and any allocation entry point in the undefined-symbol list fails the
 * gate -- that half is static and sees every instantiation, whether or not the code runs.
 *
 * The dynamic half needs more care. Two paths exist in this repository and they are not the
 * same path, so measuring one and calling it the engine would be the fixture mistake this
 * project keeps making:
 *
 *   decide()    Observation -> parse -> evaluate -> write_decision. This is the ExpertSystem
 *               interface. The washing-machine pack's `parse` reads only `item_count`, and
 *               the garment array cannot be expressed in an Observation at all, so this path
 *               always lands on the conservative RetryInput. Determinism here is real but
 *               shallow -- a constant is very deterministic.
 *   evaluate()  A hand-built WashRequest, which is what the C ABI does
 *               (`xpert_washing_evaluate` skips `parse` entirely). This reaches the actual
 *               program-selection code.
 *
 * So the probe prints both sections. If only `decide()` were measured, "same answer twice"
 * would be a statement about a fallback branch.
 *
 * The output format is deliberately dull -- field name, value kind, integer or text, origin,
 * certainty -- because the gate compares bytes, and anything the program decided to format
 * differently between runs would look like nondeterminism that is really formatting.
 */

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "xpert/core/decision.hpp"
#include "xpert/core/modality.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/examples/washing_machine/types.hpp"

namespace {

using Pack = xpert::examples::washing_machine::WashingRulePack;
using Engine = xpert::rule::RuleEngine<Pack>;

constexpr int kRepeats = 4;

xpert::Modal<xpert::Value> observed_int(std::int64_t v) {
    return xpert::Modal<xpert::Value>::observed(xpert::Value::integer(v));
}

xpert::Modal<xpert::Value> observed_text(std::string_view v) {
    return xpert::Modal<xpert::Value>::observed(xpert::Value::text(v));
}

/// One observation, built the same way every time: the point is the engine's answer, not
/// the input, so the input is fixed in code rather than read from anywhere.
xpert::Observation build_observation() {
    xpert::Observation obs;
    // Values chosen so the pack reaches a real decision instead of the empty-input fallback:
    // a fallback path would make both the allocation and the determinism check weaker.
    (void)obs.set("item_count", observed_int(4));
    (void)obs.set("color_strategy", observed_text("separate"));
    (void)obs.set("color_group", observed_text("light"));
    (void)obs.set("fabric", observed_text("cotton"));
    (void)obs.set("soil_level", observed_int(2));
    return obs;
}

/// A request the pack accepts: every mask non-zero and inside its allowed set, every tri-state
/// set, a weight the pack considers valid. Built here rather than read from the parity CSV so
/// the probe stays a single translation unit with no data files behind it.
xpert::examples::washing_machine::WashRequest build_valid_request() {
    using namespace xpert::examples::washing_machine;
    WashRequest req;
    req.item_count = 2;
    for (std::uint8_t i = 0; i < req.item_count; ++i) {
        Garment& it = req.items[i];
        it.materials = kCotton;
        it.category = GarmentCategory::Shirt;
        it.dry_weight_g = 300.0f;
        it.soil_level = SoilLevel::Light;
        it.lint_giver = TriState::No;
        it.lint_taker = TriState::No;
        it.constructions = kOrdinary;
        it.bulk_or_fill = BulkOrFill::None;
        it.special_finish = 0;
        it.stain_type = kStainDefault;
    }
    req.color_strategy = ColorStrategy::Mixed;
    req.has_color_group = false;
    return req;
}

/// The pack's own verdict, canonically: what the C ABI publishes.
void print_result(const xpert::examples::washing_machine::WashResult& r) {
    using namespace xpert::examples::washing_machine;
    std::printf(
        "R|%d|%d|%d|%d|%d|%d|%d|%d|%d|%u|%u\n",
        static_cast<int>(r.status), static_cast<int>(r.program),
        static_cast<int>(r.has_temperature), static_cast<int>(r.temperature_c),
        static_cast<int>(r.has_spin), static_cast<int>(r.spin_rpm),
        static_cast<int>(r.has_duration), static_cast<int>(r.wash_duration_min),
        static_cast<int>(r.has_rinse), static_cast<unsigned>(r.rinse_count),
        static_cast<unsigned>(r.reload_prompt.size()));
}

int kind_code(xpert::Value::Kind kind) { return static_cast<int>(kind); }

/// One repetition, one line. Multi-line output would make the gate's "did this answer the
/// same way twice" comparison ambiguous: a block of two lines per repetition looks like two
/// different answers to a set-based comparison, and the rule would fail on a correct engine.
void print_decision(const xpert::Expected<xpert::Decision>& decision) {
    if (!decision.has_value()) {
        std::printf("ERR|%d\n", static_cast<int>(decision.error()));
        return;
    }
    std::printf("OK|%zu", decision.value().fields.size());
    for (const xpert::FieldValue& field : decision.value().fields) {
        std::printf(
            "|%.*s,%d,%lld,%.*s,%d,%d",
            static_cast<int>(field.field.size()), field.field.data(),
            kind_code(field.value.kind),
            static_cast<long long>(field.value.as_int),
            static_cast<int>(field.value.as_str.size()), field.value.as_str.data(),
            static_cast<int>(field.origin),
            static_cast<int>(field.certainty));
    }
    std::printf("\n");
}

} // namespace

int main(int argc, char** argv) {
    // The probe also has to prove it is the thing being measured. `--describe` names the
    // engine the object was built from, so a build that linked a stub fails H3 instead of
    // passing on an empty symbol table.
    if (argc > 1 && argv[1] != nullptr && std::string_view(argv[1]) == "--describe") {
        std::printf("probe=rule_zero_heap engine=RuleEngine<WashingRulePack> repeats=%d\n", kRepeats);
        return 0;
    }

    // Section 1: the ExpertSystem interface, one engine, repeated evaluation. A decision that
    // leaked state into the buffer would show up on the second line, not the first.
    const xpert::Observation obs = build_observation();
    Engine engine;
    std::printf("SECTION|decide\n");
    for (int i = 0; i < kRepeats; ++i) {
        print_decision(engine.decide(obs));
    }

    // Section 2: the path the C ABI takes, which is the one that reaches program selection.
    const xpert::examples::washing_machine::WashRequest req = build_valid_request();
    std::printf("SECTION|evaluate\n");
    for (int i = 0; i < kRepeats; ++i) {
        print_result(Pack::evaluate(req));
    }
    return 0;
}
