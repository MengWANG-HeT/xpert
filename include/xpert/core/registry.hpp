#pragma once

/**
 * @brief xpert 稳定 core：运行期注册表（域内词表 / 属性 / 引擎 / 反馈 / 注入）。
 *
 * 域包清单（哪些域存在）是编译期 TypeList；域内词表/属性是运行期注册表（E1）。
 * 新增属性 = 追加数据，零 core 改动。
 *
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
