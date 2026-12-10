#pragma once

/**
 * @ingroup group_pack
 * @file registry.hpp
 *
 * @brief [en] The compile-time type list and the walker that calls a function once per type.
 * @brief [zh] 编译期类型清单，以及逐类型调用一次函数的遍历器。
 * @warning [en] Nothing here knows what a pack is: `TypeList` counts whatever it is given and `for_each_type` visits every element, so the same pack listed twice is visited twice and counted twice, with no diagnostic.
 * @warning [zh] 这里不知道什么是包：`TypeList` 照单计数，`for_each_type` 逐个访问，所以同一个包被列两次就访问两次、计数两次，没有任何提示。
 * @note [en] Both are header-only and hold no data: `TypeList` is an empty struct whose only member is a `static constexpr size`, and `for_each_type` expands the list into one `initializer_list` statement rather than recursing.
 * @note [zh] 两者都是 header-only 且不存数据：`TypeList` 是空结构体，唯一成员是 `static constexpr` 的尺寸；`for_each_type` 用一条 `initializer_list` 语句展开整张清单，不做递归。
 * @since 0.1.0
 */

#include <cstddef>
#include <initializer_list>
#include <utility>

namespace xpert {

/**
 * @brief [en] A list of types, held at compile time.
 * @brief [zh] 编译期类型清单。
 */
template <typename... Ts> struct TypeList {
    static constexpr std::size_t size = sizeof...(Ts);
};

/**
 * @brief [en] Walk a `TypeList`, calling `f(static_cast<T*>(nullptr))` once per type.
 * @brief [zh] 遍历 TypeList：对每个类型调用 `f(static_cast<T*>(nullptr))`。
 *
 * @note [en] A consumer recovers the type inside a generic lambda with `std::remove_pointer_t<decltype(tag)>`, which is how C++17 is worked around: a generic lambda cannot be given explicit template arguments.
 * @note [zh] 消费者在泛型 lambda 内用 `std::remove_pointer_t<decltype(tag)>` 取回类型，避免 C++17 无法对泛型 lambda 显式传模板实参的限制。
 */
template <typename... Ts, typename F> void for_each_type(TypeList<Ts...>, F&& f) {
    (void)std::initializer_list<int>{(f(static_cast<Ts*>(nullptr)), 0)...};
}

} // namespace xpert
