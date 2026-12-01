// 规则引擎 KAT 裸机 driver：读冻结输入/期望向量，逐向量 evaluate + 目标内比对，
// 任一不符以退出码报告（第 i 个向量不符 → 退出码 i+1，全对 → 0）。零堆、零控制台。
//
// cases 由宿主生成脚本从 Python oracle 烘焙为 kRuleKatCases[]（见 rule_kat_cases.h），
// 与目标编译同一份常量，二者不可能对不上。本 driver 只做「比对」，不做算术。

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

// Semihosting 退出（SYS_EXIT_EXTENDED）：QEMU 把应用状态转成自身退出码。
extern "C" void arm_exit(uint32_t code) {
    static uint32_t block[2];
    block[0] = 0x20026U;
    block[1] = code;
    register uint32_t r0 __asm__("r0") = 0x20U;
    register uint32_t r1 __asm__("r1") = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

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

extern "C" int main(void) {
    // 长稳：N 次循环全部一致才通过（规则引擎纯函数，无漂移）。
    // 首轮（round 0）向量不符 → 退出码 i+1（KAT 比对失败）；第 r 轮（r≥1）漂移 → 退出码 100+r。
    for (uint32_t round = 0; round < kLongStabilityRounds; ++round) {
        const uint32_t fail = check_cases();
        if (fail != 0) {
            arm_exit(round == 0 ? fail : 100U + round);
        }
    }
    arm_exit(0U);
    return 0;
}

typedef void (*handler_t)(void);

extern "C" void _start(void) {
    main();
    for (;;) {
    }
}

__attribute__((section(".vectors"), used)) const handler_t vector_table[2] = {
    reinterpret_cast<handler_t>(0x20010000),
    reinterpret_cast<handler_t>(&_start),
};
