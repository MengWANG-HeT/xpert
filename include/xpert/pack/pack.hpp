#pragma once

/**
 * @ingroup group_pack
 * @file pack.hpp
 *
 * @brief [en] The two pack traits: `RulePack` needs five member types, `BayesPack` needs seven.
 * @brief [zh] 两个包特征：`RulePack` 需五个成员类型，`BayesPack` 需七个。
 * @warning [en] The traits look only for member types, never for behaviour: a struct whose five members are all `using Vocabulary = int;` satisfies `is_rule_pack_v`, so a pass says nothing about what a pack produces and does not involve `manifest()` at all.
 * @warning [zh] 这两个特征只找成员类型，不找行为：五个成员都写成 `using Vocabulary = int;` 的结构体也满足 `is_rule_pack_v`，所以通过并不能说明这个包产出什么，也完全不涉及 `manifest()`。
 * @note [en] `std::void_t<...>` over nested type names evaluates at compile time and stores nothing, and this is a different question from the expression probe in `system.hpp`: this one asks what a pack declares, that one asks what a pack can be called with.
 * @note [zh] 对嵌套类型名做 `std::void_t<...>` 在编译期求值、不占存储；这和 `system.hpp` 里的表达式探测回答的是不同的问题：这里问包声明了什么，那里问包能被怎样调用。
 * @since 0.1.0
 */

#include <type_traits>
#include <utility>

namespace xpert {

namespace detail {

/**
 * @brief [en] The five-piece test for a rule pack: Vocabulary, Derivation, Policy, ThresholdRoles, Messages.
 * @brief [zh] RulePack 五件套检测：Vocabulary / Derivation / Policy / ThresholdRoles / Messages。
 */
template <typename Pack, typename = void> struct IsRulePack : std::false_type {};

template <typename Pack>
struct IsRulePack<Pack, std::void_t<typename Pack::Vocabulary, typename Pack::Derivation, typename Pack::Policy,
                                    typename Pack::ThresholdRoles, typename Pack::Messages>> : std::true_type {};

/**
 * @brief [en] The schema test for a Bayesian pack: attributes, condition_schema, support, gate, constraints, topology_order, shared.
 * @brief [zh] BayesPack schema 检测：attributes / condition_schema / support / gate / constraints / topology_order / shared。
 */
template <typename Pack, typename = void> struct IsBayesPack : std::false_type {};

template <typename Pack>
struct IsBayesPack<Pack, std::void_t<typename Pack::Attributes, typename Pack::ConditionSchema, typename Pack::Support,
                                     typename Pack::Gate, typename Pack::Constraints, typename Pack::TopologyOrder,
                                     typename Pack::Shared>> : std::true_type {};

} // namespace detail

template <typename Pack> constexpr bool is_rule_pack_v = detail::IsRulePack<Pack>::value;

template <typename Pack> constexpr bool is_bayes_pack_v = detail::IsBayesPack<Pack>::value;

} // namespace xpert
