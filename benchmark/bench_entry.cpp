/**
 * xpert benchmark cases. The benchmark framework supplies timing and output.
 * Bare-metal builds run the rule cases by default. Define XPERT_BENCH_BAYES
 * to attempt the allocation-using Bayesian cases on a suitable target.
 */
#include "core/het_bench_core.h"

#include <cstdint>

#include "xpert/examples/washing_machine/rule_pack.hpp"

#if defined(__linux__) || defined(XPERT_BENCH_BAYES)
#include <map>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/update.hpp"
#endif

using namespace xpert::examples::washing_machine;

namespace {

constexpr const char* kModuleName = "xpert";
WashRequest g_one{};
WashRequest g_eight{};
DerivedGarment g_derived[8]{};
volatile std::int32_t g_result = 0;

WashRequest make_request(std::uint8_t item_count) {
    WashRequest request{};
    request.item_count = item_count;
    for (std::uint8_t i = 0; i < item_count; ++i) {
        auto& item = request.items[i];
        item.materials = kCotton;
        item.category = GarmentCategory::Top;
        item.dry_weight_g = 100.0F * static_cast<float>(i + 1U);
        item.soil_level = SoilLevel::Light;
        item.lint_giver = TriState::No;
        item.lint_taker = TriState::No;
        item.constructions = kOrdinary;
        item.bulk_or_fill = BulkOrFill::None;
        item.special_finish = 0;
        item.stain_type = kNoVisibleStain;
    }
    request.color_strategy = ColorStrategy::Mixed;
    return request;
}

#if defined(__linux__) || defined(XPERT_BENCH_BAYES)
using namespace xpert::bayes;

Model g_model{};
BayesFeedback g_feedback{};
std::map<std::string, AttrDist> g_upstream{};
std::map<std::string, std::int64_t> g_observed_indices{};
std::string g_model_bytes{};
bool g_bayes_ready = false;

void prepare_bayes() {
    auto shared = parse_json(
        R"({"vocabularies":{"material":["cotton"]},"condition_binning":{"weight_kg":[0,100]}})");
    auto support = parse_json(R"({"categories":[0,1]})");
    auto schema = parse_json(R"([{"kind":"upstream","domain":"prewash","value_type":"categorical"}])");
    auto observed = parse_json(R"({"weight_kg":2,"material":{"value":"cotton","available":1}})");
    auto selections = parse_json(R"({"prewash":1})");
    if (!shared.has_value() || !support.has_value() || !schema.has_value() || !observed.has_value() ||
        !selections.has_value()) {
        return;
    }

    g_model.schema_version = "benchmark-v1";
    g_model.model_version = "benchmark-v1";
    g_model.shared = shared.value();
    g_model.topology_order = {"prewash", "downstream"};

    Attribute upstream{};
    upstream.target_attribute = "prewash";
    upstream.model_kind = "global_bernoulli";
    upstream.support = support.value();
    upstream.condition_schema.kind = Json::Kind::Array;
    Array alpha{};
    alpha.dtype = "float32";
    alpha.shape = {2};
    alpha.f32 = {2.0F, 1.0F};
    upstream.arrays["alpha"] = alpha;
    g_model.attributes["prewash"] = upstream;

    Attribute downstream{};
    downstream.target_attribute = "downstream";
    downstream.model_kind = "grouped_categorical";
    downstream.support = support.value();
    downstream.condition_schema = schema.value();
    alpha.shape = {2, 2};
    alpha.f32 = {3.0F, 1.0F, 1.0F, 3.0F};
    downstream.arrays["alpha"] = alpha;
    g_model.attributes["downstream"] = downstream;

    AttrDist distribution{};
    distribution.valid = true;
    distribution.values = support.value().at("categories").arr;
    distribution.probs = {0.5F, 0.5F};
    g_upstream["prewash"] = distribution;
    g_feedback.observed = observed.value();
    g_feedback.selections = selections.value();
    g_model_bytes = serialize_model(g_model);
    g_bayes_ready = !g_model_bytes.empty() && load_model_bytes(g_model_bytes).has_value();
}
#endif

} // namespace

