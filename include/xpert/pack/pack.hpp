#pragma once

/**
 * @brief xpert 域包契约：`RulePack`（五件套）与 `BayesPack`（model.bin schema）。
 *
 * 两者都提供 `manifest()` 与域级输入/输出词表；新增域 = 新增域包，不改 core。
 *
 * @since 0.1
 */

#include <type_traits>
#include <utility>

namespace xpert {

namespace detail {

/** RulePack 五件套检测：Vocabulary / Derivation / Policy / ThresholdRoles / Messages。 */
template <typename Pack, typename = void> struct IsRulePack : std::false_type {};

template <typename Pack>
struct IsRulePack<Pack, std::void_t<typename Pack::Vocabulary, typename Pack::Derivation, typename Pack::Policy,
                                    typename Pack::ThresholdRoles, typename Pack::Messages>> : std::true_type {};

/** BayesPack schema 检测：attributes / condition_schema / support / gate / constraints / topology_order / shared。 */
template <typename Pack, typename = void> struct IsBayesPack : std::false_type {};

template <typename Pack>
struct IsBayesPack<Pack, std::void_t<typename Pack::Attributes, typename Pack::ConditionSchema, typename Pack::Support,
                                     typename Pack::Gate, typename Pack::Constraints, typename Pack::TopologyOrder,
                                     typename Pack::Shared>> : std::true_type {};

} // namespace detail

template <typename Pack> constexpr bool is_rule_pack_v = detail::IsRulePack<Pack>::value;

template <typename Pack> constexpr bool is_bayes_pack_v = detail::IsBayesPack<Pack>::value;

} // namespace xpert
