#pragma once

/**
 * @brief xpert 稳定 core：`ExpertSystem` 唯一接口（C++17 检测实现）。
 *
 * 规则引擎与贝叶斯引擎都实现此接口，外部不区分内部（D-05）。
 * C++17 无 concept，用检测惯用法表达 §3.4 的接口约束；缺件由 `static_assert` 编译期报错（E1）。
 *
 * @since 0.1
 */

#include <type_traits>
#include <utility>

#include "xpert/core/decision.hpp"
#include "xpert/core/feedback.hpp"
#include "xpert/core/observation.hpp"

namespace xpert {

namespace detail {

template <typename Pack, typename = void> struct IsExpertSystem : std::false_type {};

template <typename Pack>
struct IsExpertSystem<Pack, std::void_t<decltype(std::declval<Pack&>().decide(std::declval<const Observation&>())),
                                        decltype(std::declval<Pack&>().adapt(std::declval<const Feedback&>())),
                                        decltype(std::declval<Pack&>().export_state()),
                                        decltype(std::declval<Pack&>().import_state(std::declval<const StateBlob&>())),
                                        decltype(Pack::manifest())>> : std::true_type {};

} // namespace detail

/** 编译期断言：Pack 实现 ExpertSystem 接口。 */
template <typename Pack> constexpr bool is_expert_system_v = detail::IsExpertSystem<Pack>::value;

} // namespace xpert
