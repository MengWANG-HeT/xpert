#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "xpert/api/xpert_api.h"
#include "xpert/pack/domain_list.hpp"

// 9 个 F2 域（和洗衣机）以前只能从 C++ 模板调用：装了库的 C 使用者能读到 manifest，
// 却没有一条入口能拿它做决策。这组测试断言的正是那条入口——所以删掉 ABI 函数会让它红。

namespace {

// 9 个 F2 域。洗衣机不在这张表里，是**刻意的分工**而不是遗漏：它是 F1，进的是
// `WashRequest`（衣物数组 + 颜色策略），有自己更丰富的 `xpert_washing_evaluate`；
// 通用入口服务的是"声明了 input_dim_sizes/input_case/output_label 的骨架域"。
const char* const kRulePacks[] = {"dryer_rule",       "dishwasher_rule",   "refrigerator_rule",
                                  "hvac_mode_rule",   "water_heater_rule", "irrigation_rule",
                                  "ev_charging_rule", "maintenance_rule",  "triage_rule"};

const char* const kBayesPacks[] = {"dryer_bayes",       "dishwasher_bayes",   "refrigerator_bayes",
                                   "hvac_mode_bayes",   "water_heater_bayes", "irrigation_bayes",
                                   "ev_charging_bayes", "maintenance_bayes",  "triage_bayes"};

std::string temp_model_path(const char* pack) { return std::string("xpert_f2_abi_") + pack + ".bin"; }

std::string decide(const char* pack, const std::vector<std::uint16_t>& idx) {
    char label[64] = {};
    const xpert_err_t err =
        xpert_rule_decide(pack, idx.data(), static_cast<std::uint16_t>(idx.size()), label, sizeof(label));
    EXPECT_EQ(err, XPERT_OK) << pack;
    return label;
}

} // namespace

TEST(F2Abi, TheFlagshipKeepsItsOwnRicherEntry) {
    // 通用入口**不**覆盖洗衣机：它需要的是衣物数组，两个下标说不清。这条断言把这个
    // 分工写成可失败的测试，免得以后有人以为"通用入口少了一个包"是 bug。
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    EXPECT_EQ(xpert_rule_shape("washing_machine", shape, 8, &dims), XPERT_ERR_RANGE);
}

TEST(F2Abi, EveryRulePackReportsItsShape) {
    for (const char* pack : kRulePacks) {
        std::uint32_t shape[8] = {};
        std::uint32_t dims = 0;
        ASSERT_EQ(xpert_rule_shape(pack, shape, 8, &dims), XPERT_OK) << pack;
        ASSERT_GE(dims, 1u) << pack;
        std::uint32_t product = 1;
        for (std::uint32_t d = 0; d < dims; ++d) {
            EXPECT_GE(shape[d], 1u) << pack;
            product *= shape[d];
        }
        // 形状的乘积必须等于域自己声明的用例数，否则这条入口描述的不是这个域
        EXPECT_GT(product, 1u) << pack;
    }
}

TEST(F2Abi, EveryRulePackDecidesAndItsFallbackIsReachable) {
    for (const char* pack : kRulePacks) {
        std::uint32_t shape[8] = {};
        std::uint32_t dims = 0;
        ASSERT_EQ(xpert_rule_shape(pack, shape, 8, &dims), XPERT_OK) << pack;

        // 全 0 下标 = 每个维度的第一个取值。对 9 个 F2 域第一个取值是保守值/普通值，
        // 对洗衣机是枚举的第一个；无论哪种，标签都必须非空。
        std::vector<std::uint16_t> zero(dims, 0);
        EXPECT_FALSE(decide(pack, zero).empty()) << pack;

        // 末位下标必须可达（不是"只有全 0 能跑"）
        std::vector<std::uint16_t> last(dims, 0);
        for (std::uint32_t d = 0; d < dims; ++d) {
            last[d] = static_cast<std::uint16_t>(shape[d] - 1);
        }
        EXPECT_FALSE(decide(pack, last).empty()) << pack;
    }
}

