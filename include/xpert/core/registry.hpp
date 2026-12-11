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
 * @since 0.1.0
 */

#include <cstddef>

#include <etl/vector.h>

#include "xpert/core/error.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/**
 * @brief [en] The ceiling on registry entries.
 * @brief [zh] 注册表条目上限。
 */
inline constexpr std::size_t kMaxRegistryEntries = 128;

/**
 * @brief [en] One field declaration: a canonical name plus each engine's alias for it.
 * @brief [zh] 一个字段声明：规范名加各引擎的别名。
 */
struct FieldDecl {
    Name canonical{};
    Name rule_alias{};
    Name bayes_alias{};

    /**
     * @brief [en] Resolve an alias to its canonical name, returning an empty name when nothing matches.
     * @brief [zh] 把别名解析成规范名；没有匹配时返回空名。
     */
    [[nodiscard]] Name resolve(Name alias) const {
        if (same_name(alias, canonical) || same_name(alias, rule_alias) || same_name(alias, bayes_alias)) {
            return canonical;
        }
        return kNoName;
    }
};

/**
 * @brief [en] The runtime field registry: a fixed capacity that allocates nothing.
 * @brief [zh] 运行期字段注册表：定容，零堆。
 */
class FieldRegistry {
  public:
    /**
     * @brief [en] Append a declaration, replacing any entry with the same canonical name.
     * @brief [zh] 追加一条声明；规范名相同的条目被替换。
     *
     * @note [en] A registry that is full and a canonical name that is new is `XPERT_ERR_RANGE`: a re-registration of an existing field still succeeds, because it replaces rather than grows.
     * @note [zh] 注册表已满且规范名是新的，返回 `XPERT_ERR_RANGE`；重新注册已有字段仍然成功，因为它替换而不是增长。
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

    /**
     * @brief [en] Look a field up by its canonical name; nullptr when it is not there.
     * @brief [zh] 按规范名查询；没有则返回 nullptr。
     */
    [[nodiscard]] const FieldDecl* find(Name canonical) const {
        for (const auto& e : entries_) {
            if (same_name(e.canonical, canonical)) {
                return &e;
            }
        }
        return nullptr;
    }

    /**
     * @brief [en] Look a field up by any of its aliases; nullptr when none of them matches.
     * @brief [zh] 按任一别名查询；都不匹配则返回 nullptr。
     */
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
