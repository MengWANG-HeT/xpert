#pragma once

/**
 * @brief xpert F2 域包符合性检测框架（G15，7 条 DoD 的代码侧）。
 *
 * 框架只做「遍历 + 断言」，语义由每域自持（域自治，D-26 / G17）。契约如下：
 *
 *  RulePack（F2，五件套之外）：
 *   - `using Input` / `using Output`
 *   - `static Output evaluate(const Input&)`
 *   - `static std::size_t input_case_count()`          // DoD 3 穷举
 *   - `static Input input_case(std::size_t)`           // DoD 3 穷举
 *   - `static Name output_label(const Output&)`        // DoD 2 输出已定义
 *   - `static bool input_is_unknown(const Input&)`     // DoD 4 保守回退
 *   - `static bool is_conservative(const Output&)`     // DoD 4 保守回退
 *   - `static PackManifest manifest()`
 *
 *  BayesPack（F2，七件套之外）：
 *   - `static bayes::Model make_uniform_model()`       // DoD 4/6 均匀先验
 *   - `static PackManifest manifest()`
 *
 * 扩展契约用 void_t 探测（C++17 无 concept）；未提供的域降级跳过对应检测，
 * 便于框架先行、域包在数据层逐步补全（G0「空骨架先行」的精神）。
 *
 * @since 0.1
 */

#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "xpert/core/names.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/pack.hpp"

namespace xpert {

// ---------------------------------------------------------------------------
// 能力探测（void_t SFINAE）
// ---------------------------------------------------------------------------

template <typename Pack, typename = void> struct HasRuleDecisionTable : std::false_type {};

template <typename Pack>
struct HasRuleDecisionTable<Pack,
                            std::void_t<decltype(Pack::input_case_count()), decltype(Pack::input_case(std::size_t{})),
                                        decltype(Pack::output_label(std::declval<typename Pack::Output>()))>>
    : std::true_type {};

template <typename Pack, typename = void> struct HasRuleConservative : std::false_type {};

template <typename Pack>
struct HasRuleConservative<Pack, std::void_t<decltype(Pack::input_is_unknown(std::declval<typename Pack::Input>())),
                                             decltype(Pack::is_conservative(std::declval<typename Pack::Output>()))>>
    : std::true_type {};

template <typename Pack, typename = void> struct HasBayesUniformModel : std::false_type {};

template <typename Pack>
struct HasBayesUniformModel<Pack, std::void_t<decltype(Pack::make_uniform_model())>> : std::true_type {};

// ---------------------------------------------------------------------------
// 检测报告
// ---------------------------------------------------------------------------

/** 一个域包的符合性检测结果。 */
struct ConformanceReport {
    std::string pack;
    std::vector<std::string> failures;

    [[nodiscard]] bool ok() const { return failures.empty(); }
};

namespace detail {

inline void check_manifest_fields(const PackManifest& m, ConformanceReport& r) {
    if (m.id.empty()) {
        r.failures.push_back("manifest.id empty");
    }
    if (m.version.empty()) {
        r.failures.push_back("manifest.version empty");
    }
    if (m.claims.empty()) {
        r.failures.push_back("manifest.claims empty (DoD 1)");
    }
    for (std::size_t i = 0; i < m.claims.size(); ++i) {
        if (m.claims[i].claim.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].claim empty");
        }
        if (m.claims[i].artifact.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].artifact empty (G16)");
        }
        if (m.claims[i].falsifier.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].falsifier empty (G16)");
        }
    }
    if (m.sources.empty()) {
        r.failures.push_back("manifest.sources empty (G16: 每条规则需 src/assumption)");
    }
}

inline std::vector<float> probs_of(const bayes::Json& dist) {
    std::vector<float> out;
    const bayes::Json& probs = dist.at("probs");
    if (!probs.is_array()) {
        return out;
    }
    out.reserve(probs.arr.size());
    for (const bayes::Json& p : probs.arr) {
        out.push_back(static_cast<float>(p.get_float()));
    }
    return out;
}

} // namespace detail

// ---------------------------------------------------------------------------
// 检测入口
// ---------------------------------------------------------------------------

/** 检测 F2 规则包：DoD 1/2/3/4（代码侧）。 */
template <typename Pack> ConformanceReport check_rule_pack() {
    ConformanceReport r;
    r.pack = std::string(Pack::manifest().id);
    if (!is_rule_pack_v<Pack>) {
        r.failures.push_back("rule five-piece missing (DoD 1)");
    }
    detail::check_manifest_fields(Pack::manifest(), r);

    if constexpr (HasRuleDecisionTable<Pack>::value && HasRuleConservative<Pack>::value) {
        const std::size_t n = Pack::input_case_count();
        if (n == 0) {
            r.failures.push_back("input_case_count() == 0 (DoD 3)");
        }
        for (std::size_t i = 0; i < n; ++i) {
            const auto in = Pack::input_case(i);
            const auto out = Pack::evaluate(in);
            if (Pack::output_label(out).empty()) {
                r.failures.push_back("case " + std::to_string(i) + " output undefined (DoD 2/3)");
            }
            if (Pack::input_is_unknown(in) && !Pack::is_conservative(out)) {
                r.failures.push_back("case " + std::to_string(i) + " unknown -> non-conservative (DoD 4)");
            }
        }
    }
    return r;
}

/** 检测 F2 贝叶斯包：DoD 1/4/6（代码侧）。 */
template <typename Pack> ConformanceReport check_bayes_pack() {
    ConformanceReport r;
    r.pack = std::string(Pack::manifest().id);
    if (!is_bayes_pack_v<Pack>) {
        r.failures.push_back("bayes seven-piece missing (DoD 1)");
    }
    detail::check_manifest_fields(Pack::manifest(), r);

    if constexpr (HasBayesUniformModel<Pack>::value) {
        const bayes::Model m = Pack::make_uniform_model();
        if (m.schema_version.empty()) {
            r.failures.push_back("uniform model schema_version empty");
        }
        if (m.topology_order.empty()) {
            r.failures.push_back("uniform model topology_order empty");
        }
        for (const auto& kv : m.attributes) {
            const auto alpha_it = kv.second.arrays.find("alpha");
            if (alpha_it == kv.second.arrays.end()) {
                r.failures.push_back("attribute '" + kv.first + "' has no alpha array");
                continue;
            }
            if (!bayes::is_empty_cell(alpha_it->second, 0)) {
                r.failures.push_back("attribute '" + kv.first + "' alpha not uniform (DoD 4)");
            }
        }
        // 空观测 infer → 均匀 → argmax 取第一索引（tie-break 契约，DoD 6）。
        const bayes::InferenceRequest empty_obs;
        const auto rec = bayes::infer(m, empty_obs);
        if (!rec.has_value()) {
            r.failures.push_back("uniform infer failed: err " + std::to_string(static_cast<int>(rec.error())));
        } else {
            for (const auto& target : m.topology_order) {
                const std::vector<float> probs = detail::probs_of(rec.value().dists.at(target));
                if (!probs.empty() && bayes::argmax_index(probs) != 0) {
                    r.failures.push_back("target '" + target + "' uniform argmax != 0 (DoD 6)");
                }
            }
        }
    }
    return r;
}

} // namespace xpert
