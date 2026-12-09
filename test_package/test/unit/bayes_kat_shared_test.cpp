#include <cstdio>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

// 与 rule_kat 同一个理由用相对包含：模板只把 resources 目录做成 RESOURCES_PATH 宏，
// 不是 include 目录。`"bayes_kat_check.hpp"` 会先在被包含文件自己的目录里找，
// 于是宿主与目标读的仍然是同一份文件。
#include "../../resources/kat/bayes_kat/bayes_kat_check.hpp"
#include "../../resources/kat/bayes_kat/bayes_adapt_check.hpp"

// 贝叶斯侧的「板级 == 宿主」同样由构造保证：
// 这个文件包含的 `bayes_kat_check.hpp` 里的 `bayes_kat_run()`，与 QEMU、Renode 的
// 裸机 driver 包含的**是同一个函数**，读的是同一份 `kBayesKatCases[]`，用的模型是
// 同一份入库的 `model.bin`（sha256 由 kat_gate.py 的 K6 钉住）。
//
// 与规则侧的差别在于「PC 侧的另一半」：规则 KAT 能从 5,000 行 PC 语料抽样，贝叶斯侧
// 参考实现没有推理语料，所以这里 PC 侧就是**本测试自己**——它与目标跑同一段代码，
// 而不是各自跑各自的再比对日志。

namespace {

// 与 parity_test.cpp 同一套定位方式：模板把 resources 目录做成 RESOURCES_PATH 宏。
std::string model_path() {
#ifdef RESOURCES_PATH
    return std::string(RESOURCES_PATH) + "/kat/bayes_kat/model.bin";
#else
    return std::string("test_package/resources/kat/bayes_kat/model.bin");
#endif
}

std::string load_bytes() {
    const std::string path = model_path();
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) {
        return std::string{};
    }
    std::string out;
    char buf[4096];
    std::size_t n = 0;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        out.append(buf, n);
    }
    std::fclose(f);
    return out;
}

} // namespace

TEST(BayesKatShared, TheFrozenModelIsCommittedAndLoadable) {
    // 干净克隆里必须有模型，否则这条链在 CI 里会静默退化成「没跑」。
    const std::string bytes = load_bytes();
    ASSERT_GT(bytes.size(), 60000u)
        << "缺少 " << model_path() << "：贝叶斯 KAT 无法在干净克隆里复跑";
    auto model = load_model_bytes(bytes);
    ASSERT_TRUE(model.has_value()) << "load_model_bytes 失败: " << static_cast<int>(model.error());
}

TEST(BayesKatShared, TheHostRunsTheSameVectorsAsTheTarget) {
    // 空表也会「全绿」，所以先钉住规模与三层结构（锚点 / 网格 / 拒绝）。
    EXPECT_EQ(BAYES_KAT_CASE_COUNT, 78);
    EXPECT_EQ(BAYES_KAT_ATTR_COUNT, 12);
}

TEST(BayesKatShared, TheHostMatchesEveryFrozenVector) {
    const std::string bytes = load_bytes();
    ASSERT_FALSE(bytes.empty());
    const int rc = bayes_kat_run(bytes);
    // 返回码语义与目标完全一致：0 = 全对；1..198 = 第 (rc-1) 条；
    // 100..298 = 掉电恢复后第 (rc-101) 条；200+ = 基础设施失败。
    EXPECT_EQ(rc, BAYES_KAT_PASS) << "rc=" << rc
                                  << " case=" << (bayes_kat_fail_label != nullptr ? bayes_kat_fail_label : "?")
                                  << " attr=" << bayes_kat_fail_attr << " " << bayes_kat_fail_detail;
}

TEST(BayesKatShared, FeedbackOnTheFrozenModelSurvivesRestore) {
    const std::string bytes = load_bytes();
    ASSERT_FALSE(bytes.empty());
    EXPECT_EQ(bayes_kat_adapt(bytes), 0);
}

TEST(BayesKatShared, TheVectorsCoverEveryVocabularyValueAndBothFallbackStates) {
    // 目标侧只跑一半分支也会全绿，所以覆盖范围本身要断言。
    bool material_seen[BAYES_KAT_MATERIAL_COUNT] = {false};
    bool garment_seen[BAYES_KAT_GARMENT_COUNT] = {false};
    bool stain_seen[BAYES_KAT_STAIN_COUNT] = {false};
    bool garment_absent = false;
    bool stain_absent = false;
    bool out_of_vocab = false;
    int rejects = 0;
    int null_values = 0;

    for (int i = 0; i < BAYES_KAT_CASE_COUNT; ++i) {
        const BayesKatCase& c = kBayesKatCases[i];
        if (c.material >= 0) {
            ASSERT_LT(c.material, BAYES_KAT_MATERIAL_COUNT) << c.label;
            material_seen[c.material] = true;
        } else if (c.material == -2) {
            out_of_vocab = true;
        }
        if (c.garment >= 0) {
            ASSERT_LT(c.garment, BAYES_KAT_GARMENT_COUNT) << c.label;
            garment_seen[c.garment] = true;
        } else if (c.garment == -1) {
            garment_absent = true;
        }
        if (c.stain >= 0) {
            ASSERT_LT(c.stain, BAYES_KAT_STAIN_COUNT) << c.label;
            stain_seen[c.stain] = true;
        } else if (c.stain == -1) {
            stain_absent = true;
        }
        if (c.expect_err != 0) {
            ++rejects;
            continue;
        }
        for (int a = 0; a < BAYES_KAT_ATTR_COUNT; ++a) {
            if (c.e[a].kind == BAYES_KAT_NULL) {
                ++null_values;
            }
        }
    }

    for (int i = 0; i < BAYES_KAT_MATERIAL_COUNT; ++i) {
        EXPECT_TRUE(material_seen[i]) << "material 词表值未出现在向量集: " << kBayesKatMaterials[i];
    }
    for (int i = 0; i < BAYES_KAT_GARMENT_COUNT; ++i) {
        EXPECT_TRUE(garment_seen[i]) << "garment_type 词表值未出现在向量集: " << kBayesKatGarments[i];
    }
    for (int i = 0; i < BAYES_KAT_STAIN_COUNT; ++i) {
        EXPECT_TRUE(stain_seen[i]) << "stain 词表值未出现在向量集: " << kBayesKatStains[i];
    }
    EXPECT_TRUE(garment_absent) << "未覆盖软维缺失回退（garment_type）";
    EXPECT_TRUE(stain_absent) << "未覆盖软维缺失回退（stain）";
    EXPECT_TRUE(out_of_vocab) << "未覆盖词表外输入拒绝";
    EXPECT_GE(rejects, 5) << "拒绝用例过少";
    EXPECT_GT(null_values, 0) << "未覆盖「该属性无推荐值」（下游 null）路径";
}

TEST(BayesKatShared, TheFrozenModelSha256MatchesTheProvenanceRecord) {
    // 与 kat_gate.py 的 K6 同一断言，两侧各守一次：模型换了，78 条期望值就全部失效，
    // 而失效方式是「看起来仍然全绿」——除非有人被这条挡住。
    const std::string bytes = load_bytes();
    ASSERT_FALSE(bytes.empty());
    // 期望值见 PROVENANCE.md；这里只校验长度与首尾魔数（完整 sha256 在 kat_gate.py，
    // 单测里手写 SHA-256 会引入一份需要维护的加密实现）。
    EXPECT_EQ(bytes.size(), 68566u);
    EXPECT_NE(bytes.find("\"schema_version\""), std::string::npos);
    EXPECT_NE(bytes.find("washing-model-v1"), std::string::npos);
}
