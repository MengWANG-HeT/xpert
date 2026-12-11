/**
 * @ingroup group_bayes
 * @file json.cpp
 *
 * @brief [en] The engine's text boundary: a `Json` reader, and a writer that prints six decimals.
 * @brief [zh] 引擎的文本边界：递归下降的 `Json` 解析，以及只写六位小数的序列化。
 * @warning [en] The parser has no depth limit: `parse_value` recurses once per `{` or `[` and the only bound is the input length, so deeply nested text exhausts the stack instead of returning `XPERT_ERR_MODEL_SCHEMA` -- and that text need not come from a model file, since `xpert_bayes_infer` hands caller bytes to `parse_json`.
 * @warning [zh] 解析器没有深度上限：`parse_value` 每遇到一个 `{` 或 `[` 就递归一层，唯一的界限是输入长度，所以深度嵌套的文本会耗尽栈，而不是返回 `XPERT_ERR_MODEL_SCHEMA`——而这段文本未必来自模型文件，`xpert_bayes_infer` 就把调用方的字节直接交给 `parse_json`。
 * @since 0.1.0
 */

#include "xpert/engine/bayes/json.hpp"

#include <cctype>
#include <string>

namespace xpert::bayes {
namespace {

class Parser {
  public:
    explicit Parser(std::string s) : s_(std::move(s)) {}

    Expected<Json> parse() {
        auto v = parse_value();
        if (!v.has_value()) {
            return v;
        }
        skip_ws();
        if (i_ != s_.size()) {
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        return v;
    }

  private:
    void skip_ws() {
        while (i_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[i_])) != 0) {
            ++i_;
        }
    }

