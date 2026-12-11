#pragma once

/**
 * @ingroup group_core
 * @file observation.hpp
 *
 * @brief [en] A fixed-capacity map from field name to modal value, read by linear scan.
 * @brief [zh] 字段名到模态值的定容映射，按线性扫描读取。
 * @warning [en] `get` answers "no value" in two different shapes: `nullptr` for a name that was never set, and a non-null `Modal` in state `Unknown` or `NotApplicable` for a name that was set, so a null check alone says nothing about whether the field carries a value.
 * @warning [zh] `get` 用两种不同形态回答「没有值」：从未写过的名字得到 `nullptr`，写过但状态为 `Unknown` 或 `NotApplicable` 的名字得到一个非空的 `Modal`，所以只做空指针检查并不能说明该字段是否带值。
 * @warning [en] `set` returns the same empty `Expected` on the insert path and on the overwrite path, so only `size()` separates them; its one refusal, `XPERT_ERR_RANGE`, fires for a new name once the 64 slots are full, while an existing name still overwrites at capacity.
 * @warning [zh] `set` 在插入路径与覆盖路径上返回同一个空的 `Expected`，只有 `size()` 能区分二者；它唯一的拒绝 `XPERT_ERR_RANGE` 只在 64 个槽位已满且名字是新的时触发，而已有的名字在满载时仍然可以覆盖。
 * @note [en] `ObservedField::name` is a `Name`, a view and not a copy: a caller that passes a temporary's name leaves a dangling view, the entry still counts in `size()`, and every later comparison reads freed memory, so what `get` answers is undefined.
 * @note [zh] `ObservedField::name` 是 `Name`，是视图而不是副本：调用方若传入临时对象的名字，就留下一个悬空视图，这条记录仍计入 `size()`，此后每次比较都读已释放的内存，因此 `get` 的答案是未定义的。
 * @since 0.1.0
 */

#include <cstddef>

#include <etl/vector.h>

#include "xpert/core/decision.hpp"
#include "xpert/core/error.hpp"
#include "xpert/core/modality.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/**
 * @brief [en] The ceiling on observed fields: the union of a domain's input vocabulary and the engine's subset of it.
 * @brief [zh] 观测字段上限：域级输入词表与引擎所用子集的并集。
 */
inline constexpr std::size_t kMaxObservationFields = 64;

/**
 * @brief [en] One observation: a canonical name mapped to a modal value.
 * @brief [zh] 一条观测：规范名映射到模态值。
 */
struct ObservedField {
    Name name{};
    Modal<Value> value{Modal<Value>::unknown()};
};

/**
 * @brief [en] One domain's input observations, at a fixed capacity and allocating nothing.
 * @brief [zh] 域级输入观测：定容，零堆。
 */
class Observation {
  public:
    /**
     * @brief [en] Write one field, replacing any entry with the same name.
     * @brief [zh] 写入一条字段；同名字段被覆盖。
     *
     * @note [en] A full container and a new name is `XPERT_ERR_RANGE`, because a fixed-capacity container needs a refusal at the bound: without it the `kMaxObservationFields + 1`-th entry writes past the end.
     * @note [zh] 容器已满且字段名是新的，返回 `XPERT_ERR_RANGE`：定容容器必须有上界拒绝路径，否则第 `kMaxObservationFields + 1` 条会写越界。
     */
    [[nodiscard]] Expected<void> set(Name name, Modal<Value> value) {
        for (auto& f : fields_) {
            if (same_name(f.name, name)) {
                f.value = value;
                return {};
            }
        }
        if (fields_.size() >= kMaxObservationFields) {
            return fail(XPERT_ERR_RANGE);
        }
        fields_.push_back(ObservedField{name, value});
        return {};
    }

    /**
     * @brief [en] Look a field up by its canonical name; nullptr when it was never set.
     * @brief [zh] 按规范名查询；从未写过则返回 nullptr。
     */
    [[nodiscard]] const Modal<Value>* get(Name name) const {
        for (const auto& f : fields_) {
            if (same_name(f.name, name)) {
                return &f.value;
            }
        }
        return nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept { return fields_.size(); }

    [[nodiscard]] bool empty() const noexcept { return fields_.empty(); }

    void clear() noexcept { fields_.clear(); }

    [[nodiscard]] etl::vector<ObservedField, kMaxObservationFields>::const_iterator begin() const {
        return fields_.begin();
    }

    [[nodiscard]] etl::vector<ObservedField, kMaxObservationFields>::const_iterator end() const {
        return fields_.end();
    }

  private:
    etl::vector<ObservedField, kMaxObservationFields> fields_{};
};

} // namespace xpert
