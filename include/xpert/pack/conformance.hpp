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
 *   - `static etl::span<const std::size_t> input_dim_sizes()`  // DoD 3 穷尽性分母
 *   - `static etl::span<const Name> output_labels()`   // DoD 2 每个值有名字
 *   - `static Name output_label(const Output&)`        // DoD 2 输出已定义
 *   - `static bool input_is_unknown(const Input&)`     // DoD 4 保守回退
 *   - `static bool is_conservative(const Output&)`     // DoD 4 保守回退
 *   - `static PackManifest manifest()`
 *
 *  BayesPack（F2，七件套之外）：
 *   - `static bayes::Model make_uniform_model()`       // DoD 4/6 均匀先验
 *   - `static PackManifest manifest()`
 *
 * 扩展契约用 void_t 探测（C++17 无 concept）。**缺契约不是通过，也不是失败**：
 * 它进 `ConformanceReport::skipped` 并被计数。`conformance_test.cpp` 里有一张
 * 显式的「还不完整的包」清单，P14 每推进一批就少一行，清空即 9/9 —— 于是
 * 「还没做」是被点名的，而不是静默消失的。
 *
 * 两条判据值得单独说明，因为它们都是「绿而不真」的历史形状：
 *  - DoD 3 只信 `input_case_count()` 等于「域自述穷尽」，那句话无法证伪；
 *    声明 `input_dim_sizes()` 后，笛卡尔积是分母，两者不等即红（A1）。
 *  - DoD 4 的贝叶斯侧：argmax 平局取最小索引是冻结契约，所以回退值恒为
 *    `support[0]`；「它是保守的」只能由 `support.conservative_index == 0`
 *    在**决定答案的那份数据里**声明并检查，否则把 categories 重排一次就静默变危险（A2）。
 *
 * @since 0.1
 */

#include <cstddef>
#include <map>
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

/** A1：声明的输入维度尺寸 —— 决策表「穷尽」的分母，缺它就只剩域的自述。 */
template <typename Pack, typename = void> struct HasRuleDimSizes : std::false_type {};

template <typename Pack>
struct HasRuleDimSizes<Pack, std::void_t<decltype(Pack::input_dim_sizes())>> : std::true_type {};

/** B1：声明的输出域全部标签 —— 词表完整性（每个值有名字）与可达性的底账。 */
template <typename Pack, typename = void> struct HasRuleOutputLabels : std::false_type {};

template <typename Pack>
struct HasRuleOutputLabels<Pack, std::void_t<decltype(Pack::output_labels())>> : std::true_type {};

// ---------------------------------------------------------------------------
// 检测报告
// ---------------------------------------------------------------------------

/** 一个域包的符合性检测结果。 */
struct ConformanceReport {
    std::string pack;
    std::vector<std::string> failures;
    /** 契约缺失而**没法查**的项（不是通过，也不是失败）。P14 收尾要求它为空。 */
    std::vector<std::string> skipped;

    [[nodiscard]] bool ok() const { return failures.empty(); }
};

