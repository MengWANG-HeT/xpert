// The smallest rule pack the engine will drive, printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `rule_pack.expected` and its
// `--csv` output with `rule_pack.csv`.  Both files are generated from here.
//
// This pack is deliberately NOT registered in `include/xpert/pack/domain_list.hpp`: it exists
// to show the three surfaces a pack answers to, and adding it to the registry would make a
// teaching example look like a delivered domain (`domain-list-derived`).
//
// The three surfaces are different contracts and the page states each one separately:
//   - the five member type names, all a pack has to declare for `is_rule_pack_v` to be true
//   - `parse` / `evaluate` / `write_decision` / `manifest`, which `rule::RuleEngine` calls
//   - the decision table (`input_case_count`, `input_case`, `input_dim_sizes`,
//     `output_labels`, `output_label`, `input_is_unknown`, `is_conservative`), which
//     `pack::check_rule_pack` reads
// The three overlap but none contains another, and the last block of this program prints what
// each one accepts that the others would reject.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

#include "xpert/core/decision.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/pack/conformance.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/pack.hpp"

namespace xpert::docs {

    // [pack]
    /** Fabric. `Unknown` must come last: `read_enum` uses its value as the upper bound. */
    enum class Fabric : std::uint8_t { Cotton, Wool, Unknown };

    /** Load size. */
    enum class Load : std::uint8_t { Light, Heavy, Unknown };

    /** Programme. The name and the temperature are one decision; see `kWashNames`. */
    enum class Program : std::uint8_t { Quick30, Normal40, Wool30 };

    /** The rule output: a programme, and whether the answer is a deterministic one. */
    struct WashOut {
        Program program = Program::Quick30;
        Certainty certainty = Certainty::Fallback;
    };

    /** A minimal rule pack: two dimensions of three values each, so nine cells. */
    struct MinimalRulePack {
        struct Vocabulary {};
        struct Derivation {};
        struct Policy {};
        struct ThresholdRoles {};
        struct Messages {};

        struct Input {
            Fabric fabric = Fabric::Unknown;
            Load load = Load::Unknown;
        };
        using Request = Input;
        using Output = WashOut;

        static constexpr std::size_t kFabricCount = 3;
        static constexpr std::size_t kLoadCount = 3;

        /// The vocabulary: the only array that maps an enum to a name. The CSV axis labels and
        /// `output_label` both read it, but nothing ties the array to the enum, and only
        /// `kFabricCount` can be caught disagreeing.
        static constexpr Name kFabricNames[] = {"cotton", "wool", "unknown"};
        static constexpr Name kLoadNames[] = {"light", "heavy", "unknown"};
        static constexpr Name kWashNames[] = {"quick30", "normal40", "wool30"};
    // [/pack]

    // [hooks]
        /// Read one observed field into the enum: an absent field and `Unknown` are the same thing,
        /// and out of range is a refusal rather than a truncation.
        template <typename E> static bool read_enum(const Observation& obs, Name field, E& out) {
            const Modal<Value>* m = obs.get(field);
            if (m == nullptr || !m->is_observed()) {
                return true; // not given means Unknown, so the engine takes the conservative branch
            }
            if (m->value().kind != Value::Kind::Int) {
                return false;
            }
            const std::int64_t raw = m->value().as_int;
            if (raw < 0 || raw >= static_cast<std::int64_t>(E::Unknown)) {
                return false; // an out-of-range field is a transport failure, not a domain verdict
            }
            out = static_cast<E>(raw);
            return true;
        }

        static Expected<Input> parse(const Observation& obs) {
            Input in;
            if (!read_enum(obs, "fabric", in.fabric) || !read_enum(obs, "load", in.load)) {
                return fail(XPERT_ERR_RANGE);
            }
            return in;
        }

        static Output evaluate(const Input& in) {
            Output o;
            if (in.fabric == Fabric::Unknown || in.load == Load::Unknown) {
                return o; // quick30 and Fallback: the gentlest step this pack will still call a wash
            }
            o.certainty = Certainty::Deterministic;
            if (in.fabric == Fabric::Wool) {
                o.program = Program::Wool30;
            } else if (in.load == Load::Heavy) {
                o.program = Program::Normal40;
            }
            return o;
        }

