#pragma once

/**
 * @brief xpert 编译期域包清单（TypeList，header-only）。
 *
 * 新增域 = 加 include + 进 TypeList 一行，不改 core（D-08）。
 *
 * @since 0.1
 */

#include <cstddef>
#include <initializer_list>
#include <utility>

namespace xpert {

/** 编译期类型清单。 */
template <typename... Ts> struct TypeList {
    static constexpr std::size_t size = sizeof...(Ts);
};

/**
 * 遍历 TypeList：对每个类型调用 `f(static_cast<T*>(nullptr))`。
 *
 * 消费者在泛型 lambda 内用 `std::remove_pointer_t<decltype(tag)>` 取回类型，
 * 避免 C++17 无法对泛型 lambda 显式传模板实参的限制。
 */
template <typename... Ts, typename F> void for_each_type(TypeList<Ts...>, F&& f) {
    (void)std::initializer_list<int>{(f(static_cast<Ts*>(nullptr)), 0)...};
}

} // namespace xpert
