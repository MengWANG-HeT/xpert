#pragma once

/**
 * @ingroup group_core
 * @file registry.hpp
 *
 * @brief [en] A fixed-capacity table of field declarations, looked up by canonical name or alias.
 * @brief [zh] 字段声明的定容表，按规范名或别名查找。
 * @warning [en] `add` deduplicates on `canonical` alone, so two declarations may both claim one `rule_alias` or `bayes_alias`; both calls succeed and `find_by_alias` returns whichever was added first, with nothing anywhere reporting the collision.
 * @warning [zh] `add` 只按 `canonical` 去重，所以两条声明可以同时占有一个 `rule_alias` 或 `bayes_alias`；两次调用都成功，`find_by_alias` 返回先加入的那一条，而没有任何地方报告这次冲突。
 * @warning [en] `kNoName` is `""` and `""` is a legal canonical, so a default-constructed `FieldDecl` can be registered and `find("")` can return a real entry: the value that means "missing" is also a usable key.
 * @warning [zh] `kNoName` 是 `""`，而 `""` 是合法的规范名，所以默认构造的 `FieldDecl` 可以被注册，`find("")` 会返回一条真实记录：表示「缺失」的值同时也是一个可用的键。
 * @note [en] `FieldDecl::resolve` returns the stored `canonical` view itself, never a copy and never a normalised form, so a successful lookup hands back the same bytes the declaration was built from.
 * @note [zh] `FieldDecl::resolve` 返回的就是存下来的 `canonical` 视图本身，既不是副本也不做规范化，所以查找成功时交回的就是构造该声明时的那串字节。
 * @since 0.1
 */

#include <cstddef>

#include <etl/vector.h>

#include "xpert/core/error.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/** 注册表条目上限。 */
inline constexpr std::size_t kMaxRegistryEntries = 128;

/** 一个字段声明：规范名 + 各引擎别名（H2）。 */
struct FieldDecl {
    Name canonical{};
    Name rule_alias{};
    Name bayes_alias{};

    /** 别名解析（无匹配时回退规范名）。 */
    [[nodiscard]] Name resolve(Name alias) const {
        if (same_name(alias, canonical) || same_name(alias, rule_alias) || same_name(alias, bayes_alias)) {
            return canonical;
        }
        return kNoName;
    }
};

/** 运行期字段注册表（固定容量，零堆）。 */
class FieldRegistry {
  public:
    /**
     * @brief 追加一条声明；重复 canonical 覆盖。
     *
     * 满载且是新 canonical 时返回 `XPERT_ERR_RANGE`（Q4 / I19）。
     */
    [[nodiscard]] Expected<void> add(FieldDecl decl) {
        for (auto& e : entries_) {
            if (same_name(e.canonical, decl.canonical)) {
                e = decl;
                return {};
            }
        }
        if (entries_.size() >= kMaxRegistryEntries) {
            return fail(XPERT_ERR_RANGE);
        }
        entries_.push_back(decl);
        return {};
    }

    /** 按规范名查询；缺失返回 nullptr。 */
    [[nodiscard]] const FieldDecl* find(Name canonical) const {
        for (const auto& e : entries_) {
            if (same_name(e.canonical, canonical)) {
                return &e;
            }
        }
        return nullptr;
    }

    /** 按任意别名查询；缺失返回 nullptr。 */
    [[nodiscard]] const FieldDecl* find_by_alias(Name alias) const {
        for (const auto& e : entries_) {
            if (same_name(e.resolve(alias), e.canonical) && !same_name(e.resolve(alias), kNoName)) {
                return &e;
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

    void clear() noexcept { entries_.clear(); }

  private:
    etl::vector<FieldDecl, kMaxRegistryEntries> entries_{};
};

} // namespace xpert
