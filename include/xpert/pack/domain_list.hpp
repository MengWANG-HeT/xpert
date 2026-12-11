#pragma once

/**
 * @ingroup group_pack
 * @file domain_list.hpp
 *
 * @brief [en] The two registers of delivered packs, and the by-id manifest lookup over them.
 * @brief [zh] 已交付域包的两张清单，以及按 id 查询 manifest 的入口。
 * @warning [en] The lookup returns the first registered pack whose `id` matches and then stops, so two packs sharing an `id` resolve to whichever the list declares first: swapping the two lines changes the answer and nothing reports the clash.
 * @warning [zh] 查询返回第一个 `id` 匹配的已注册包，然后就不再往下看，所以两个包共用同一个 `id` 时，得到的是清单里先声明的那个：交换两行就换了答案，而没有任何地方报告这次冲突。
 * @note [en] The answer is a copy: `find_rule_manifest` and `find_bayes_manifest` each search one list and return the manifest by value, and the `etl::span` members of that copy still point at the pack's own `static constexpr` arrays.
 * @note [zh] 返回的是副本：`find_rule_manifest` 与 `find_bayes_manifest` 各查一张清单并按值返回 manifest，副本里的 `etl::span` 成员仍指向该包自己的 `static constexpr` 数组。
 * @since 0.1.0
 */

#include <initializer_list>
#include <optional>
#include <string_view>

#include "xpert/examples/dishwasher.hpp"
#include "xpert/examples/dryer.hpp"
#include "xpert/examples/ev_charging.hpp"
#include "xpert/examples/maintenance.hpp"
#include "xpert/examples/triage.hpp"
#include "xpert/examples/hvac_mode.hpp"
#include "xpert/examples/irrigation.hpp"
#include "xpert/examples/water_heater.hpp"
#include "xpert/examples/refrigerator.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/registry.hpp"

namespace xpert {

/**
 * @brief [en] Every rule pack, both the reference-aligned ones and the uncalibrated ones. A new domain is one more line at the end.
 * @brief [zh] 全部规则包：参考对齐的与未标定的都在这里。新增域在末尾加一行。
 */
using RulePackList = TypeList<examples::washing_machine::WashingRulePack, examples::dryer::DryerRulePack,
                              examples::dishwasher::DishwasherRulePack, examples::refrigerator::RefrigeratorRulePack,
                              examples::hvac_mode::HvacRulePack, examples::water_heater::WaterHeaterRulePack,
                              examples::irrigation::IrrigationRulePack, examples::ev_charging::EvChargingRulePack,
                              examples::maintenance::MaintenanceRulePack, examples::triage::TriageRulePack>;

/**
 * @brief [en] Every header-only Bayesian pack, which today are all uncalibrated examples. A new domain is one more line at the end.
 * @brief [zh] 全部 header-only 贝叶斯包，目前都是未标定的示例。新增域在末尾加一行。
 */
using BayesPackList = TypeList<examples::dryer::DryerBayesPack, examples::dishwasher::DishwasherBayesPack,
                               examples::refrigerator::RefrigeratorBayesPack, examples::hvac_mode::HvacBayesPack,
                               examples::water_heater::WaterHeaterBayesPack, examples::irrigation::IrrigationBayesPack,
                               examples::ev_charging::EvChargingBayesPack, examples::maintenance::MaintenanceBayesPack,
                               examples::triage::TriageBayesPack>;

namespace detail {

template <typename... Packs> std::optional<PackManifest> find_manifest(std::string_view id, TypeList<Packs...>) {
    std::optional<PackManifest> result;
    (void)std::initializer_list<int>{(([&] {
                                          if (!result.has_value()) {
                                              const PackManifest m = Packs::manifest();
                                              if (std::string_view(m.id) == id) {
                                                  result = m;
                                              }
                                          }
                                      })(),
                                      0)...};
    return result;
}

} // namespace detail

/**
 * @brief [en] Look a rule pack's manifest up by pack id; an unregistered id answers nullopt.
 * @brief [zh] 按 pack id 查找规则包 manifest；未注册返回 nullopt。
 */
inline std::optional<PackManifest> find_rule_manifest(std::string_view id) {
    return detail::find_manifest(id, RulePackList{});
}

/**
 * @brief [en] Look a Bayesian pack's manifest up by pack id; an unregistered id answers nullopt.
 * @brief [zh] 按 pack id 查找贝叶斯包 manifest；未注册返回 nullopt。
 */
inline std::optional<PackManifest> find_bayes_manifest(std::string_view id) {
    return detail::find_manifest(id, BayesPackList{});
}

} // namespace xpert