namespace detail {

/** §7.6：每域来源数上限。超过就没有做完「时间盒 + ≤8 条」的纪律。 */
inline constexpr std::size_t kMaxSourcesPerDomain = 8;

/** A1：一次符合性检查最多枚举多少组合。超过说明维度声明得比域的真实输入空间大。 */
inline constexpr std::size_t kMaxConformanceCases = 4096;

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
    if (m.sources.size() > kMaxSourcesPerDomain) {
        r.failures.push_back("manifest.sources has " + std::to_string(m.sources.size()) +
                             " entries, §7.6 caps a domain at " + std::to_string(kMaxSourcesPerDomain));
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
    const PackManifest m = Pack::manifest();
    r.pack = std::string(m.id);
    if (!is_rule_pack_v<Pack>) {
        r.failures.push_back("rule five-piece missing (DoD 1)");
    }
    detail::check_manifest_fields(m, r);

    // F1 定稿域的取证渠道是 parity/KAT（G3），不是这里的决策表契约：
    // 洗衣机有 18 材质 × 12 构造的输入空间，`input_dim_sizes()` 对它没有意义。
    // 契约只约束 F2（Skeleton）——「谁来证」按保真度分工，不按文件分发。
    if (m.fidelity != Fidelity::Skeleton) {
        return r;
    }

    if constexpr (HasRuleDecisionTable<Pack>::value && HasRuleConservative<Pack>::value) {
        const std::size_t n = Pack::input_case_count();
        if (n == 0) {
            r.failures.push_back("input_case_count() == 0 (DoD 3)");
        }

        // A1：穷尽性。只信 input_case_count() 等于「域说自己穷尽」，而那句话无法证伪。
        // 声明每维尺寸后，笛卡尔积就是能不能穷尽的分母：两者不等即红。
        if constexpr (HasRuleDimSizes<Pack>::value) {
            const auto dims = Pack::input_dim_sizes();
            std::size_t product = dims.size() == 0 ? 0 : 1;
            for (std::size_t d = 0; d < dims.size(); ++d) {
                if (dims[d] == 0) {
                    product = 0;
                    break;
                }
                if (product > detail::kMaxConformanceCases / dims[d]) {
                    product = detail::kMaxConformanceCases + 1; // 溢出即视为过大
                    break;
                }
                product *= dims[d];
            }
            if (product == 0) {
                r.failures.push_back("input_dim_sizes() declares a zero-sized dimension (DoD 3)");
            } else if (product > detail::kMaxConformanceCases) {
                r.failures.push_back("input_dim_sizes() product exceeds " +
                                     std::to_string(detail::kMaxConformanceCases) +
                                     " cases; declare fewer dimensions or an explicit bounded enumeration");
            } else if (product != n) {
                r.failures.push_back("input_case_count() = " + std::to_string(n) +
                                     " but the declared dimensions give " + std::to_string(product) +
                                     " combinations -- the table is not exhaustive (DoD 3)");
            }
        } else {
            r.skipped.push_back("no input_dim_sizes(): exhaustiveness is asserted, not checked (DoD 3)");
        }

        std::vector<std::string> observed;
        observed.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            const auto in = Pack::input_case(i);
            const auto out = Pack::evaluate(in);
            const std::string label(Pack::output_label(out));
            if (label.empty()) {
                r.failures.push_back("case " + std::to_string(i) + " output undefined (DoD 2/3)");
            } else {
                observed.push_back(label);
            }
            if (Pack::input_is_unknown(in) && !Pack::is_conservative(out)) {
                r.failures.push_back("case " + std::to_string(i) + " unknown -> non-conservative (DoD 4)");
            }
        }

        // B1：词表完整性（每个值有名字）+ 可达性（每个声明的值都被某个输入组合产出）。
        if constexpr (HasRuleOutputLabels<Pack>::value) {
            const auto labels = Pack::output_labels();
            if (labels.size() == 0) {
                r.failures.push_back("output_labels() is empty (DoD 2)");
            }
            for (std::size_t i = 0; i < labels.size(); ++i) {
                const std::string declared(labels[i]);
                if (declared.empty()) {
                    r.failures.push_back("output_labels()[" + std::to_string(i) + "] is empty (DoD 2)");
                    continue;
                }
                bool produced = false;
                for (const std::string& seen : observed) {
                    if (seen == declared) {
                        produced = true;
                        break;
                    }
                }
                if (!produced) {
                    r.failures.push_back(
                        "output label '" + declared +
                        "' is declared but no input combination produces it (DoD 2: defined behaviour)");
                }
            }
            for (const std::string& seen : observed) {
                bool declared = false;
                for (std::size_t i = 0; i < labels.size(); ++i) {
                    if (std::string(labels[i]) == seen) {
                        declared = true;
                        break;
                    }
                }
                if (!declared) {
                    r.failures.push_back("case produces label '" + seen +
                                         "' that output_labels() never declares (DoD 2: a value with no name)");
                }
            }
        } else {
            r.skipped.push_back("no output_labels(): every output value must have a name (DoD 2)");
        }
    }
    if constexpr (!(HasRuleDecisionTable<Pack>::value && HasRuleConservative<Pack>::value)) {
        r.skipped.push_back("no decision table or conservative predicate: DoD 2/3/4 are not checked");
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

            // A2：回退值 = support 的第 0 项（argmax 平局取最小索引是冻结契约），
            // 所以「回退是保守的」只能由 support 顺序保证。把这条不变量写在决定答案的
            // 那份数据里，而不是写在注释里：重排 categories 而忘记同步就会红。
            const bayes::Json& support = kv.second.support;
            if (!support.is_object()) {
                r.failures.push_back("attribute '" + kv.first + "' has no support object (DoD 4)");
                continue;
            }
            const bayes::Json& ci = support.at("conservative_index");
            if (ci.is_null()) {
                r.failures.push_back("attribute '" + kv.first +
                                     "' declares no support.conservative_index; the fallback value is support[0] and "
                                     "nothing states that it is the conservative one (DoD 4)");
            } else if (ci.get_int() != 0) {
                r.failures.push_back("attribute '" + kv.first +
                                     "' declares support.conservative_index = " + std::to_string(ci.get_int()) +
                                     " but the uniform fallback returns support[0], which is not conservative (DoD 4)");
            }
        }
        // 空观测 → 每属性走「缺失回退」→ m0_alpha（均匀）→ argmax 取最小索引（DoD 4/6）。
        //
        // 这里调 infer_attribute（单属性）而不是 infer()：后者当前的入参校验是洗衣机形状的
        // （weight_kg / material），拿任何别的域去问都会得到 XPERT_ERR_FEEDBACK_RANGE，
        // 于是「9 个 F2 域的贝叶斯侧」只有编译、没有推理。这条限制已在 gaps 台账登记。
        bayes::Json empty_obs;
        empty_obs.kind = bayes::Json::Kind::Object;
        std::map<std::string, bayes::AttrDist> dists;
        for (const auto& target : m.topology_order) {
            const auto d = bayes::infer_attribute(m, empty_obs, target, dists);
            if (!d.has_value()) {
                r.failures.push_back("target '" + target + "' uniform inference failed: err " +
                                     std::to_string(static_cast<int>(d.error())));
                continue;
            }
            const std::vector<float> probs = d.value().probs;
            if (probs.empty()) {
                r.failures.push_back("target '" + target + "' uniform distribution is empty (DoD 6)");
                continue;
            }
            if (bayes::argmax_index(probs) != 0) {
                r.failures.push_back("target '" + target + "' uniform argmax != 0 (DoD 6)");
            }
            // B5：页面上那张「均匀先验概率图」画的必须是真实分布。若某个先验其实不平
            // （例如 alpha 不是全等，或 m0_alpha 带偏），argmax 仍可能是 0 而检查全绿，
            // 而图会与推理不一致 —— 图和数据各有各的真相。这里断言确实等概率。
            const float equal_share = 1.0f / static_cast<float>(probs.size());
            for (std::size_t i = 0; i < probs.size(); ++i) {
                const float diff = probs[i] - equal_share;
                if (diff > 1.0e-5f || diff < -1.0e-5f) {
                    r.failures.push_back("target '" + target + "' is not uniform: p[" + std::to_string(i) + "] = " +
                                         std::to_string(probs[i]) + ", expected " + std::to_string(equal_share) +
                                         " (B5: the prior figure would not match the engine)");
                    break;
                }
            }
            // 回退给出的值必须就是 support[0]：这条把「顺序即答案」钉在数据上。
            const bayes::Json expected = bayes::value_at(m.attributes.at(target), 0);
            if (!d.value().values.empty() && !bayes::json_equal(d.value().values[0], expected)) {
                r.failures.push_back("target '" + target +
                                     "' fallback value is not support[0]; the declared order does not answer the "
                                     "fallback (DoD 4)");
            }
        }
    } else {
        r.skipped.push_back("no make_uniform_model(): DoD 4/6 are not checked on the Bayesian side");
    }
    return r;
}

} // namespace xpert
