#pragma once

/**
 * @brief xpert 贝叶斯引擎：最小 JSON 解析器（model.bin 头，自包含零依赖）。
 *
 * 只覆盖 model.bin JSON 头所需子集：object / array / string / number / bool / null。
 * 运行时零堆外依赖；推理路径只读，不复制。
 *
 * @since 0.1
 */

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/error.hpp"

namespace xpert::bayes {

class Json {
public:
    enum class Kind : std::uint8_t {
        Null,
        Bool,
        Int,
        Float,
        Str,
        Array,
        Object
    };

    Kind kind = Kind::Null;
    bool as_bool = false;
    std::int64_t as_int = 0;
    double as_float = 0.0;
    std::string as_str;
    std::vector<Json> arr;
    std::map<std::string, Json> obj;

    static Json null() {
        return Json{};
    }

    [[nodiscard]] bool is_null() const {
        return kind == Kind::Null;
    }

    [[nodiscard]] bool is_array() const {
        return kind == Kind::Array;
    }

    [[nodiscard]] bool is_object() const {
        return kind == Kind::Object;
    }

    [[nodiscard]] bool is_number() const {
        return kind == Kind::Int || kind == Kind::Float;
    }

    [[nodiscard]] bool contains(const std::string& key) const {
        return is_object() && obj.count(key) != 0;
    }

    [[nodiscard]] const Json& at(const std::string& key) const {
        static const Json kNull = Json::null();
        const auto it = obj.find(key);
        return it == obj.end() ? kNull : it->second;
    }

    [[nodiscard]] const Json& at(std::size_t idx) const {
        static const Json kNull = Json::null();
        return idx < arr.size() ? arr[idx] : kNull;
    }

    [[nodiscard]] Json value(const std::string& key, const Json& def) const {
        return contains(key) ? at(key) : def;
    }

    [[nodiscard]] std::size_t size() const {
        return is_array() ? arr.size() : (is_object() ? obj.size() : 0);
    }

    [[nodiscard]] bool empty() const {
        return size() == 0;
    }

    [[nodiscard]] std::string get_string() const {
        return kind == Kind::Str ? as_str : std::string{};
    }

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

/** JSON 文本 → Json；解析失败返回错误。 */
Expected<Json> parse_json(const std::string& text);

/** Json → JSON 文本（紧凑序列化）。 */
std::string serialize_json(const Json& j);

}  // namespace xpert::bayes
