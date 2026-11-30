/**
 * bench_entry.cpp — xpert 上板基准入口（B2 用例表）。
 *
 * 度量：规则全管道 / 贝叶斯归一化+argmax / 后验更新。
 * 其它（链接脚本、描述符、RAM 初始化、计时）由框架自动处理，勿改分隔线以下。
 */
#include "core/het_bench_core.h"
#include <stdint.h>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"

using namespace xpert::examples::washing_machine;

constexpr const char *MODULE_NAME = "xpert";

namespace {

WashRequest build_rule_request(uint32_t item_count) {
    WashRequest req;
    req.item_count = static_cast<std::uint8_t>(item_count);
    for (uint32_t i = 0; i < item_count; ++i) {
        req.items[i].materials = kCotton;
        req.items[i].category = GarmentCategory::Top;
        req.items[i].dry_weight_g = 100.0f * static_cast<float>(i + 1);
        req.items[i].soil_level = SoilLevel::Light;
        req.items[i].lint_giver = TriState::No;
        req.items[i].lint_taker = TriState::No;
        req.items[i].constructions = kOrdinary;
        req.items[i].bulk_or_fill = BulkOrFill::None;
        req.items[i].special_finish = 0;
        req.items[i].stain_type = kNoVisibleStain;
    }
    req.color_strategy = ColorStrategy::Mixed;
    return req;
}

}  // namespace

static int bench_rule_pipeline_1(const void *const ctx) {
    (void)ctx;
    const WashRequest req = build_rule_request(1);
    const WashResult r = WashingRulePack::evaluate(req);
    return r.status == Status::Recommendable;
}

static int bench_rule_pipeline_8(const void *const ctx) {
    (void)ctx;
    const WashRequest req = build_rule_request(8);
    const WashResult r = WashingRulePack::evaluate(req);
    return r.status == Status::Recommendable;
}

static int bench_bayes_normalize(const void *const ctx) {
    (void)ctx;
    // 固定 3 档 alpha 归一化 + argmax（tie-break 取最小索引）
    xpert::bayes::Array alpha;
    alpha.dtype = "float32";
    alpha.shape = {3};
    alpha.f32 = {1.0f, 2.0f, 1.0f};
    xpert::bayes::Attribute attr;
    attr.arrays["alpha"] = alpha;
    auto dist = xpert::bayes::cell_dist(attr, 0);
    if (!dist.has_value()) {
        return 0;
    }
    return xpert::bayes::argmax_index(dist.value()) == 1;
}

static const Case bench_table[] = {
    BENCHMARK_CASE_IMPLEMENTATION("rule_pipeline_1", nullptr, bench_rule_pipeline_1, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("rule_pipeline_8", nullptr, bench_rule_pipeline_8, BENCH_INITIAL_REPEAT),
    BENCHMARK_CASE_IMPLEMENTATION("bayes_normalize", nullptr, bench_bayes_normalize, BENCH_INITIAL_REPEAT),
};

BENCHMARK_IMPLEMENTATION(MODULE_NAME, bench_table);