        static Expected<std::size_t> write_decision(const Output& o, const etl::span<FieldValue>& out) {
            constexpr std::size_t kNeeded = 2;
            if (out.size() < kNeeded) {
                return fail(XPERT_ERR_RANGE); // check before writing: not fitting is a failure, not
                                              // one field fewer
            }
            out[0] = FieldValue{"program", Value::text(output_label(o)), Origin::Supported, o.certainty};
            out[1] = FieldValue{"certainty",
                                Value::text(o.certainty == Certainty::Deterministic ? "deterministic" : "fallback"),
                                Origin::Supported, o.certainty};
            return kNeeded;
        }

        static PackManifest manifest() {
            static constexpr ClaimDecl kClaims[] = {
                {"conservative fallback", "docs/sphinx/examples/rule_pack.cxx",
                     "any dimension that is Unknown must fall back to quick30"},
            };
            static constexpr SourceRef kSources[] = {
                {"docs-assumption", "model_knowledge", "minimal pack for the guide page", "", "", "",
                 "three fabric values and three load values stand in for a policy table", "low"},
            };
            PackManifest m;
            m.id = "minimal_rule";
            m.version = "0.1.0";
            m.safety_class = SafetyClass::ClassA;
            m.fidelity = Fidelity::Skeleton;
            m.validity = ModelValidity::Unverified;
            m.claims = etl::span<const ClaimDecl>(kClaims);
            m.sources = etl::span<const SourceRef>(kSources);
            return m;
        }
    // [/hooks]

        // --- the decision table: the seven members `check_rule_pack` reads, which are not engine
        // hooks ---
        static std::size_t input_case_count() { return kFabricCount * kLoadCount; }

        static Input input_case(std::size_t i) {
            Input in;
            in.fabric = static_cast<Fabric>(i % kFabricCount);
            in.load = static_cast<Load>((i / kFabricCount) % kLoadCount);
            return in;
        }

        static etl::span<const std::size_t> input_dim_sizes() {
            static const std::size_t dims[] = {kFabricCount, kLoadCount};
            return etl::span<const std::size_t>(dims);
        }

        static etl::span<const Name> output_labels() { return etl::span<const Name>(kWashNames); }

        static Name output_label(const Output& o) { return kWashNames[static_cast<std::size_t>(o.program)]; }

        static bool input_is_unknown(const Input& in) { return in.fabric == Fabric::Unknown || in.load == Load::Unknown; }

        /// Conservative means the gentlest programme. Note that it is also true of `cotton` with
        /// `light`, so it cannot answer whether the input was unknown; only `input_is_unknown` does.
        static bool is_conservative(const Output& o) { return o.program == Program::Quick30; }
    };

    // [broken]
    /// One thing changed: the cell count is written as a literal. Everything else is inherited.
    struct CountIsALiteral : MinimalRulePack {
        static std::size_t input_case_count() { return 5; }
    };

    /// One thing changed: one label is declared that no case can ever produce.
    struct DanglingLabel : MinimalRulePack {
        static etl::span<const Name> output_labels() {
            static constexpr Name labels[] = {"quick30", "normal40", "wool30", "delicate30"};
            return etl::span<const Name>(labels);
        }
    };
    // [/broken]

} // namespace xpert::docs

namespace doc = xpert::docs;
using Pack = doc::MinimalRulePack;

/// All five member type names are written as `using ... = int`, and the compile-time traits still
/// hold. A local type is enough, because it only has to answer one compile-time question.
static bool trait_accepts_a_shell() {
    struct Shell {
        using Vocabulary = int;
        using Derivation = int;
        using Policy = int;
        using ThresholdRoles = int;
        using Messages = int;
    };
    static_assert(xpert::is_rule_pack_v<Shell>, "five member type names are all the trait looks for");
    return xpert::is_rule_pack_v<Shell>;
}

static void print_decision(const xpert::Decision& decision) {
    bool first = true;
    for (const auto& field : decision.fields) {
        const std::string name(field.field);
        printf("%s", first ? "" : " ");
        first = false;
        if (field.value.kind == xpert::Value::Kind::Str) {
            printf("%s=%s", name.c_str(), std::string(field.value.as_str).c_str());
        } else {
            printf("%s=%lld", name.c_str(), static_cast<long long>(field.value.as_int));
        }
    }
    printf("\n");
}

