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

/** 值来源（值从哪来）。 */
enum class Origin : std::uint8_t {
    Supported,  // 本引擎算出的值
    Prior,      // 本域语义但不计算，填域默认
    Unsupported // 本引擎语义空间外（没这个概念）
};

/** 置信度（值多可信）。 */
enum class Certainty : std::uint8_t {
    Deterministic, // 规则引擎确定性输出
    Confident,     // 贝叶斯有证据且众数显著高于均匀
    Fallback,      // 回退（维度缺失 / 空 cell 回退 m0_alpha）
    Abstain        // 弃权（硬约束维缺失，拒绝推荐）
};

/** 标量值（零堆 tagged struct：`kind` 标签 + int / double / 字符串三个载荷并存）。 */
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

/** 域级输出词表上的一条偏赋值。 */
struct FieldValue {
    Name field; // canonical name（权威标识）
    Value value;
    Origin origin = Origin::Unsupported;
    Certainty certainty = Certainty::Abstain;
};

/** 一次决策：域级输出词表上的偏赋值（非拥有视图）。 */
struct Decision {
    etl::span<const FieldValue> fields;
};

/** 审计记录：命中路径 + 快照 + 摘要（C4）。 */
struct DecisionRecord {
    Name cell_id{};                        // 条件格 id（规则引擎为空）
    std::uint64_t alpha_digest = 0;        // 后验浓度摘要
    std::uint64_t dist_digest = 0;         // 归一化分布摘要
    std::uint32_t constraints_applied = 0; // 应用过的物理约束位集
};

/** 状态快照：只存数据 + schema_version 头（E7）；bytes 非拥有视图。 */
struct StateBlob {
    std::uint32_t schema_version = 0;
    etl::span<const std::uint8_t> bytes{};
};

} // namespace xpert
