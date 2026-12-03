#pragma once

/**
 * @brief xpert 域级输入/输出词表（canonical + 别名 + 单位归一化，G1）。
 *
 * 输入词表 = 各引擎输入字段并集；输出词表 = 各引擎产出字段并集（每字段带 origin + certainty）。
 *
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
