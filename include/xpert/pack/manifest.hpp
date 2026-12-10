#pragma once

/**
 * @ingroup group_pack
 * @file manifest.hpp
 *
 * @brief [en] The pack manifest: identity, safety class, fidelity, and four declaration lists.
 * @brief [zh] 域包 manifest：包的标识、安全分类、保真度，以及四张声明清单。
 * @warning [en] `ThresholdDecl` restates the role and the learnable flag as free-form data, and nothing compares them with `ThresholdRole` or with the threshold types: the conformance check never reads thresholds and nothing validates `learnable`, so a manifest can label a `Preference` threshold as not learnable and every check stays green.
 * @warning [zh] `ThresholdDecl` 把角色与可学习标志重新写成了自由数据，而没有任何东西把它们与 `ThresholdRole` 或阈值类型对照：符合性检查从不读阈值，也没有任何东西校验 `learnable`，于是 manifest 可以把一个 `Preference` 阈值标成不可学习，而所有检查照旧通过。
 * @note [en] Every list here is a non-owning `etl::span`, so what it points at has to outlive the manifest and the delivered packs build them over `static constexpr` arrays; `ClaimDecl::artifact` is the one field checked outside this header, by provenance_gate.py, which requires the path to resolve.
 * @note [zh] 这里的每个清单都是非拥有的 `etl::span`，它指向的东西必须比 manifest 活得更久，已交付的包都把清单建在 `static constexpr` 数组上；`ClaimDecl::artifact` 是唯一在本头文件之外被检查的字段，由 provenance_gate.py 要求该路径真实存在。
 * @since 0.1.0
 */

#include <cstdint>

#include <etl/span.h>

#include "xpert/core/names.hpp"

namespace xpert {

/**
 * @brief [en] The IEC 60730-1 software classification.
 * @brief [zh] IEC 60730-1 软件分类。
 */
enum class SafetyClass : std::uint8_t { ClassA, ClassB, NotApplicable };

/**
 * @brief [en] Fidelity: Frozen once the design is settled, Skeleton while it is a way through the chain.
 * @brief [zh] 保真度。Frozen 表示定稿，Skeleton 表示贯通。
 */
enum class Fidelity : std::uint8_t { Frozen, Skeleton };

/**
 * @brief [en] How valid the model is: Reference when a baseline exists, Unverified when nothing has been calibrated.
 * @brief [zh] 模型有效性。Reference 表示有基准，Unverified 表示未标定。
 */
enum class ModelValidity : std::uint8_t { Reference, Unverified };

/**
 * @brief [en] One threshold declaration: a role, the frozen value it chooses and whether it may be learned.
 * @brief [zh] 一条阈值声明。角色 + 冻结值 + 可学习。
 */
struct ThresholdDecl {
    Name name{};
    Name role{}; // Safety / Engineering / Preference
    bool learnable = false;
};

/**
 * @brief [en] One claim: what is asserted, the artifact that shows it, and what would falsify it. The artifact must be a real path in this repository.
 * @brief [zh] 一条能力声明。断言什么、由哪个产物佐证、以及什么能推翻它；artifact 必须指向仓库内真实路径。
 */
struct ClaimDecl {
    Name claim{};
    Name artifact{};
    Name falsifier{};
};

/**
 * @brief [en] One standard the pack claims to follow.
 * @brief [zh] 一条标准引用。
 */
struct StandardRef {
    Name id{};
    Name title{};
};

/**
 * @brief [en] One source the pack's numbers came from.
 * @brief [zh] 一条溯源引用。
 */
struct SourceRef {
    Name id{};
    Name type{}; // vendor_manual / standard_summary / paper / dataset / model_knowledge
    Name title{};
    Name url{};
    Name accessed_on{};
    Name license_note{};
    Name used_for{};
    Name confidence{}; // high / medium / low
};

/**
 * @brief [en] The manifest of a domain pack, and the single source of truth for what it claims.
 * @brief [zh] 域包清单，也是它所有声明的唯一事实源。
 */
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

} // namespace xpert
