#pragma once

/**
 * @brief `PackManifest` → JSON 序列化（header-only，core 层不依赖
 * bayes::Json）。
 *
 * 供 C ABI（xpert_pack_manifest_json）与合规生成工具（workspace/tools）共用，
 * 保证「单一事实源在 PackManifest」的导出只有一份实现。
 *
 * @since 0.1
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

/** PackManifest → 紧凑 JSON 字符串（字段顺序稳定，供测试与工具消费）。 */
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
