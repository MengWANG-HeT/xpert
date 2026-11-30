#pragma once

/**
 * @brief xpert 域包上层支撑：`PackManifest` 与标准画像。
 *
 * `PackManifest` 是合规页（§7.5）的唯一数据源；缺件由 static_assert 编译期报错（E1）。
 *
 * @since 0.1
 */

#include <cstdint>

#include <etl/span.h>

#include "xpert/core/names.hpp"

namespace xpert {

/** IEC 60730-1 软件分类。 */
enum class SafetyClass : std::uint8_t {
    ClassA,
    ClassB,
    NotApplicable
};

/** 保真度：Frozen（定稿）/ Skeleton（贯通）。 */
enum class Fidelity : std::uint8_t {
    Frozen,
    Skeleton
};

/** 模型有效性：Reference（有基准）/ Unverified（未标定）。 */
enum class ModelValidity : std::uint8_t {
    Reference,
    Unverified
};

/** 一条阈值声明（角色 + 冻结值 + 可学习）。 */
struct ThresholdDecl {
    Name name{};
    Name role{};      // Safety / Engineering / Preference
    bool learnable = false;
};

/** 一条能力声明（artifact 必须指向仓库内真实路径）。 */
struct ClaimDecl {
    Name claim{};
    Name artifact{};
    Name falsifier{};
};

/** 一条标准引用。 */
struct StandardRef {
    Name id{};
    Name title{};
};

/** 一条溯源引用。 */
struct SourceRef {
    Name id{};
    Name type{};       // vendor_manual / standard_summary / paper / dataset / model_knowledge
    Name title{};
    Name url{};
    Name accessed_on{};
    Name license_note{};
    Name used_for{};
    Name confidence{};  // high / medium / low
};

/** 域包清单（唯一事实源）。 */
struct PackManifest {
    Name id{};
    Name version{};
    SafetyClass safety_class = SafetyClass::NotApplicable;
    Fidelity fidelity = Fidelity::Skeleton;
    ModelValidity validity = ModelValidity::Unverified;

    etl::span<const ThresholdDecl> thresholds{};
    etl::span<const ClaimDecl> claims{};
    etl::span<const StandardRef> standards{};
    etl::span<const SourceRef> sources{};
};

}  // namespace xpert
