#pragma once

/**
 * @ingroup group_core
 * @file decision.hpp
 *
 * @brief [en] Decision output, its provenance and certainty, and the audit record kept with it.
 * @brief [zh] 决策输出、它的来源、它的置信度，以及随身的审计记录。
 * @warning [en] `Value` keeps all three payloads in one struct and no accessor checks the tag, so reading the field that `kind` does not name returns that field's default instead of failing.
 * @warning [zh] `Value` 把三种载荷放在同一个结构体里，而没有任何访问函数检查标签，于是读到 `kind` 没有指明的那个字段时，得到的是该字段的默认值，而不是一次失败。
 * @warning [en] `Decision` and `StateBlob` hold `etl::span` views rather than storage, so what they point at has to outlive the value that views it.
 * @warning [zh] `Decision` 与 `StateBlob` 持有的是 `etl::span` 视图而不是存储，所以它们指向的东西必须比持有视图的那个值活得更久。
 * @note [en] Origin and certainty are two independent fields with independent defaults, so nothing in the type stops any combination; an aggregate-initialised `FieldValue` starts at `Unsupported` with `Abstain`.
 * @note [zh] 来源与置信度是两个各自带默认值的独立字段，类型本身不阻止任何组合；聚合初始化的 `FieldValue` 从 `Unsupported` 与 `Abstain` 开始。
 * @since 0.1.0
 */

#include <cstdint>

#include <etl/span.h>

#include "xpert/core/names.hpp"

namespace xpert {

/**
 * @brief [en] Where a value came from.
 * @brief [zh] 值来源，即值从哪来。
 */
enum class Origin : std::uint8_t {
    Supported,  // this engine computed it
    Prior,      // the domain has a meaning for it but computes nothing, so the domain default is filled in
    Unsupported // outside this engine's semantic space, which has no such concept
};

/**
 * @brief [en] How far the value can be trusted.
 * @brief [zh] 置信度，即值多可信。
 */
enum class Certainty : std::uint8_t {
    Deterministic, // the rule engine answered, so the value is decided
    Confident,     // the Bayesian engine has evidence and its mode stands clear of uniform
    Fallback,      // a fallback: a dimension was missing, or an empty cell fell back to m0_alpha
    Abstain        // abstained: a hard dimension was missing, so nothing is recommended
};

/**
 * @brief [en] A scalar: a tagged struct that allocates nothing, carrying a `kind` tag with the int, double and string payloads all present at once.
 * @brief [zh] 标量值。零堆的 tagged struct：kind 标签与 int / double / 字符串三个载荷并存。
 */
struct Value {
    enum class Kind : std::uint8_t { None, Int, Float, Str };

    Kind kind = Kind::None;
    std::int64_t as_int = 0;
    double as_float = 0.0;
    Name as_str{};

    static Value integer(std::int64_t v) noexcept {
        Value out;
        out.kind = Kind::Int;
        out.as_int = v;
        return out;
    }

    static Value real(double v) noexcept {
        Value out;
        out.kind = Kind::Float;
        out.as_float = v;
        return out;
    }

    static Value text(Name v) noexcept {
        Value out;
        out.kind = Kind::Str;
        out.as_str = v;
        return out;
    }

    static Value none() noexcept { return Value{}; }
};

/**
 * @brief [en] One field the domain's output vocabulary leaves partly assigned.
 * @brief [zh] 域级输出词表上的一条偏赋值。
 */
struct FieldValue {
    Name field; // the canonical name, which says what this field is
    Value value;
    Origin origin = Origin::Unsupported;
    Certainty certainty = Certainty::Abstain;
};

/**
 * @brief [en] One decision: partial assignments over the domain's output vocabulary, held as a view that owns nothing.
 * @brief [zh] 一次决策：域级输出词表上的偏赋值，以非拥有视图持有。
 */
struct Decision {
    etl::span<const FieldValue> fields;
};

/**
 * @brief [en] The audit record kept with a decision: the cell that was hit, its snapshot, and two digests.
 * @brief [zh] 审计记录：命中的条件格、快照与两份摘要。
 */
struct DecisionRecord {
    Name cell_id{};                        // the condition-cell id, empty for the rule engine
    std::uint64_t alpha_digest = 0;        // a digest of the posterior concentrations
    std::uint64_t dist_digest = 0;         // a digest of the normalised distribution
    std::uint32_t constraints_applied = 0; // the physical constraints applied, as a bitset
};

/**
 * @brief [en] A state snapshot: the data plus a `schema_version` header, with `bytes` as a view that owns nothing.
 * @brief [zh] 状态快照：数据加 schema_version 头；bytes 是非拥有视图。
 */
struct StateBlob {
    std::uint32_t schema_version = 0;
    etl::span<const std::uint8_t> bytes{};
};

} // namespace xpert
