// 裸机链接探针：C++17 规则引擎（模板 + etl）能否在 Cortex-M 以 freestanding 链接并跑通。
//
// 重点不是算术（棉+轻污+1000g → 日常洗 30°C 是固定结果），而是**链接**：
// 若本镜像能构建并跑通，说明规则引擎（rule_pack.hpp 模板 + etl）可被裸机 C 驱动使用，
// 规则 KAT 重放才有落点。判定通过退出码传出（semihosting），无需控制台。
//
// 只 include 规则引擎 + core（G19 拆分探针的裸机侧），不引入贝叶斯符号。

#include <cstdint>

#include "xpert/examples/washing_machine/rule_pack.hpp"

using xpert::examples::washing_machine::BulkOrFill;
using xpert::examples::washing_machine::ColorStrategy;
using xpert::examples::washing_machine::Garment;
using xpert::examples::washing_machine::GarmentCategory;
using xpert::examples::washing_machine::ProgramId;
using xpert::examples::washing_machine::SoilLevel;
using xpert::examples::washing_machine::Status;
using xpert::examples::washing_machine::TriState;
using xpert::examples::washing_machine::WashingRulePack;
using xpert::examples::washing_machine::WashRequest;
using xpert::examples::washing_machine::WashResult;

// Semihosting 退出：SYS_EXIT_EXTENDED，QEMU 把应用状态转成自身退出码。
extern "C" void arm_exit(uint32_t code) {
    static uint32_t block[2];
    block[0] = 0x20026U; /* ADP_Stopped_ApplicationExit */
    block[1] = code;
    register uint32_t r0 __asm__("r0") = 0x20U; /* SYS_EXIT_EXTENDED */
    register uint32_t r1 __asm__("r1") = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block));
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

// 棉 + 轻污 + 1000g → 日常洗 30°C / 1000rpm（与 c_api_validation.c 同一黄金向量）。
extern "C" int main(void) {
    WashRequest r;
    r.item_count = 1;
    Garment& g = r.items[0];
    g.materials = 1u;                          /* 棉 = bit 0 */
    g.category = GarmentCategory::Top;         /* 日常上衣 */
    g.dry_weight_g = 1000.0f;
    g.soil_level = SoilLevel::Light;           /* 轻污 */
    g.lint_giver = TriState::No;               /* 否 */
    g.lint_taker = TriState::No;               /* 否 */
    g.constructions = 1u;                      /* 普通无特殊外观 */
    g.bulk_or_fill = BulkOrFill::None;         /* 无填充 */
    g.special_finish = 0u;
    g.stain_type = 1u;                         /* 无可见特殊污渍 */
    r.color_strategy = ColorStrategy::Mixed;   /* 混色洗 */
    r.has_color_group = false;
    r.color_group = xpert::examples::washing_machine::ColorGroup::White;

    const WashResult result = WashingRulePack::evaluate(r);

    if (result.status != Status::Recommendable) {
        arm_exit(11U);
    }
    if (result.program != ProgramId::Daily) {
        arm_exit(12U);
    }
    if (!result.has_temperature || result.temperature_c != 30) {
        arm_exit(13U);
    }
    if (!result.has_spin || result.spin_rpm != 1000) {
        arm_exit(14U);
    }
    arm_exit(0U);
    return 0;
}

typedef void (*handler_t)(void);

// reset handler：进入 main 后空转（arm_exit 不返回）。
extern "C" void _start(void) {
    main();
    for (;;) {
    }
}

// 向量表：word 0 = 初始 SP，word 4 = reset handler（thumb 位由函数指针携带）。
__attribute__((section(".vectors"), used)) const handler_t vector_table[2] = {
    reinterpret_cast<handler_t>(0x20010000), /* SP */
    reinterpret_cast<handler_t>(&_start),    /* reset */
};
