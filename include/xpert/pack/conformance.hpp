#pragma once

/**
 * @ingroup group_pack
 * @file conformance.hpp
 *
 * @brief [en] The conformance check: a pack against the contract it declares about itself.
 * @brief [zh] 符合性检查：按包自己声明的契约逐条求证，把差距写成句子回报。
 * @warning [en] `ok()` is `failures.empty()` and ignores `skipped`, so a pack that implements none of the optional members reports as ok: the checks that could not run are listed in `skipped` and counted nowhere.
 * @warning [zh] `ok()` 就是 `failures.empty()`，不看 `skipped`，所以一个可选成员都没实现的包也报告为 ok：跑不了的检查只是列在 `skipped` 里，不参与任何判断。
 * @warning [en] `check_rule_pack` returns at the fidelity gate before it records anything, so a reference-aligned rule pack's report has an empty `skipped` too: a fully checked report and one where the case-count, conservative-fallback and exhaustiveness checks never ran differ only in `failures`. `check_bayes_pack` has no such gate.
 * @warning [zh] `check_rule_pack` 在保真度闸门处就返回，还没有记录任何跳过项，所以参考对齐的规则包 `skipped` 也是空的：一份完整检查过的报告，和一份用例计数、保守回退、穷尽性都没跑的报告，只在 `failures` 上不同。`check_bayes_pack` 没有这道闸门。
 * @note [en] Every capability here is a `void_t` probe on a pack's members and both entry points are header-only templates, so nothing in this file allocates per call beyond the `std::string` and `std::vector` sentences it builds in the report.
 * @note [zh] 这里每项能力都是对包成员做 `void_t` 探测，两个入口都是 header-only 模板；除了报告里拼出的 `std::string` 与 `std::vector` 句子，本文件每次调用不再额外分配。
 * @since 0.1.0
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

/** How many sources one domain may declare; past this the list stops being a short, reviewed set. */
inline constexpr std::size_t kMaxSourcesPerDomain = 8;

/** How many input combinations one check may enumerate; past this the declared dimensions
 * describe a larger input space than the domain really has. */
inline constexpr std::size_t kMaxConformanceCases = 4096;

inline void check_manifest_fields(const PackManifest& m, ConformanceReport& r) {
    if (m.id.empty()) {
        r.failures.push_back("manifest.id empty");
    }
    if (m.version.empty()) {
        r.failures.push_back("manifest.version empty");
    }
    if (m.claims.empty()) {
        r.failures.push_back("manifest.claims empty");
    }
    for (std::size_t i = 0; i < m.claims.size(); ++i) {
        if (m.claims[i].claim.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].claim empty");
        }
        if (m.claims[i].artifact.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].artifact empty");
        }
        if (m.claims[i].falsifier.empty()) {
            r.failures.push_back("claim[" + std::to_string(i) + "].falsifier empty");
        }
    }
    if (m.sources.empty()) {
        r.failures.push_back("manifest.sources empty (every rule needs a source or a stated assumption)");
    }
    if (m.sources.size() > kMaxSourcesPerDomain) {
        r.failures.push_back("manifest.sources has " + std::to_string(m.sources.size()) + " entries, more than the " +
                             std::to_string(kMaxSourcesPerDomain) + " a domain may declare");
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

/** 检查未标定的规则包：清单、用例、标签与保守回退（代码侧）。 */
template <typename Pack> ConformanceReport check_rule_pack() {
    ConformanceReport r;
    const PackManifest m = Pack::manifest();
    r.pack = std::string(m.id);
    if (!is_rule_pack_v<Pack>) {
        r.failures.push_back("rule pack does not declare all five required pieces");
    }
    detail::check_manifest_fields(m, r);

    // 参考对齐的域用对拍和冻结向量取证，这里的决策表契约不适用于它：
    // 洗衣机有 18 材质 × 12 构造的输入空间，`input_dim_sizes()` 对它没有意义。
    // 契约只约束未标定的示例——「谁来证」按校准程度分工，不按文件分发。
    if (m.fidelity != Fidelity::Skeleton) {
        return r;
    }

    if constexpr (HasRuleDecisionTable<Pack>::value && HasRuleConservative<Pack>::value) {
        const std::size_t n = Pack::input_case_count();
        if (n == 0) {
            r.failures.push_back("input_case_count() == 0");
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
                r.failures.push_back("input_dim_sizes() declares a zero-sized dimension");
            } else if (product > detail::kMaxConformanceCases) {
                r.failures.push_back("input_dim_sizes() product exceeds " +
                                     std::to_string(detail::kMaxConformanceCases) +
                                     " cases; declare fewer dimensions or an explicit bounded enumeration");
            } else if (product != n) {
                r.failures.push_back("input_case_count() = " + std::to_string(n) +
                                     " but the declared dimensions give " + std::to_string(product) +
                                     " combinations -- the table is not exhaustive");
            }
        } else {
            r.skipped.push_back("no input_dim_sizes(), so exhaustiveness is asserted rather than checked");
        }

        std::vector<std::string> observed;
        observed.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            const auto in = Pack::input_case(i);
            const auto out = Pack::evaluate(in);
            const std::string label(Pack::output_label(out));
            if (label.empty()) {
                r.failures.push_back("case " + std::to_string(i) + " output undefined");
            } else {
                observed.push_back(label);
            }
            if (Pack::input_is_unknown(in) && !Pack::is_conservative(out)) {
                r.failures.push_back("case " + std::to_string(i) + " unknown -> non-conservative");
            }
        }

        // B1：词表完整性（每个值有名字）+ 可达性（每个声明的值都被某个输入组合产出）。
        if constexpr (HasRuleOutputLabels<Pack>::value) {
            const auto labels = Pack::output_labels();
            if (labels.size() == 0) {
                r.failures.push_back("output_labels() is empty");
            }
            for (std::size_t i = 0; i < labels.size(); ++i) {
                const std::string declared(labels[i]);
                if (declared.empty()) {
                    r.failures.push_back("output_labels()[" + std::to_string(i) + "] is empty");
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
                        "' is declared but no input combination produces it (a declared value must be reachable)");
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
                                         "' that output_labels() never declares (a value with no name)");
                }
            }
        } else {
            r.skipped.push_back("no output_labels(), so the label checks did not run");
        }
    }
    if constexpr (!(HasRuleDecisionTable<Pack>::value && HasRuleConservative<Pack>::value)) {
        r.skipped.push_back(
            "no decision table or conservative predicate, so the case, label and fallback checks did not run");
    }
    return r;
}

