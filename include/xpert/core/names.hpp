#pragma once

/**
 * @brief xpert 稳定 core：规范名（canonical name）机制。
 *
 * 域级词表的权威字段标识是 `canonical_name`（H2）；这里统一别名与相等比较。
 *
 * @since 0.1
 */

#include <cstddef>
#include <string_view>

namespace xpert {

/** 字段 / 域 / 属性的规范名（零拷贝字符串视图）。 */
using Name = std::string_view;

/** 规范名相等比较。 */
constexpr bool same_name(Name a, Name b) {
    return a == b;
}

/** 未知名占位（注册表缺失时返回）。 */
constexpr Name kNoName = "";

}  // namespace xpert