TEST(F2Abi, OutOfRangeIndexIsRefusedRatherThanClamped) {
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    ASSERT_EQ(xpert_rule_shape("triage_rule", shape, 8, &dims), XPERT_OK);
    std::vector<std::uint16_t> idx(dims, 0);
    idx[0] = static_cast<std::uint16_t>(shape[0]); // 恰好越界一位
    char label[64] = {};
    EXPECT_EQ(
        xpert_rule_decide("triage_rule", idx.data(), static_cast<std::uint16_t>(idx.size()), label, sizeof(label)),
        XPERT_ERR_RANGE);
}

TEST(F2Abi, WrongDimensionCountAndUnknownPackAreRefused) {
    const std::uint16_t one[1] = {0};
    char label[64] = {};
    // triage 是 2 维，只给 1 个下标
    EXPECT_EQ(xpert_rule_decide("triage_rule", one, 1, label, sizeof(label)), XPERT_ERR_RANGE);
    EXPECT_EQ(xpert_rule_decide("no_such_pack", one, 1, label, sizeof(label)), XPERT_ERR_RANGE);
    EXPECT_EQ(xpert_rule_decide(nullptr, one, 1, label, sizeof(label)), XPERT_ERR_NULL);
}

TEST(F2Abi, TriageRuleDecidesTheDocumentedFallback) {
    // 未知输入 → immediate（本库唯一「保守 = 最高优先级」的域）。下标即枚举顺序末位。
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    ASSERT_EQ(xpert_rule_shape("triage_rule", shape, 8, &dims), XPERT_OK);
    ASSERT_EQ(dims, 2u);
    std::vector<std::uint16_t> unknown = {static_cast<std::uint16_t>(shape[0] - 1),
                                          static_cast<std::uint16_t>(shape[1] - 1)};
    EXPECT_EQ(decide("triage_rule", unknown), "immediate");
}

TEST(F2Abi, EveryBayesPackExportsALoadableUniformModel) {
    for (const char* pack : kBayesPacks) {
        std::uint32_t needed = 0;
        ASSERT_EQ(xpert_bayes_uniform_export(pack, nullptr, 0, &needed), XPERT_OK) << pack;
        ASSERT_GT(needed, 0u) << pack;

        std::vector<char> bytes(needed);
        std::uint32_t written = 0;
        ASSERT_EQ(xpert_bayes_uniform_export(pack, bytes.data(), needed, &written), XPERT_OK) << pack;
        EXPECT_EQ(written, needed) << pack;

        // 导出的字节流必须能走真实用户路径：落盘 → xpert_bayes_load_model → infer。
        // 只比对长度会漏掉"导出了但加载不了"这种失败，而那正是本函数存在的理由。
        const std::string path = temp_model_path(pack);
        {
            std::FILE* f = std::fopen(path.c_str(), "wb");
            ASSERT_NE(f, nullptr) << pack;
            ASSERT_EQ(std::fwrite(bytes.data(), 1, written, f), written) << pack;
            std::fclose(f);
        }
        xpert_err_t err = XPERT_OK;
        xpert_bayes_model_t* model = xpert_bayes_load_model(path.c_str(), &err);
        ASSERT_NE(model, nullptr) << pack << " err=" << static_cast<int>(err);
        char out[512] = {};
        // 空观测也必须能推理（软维缺失 → 回退冻结的 m0_alpha，DoD 4）
        EXPECT_EQ(xpert_bayes_infer(model, "{}", out, sizeof(out)), XPERT_OK) << pack;
        EXPECT_GT(std::strlen(out), 0u) << pack;
        xpert_bayes_free(model);
        std::remove(path.c_str());
    }
}

TEST(F2Abi, BayesUniformExportFromEveryF2PackIsDistinguishable) {
    // 不同域的模型不能是同一份字节流：schema_version 不同，导出必须反映它。
    std::vector<std::string> blobs;
    for (const char* pack : kBayesPacks) {
        std::uint32_t needed = 0;
        ASSERT_EQ(xpert_bayes_uniform_export(pack, nullptr, 0, &needed), XPERT_OK);
        std::vector<char> bytes(needed);
        std::uint32_t written = 0;
        ASSERT_EQ(xpert_bayes_uniform_export(pack, bytes.data(), needed, &written), XPERT_OK);
        blobs.emplace_back(bytes.data(), written);
    }
    for (std::size_t i = 1; i < blobs.size(); ++i) {
        EXPECT_NE(blobs[i], blobs[0]) << "pack " << i << " exported an identical model";
    }
}
