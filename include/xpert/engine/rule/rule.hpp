#pragma once

/**
 * @ingroup group_rule
 * @file rule.hpp
 *
 * @brief [en] The deterministic decision pipeline: parse, evaluate, write the domain's fields.
 * @brief [zh] 确定性决策管道：解析、评估、写出域级输出字段。
 * @warning [en] `adapt` is an empty body and the engine has no state to change, so the rule path never learns: feedback handed to it is discarded silently while the class still satisfies the expert-system interface.
 * @warning [zh] `adapt` 是空函数体，引擎也没有可改的状态，所以规则路径从不学习：传给它的反馈被静默丢弃，而该类仍然满足专家系统接口。
 * @warning [en] A `Decision` from `decide` points into the engine's own `buffer_`, so the next `decide` on that same engine overwrites the fields the earlier `Decision` still refers to, and reading it afterwards returns the new values.
 * @warning [zh] `decide` 返回的 `Decision` 指向引擎自己的 `buffer_`，所以在同一个引擎上再调用一次 `decide` 就会改写先前那个 `Decision` 仍然引用的字段，之后再读它得到的是新的值。
 * @warning [en] `export_state` reports schema version 1 with an empty byte range and `import_state` ignores the blob, so no version is ever compared, a blob from another version is accepted silently, and the interface's `void` return leaves no way to refuse.
 * @warning [zh] `export_state` 报告 schema 版本 1 并给出空的字节区间，而 `import_state` 忽略传入的 blob，所以版本从不比较，别的版本的 blob 被静默接受，而接口的 `void` 返回也没有留下拒绝的途径。
 * @note [en] `RuleEngine` holds exactly one member, the fixed 64-slot `buffer_`, and allocates nothing on any path; two runs on identical input produce identical output (`rule-engine-zero-heap`, level 2, artifact .github/project/probes/rule_zero_heap.cpp).
 * @note [zh] `RuleEngine` 只有一个成员，即固定 64 槽的 `buffer_`，任何路径都不分配内存；相同输入两次运行得到相同输出（`rule-engine-zero-heap`，level 2，证据文件 .github/project/probes/rule_zero_heap.cpp）。
 * @since 0.1.0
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

/**
 * @brief [en] The most fields one decision may write.
 * @brief [zh] 决策输出字段上限。
 */
inline constexpr std::size_t kMaxOutputFields = 64;

/**
 * @brief [en] The schema version of the rule engine's state, which is deterministic and has no body.
 * @brief [zh] 规则引擎状态 schema（确定性，无状态体）。
 */
inline constexpr std::uint32_t kRuleStateSchemaVersion = 1;

/**
 * @brief [en] The deterministic rule engine, implementing the `ExpertSystem` interface: decide, adapt, export, import, manifest.
 * @brief [zh] 确定性规则引擎：实现 ExpertSystem 接口（decide / adapt / export / import / manifest）。
 *
 * @note [en] A `RulePack` has to supply `static Expected<Request> parse(const Observation&)`, `static Result evaluate(const Request&)`, `static Expected<std::size_t> write_decision(const Result&, etl::span<FieldValue>)`, and `static PackManifest manifest()`.
 * @note [zh] 要求 RulePack 提供 `static Expected<Request> parse(const Observation&)`、`static Result evaluate(const Request&)`、`static Expected<std::size_t> write_decision(const Result&, etl::span<FieldValue>)`，以及 `static PackManifest manifest()`。
 *
 * @par [en] The failure channel and the domain's own verdict are different things
 * `decide` returns `Expected<Decision>`, and what fails is **transport**: an observation that does not parse, or output that does not fit. No decision was produced. What the domain itself concluded -- "split this load", "load it again" -- is a **domain state**; it stays inside `Result` and `write_decision` writes it into the output vocabulary. It is not an error code in `Expected`.
 *
 * @par [zh] 失败通道与域状态是两件事
 * `decide` 返回 `Expected<Decision>`：失败的是**传输**（观测解析不了、输出装不下），它没有产生任何决策。域自己的结论——「建议拆分」「需要重新装载」——是**域状态**，留在 `Result` 里由 `write_decision` 写进输出词表，不是 `Expected` 的错误码。
 *
 * @warning [en] That boundary has to hold: putting `RetryInput` inside `Expected` costs the caller the ability to tell whether a decision was made at all, which is exactly what a fixed-capacity container exists to keep (`output-fields`).
 * @warning [zh] 这条边界必须守住：把 `RetryInput` 塞进 `Expected` 会让调用方失去「这次到底有没有决策」的判断能力，而那正是定容容器上要恢复的东西（`output-fields`）。
 *
 * @note [en] Refusal beats truncation: `write_decision` returns the number of fields it **actually wrote**, and anything past the buffer's capacity is a failure rather than a silent drop. Both look like "fewer fields" to the caller, but only a refusal can be noticed.
 * @note [zh] 拒绝优先于截断：`write_decision` 返回它**实际写入**的字段数；超过缓冲容量的部分不是「丢弃后照常返回」，而是失败。截断与拒绝在调用方看来都是「少了字段」，但只有拒绝能被察觉。
 */
template <typename RulePack> class RuleEngine {
  public:
    /**
     * @brief [en] Decide: parse, evaluate, then write the domain's output vocabulary.
     * @brief [zh] 决策：解析 → 评估 → 写域级输出词表。
     *
     * @warning [en] All three failure points return an error code and none of them pretends to be a normal result with zero fields: an observation that does not parse returns `parse`'s own code unchanged; a pack that cannot write returns `XPERT_ERR_RANGE`, after checking the count it reports a second time; and a reported count larger than the buffer is also `XPERT_ERR_RANGE`, because refusal beats truncation.
     * @warning [zh] 三个失败点都返回错误码，都不伪装成「零字段的正常结果」：观测解析失败原样传回 `parse` 的错误码；域包写不下返回 `XPERT_ERR_RANGE`，并在它上报的数量上再核一次；上报字段数超过缓冲同样是 `XPERT_ERR_RANGE`，因为拒绝优先于截断。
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
        // hundred, got three".
        const std::size_t n = written.value();
        if (n > buffer_.size()) {
            return fail(XPERT_ERR_RANGE);
        }
        return Decision{etl::span<const FieldValue>(buffer_.data(), n)};
    }

    /**
     * @brief [en] The deterministic engine has nothing to learn, so adapt is a no-op.
     * @brief [zh] 确定性引擎：无学习，adapt 为 no-op。
     */
    void adapt(const Feedback& /*fb*/) const noexcept {}

    /**
     * @brief [en] The state snapshot: the deterministic engine has no state body.
     * @brief [zh] 状态快照：确定性引擎无状态体。
     */
    [[nodiscard]] StateBlob export_state() const noexcept { return StateBlob{kRuleStateSchemaVersion, {}}; }

    /**
     * @brief [en] Import state: the engine has none, so this ignores the blob and does not check its version.
     * @brief [zh] 导入状态：确定性引擎无状态，本实现直接忽略 blob，也不校验版本。
     */
    void import_state(const StateBlob& /*blob*/) const noexcept {}

    /**
     * @brief [en] The domain pack's manifest.
     * @brief [zh] 域包清单。
     */
    static PackManifest manifest() { return RulePack::manifest(); }

  private:
    std::array<FieldValue, kMaxOutputFields> buffer_{};
};

} // namespace xpert::rule
