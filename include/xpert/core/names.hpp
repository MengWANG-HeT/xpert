#pragma once

/**
 * @ingroup group_core
 * @file names.hpp
 *
 * @brief [en] `Name`, the type a `canonical_name` is made of; byte equality and the empty name.
 * @brief [zh] `Name` 就是 `canonical_name` 所用的类型；另有字节相等比较与代表缺失的空名字。
 * @warning [en] `Name` is a `std::string_view`: it owns nothing, so a name built from a temporary outlives nothing, and the type has no way to notice.
 * @warning [zh] `Name` 就是 `std::string_view`：它不拥有任何存储，所以由临时对象构造的名字什么都不比它活得久，而类型没有办法察觉。
 * @warning [en] `kNoName` is `""`, which is also an ordinary empty name, so a default-constructed `Name` compares equal to the miss constant and nothing separates "absent" from "deliberately empty".
 * @warning [zh] `kNoName` 就是 `""`，而 `""` 也是一个普通的空名字，所以默认构造的 `Name` 与表示缺失的常量相等，没有任何东西区分「缺失」与「有意留空」。
 * @warning [en] `same_name` is `operator==` on the bytes: no case folding and no Unicode normalisation, so two spellings of one name are two different names.
 * @warning [zh] `same_name` 比较的是字节上的 `operator==`：没有大小写折叠，也没有 Unicode 归一化，所以同一个名字的两种写法是两个不同的名字。
 * @note [en] `same_name` and `kNoName` are `constexpr` and this header allocates nothing, so a comparison is usable in a constant expression and costs one string compare at run time.
 * @note [zh] `same_name` 与 `kNoName` 都是 `constexpr`，本头文件不分配内存，于是比较可用于常量表达式，运行期只花一次字符串比较。
 * @since 0.1.0
 */

#include <cstddef>
#include <string_view>

namespace xpert {

/**
 * @brief [en] The canonical name of a field, domain or attribute, as a string view with no copy.
 * @brief [zh] 字段 / 域 / 属性的规范名（零拷贝字符串视图）。
 */
using Name = std::string_view;

/**
 * @brief [en] Compares two canonical names for equality.
 * @brief [zh] 规范名相等比较。
 */
constexpr bool same_name(Name a, Name b) { return a == b; }

/**
 * @brief [en] The placeholder for a name that is not known, returned when a registry has no entry.
 * @brief [zh] 未知名占位（注册表缺失时返回）。
 */
constexpr Name kNoName = "";

} // namespace xpert