static void bench_prepare_input() {
    g_one = make_request(1);
    g_eight = make_request(8);
    for (std::uint8_t i = 0; i < g_eight.item_count; ++i) {
        g_derived[i] = WashingRulePack::derive(g_eight.items[i]);
    }
#if defined(__linux__) || defined(XPERT_BENCH_BAYES)
    prepare_bayes();
#endif
}

static int bench_rule_pipeline(const void* context) {
    const auto& request = *static_cast<const WashRequest*>(context);
    const auto result = WashingRulePack::evaluate(request);
    g_result = static_cast<std::int32_t>(result.program);
    return result.status == Status::Recommendable && result.program == ProgramId::Daily;
}

static int bench_rule_derive(const void* context) {
    const auto& item = *static_cast<const Garment*>(context);
    const auto result = WashingRulePack::derive(item);
    g_result = result.care_wash_max_c;
    return result.has_max_c && result.care_wash_max_c == 30;
}

static int bench_rule_route(const void* context) {
    const auto& request = *static_cast<const WashRequest*>(context);
    const auto result = WashingRulePack::select_program(request, g_derived);
    g_result = static_cast<std::int32_t>(result);
    return result == ProgramId::Daily;
}

#if defined(__linux__) || defined(XPERT_BENCH_BAYES)
static int bench_bayes_load_bytes(const void*) {
    if (!g_bayes_ready) {
        return 0;
    }
    auto model = load_model_bytes(g_model_bytes);
    return model.has_value() && model.value().attributes.size() == 2U;
}

static int bench_bayes_normalize(const void*) {
    if (!g_bayes_ready) {
        return 0;
    }
    auto dist = cell_dist(g_model.attributes.at("prewash"), 0);
    return dist.has_value() && dist.value().size() == 2U && argmax_index(dist.value()) == 0;
}

static int bench_bayes_marginalize(const void*) {
    if (!g_bayes_ready) {
        return 0;
    }
    auto dist = marginalize(g_model, g_model.attributes.at("downstream"), g_observed_indices, g_upstream);
    return dist.has_value() && dist.value().size() == 2U && dist.value()[0] > 0.49F && dist.value()[0] < 0.51F;
}

static int bench_bayes_update(const void*) {
    if (!g_bayes_ready) {
        return 0;
    }
    auto& alpha = g_model.attributes.at("prewash").arrays.at("alpha").f32;
    const xpert_err_t status = apply_feedback(g_model, g_feedback);
    const bool updated = status == XPERT_OK && alpha[1] == 2.0F;
    alpha[1] = 1.0F;
    return updated;
}

static int bench_state_export(const void*) {
    if (!g_bayes_ready) {
        return 0;
    }
    const std::string bytes = serialize_model(g_model);
    return bytes.size() == g_model_bytes.size();
}
#endif

static const Case bench_table[] = {
    BENCHMARK_CASE_IMPLEMENTATION("rule_pipeline_1", &g_one, bench_rule_pipeline, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("rule_pipeline_8", &g_eight, bench_rule_pipeline, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("rule_derive_only", &g_eight.items[0], bench_rule_derive, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("rule_route_only", &g_eight, bench_rule_route, BENCH_INITIAL_REPEAT),
#if defined(__linux__) || defined(XPERT_BENCH_BAYES)
    BENCHMARK_CASE_IMPLEMENTATION("bayes_load_model_bytes", nullptr, bench_bayes_load_bytes, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("bayes_normalize", nullptr, bench_bayes_normalize, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("bayes_marginalize", nullptr, bench_bayes_marginalize, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("bayes_update_alpha", nullptr, bench_bayes_update, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("state_export", nullptr, bench_state_export, BENCH_INITIAL_REPEAT),
#endif
};

BENCHMARK_IMPLEMENTATION(kModuleName, bench_table);
