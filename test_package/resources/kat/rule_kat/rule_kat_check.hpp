// 规则引擎 KAT 比对逻辑（QEMU 与 Renode 共享）。
//
// 读冻结输入/期望向量，逐向量 evaluate + 目标内比对，返回首个失败向量下标+1
// （0 = 全对）。本头只做「比对」，退出协议与启动代码由各模拟器的 driver 各自提供
// （QEMU/Renode Cortex-M 走 semihosting，RISC-V 走 finisher），三者复用同一份常量
// 与同一份比对，不可能对不上。

#pragma once

#include <cstdint>

#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "rule_kat_cases.h"

using xpert::examples::washing_machine::BulkOrFill;
using xpert::examples::washing_machine::ColorGroup;
using xpert::examples::washing_machine::ColorStrategy;
using xpert::examples::washing_machine::Garment;
using xpert::examples::washing_machine::GarmentCategory;
using xpert::examples::washing_machine::SoilLevel;
using xpert::examples::washing_machine::TriState;
using xpert::examples::washing_machine::WashingRulePack;
using xpert::examples::washing_machine::WashRequest;
using xpert::examples::washing_machine::WashResult;

// 长稳轮数：重复跑全部 cases 该次数，验证无漂移（规则引擎纯函数、零状态）。
static const uint32_t kLongStabilityRounds = 100;

static WashRequest make_request(const RuleKatCase& c) {
    WashRequest r;
    r.item_count = static_cast<std::uint8_t>(c.item_count);
    for (std::uint8_t i = 0; i < c.item_count && i < 2; ++i) {
        const RuleKatItem& it = c.items[i];
        Garment& g = r.items[i];
        g.materials = it.materials;
        g.category = static_cast<GarmentCategory>(it.category);
        g.dry_weight_g = it.dry_weight_g;
        g.soil_level = static_cast<SoilLevel>(it.soil_level);
        g.lint_giver = static_cast<TriState>(it.lint_giver);
        g.lint_taker = static_cast<TriState>(it.lint_taker);
        g.constructions = it.constructions;
        g.bulk_or_fill = static_cast<BulkOrFill>(it.bulk_or_fill);
        g.special_finish = it.special_finish;
        g.stain_type = it.stain_type;
    }
    r.color_strategy = (c.color_strategy == 0) ? ColorStrategy::Separate : ColorStrategy::Mixed;
    r.has_color_group = (c.color_group >= 0);
    r.color_group = r.has_color_group ? static_cast<ColorGroup>(c.color_group) : ColorGroup::White;
    return r;
}

// 期望温度映射（与 bridge.cpp 的 out->temperature_c 编码一致）。
static int16_t expect_temperature(const WashResult& r) {
    if (!r.has_temperature) {
        return -2; /* 未推荐 */
    }
    if (r.ambient_water) {
        return -1; /* 常温/冷水 */
    }
    return r.temperature_c;
}

// 单次 KAT 比对：逐向量 evaluate + 比对。返回 0 = 全对；否则返回 i+1（第 i 个向量不符）。
static uint32_t check_cases() {
    for (uint32_t i = 0; i < kRuleKatCount; ++i) {
        const RuleKatCase& c = kRuleKatCases[i];
        const WashResult result = WashingRulePack::evaluate(make_request(c));

        if (static_cast<uint8_t>(result.status) != c.status) {
            return i + 1;
        }
        if (static_cast<uint8_t>(result.program) != c.program) {
            return i + 1;
        }
        if (expect_temperature(result) != c.temperature_c) {
            return i + 1;
        }
        if ((result.has_spin ? result.spin_rpm : -1) != c.spin_rpm) {
            return i + 1;
        }
        if ((result.has_duration ? result.wash_duration_min : -1) != c.wash_duration_min) {
            return i + 1;
        }
        if ((result.has_rinse ? result.rinse_count : -1) != c.rinse_count) {
            return i + 1;
        }
    }
    return 0;
}