/** 检查未标定的贝叶斯包：清单、保守回退与均匀先验（代码侧）。 */
template <typename Pack> ConformanceReport check_bayes_pack() {
    ConformanceReport r;
    r.pack = std::string(Pack::manifest().id);
    if (!is_bayes_pack_v<Pack>) {
        r.failures.push_back("Bayesian pack does not declare all seven required pieces");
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
                r.failures.push_back("attribute '" + kv.first + "' alpha not uniform");
            }

            // A2：回退值 = support 的第 0 项（argmax 平局取最小索引是冻结契约），
            // 所以「回退是保守的」只能由 support 顺序保证。把这条不变量写在决定答案的
            // 那份数据里，而不是写在注释里：重排 categories 而忘记同步就会红。
            const bayes::Json& support = kv.second.support;
            if (!support.is_object()) {
                r.failures.push_back("attribute '" + kv.first + "' has no support object");
                continue;
            }
            const bayes::Json& ci = support.at("conservative_index");
            if (ci.is_null()) {
                r.failures.push_back("attribute '" + kv.first +
                                     "' declares no support.conservative_index; the fallback value is support[0] and "
                                     "nothing states that it is the conservative one");
            } else if (ci.get_int() != 0) {
                r.failures.push_back("attribute '" + kv.first +
                                     "' declares support.conservative_index = " + std::to_string(ci.get_int()) +
                                     " but the uniform fallback returns support[0], which is not conservative");
            }
        }
        // 空观测 → 每属性走「缺失回退」→ m0_alpha（均匀）→ argmax 取最小索引。
        //
        // 这里调 infer_attribute（单属性）而不是 infer()：本检查只关心「空观测落到均匀先验」
        // 这一条，不需要整条请求的组装与门控。infer() 的入参校验自 infer.hpp:929 起已由
        // model 的 condition_schema 派生，不再含域名字，所以别的域也能问。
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
                r.failures.push_back("target '" + target + "' uniform distribution is empty");
                continue;
            }
            if (bayes::argmax_index(probs) != 0) {
                r.failures.push_back("target '" + target + "' uniform argmax != 0");
            }
            // 页面上那张「均匀先验概率图」画的必须是真实分布。若某个先验其实不平
            // （例如 alpha 不是全等，或 m0_alpha 带偏），argmax 仍可能是 0 而检查全绿，
            // 而图会与推理不一致 —— 图和数据各有各的真相。这里断言确实等概率。
            const float equal_share = 1.0f / static_cast<float>(probs.size());
            for (std::size_t i = 0; i < probs.size(); ++i) {
                const float diff = probs[i] - equal_share;
                if (diff > 1.0e-5f || diff < -1.0e-5f) {
                    r.failures.push_back("target '" + target + "' is not uniform: p[" + std::to_string(i) + "] = " +
                                         std::to_string(probs[i]) + ", expected " + std::to_string(equal_share) +
                                         " (the prior figure would then disagree with the engine)");
                    break;
                }
            }
            // 回退给出的值必须就是 support[0]：这条把「顺序即答案」钉在数据上。
            const bayes::Json expected = bayes::value_at(m.attributes.at(target), 0);
            if (!d.value().values.empty() && !bayes::json_equal(d.value().values[0], expected)) {
                r.failures.push_back("target '" + target +
                                     "' fallback value is not support[0]; the declared order does not answer the "
                                     "fallback");
            }
        }
    } else {
        r.skipped.push_back("no make_uniform_model(), so the Bayesian fallback checks did not run");
    }
    return r;
}

} // namespace xpert
