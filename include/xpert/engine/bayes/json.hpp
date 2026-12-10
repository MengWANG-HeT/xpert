#pragma once

/**
 * @ingroup group_bayes
 * @file json.hpp
 *
 * @brief [en] A minimal JSON parser for the model.bin header: objects, arrays, strings, numbers.
 * @brief [zh] model.bin 头部所需的最小 JSON 解析器：对象、数组、字符串、数字。
 * @warning [en] `at` never reports absence: each overload returns its own `static const Json` null, so a missing key, an out-of-range index and a key that is present but null all reach the caller as the same value, and only `contains` separates them.
 * @warning [zh] `at` 从不报告缺失：两个重载各自返回自己的 `static const Json` 空值，所以缺键、越界下标与「有键但值为空」到达调用方时都是同一个值，只有 `contains` 能区分它们。
 * @warning [en] The getters coerce instead of reporting a mismatch: `get_int` returns 0 for a string and turns a bool into 0 or 1, `get_string` returns "" for anything that is not a string, so a misspelled key reads as a legitimate zero.
 * @warning [zh] 取值函数做强制转换而不报告类型不符：`get_int` 对字符串返回 0、把布尔变成 0 或 1，`get_string` 对任何非字符串返回空串，于是一个拼错的键读出来就像合法的 0。
 * @note [en] The type has no error channel of its own: `parse_json` is the only thing here that can fail, and every accessor returns a value rather than an `Expected`.
 * @note [zh] 这个类型自身没有错误通道：本头文件里唯一会失败的是 `parse_json`，其余访问函数都返回值而不是 `Expected`。
 * @since 0.1.0
 */

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"

namespace xpert::bayes {

class Json {
  public:
    enum class Kind : std::uint8_t { Null, Bool, Int, Float, Str, Array, Object };

    Kind kind = Kind::Null;
    bool as_bool = false;
    std::int64_t as_int = 0;
    double as_float = 0.0;
    std::string as_str;
    std::vector<Json> arr;
    std::map<std::string, Json> obj;

    static Json null() { return Json{}; }

    [[nodiscard]] bool is_null() const { return kind == Kind::Null; }

    [[nodiscard]] bool is_array() const { return kind == Kind::Array; }

    [[nodiscard]] bool is_object() const { return kind == Kind::Object; }

    [[nodiscard]] bool is_number() const { return kind == Kind::Int || kind == Kind::Float; }

    [[nodiscard]] bool is_bool() const { return kind == Kind::Bool; }

    [[nodiscard]] bool contains(const std::string& key) const { return is_object() && obj.count(key) != 0; }

    [[nodiscard]] const Json& at(const std::string& key) const {
        static const Json kNull = Json::null();
        const auto it = obj.find(key);
        return it == obj.end() ? kNull : it->second;
    }

    [[nodiscard]] const Json& at(std::size_t idx) const {
        static const Json kNull = Json::null();
        return idx < arr.size() ? arr[idx] : kNull;
    }

    [[nodiscard]] Json value(const std::string& key, const Json& def) const { return contains(key) ? at(key) : def; }

    [[nodiscard]] std::size_t size() const { return is_array() ? arr.size() : (is_object() ? obj.size() : 0); }

    [[nodiscard]] bool empty() const { return size() == 0; }

    [[nodiscard]] std::string get_string() const { return kind == Kind::Str ? as_str : std::string{}; }

    [[nodiscard]] std::int64_t get_int() const {
        if (kind == Kind::Int) {
            return as_int;
        }
        if (kind == Kind::Float) {
            return static_cast<std::int64_t>(as_float);
        }
        if (kind == Kind::Bool) {
            return as_bool ? 1 : 0;
        }
        return 0;
    }

    [[nodiscard]] double get_float() const {
        if (kind == Kind::Float) {
            return as_float;
        }
        if (kind == Kind::Int) {
            return static_cast<double>(as_int);
        }
        return 0.0;
    }
};

/**
 * @brief [en] JSON text into a `Json`; a text that does not parse comes back as an error.
 * @brief [zh] JSON 文本 → Json；解析失败返回错误。
 */
Expected<Json> parse_json(const std::string& text);

/**
 * @brief [en] A `Json` as text: compact, no spaces added between tokens.
 * @brief [zh] Json → JSON 文本（紧凑序列化）。
 */
std::string serialize_json(const Json& j);

} // namespace xpert::bayes
