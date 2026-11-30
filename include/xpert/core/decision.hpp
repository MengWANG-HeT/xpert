#pragma once

/**
 * @brief xpert 稳定 core：决策输出（origin + certainty 双维度）+ 审计记录 + 状态快照。
 *
 * `Decision` 是域级输出词表上的偏赋值；`origin` 回答「值从哪来」，
 * `certainty` 回答「值多可信」，二者正交（F3）。
 *
 * @since 0.1
 */

#include <cstdint>

#include <etl/span.h>

#include "xpert/core/names.hpp"

namespace xpert {

/** 值来源（值从哪来）。 */
enum class Origin : std::uint8_t {
    Supported,    // 本引擎算出的值
    Prior,        // 本域语义但不计算，填域默认
    Unsupported   // 本引擎语义空间外（没这个概念）
};

/** 置信度（值多可信）。 */
enum class Certainty : std::uint8_t {
    Deterministic,  // 规则引擎确定性输出
    Confident,      // 贝叶斯有证据且众数显著高于均匀
    Fallback,       // 回退（维度缺失 / 空 cell 回退 m0_alpha）
    Abstain         // 弃权（硬约束维缺失，拒绝推荐）
};

/** 标量值（零堆 tagged union；覆盖 int / float / 字符串）。 */
struct Value {
    enum class Kind : std::uint8_t {
        None,
        Int,
        Float,
        Str
    };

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

    static Value none() noexcept {
        return Value{};
    }
};

/** 域级输出词表上的一条偏赋值。 */
struct FieldValue {
    Name field;         // canonical name（权威标识）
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
    Name cell_id{};                     // 条件格 id（规则引擎为空）
    std::uint64_t alpha_digest = 0;     // 后验浓度摘要
    std::uint64_t dist_digest = 0;      // 归一化分布摘要
    std::uint32_t constraints_applied = 0;  // 应用过的物理约束位集
};

/** 状态快照：只存数据 + schema_version 头（E7）；bytes 非拥有视图。 */
struct StateBlob {
    std::uint32_t schema_version = 0;
    etl::span<const std::uint8_t> bytes{};
};

}  // namespace xpert
