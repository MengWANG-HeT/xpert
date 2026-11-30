#pragma once

/**
 * @brief xpert 编译期域包清单（TypeList，header-only）。
 *
 * 新增域 = 加 include + 进 TypeList 一行，不改 core（D-08）。
 *
 * @since 0.1
 */

#include <cstddef>

namespace xpert {

/** 编译期类型清单。 */
template <typename... Ts>
struct TypeList {
    static constexpr std::size_t size = sizeof...(Ts);
};

}  // namespace xpert
