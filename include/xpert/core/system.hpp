#pragma once

/**
 * @ingroup group_core
 * @file system.hpp
 *
 * @brief [en] The one interface a pack must satisfy: five expressions and a static manifest.
 * @brief [zh] 一个包必须满足的唯一接口：五个表达式与一个静态清单。
 * @warning [en] The trait asks only that the five expressions are well-formed, never what they return, so a pack whose `decide`, `export_state` and `manifest` all return `int` satisfies `is_expert_system_v` exactly as a real pack does.
 * @warning [zh] 这个特征只要求那五个表达式成立，从不检查它们返回什么，所以 `decide`、`export_state`、`manifest` 全都返回 `int` 的包也会像真正的包一样通过 `is_expert_system_v`。
 * @note [en] Nothing here runs and nothing here asserts: the primary template is `std::false_type`, the specialisation is `std::true_type`, and the result is a compile-time constant with no storage and no emitted code.
 * @note [zh] 本头文件既不运行也不做断言：主模板是 `std::false_type`，特化是 `std::true_type`，结果是编译期常量，不占存储、不产生代码。
 * @since 0.1.0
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

/**
 * @brief [en] A compile-time assertion that `Pack` satisfies the `ExpertSystem` interface.
 * @brief [zh] 编译期断言：Pack 实现 ExpertSystem 接口。
 */
template <typename Pack> constexpr bool is_expert_system_v = detail::IsExpertSystem<Pack>::value;

} // namespace xpert
