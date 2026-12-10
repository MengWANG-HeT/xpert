#pragma once

/**
 * @ingroup group_pack
 * @file manifest_json.hpp
 *
 * @brief [en] `PackManifest` to one compact JSON string, escaped by hand, no third-party parser.
 * @brief [zh] 把 `PackManifest` 写成一条紧凑 JSON：转义在本文件里实现，不依赖第三方解析器。
 * @warning [en] The escaper handles five characters -- quote, backslash, newline, carriage return, tab -- and copies every other byte through, so a manifest string holding any other control character yields text no JSON parser accepts.
 * @warning [zh] 转义只处理五个字符——引号、反斜杠、换行、回车、制表——其余字节原样拷贝，于是 manifest 字符串里若含别的控制字符，写出的文本任何 JSON 解析器都不接受。
 * @note [en] There is no parser and no error channel on this side: `manifest_to_json` returns a `std::string`, builds it with literal concatenation in a fixed field order, and cannot report that a value was unrepresentable.
 * @note [zh] 这一侧既没有解析器也没有错误通道：`manifest_to_json` 返回 `std::string`，按固定字段顺序用字面量拼接而成，无法报告某个值表示不出来。
 * @since 0.1.0
 */

#include <string>

#include "xpert/pack/manifest.hpp"

namespace xpert {

namespace detail {

inline std::string manifest_sv(Name n) { return std::string(n.data(), n.size()); }

inline std::string manifest_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

inline const char* safety_class_str(SafetyClass c) {
    switch (c) {
    case SafetyClass::ClassA:
        return "ClassA";
    case SafetyClass::ClassB:
        return "ClassB";
    default:
        return "NotApplicable";
    }
}

inline const char* fidelity_str(Fidelity f) { return f == Fidelity::Frozen ? "Frozen" : "Skeleton"; }

inline const char* validity_str(ModelValidity v) { return v == ModelValidity::Reference ? "Reference" : "Unverified"; }

} // namespace detail

/**
 * @brief [en] A `PackManifest` as one compact JSON string, with a stable field order so tests and tools can read it.
 * @brief [zh] PackManifest → 紧凑 JSON 字符串（字段顺序稳定，供测试与工具消费）。
 */
inline std::string manifest_to_json(const PackManifest& m) {
    using detail::fidelity_str;
    using detail::manifest_escape;
    using detail::manifest_sv;
    using detail::safety_class_str;
    using detail::validity_str;

    std::string s;
    s += "{\"id\":\"" + manifest_escape(manifest_sv(m.id)) + "\"";
    s += ",\"version\":\"" + manifest_escape(manifest_sv(m.version)) + "\"";
    s += ",\"safety_class\":\"" + std::string(safety_class_str(m.safety_class)) + "\"";
    s += ",\"fidelity\":\"" + std::string(fidelity_str(m.fidelity)) + "\"";
    s += ",\"validity\":\"" + std::string(validity_str(m.validity)) + "\"";

    s += ",\"thresholds\":[";
    for (std::size_t i = 0; i < m.thresholds.size(); ++i) {
        const auto& t = m.thresholds[i];
        if (i != 0) {
            s += ',';
        }
        s += "{\"name\":\"" + manifest_escape(manifest_sv(t.name)) + "\",\"role\":\"" +
             manifest_escape(manifest_sv(t.role)) +
             "\",\"learnable\":" + (t.learnable ? std::string("true") : std::string("false")) + '}';
    }
    s += ']';

    s += ",\"claims\":[";
    for (std::size_t i = 0; i < m.claims.size(); ++i) {
        const auto& c = m.claims[i];
        if (i != 0) {
            s += ',';
        }
        s += "{\"claim\":\"" + manifest_escape(manifest_sv(c.claim)) + "\",\"artifact\":\"" +
             manifest_escape(manifest_sv(c.artifact)) + "\",\"falsifier\":\"" +
             manifest_escape(manifest_sv(c.falsifier)) + "\"}";
    }
    s += ']';

    s += ",\"standards\":[";
    for (std::size_t i = 0; i < m.standards.size(); ++i) {
        const auto& st = m.standards[i];
        if (i != 0) {
            s += ',';
        }
        s += "{\"id\":\"" + manifest_escape(manifest_sv(st.id)) + "\",\"title\":\"" +
             manifest_escape(manifest_sv(st.title)) + "\"}";
    }
    s += ']';

    s += ",\"sources\":[";
    for (std::size_t i = 0; i < m.sources.size(); ++i) {
        const auto& sr = m.sources[i];
        if (i != 0) {
            s += ',';
        }
        s += "{\"id\":\"" + manifest_escape(manifest_sv(sr.id)) + "\",\"type\":\"" +
             manifest_escape(manifest_sv(sr.type)) + "\",\"title\":\"" + manifest_escape(manifest_sv(sr.title)) +
             "\",\"url\":\"" + manifest_escape(manifest_sv(sr.url)) + "\",\"accessed_on\":\"" +
             manifest_escape(manifest_sv(sr.accessed_on)) + "\",\"license_note\":\"" +
             manifest_escape(manifest_sv(sr.license_note)) + "\",\"used_for\":\"" +
             manifest_escape(manifest_sv(sr.used_for)) + "\",\"confidence\":\"" +
             manifest_escape(manifest_sv(sr.confidence)) + "\"}";
    }
    s += ']';

    s += '}';
    return s;
}

} // namespace xpert
