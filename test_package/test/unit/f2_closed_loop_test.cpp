#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <type_traits>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/update.hpp"
#include "xpert/pack/domain_list.hpp"

// 九个 F2 域的方法论闭环，一个包三组断言：
//   起点 = 均匀先验，argmax 取索引 0，而索引 0 在每个包里都是保守档
//   反馈 = 已知观测选到的那一格学得动，答案真的翻到被偏好的那一端
//   未知 = 空 cell 回退冻结，学完之后答案仍然不动
//
// 这三条必须对**每一个**包同时成立。只断言「导出成功 / 能加载 / 能推理」的测试会让
// 九个壳子全绿：一个条件维度为 0 的模型照样导出、加载、推理，只是永远学不动，
// argmax 永远等于索引 0。
namespace {

using xpert::bayes::apply_feedback;
using xpert::bayes::BayesFeedback;
using xpert::bayes::infer;
using xpert::bayes::Json;
using xpert::bayes::Model;

// 观测值必须包成 {available, value}：裸字符串在契约里是「不可用」，于是定位不到 cell，
// adapt 会静默地什么都不学，而测试看不出来。
Json modality(const std::string& value) {
    Json m;
    m.kind = Json::Kind::Object;
    Json v;
    v.kind = Json::Kind::Str;
    v.as_str = value;
    m.obj["value"] = v;
    // available 必须是整数：契约里 locate_observed_dim 读的是 get_int()，
    // 写成 1.0 会被当成「不可用」，于是 cell 定位失败、adapt 静默不学。
    Json a;
    a.kind = Json::Kind::Int;
    a.as_int = 1;
    m.obj["available"] = a;
    return m;
}

Json empty_object() {
    Json j;
    j.kind = Json::Kind::Object;
    return j;
}

// 每个包一个「最不保守」的类别与对应的观测。手写，所以另有一条测试证明这些名字
// 都真实存在——否则「找不到就跳过」会让本文件看起来是绿的。
struct Preference {
    const char* pack;
    const char* dim0_field;
    const char* dim0_value;
    const char* dim1_field;
    const char* dim1_value;
    const char* target;
    const char* preferred;
};

const Preference kPreferences[] = {
    {"dryer_bayes", "fabric", "wool", "load_size", "small", "temperature", "high"},
    {"dishwasher_bayes", "ware", "steel", "soil", "heavy", "program", "intensive70"},
    {"refrigerator_bayes", "food", "produce", "ambient", "cold", "level", "normal"},
    {"hvac_mode_bayes", "mode", "heat", "room_temp", "hot", "mode", "dry"},
    {"water_heater_bayes", "use", "shower", "inlet", "cold", "heat_level", "store60"},
    {"irrigation_bayes", "soil", "dry", "weather", "clear", "plan", "long"},
    {"ev_charging_bayes", "soc", "high", "window", "overnight", "plan", "defer"},
    {"maintenance_bayes", "condition", "nominal", "criticality", "supporting", "action", "monitor"},
    {"triage_bayes", "impact", "single", "blocking", "cosmetic", "priority", "deferred"},
};

struct PackCase {
    std::string id;
    Model model;
};

std::vector<PackCase> all_packs() {
    std::vector<PackCase> out;
    xpert::for_each_type(xpert::BayesPackList{}, [&out](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        out.push_back(PackCase{std::string(Pack::manifest().id), Pack::make_uniform_model()});
    });
    return out;
}

Model* find_pack(std::vector<PackCase>& packs, const char* id) {
    for (auto& c : packs) {
        if (c.id == id) {
            return &c.model;
        }
    }
    ADD_FAILURE() << "pack not in the domain list: " << id;
    return nullptr;
}

Json observation(const Preference& p) {
    Json obs;
    obs.kind = Json::Kind::Object;
    obs.obj[p.dim0_field] = modality(p.dim0_value);
    obs.obj[p.dim1_field] = modality(p.dim1_value);
    return obs;
}

void adapt_twelve_times(Model& model, const Preference& p) {
    const Json obs = observation(p);
    for (int i = 0; i < 12; ++i) {
        BayesFeedback fb;
        fb.observed = obs;
        fb.selections.kind = Json::Kind::Object;
        Json chosen;
        chosen.kind = Json::Kind::Str;
        chosen.as_str = p.preferred;
        fb.selections.obj[p.target] = chosen;
        ASSERT_EQ(apply_feedback(model, fb), XPERT_OK) << p.pack << " round " << i;
    }
}

// 分布是否仍然均匀（回退冻结的直接证据）。
bool is_uniform(const Json& dist) {
    const auto& probs = dist.obj.at("probs").arr;
    const float expected = 1.0F / static_cast<float>(probs.size());
    for (const auto& p : probs) {
        if (p.as_float < expected - 1e-5F || p.as_float > expected + 1e-5F) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST(F2ClosedLoop, EveryPackStartsAtItsConservativeIndex) {
    for (auto& c : all_packs()) {
        const auto out = infer(c.model, empty_object());
        ASSERT_TRUE(out.has_value()) << c.id;
        ASSERT_EQ(out.value().dists.kind, Json::Kind::Object) << c.id;
        for (const auto& target : c.model.topology_order) {
            const Json& dist = out.value().dists.obj.at(target);
            ASSERT_TRUE(is_uniform(dist)) << c.id << "/" << target << ": prior is not uniform";
            // 均匀先验 → argmax 取索引 0，而每个包的第 0 个类别就是保守档。
            const Json& cats = c.model.attributes.at(target).support.obj.at("categories");
            EXPECT_EQ(out.value().values.obj.at(target).as_str, cats.arr.at(0).as_str)
                << c.id << "/" << target;
        }
    }
}

TEST(F2ClosedLoop, EveryPackLearnsAKnownCellAndLeavesTheFallbackFrozen) {
    for (const auto& p : kPreferences) {
        auto packs = all_packs();
        Model* model = find_pack(packs, p.pack);
        ASSERT_NE(model, nullptr) << p.pack;

        const Json obs = observation(p);
        const auto before = infer(*model, obs);
        ASSERT_TRUE(before.has_value()) << p.pack;
        EXPECT_TRUE(is_uniform(before.value().dists.obj.at(p.target))) << p.pack;

        adapt_twelve_times(*model, p);

        const auto after = infer(*model, obs);
        ASSERT_TRUE(after.has_value()) << p.pack;
        EXPECT_EQ(after.value().values.obj.at(p.target).as_str, p.preferred)
            << p.pack << ": a known observation did not move the answer";
        EXPECT_FALSE(is_uniform(after.value().dists.obj.at(p.target))) << p.pack;

        // 同一份模型、同一组反馈之后，未知观测仍必须落在保守档（DoD 4 / D-09）。
        const auto unknown = infer(*model, empty_object());
        ASSERT_TRUE(unknown.has_value()) << p.pack;
        EXPECT_TRUE(is_uniform(unknown.value().dists.obj.at(p.target)))
            << p.pack << ": the empty-cell fallback learned";
        const Json& cats = model->attributes.at(p.target).support.obj.at("categories");
        EXPECT_EQ(unknown.value().values.obj.at(p.target).as_str, cats.arr.at(0).as_str)
            << p.pack << ": unreadable input stopped getting the safe answer";
    }
}

TEST(F2ClosedLoop, ThePreferenceTableNamesRealPacksCategoriesAndDimensions) {
    auto packs = all_packs();
    ASSERT_EQ(packs.size(), sizeof(kPreferences) / sizeof(kPreferences[0]));
    for (const auto& p : kPreferences) {
        Model* model = find_pack(packs, p.pack);
        ASSERT_NE(model, nullptr) << p.pack;
        ASSERT_EQ(model->attributes.count(p.target), 1u) << p.pack << "/" << p.target;
        const Json& cats = model->attributes.at(p.target).support.obj.at("categories");
        bool found = false;
        for (const auto& c : cats.arr) {
            found = found || c.as_str == p.preferred;
        }
        EXPECT_TRUE(found) << p.pack << ": " << p.preferred << " is not a declared category";

        std::vector<std::string> dims;
        for (const auto& dim : model->attributes.at(p.target).condition_schema.arr) {
            dims.push_back(dim.obj.at("name").as_str);
        }
        EXPECT_EQ(dims.size(), 2u) << p.pack << ": a dimensionless model cannot learn";
        for (const char* field : {p.dim0_field, p.dim1_field}) {
            bool has = false;
            for (const auto& d : dims) {
                has = has || d == field;
            }
            EXPECT_TRUE(has) << p.pack << ": no conditioning dimension " << field;
        }
    }
}
