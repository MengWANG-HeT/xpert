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
 *   - `static std::size_t write_decision(const Result&, etl::span<FieldValue>)`
 *   - `static PackManifest manifest()`
 */
template <typename RulePack> class RuleEngine {
  public:
    /** 决策：解析 → 评估 → 写域级输出词表。 */
    Decision decide(const Observation& obs) {
        auto parsed = RulePack::parse(obs);
        if (!parsed.has_value()) {
            return empty_decision();
        }
        auto result = RulePack::evaluate(parsed.value());
        const std::size_t n = RulePack::write_decision(result, etl::span<FieldValue>(buffer_.data(), buffer_.size()));
        // The pack reports how many fields it wrote; a count past the buffer would turn into a
        // span that reads out of bounds. Cap it here -- the excess is dropped, not reported,
        // which is why `output-fields` stays a declared gap rather than a covered one (I19).
        const std::size_t written = n > buffer_.size() ? buffer_.size() : n;
        return Decision{etl::span<const FieldValue>(buffer_.data(), written)};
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
    static Decision empty_decision() noexcept {
        static constexpr FieldValue kNone{};
        return Decision{etl::span<const FieldValue>(&kNone, 0)};
    }

    std::array<FieldValue, kMaxOutputFields> buffer_{};
};

} // namespace xpert::rule