    Expected<Json> parse_value() {
        skip_ws();
        if (i_ >= s_.size()) {
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        const char c = s_[i_];
        if (c == '{') {
            return parse_object();
        }
        if (c == '[') {
            return parse_array();
        }
        if (c == '"') {
            Json v;
            v.kind = Json::Kind::Str;
            auto str = parse_string();
            if (!str.has_value()) {
                return fail(XPERT_ERR_MODEL_SCHEMA);
            }
            v.as_str = str.value();
            return v;
        }
        if (c == 't') {
            return parse_literal("true", Json::Kind::Bool);
        }
        if (c == 'f') {
            return parse_literal("false", Json::Kind::Bool);
        }
        if (c == 'n') {
            return parse_literal("null", Json::Kind::Null);
        }
        return parse_number();
    }

    Expected<Json> parse_object() {
        Json v;
        v.kind = Json::Kind::Object;
        ++i_; // '{'
        skip_ws();
        if (i_ < s_.size() && s_[i_] == '}') {
            ++i_;
            return v;
        }
        while (i_ < s_.size()) {
            skip_ws();
            if (i_ >= s_.size() || s_[i_] != '"') {
                return fail(XPERT_ERR_MODEL_SCHEMA);
            }
            auto key = parse_string();
            if (!key.has_value()) {
                return fail(XPERT_ERR_MODEL_SCHEMA);
            }
            skip_ws();
            if (i_ >= s_.size() || s_[i_] != ':') {
                return fail(XPERT_ERR_MODEL_SCHEMA);
            }
            ++i_;
            auto val = parse_value();
            if (!val.has_value()) {
                return val;
            }
            v.obj[key.value()] = val.value();
            skip_ws();
            if (i_ < s_.size() && s_[i_] == ',') {
                ++i_;
                continue;
            }
            if (i_ < s_.size() && s_[i_] == '}') {
                ++i_;
                return v;
            }
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    Expected<Json> parse_array() {
        Json v;
        v.kind = Json::Kind::Array;
        ++i_; // '['
        skip_ws();
        if (i_ < s_.size() && s_[i_] == ']') {
            ++i_;
            return v;
        }
        while (i_ < s_.size()) {
            auto val = parse_value();
            if (!val.has_value()) {
                return val;
            }
            v.arr.push_back(val.value());
            skip_ws();
            if (i_ < s_.size() && s_[i_] == ',') {
                ++i_;
                continue;
            }
            if (i_ < s_.size() && s_[i_] == ']') {
                ++i_;
                return v;
            }
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    Expected<std::string> parse_string() {
        if (i_ >= s_.size() || s_[i_] != '"') {
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        ++i_;
        std::string out;
        while (i_ < s_.size()) {
            const char c = s_[i_];
            if (c == '"') {
                ++i_;
                return out;
            }
            if (c == '\\') {
                ++i_;
                if (i_ >= s_.size()) {
                    return fail(XPERT_ERR_MODEL_SCHEMA);
                }
                const char e = s_[i_++];
                switch (e) {
                case '"':
                    out.push_back('"');
                    break;
                case '\\':
                    out.push_back('\\');
                    break;
                case '/':
                    out.push_back('/');
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                case 'u': {
                    auto cp = parse_hex4();
                    if (cp < 0) {
                        return fail(XPERT_ERR_MODEL_SCHEMA);
                    }
                    append_utf8(out, static_cast<std::uint32_t>(cp));
                    break;
                }
                default:
                    return fail(XPERT_ERR_MODEL_SCHEMA);
                }
            } else {
                out.push_back(c);
                ++i_;
            }
        }
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    int parse_hex4() {
        if (i_ + 4 > s_.size()) {
            return -1;
        }
        int v = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = s_[i_++];
            v <<= 4;
            if (c >= '0' && c <= '9') {
                v |= (c - '0');
            } else if (c >= 'a' && c <= 'f') {
                v |= (c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                v |= (c - 'A' + 10);
            } else {
                return -1;
            }
        }
        return v;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    Expected<Json> parse_literal(const char* lit, Json::Kind kind) {
        const std::size_t n = std::char_traits<char>::length(lit);
        if (s_.compare(i_, n, lit) != 0) {
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        i_ += n;
        Json v;
        v.kind = kind;
        v.as_bool = (kind == Json::Kind::Bool && lit[0] == 't');
        return v;
    }

    Expected<Json> parse_number() {
        const std::size_t start = i_;
        if (i_ < s_.size() && (s_[i_] == '-' || s_[i_] == '+')) {
            ++i_;
        }
        const std::size_t int_start = i_;
        bool is_float = false;
        while (i_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[i_])) != 0) {
            ++i_;
        }
        if (i_ == int_start) {
            // No digit after the sign, or none at all: this is not a number
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        if (i_ < s_.size() && s_[i_] == '.') {
            is_float = true;
            ++i_;
            while (i_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[i_])) != 0) {
                ++i_;
            }
        }
        if (i_ < s_.size() && (s_[i_] == 'e' || s_[i_] == 'E')) {
            is_float = true;
            ++i_;
            if (i_ < s_.size() && (s_[i_] == '-' || s_[i_] == '+')) {
                ++i_;
            }
            while (i_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[i_])) != 0) {
                ++i_;
            }
        }
        const std::string num = s_.substr(start, i_ - start);
        if (num.empty()) {
            return fail(XPERT_ERR_MODEL_SCHEMA);
        }
        Json v;
        if (is_float) {
            v.kind = Json::Kind::Float;
            v.as_float = std::stod(num);
        } else {
            v.kind = Json::Kind::Int;
            v.as_int = std::stoll(num);
        }
        return v;
    }

    std::string s_;
    std::size_t i_ = 0;
};

} // namespace

Expected<Json> parse_json(const std::string& text) {
    Parser p(text);
    return p.parse();
}

namespace {

void serialize_into(const Json& j, std::string& out) {
    switch (j.kind) {
    case Json::Kind::Null:
        out += "null";
        return;
    case Json::Kind::Bool:
        out += j.as_bool ? "true" : "false";
        return;
    case Json::Kind::Int:
        out += std::to_string(j.as_int);
        return;
    case Json::Kind::Float:
        out += std::to_string(j.as_float);
        return;
    case Json::Kind::Str:
        out += '"';
        for (char c : j.as_str) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else {
                out += c;
            }
        }
        out += '"';
        return;
    case Json::Kind::Array:
        out += '[';
        for (std::size_t i = 0; i < j.arr.size(); ++i) {
            if (i != 0) {
                out += ',';
            }
            serialize_into(j.arr[i], out);
        }
        out += ']';
        return;
    case Json::Kind::Object:
        out += '{';
        std::size_t i = 0;
        for (const auto& kv : j.obj) {
            if (i != 0) {
                out += ',';
            }
            out += '"';
            out += kv.first;
            out += '"';
            out += ':';
            serialize_into(kv.second, out);
            ++i;
        }
        out += '}';
        return;
    }
}

} // namespace

std::string serialize_json(const Json& j) {
    std::string out;
    serialize_into(j, out);
    return out;
}

} // namespace xpert::bayes
