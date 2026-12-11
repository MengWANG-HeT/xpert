#pragma once

/**
 * @ingroup group_bayes
 * @file model.hpp
 *
 * @brief [en] The model in memory: per-attribute row-major arrays, two loaders and one saver.
 * @brief [zh] 内存中的模型：每个属性的行主序数组，两个加载入口与一个保存入口。
 * @warning [en] The four accessors index the vectors directly: none checks a bound and none consults `dtype`, so `f1` on an `int32` array reads the empty `f32` vector and `f2` on a one-dimensional array reads `shape[1]` past the end -- both were a crash under AddressSanitizer, not an error.
 * @warning [zh] 四个访问函数都直接对 vector 取下标：既不检查范围，也不看 `dtype`，于是对 `int32` 数组调用 `f1` 会去读空的 `f32`，对一维数组调用 `f2` 会越界读 `shape[1]`；两者在 AddressSanitizer 下都是崩溃，而不是错误。
 * @warning [en] `serialize_model` is not byte-exact: the header goes through `serialize_json`, which writes a double with six decimals, so `1.2345678901234` comes back as `1.234568` and a float in `shared` survives an export-import round trip changed.
 * @warning [zh] `serialize_model` 不是逐位精确的：头部经过 `serialize_json`，而它只用六位小数写一个 double，于是 `1.2345678901234` 回来变成 `1.234568`，`shared` 里的浮点值经历一次导出导入就被改变了。
 * @note [en] A `Model` is loaded once and then updated in place: `apply_feedback` takes a `Model&` and rewrites the stored arrays, and nothing here copies a model before editing it.
 * @note [zh] `Model` 只加载一次，之后原地更新：`apply_feedback` 接受 `Model&` 并改写已存下的数组，本头文件里没有任何地方在修改前复制模型。
 * @since 0.1.0
 */

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/json.hpp"

namespace xpert::bayes {

/**
 * @brief [en] A slice of the model.bin body: float32 or int32, little-endian, row-major.
 * @brief [zh] model.bin 二进制体切片（float32 / int32，little-endian，行主序）。
 */
struct Array {
    std::string dtype;               // "float32" | "int32"
    std::vector<std::int64_t> shape; // row-major, C order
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

/**
 * @brief [en] One target attribute's prior: its metadata, and the arrays the numbers live in.
 * @brief [zh] 单个目标属性的先验（元信息 + 数值数组）。
 */
struct Attribute {
    std::string target_attribute;
    std::string model_kind;
    Json condition_schema; // the dimension list
    Json support;          // {"categories":[...]} or {"bin_edges":[...]}
    Json gate;             // null, or {"type","upstream","positive_when","else_value"}
    Json constraints;      // null, or a list
    // Whether the empty-cell fallback is frozen. When true, `adapt()` leaves `m0_alpha` alone, so a
    // missing observation always falls back to the conservative distribution the model was declared
    // with and "unknown input means the safest output" cannot be learned away. `alpha[cell]` is
    // unaffected, so a known observation still teaches the model.
    bool m0_frozen = false;
    std::map<std::string, Array> arrays;
};

/**
 * @brief [en] A prior model, as read from model.bin; its arrays are updated in place by `apply_feedback`.
 * @brief [zh] 先验模型（读 model.bin 得到；arrays 可原地更新，供 apply_feedback）。
 */
struct Model {
    std::string schema_version;
    std::string model_version;
    Json shared; // vocabularies / condition_binning / constraints
    std::vector<std::string> topology_order;
    std::map<std::string, Attribute> attributes;
};

/**
 * @brief [en] An inference request: the observed fields, keyed by the names the model's condition schema uses.
 * @brief [zh] 推理请求：观测字段，按模型条件 schema 使用的名字取键。
 */
using InferenceRequest = Json;

/**
 * @brief [en] A recommendation: `values` (the chosen value per attribute), `options` (the values each attribute could have taken), and `dists` (the full output distribution).
 * @brief [zh] 推荐：values（每属性的推荐值）+ options（每属性可选值列表）+ dists（完整输出域分布）。
 */
struct Recommendation {
    Json values;
    Json options;
    /**
     * @brief [en] The full output distribution per attribute: `target -> {"values": [...], "probs": [...]}`.
     * @brief [zh] 每属性的完整输出域分布：target -> {"values": [...], "probs": [...]}。
     */
    Json dists;
};

/**
 * @brief [en] Read model.bin into a `Model`: a little-endian `uint32` header length, the JSON header, then the binary body.
 * @brief [zh] 读 model.bin（header_len LE uint32 + JSON 头 + 二进制体）→ Model。
 *
 * @note [en] The layout is located by keyword rather than by position: `attributes[].target_attribute` and `arrays[].name` with `offset_bytes`.
 * @note [zh] 按关键字而非按位置定位：attributes[].target_attribute，以及 arrays[].name 加 offset_bytes。
 */
Expected<Model> load_model(const std::string& path);

/**
 * @brief [en] Parse the model.bin format out of a byte stream, which is what a power-cut recovery imports.
 * @brief [zh] 从字节流解析 model.bin 格式 → Model（掉电恢复 import 用）。
 *
 * @note [en] Same format as `load_model`; the input is bytes in memory rather than a path.
 * @note [zh] 与 load_model 同格式，只是输入为内存字节而非文件路径。
 */
Expected<Model> load_model_bytes(const std::string& data);

/**
 * @brief [en] The current posterior as a model.bin-format byte stream, which is what a power-cut export keeps.
 * @brief [zh] 当前后验 Model → model.bin 格式字节流（掉电保持 export 用）。
 *
 * @warning [en] Every `attributes[].arrays` entry is written -- `alpha`, `m0_alpha`, `mask` and the rest, including what `apply_feedback` changed -- but the result is compatible with `load_model` rather than bit-identical: the header goes through `serialize_json`, floats go through `std::to_string` and keep six decimals, and the array offsets are recomputed in attribute/array order.
 * @warning [zh] 全部 attributes[].arrays 都会被写出（alpha、m0_alpha、mask 等，含 adapt 之后的更新），但结果与 load_model 兼容而非逐位精确：头部经 serialize_json，浮点走 std::to_string 只保留六位小数，数组 offset 按 attributes/arrays 顺序重算。
 */
std::string serialize_model(const Model& model);

} // namespace xpert::bayes
