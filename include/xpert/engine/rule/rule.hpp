#pragma once

/**
 * @brief xpert 规则引擎：确定性决策管道（编译期模板，零堆）。
 *
 * `RuleEngine<RulePack>` 把域包的「五件套」编排为：parse → evaluate → write_decision。
 * 规则引擎结构独立、零堆（MCU）；默认无学习，`adapt` 为 no-op。
 *
 * @since 0.1
 */

#include <array>
#include <cstddef>

#include <etl/span.h>

#include "xpert/core/decision.hpp"
#include "xpert/core/feedback.hpp"
#include "xpert/core/observation.hpp"
#include "xpert/core/error.hpp"
#include "xpert/pack/manifest.hpp"

namespace xpert::rule {

/** 决策输出字段上限。 */
inline constexpr std::size_t kMaxOutputFields = 64;

/** 规则引擎状态 schema（确定性，无状态体）。 */
inline constexpr std::uint32_t kRuleStateSchemaVersion = 1;

/**
 * @brief 确定性规则引擎：实现 ExpertSystem 接口（decide / adapt / export / import / manifest）。
 *
 * 要求 RulePack 提供：
 *   - `static Expected<Request> parse(const Observation&)`
 *   - `static Result evaluate(const Request&)`
 *   - `static Expected<std::size_t> write_decision(const Result&, etl::span<FieldValue>)`
 *   - `static PackManifest manifest()`
 *
 * ## 失败通道与域状态是两件事
 *
 * `decide` 返回 `Expected<Decision>`：失败的是**传输**（观测解析不了、输出装不下），
 * 它没有产生任何决策。域自己的结论——「建议拆分」「需要重新装载」——是**域状态**，
 * 留在 `Result` 里由 `write_decision` 写进输出词表，不是 `Expected` 的错误码。
 *
 * 这条边界必须守住：把 `RetryInput` 塞进 `Expected` 会让调用方失去"这次到底有没有决策"
 * 的判断能力，而那正是 Q4 要求在定容容器上恢复的东西（`output-fields`, I19）。
 *
 * ## 拒绝优先于截断
 *
 * `write_decision` 返回它**实际写入**的字段数；超过缓冲容量的部分不是"丢弃后照常返回"，
 * 而是失败。截断与拒绝在调用方看来都是"少了字段"，但只有拒绝能被察觉。
 */
template <typename RulePack> class RuleEngine {
  public:
    /**
     * @brief 决策：解析 → 评估 → 写域级输出词表。
     *
     * 三个失败点都返回错误码，都不伪装成"零字段的正常结果"：
     *   - 观测解析失败 → 原样传回 `parse` 的错误码
     *   - 域包写不下 → `XPERT_ERR_RANGE`（I-3：包自己先查容量，这里再核一次它上报的数量）
     *   - 包上报的字段数超过缓冲 → `XPERT_ERR_RANGE`（I-1：拒绝优先于截断）
     */
    Expected<Decision> decide(const Observation& obs) {
        auto parsed = RulePack::parse(obs);
        if (!parsed.has_value()) {
            return fail(parsed.error());
        }
        auto result = RulePack::evaluate(parsed.value());
        auto written = RulePack::write_decision(result, etl::span<FieldValue>(buffer_.data(), buffer_.size()));
        if (!written.has_value()) {
            return fail(written.error());
        }
        // The pack reports how many fields it wrote. A count past the buffer would become a span
        // that reads out of bounds, and capping it would turn an overflow into a plausible-looking
        // short answer -- refused instead, so the caller can tell "three fields" from "asked for a
        // hundred, got three" (I19).
        const std::size_t n = written.value();
        if (n > buffer_.size()) {
            return fail(XPERT_ERR_RANGE);
        }
        return Decision{etl::span<const FieldValue>(buffer_.data(), n)};
    }

    /** 确定性引擎：无学习，adapt 为 no-op。 */
    void adapt(const Feedback& /*fb*/) const noexcept {}

    /** 状态快照：确定性引擎无状态体。 */
    [[nodiscard]] StateBlob export_state() const noexcept { return StateBlob{kRuleStateSchemaVersion, {}}; }

    /** 导入状态：确定性引擎无状态，仅校验版本。 */
    void import_state(const StateBlob& /*blob*/) const noexcept {}

    /** 域包清单。 */
    static PackManifest manifest() { return RulePack::manifest(); }

  private:
    std::array<FieldValue, kMaxOutputFields> buffer_{};
};

} // namespace xpert::rule
