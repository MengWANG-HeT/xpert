#pragma once

/**
 * @brief xpert 编译期域包清单（唯一注册点，D-08 / G15）。
 *
 * 新增域 = 在对应 `TypeList` 里加一行，不改 core、不改 bridge、不改 conformance。
 * `RulePackList` 收纳所有规则包（F1 Frozen + F2 Skeleton）；`BayesPackList` 收纳
 * 所有 header-only 贝叶斯包（F2）。洗衣机贝叶斯是运行时 model.bin 视图，不在列。
 *
 * @since 0.1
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

/** 全部规则包（F1 + F2）。新增域在末尾加一行。 */
using RulePackList = TypeList<examples::washing_machine::WashingRulePack, examples::dryer::DryerRulePack,
                              examples::dishwasher::DishwasherRulePack, examples::refrigerator::RefrigeratorRulePack,
                              examples::hvac_mode::HvacRulePack, examples::water_heater::WaterHeaterRulePack,
                              examples::irrigation::IrrigationRulePack, examples::ev_charging::EvChargingRulePack,
                              examples::maintenance::MaintenanceRulePack, examples::triage::TriageRulePack>;

/** 全部 header-only 贝叶斯包（F2）。新增域在末尾加一行。 */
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

/** 按 pack id 查找规则包 manifest（未注册返回 nullopt）。 */
inline std::optional<PackManifest> find_rule_manifest(std::string_view id) {
    return detail::find_manifest(id, RulePackList{});
}

/** 按 pack id 查找贝叶斯包 manifest（未注册返回 nullopt）。 */
inline std::optional<PackManifest> find_bayes_manifest(std::string_view id) {
    return detail::find_manifest(id, BayesPackList{});
}

} // namespace xpert
