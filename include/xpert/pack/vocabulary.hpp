#pragma once

/**
 * @ingroup group_pack
 * @file vocabulary.hpp
 *
 * @brief [en] The domain vocabulary: field descriptions, their aliases and authoritative units.
 * @brief [zh] 域级词表：字段描述、它们的别名与权威单位。
 * @warning [en] Aliases are resolved on the output side only: the class offers `resolve_output`, `find_input` compares `canonical` alone, and the input list has no iterator, so a `rule_alias` stored on an input can never be turned back into the canonical name it belongs to.
 * @warning [zh] 只有输出侧能解析别名：类里唯一解析别名的成员是 `resolve_output`，`find_input` 只比较 `canonical`，输入清单也没有遍历器，所以存在输入上的 `rule_alias` 永远无法换回它所属的规范名。
 * @note [en] `kMaxVocabularyFields` bounds each list separately: `add_input` and `add_output` write different containers, so one vocabulary holds up to 64 inputs and 64 outputs, and a new canonical past 64 on either side is refused with `XPERT_ERR_RANGE` while an existing one is overwritten.
 * @note [zh] `kMaxVocabularyFields` 对两张清单各自设限：`add_input` 与 `add_output` 写不同的容器，所以一个词表可容纳 64 个输入加 64 个输出；任一侧超过 64 且是新规范名时以 `XPERT_ERR_RANGE` 拒绝，而已有的规范名则被覆盖。
 * @since 0.1
 */

#include <cstddef>

#include <etl/vector.h>

#include "xpert/core/error.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/** 词表条目上限。 */
inline constexpr std::size_t kMaxVocabularyFields = 64;

/** 一个字段的规范描述：规范名 + 引擎别名 + 权威单位。 */
struct FieldSpec {
    Name canonical{};
    Name rule_alias{};
    Name bayes_alias{};
    Name unit{}; // 权威单位，如 "g" / "kg" / "celsius" / "rpm"

    [[nodiscard]] Name resolve(Name alias) const {
        if (same_name(alias, canonical) || same_name(alias, rule_alias) || same_name(alias, bayes_alias)) {
            return canonical;
        }
        return kNoName;
    }
};

/** 域级词表：输入 + 输出字段的规范描述。 */
class Vocabulary {
  public:
    /** @brief 追加输入字段描述；满载返回 `XPERT_ERR_RANGE`（Q4 / I19）。 */
    [[nodiscard]] Expected<void> add_input(FieldSpec spec) { return add_impl(inputs_, spec); }

    /** @brief 追加输出字段描述；满载返回 `XPERT_ERR_RANGE`（Q4 / I19）。 */
    [[nodiscard]] Expected<void> add_output(FieldSpec spec) { return add_impl(outputs_, spec); }

    [[nodiscard]] const FieldSpec* find_input(Name canonical) const { return find_impl(inputs_, canonical); }

    [[nodiscard]] const FieldSpec* find_output(Name canonical) const { return find_impl(outputs_, canonical); }

    /** 输出字段解析任意别名 → 规范名。 */
    [[nodiscard]] Name resolve_output(Name alias) const {
        for (const auto& s : outputs_) {
            const Name r = s.resolve(alias);
            if (!same_name(r, kNoName)) {
                return r;
            }
        }
        return kNoName;
    }

    [[nodiscard]] std::size_t input_size() const noexcept { return inputs_.size(); }

    [[nodiscard]] std::size_t output_size() const noexcept { return outputs_.size(); }

  private:
    using Container = etl::vector<FieldSpec, kMaxVocabularyFields>;

    static Expected<void> add_impl(Container& c, FieldSpec spec) {
        for (auto& e : c) {
            if (same_name(e.canonical, spec.canonical)) {
                e = spec;
                return {};
            }
        }
        if (c.size() >= kMaxVocabularyFields) {
            return fail(XPERT_ERR_RANGE);
        }
        c.push_back(spec);
        return {};
    }

    static const FieldSpec* find_impl(const Container& c, Name canonical) {
        for (const auto& e : c) {
            if (same_name(e.canonical, canonical)) {
                return &e;
            }
        }
        return nullptr;
    }

    Container inputs_{};
    Container outputs_{};
};

} // namespace xpert
