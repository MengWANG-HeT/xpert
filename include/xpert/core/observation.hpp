#pragma once

/**
 * @brief xpert 稳定 core：观测（域级输入词表，来源开放）。
 *
 * `Observation` 携带域级输入词表的全字段；人类输入与传感器读数都归一化为 `Modal<Value>`。
 * 引擎各自声明消费的子集（required/optional/ignored）。
 *
 * @since 0.1
 */

#include <cstddef>

#include <etl/vector.h>

#include "xpert/core/decision.hpp"
#include "xpert/core/error.hpp"
#include "xpert/core/modality.hpp"
#include "xpert/core/names.hpp"

namespace xpert {

/** 观测字段上限（域级输入词表 + 引擎子集并集）。 */
inline constexpr std::size_t kMaxObservationFields = 64;

/** 一条观测：规范名 → 模态值。 */
struct ObservedField {
    Name name{};
    Modal<Value> value{Modal<Value>::unknown()};
};

/** 域级输入观测（固定容量，零堆）。 */
class Observation {
  public:
    /**
     * @brief 写入一条字段（重复名覆盖）。
     *
     * 满载且是新字段时返回 `XPERT_ERR_RANGE`：定容容器必须有上界拒绝路径，否则第
     * `kMaxObservationFields + 1` 条会写越界（Q4 / I19）。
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

    /** 按规范名查询；缺失返回 nullptr。 */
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
