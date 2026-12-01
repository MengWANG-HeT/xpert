/* xpert 贝叶斯引擎：load_model（model.bin 解析，一次性有界分配）。 */

#include "xpert/engine/bayes/model.hpp"

#include <cstring>
#include <fstream>
#include <utility>

namespace xpert::bayes {

Expected<Model> load_model(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    f.seekg(0, std::ios::end);
    const std::streamoff size = f.tellg();
    f.seekg(0, std::ios::beg);
    if (size < 4) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    std::string data(static_cast<std::size_t>(size), '\0');
    f.read(data.data(), size);

    std::uint32_t header_len = 0;
    // 有界拷贝：前已校验 size >= 4；model.bin 头长度字段是 LE uint32，无 memcpy_s 可优先（Annex K 可选）。
    std::memcpy(&header_len, data.data(), 4); // devskim: ignore DS121708

    const std::size_t header_start = 4;
    if (header_start + header_len > data.size()) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }
    const std::string header_bytes = data.substr(header_start, header_len);
    const char* body = data.data() + header_start + header_len;
    const std::size_t body_size = data.size() - header_start - header_len;

    auto header = parse_json(header_bytes);
    if (!header.has_value()) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }
    const Json& h = header.value();

    if (!h.contains("schema_version") || h.at("schema_version").get_string().empty()) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }
    if (!h.contains("attributes") || !h.at("attributes").is_array()) {
        return fail(XPERT_ERR_MODEL_SHAPE);
    }

    Model model;
    model.schema_version = h.at("schema_version").get_string();
    model.model_version = h.contains("model_version") ? h.at("model_version").get_string() : std::string{};
    model.shared = h.contains("shared") ? h.at("shared") : Json::null();
    if (h.contains("topology_order")) {
        for (const auto& t : h.at("topology_order").arr) {
            model.topology_order.push_back(t.get_string());
        }
    }

    for (const auto& a : h.at("attributes").arr) {
        Attribute attr;
        attr.target_attribute = a.at("target_attribute").get_string();
        attr.model_kind = a.at("model_kind").get_string();
        attr.condition_schema = a.contains("condition_schema") ? a.at("condition_schema") : Json::null();
        attr.support = a.contains("support") ? a.at("support") : Json::null();
        attr.gate = a.contains("gate") ? a.at("gate") : Json::null();
        attr.constraints = a.contains("constraints") ? a.at("constraints") : Json::null();

        for (const auto& arr : a.at("arrays").arr) {
            const std::string name = arr.at("name").get_string();
            const std::string dtype = arr.at("dtype").get_string();
            const std::int64_t offset = arr.at("offset_bytes").get_int();
            std::vector<std::int64_t> shape;
            std::int64_t n_elem = 1;
            for (const auto& s : arr.at("shape").arr) {
                shape.push_back(s.get_int());
                n_elem *= s.get_int();
            }

            Array ar;
            ar.dtype = dtype;
            ar.shape = shape;
            const std::size_t nbytes = static_cast<std::size_t>(n_elem) * 4u;
            if (offset < 0 || static_cast<std::size_t>(offset) + nbytes > body_size) {
                return fail(XPERT_ERR_MODEL_SHAPE);
            }
            const std::uint8_t* src = reinterpret_cast<const std::uint8_t*>(body) + offset;
            if (dtype == "float32") {
                ar.f32.resize(static_cast<std::size_t>(n_elem));
                std::memcpy(ar.f32.data(), src, nbytes); // devskim: ignore DS121708
            } else if (dtype == "int32") {
                ar.i32.resize(static_cast<std::size_t>(n_elem));
                std::memcpy(ar.i32.data(), src, nbytes); // devskim: ignore DS121708
            } else {
                return fail(XPERT_ERR_MODEL_SHAPE);
            }
            attr.arrays[name] = std::move(ar);
        }
        model.attributes[attr.target_attribute] = std::move(attr);
    }
    return model;
}

} // namespace xpert::bayes