static int emit_csv() {
    const auto dims = Pack::input_dim_sizes();
    printf("# xpert decision table v1\n# domain=rule_pack\n# dims=fabric:%zu,load:%zu\n", dims[0], dims[1]);
    printf("# values=fabric:");
    for (std::size_t i = 0; i < dims[0]; ++i) {
        printf("%s%s", i == 0 ? "" : "|", std::string(doc::MinimalRulePack::kFabricNames[i]).c_str());
    }
    printf("\n# values=load:");
    for (std::size_t i = 0; i < dims[1]; ++i) {
        printf("%s%s", i == 0 ? "" : "|", std::string(doc::MinimalRulePack::kLoadNames[i]).c_str());
    }
    printf("\n# labels=");
    const auto labels = Pack::output_labels();
    for (std::size_t i = 0; i < labels.size(); ++i) {
        printf("%s%.*s", i == 0 ? "" : "|", static_cast<int>(labels[i].size()), labels[i].data());
    }
    printf("\ncase,d0,d1,label\n");
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const auto label = Pack::output_label(Pack::evaluate(Pack::input_case(i)));
        printf("%zu,%zu,%zu,%.*s\n", i, i % dims[0], (i / dims[0]) % dims[1], static_cast<int>(label.size()), label.data());
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    const auto dims = Pack::input_dim_sizes();
    std::size_t hist[3] = {0, 0, 0};
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const auto label = Pack::output_label(Pack::evaluate(Pack::input_case(i)));
        for (std::size_t k = 0; k < 3; ++k) {
            if (label == doc::MinimalRulePack::kWashNames[k]) {
                hist[k] += 1;
            }
        }
    }
    printf("rule_pack: %zu cases over %zu x %zu\n", Pack::input_case_count(), dims[0], dims[1]);
    for (std::size_t k = 0; k < 3; ++k) {
        printf("  %-10s %2zu\n", std::string(doc::MinimalRulePack::kWashNames[k]).c_str(), hist[k]);
    }

    xpert::rule::RuleEngine<Pack> engine;
    xpert::Observation obs;
    const auto fabric = obs.set("fabric", xpert::Modal<xpert::Value>::observed(xpert::Value::integer(0))); // cotton
    const auto load = obs.set("load", xpert::Modal<xpert::Value>::observed(xpert::Value::integer(1)));     // heavy
    if (!fabric.has_value() || !load.has_value()) {
        return 2;
    }
    const auto decision = engine.decide(obs);
    if (!decision.has_value()) {
        return 2;
    }
    printf("decide(cotton, heavy) -> ");
    print_decision(decision.value());

    const auto report = xpert::check_rule_pack<Pack>();
    printf("conformance: %zu failure(s), %zu skipped\n", report.failures.size(), report.skipped.size());

    // [failure]
    printf("probe: five-type shell is_rule_pack_v=%d\n", trait_accepts_a_shell() ? 1 : 0);

    xpert::Observation absent;
    printf("probe: unset field get()==nullptr %d\n", absent.get("fabric") == nullptr ? 1 : 0);
    xpert::Observation unknown_field;
    const auto set_unknown = unknown_field.set("fabric", xpert::Modal<xpert::Value>::unknown());
    if (!set_unknown.has_value()) {
        return 2;
    }
    const auto* read_back = unknown_field.get("fabric");
    printf("probe: set-unknown get()==nullptr %d is_observed=%d\n", read_back == nullptr ? 1 : 0,
           (read_back != nullptr && read_back->is_observed()) ? 1 : 0);

    const auto count_report = xpert::check_rule_pack<doc::CountIsALiteral>();
    const auto label_report = xpert::check_rule_pack<doc::DanglingLabel>();
    for (const auto* broken : {&count_report, &label_report}) {
        printf("probe: %zu failure(s)\n", broken->failures.size());
        for (const auto& failure : broken->failures) {
            printf("  - %s\n", failure.c_str());
        }
    }
    // [/failure]
    return 0;
}
