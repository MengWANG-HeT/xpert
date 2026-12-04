// xpert manifest dump CLI (project-owned: the compliance mirror is tracked, so the
// tool that produces it must be too).
//
// Emits one manifest JSON per line as `pack_id\tjson`. gen_compliance.py
// compiles and runs this to extract the single source of truth (PackManifest)
// without linking the Bayesian engine (all inputs are header-only).

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <type_traits>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/pack/domain_list.hpp"
#include "xpert/pack/manifest_json.hpp"

namespace {

void emit(const char* id, const xpert::PackManifest& m) {
    const std::string j = xpert::manifest_to_json(m);
    std::printf("%s\t%s\n", id, j.c_str());
}

// 均匀先验的**真实**分布：走引擎自己的 infer_attribute（空观测 → 缺失回退 → m0_alpha →
// 归一化），而不是在这里另算一遍 1/K。另算一遍的图与推理是两个真相，而这张图存在的
// 意义正是让读者看到推理实际会返回什么。
//
// 输出一行 `pack_id\t{json}`，attributes[] 每项含 target / values / probs / conservative。
void emit_prior(const char* id, const xpert::bayes::Model& model) {
    xpert::bayes::Json empty_obs;
    empty_obs.kind = xpert::bayes::Json::Kind::Object;
    std::map<std::string, xpert::bayes::AttrDist> dists;

    std::string json = "{\"schema_version\":\"" + model.schema_version + "\",\"attributes\":[";
    bool first_attr = true;
    for (const auto& target : model.topology_order) {
        const auto d = xpert::bayes::infer_attribute(model, empty_obs, target, dists);
        if (!d.has_value()) {
            continue;
        }
        if (!first_attr) {
            json += ',';
        }
        first_attr = false;
        json += "{\"target\":\"" + target + "\",\"values\":[";
        for (std::size_t i = 0; i < d.value().values.size(); ++i) {
            if (i != 0) {
                json += ',';
            }
            json += "\"" + d.value().values[i].get_string() + "\"";
        }
        json += "],\"probs\":[";
        for (std::size_t i = 0; i < d.value().probs.size(); ++i) {
            if (i != 0) {
                json += ',';
            }
            json += std::to_string(d.value().probs[i]);
        }
        json += "]}";
    }
    json += "]}";
    std::printf("%s\t%s\n", id, json.c_str());
}

} // namespace

// 遍历域清单，单一事实源在 PackManifest。
//
// dump key 曾经不是 id，而是 id 加 `_rule`/`_bayes` —— 因为两个烘干机包的 manifest id
// 都叫 "dryer"，导出层只能自己加后缀把它们分开。那个后缀是**补丁**，代价有两个：
//   * `xpert_pack_manifest_json("dryer")` 先查规则包，贝叶斯包因此**根本取不到**（I28）；
//   * 后缀是约定，不是数据：mirror 文件名靠它去重，而 `id` 字段仍然重复，于是
//     `claim_gate` C7 无法回答「这条 claim 说的是哪个包」。
// 现在 manifest id 本身唯一（`dryer_rule` / `dryer_bayes`），key 就是 id，后缀补丁删除：
// 一个包一个地址，文件干、`id` 字段、C ABI 参数三者相同。
int main(int argc, char** argv) {
    const bool priors = argc > 1 && std::strcmp(argv[1], "--priors") == 0;
    if (priors) {
        xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
            using Pack = std::remove_pointer_t<decltype(tag)>;
            emit_prior(std::string(Pack::manifest().id).c_str(), Pack::make_uniform_model());
        });
        return 0;
    }
    xpert::for_each_type(xpert::RulePackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::PackManifest m = Pack::manifest();
        emit(std::string(m.id).c_str(), m);
    });
    xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::PackManifest m = Pack::manifest();
        emit(std::string(m.id).c_str(), m);
    });
    return 0;
}
