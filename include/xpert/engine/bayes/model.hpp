#pragma once

/**
 * @brief xpert 贝叶斯引擎：条件化模型契约（运行期数据驱动）。
 *
 * 逐字段对齐 `model-contract.md`：attributes[] / condition_schema / support / gate /
 * constraints / topology_order / shared。换域 = 换一份 model.bin，推理代码零改动。
 * 有界堆：load_model 一次性分配，推理路径不分配（A2）。
 *
 * @since 0.1
 */

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/json.hpp"

namespace xpert::bayes {

/** model.bin 二进制体切片（float32 / int32，little-endian，行主序）。 */
struct Array {
    std::string dtype;               // "float32" | "int32"
    std::vector<std::int64_t> shape; // 行主序 C-order
    std::vector<float> f32;
    std::vector<std::int32_t> i32;

    [[nodiscard]] std::int64_t nelem() const {
        std::int64_t n = 1;
        for (auto s : shape) {
            n *= s;
        }
        return n;
    }

    [[nodiscard]] float f1(std::int64_t i) const { return f32[static_cast<std::size_t>(i)]; }

    [[nodiscard]] float f2(std::int64_t r, std::int64_t c) const {
        return f32[static_cast<std::size_t>(r * shape[1] + c)];
    }

    [[nodiscard]] std::int32_t i1(std::int64_t i) const { return i32[static_cast<std::size_t>(i)]; }

    [[nodiscard]] std::int32_t i2(std::int64_t r, std::int64_t c) const {
        return i32[static_cast<std::size_t>(r * shape[1] + c)];
    }
};

/** 单个目标属性的先验（元信息 + 数值数组）。 */
struct Attribute {
    std::string target_attribute;
    std::string model_kind;
    Json condition_schema; // 维度列表
    Json support;          // {"categories":[...]} 或 {"bin_edges":[...]}
    Json gate;             // null 或 {"type","upstream","positive_when","else_value"}
    Json constraints;      // null 或列表
    // 空 cell 回退是否冻结。为 true 时 `adapt()` 不更新 `m0_alpha`：观测缺失永远落回
    // 声明时的保守分布，于是"未知输入 → 最安全输出"（DoD 4）不会因为学习而失效。
    // `alpha[cell]` 不受影响，已知观测仍可学。
    bool m0_frozen = false;
    std::map<std::string, Array> arrays;
};

/** 先验模型（读 model.bin 得到；arrays 可原地更新，供 apply_feedback）。 */
struct Model {
    std::string schema_version;
    std::string model_version;
    Json shared; // vocabularies / condition_binning / constraints
    std::vector<std::string> topology_order;
    std::map<std::string, Attribute> attributes;
};

/** 推理请求：观测字段（records-contract §3 observed_attributes 同构）。 */
using InferenceRequest = Json;

/** 推荐：values（12 属性推荐值）+ options（每属性可选值列表）+ dists（完整输出域分布）。 */
struct Recommendation {
    Json values;
    Json options;
    /** 每属性的完整输出域分布：target -> {"values": [...], "probs": [...]}。 */
    Json dists;
};

/**
 * @brief 读 model.bin（header_len LE uint32 + JSON 头 + 二进制体）→ Model。
 *
 * 按关键字定位：attributes[].target_attribute / arrays[].name + offset_bytes。
 */
Expected<Model> load_model(const std::string& path);

/**
 * @brief 从字节流解析 model.bin 格式 → Model（掉电恢复 import 用）。
 *
 * 与 load_model 同格式，只是输入为内存字节而非文件路径。
 */
Expected<Model> load_model_bytes(const std::string& data);

/**
 * @brief 当前后验 Model → model.bin 格式字节流（掉电保持 export 用）。
 *
 * 序列化全部 attributes[].arrays（alpha/m0_alpha/mask 等，含 adapt 后的更新），
 * 输出与 load_model 可逆；数组 offset 按 attributes/arrays 顺序重算。
 */
std::string serialize_model(const Model& model);

} // namespace xpert::bayes
