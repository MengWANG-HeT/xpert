/**
 * @ingroup group_bayes
 * @file model.cpp
 *
 * @brief [en] `model.bin` in memory: a length-prefixed header, then each array taken by offset.
 * @brief [zh] 内存中的 `model.bin`：头部长度的前缀限定读出多少 JSON，正文再按偏移取各数组。
 * @warning [en] `load_model` sizes its buffer from the length the file reports about itself before validating a single byte: `tellg` decides the allocation, so a hostile `model.bin` is allocated in full first, and `header_len` bounds only the JSON parse that follows.
 * @warning [zh] `load_model` 按文件自己报告的长度分配缓冲区，在此之前没有校验任何一个字节：分配大小由 `tellg` 决定，于是恶意的 `model.bin` 会先被整份分配下来，`header_len` 只约束随后那段 JSON 解析。
 * @since 0.1.0
 */

#include "xpert/engine/bayes/model.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <utility>

namespace xpert::bayes {

namespace {

Json json_str(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

Json json_int(std::int64_t v) {
    Json j;
    j.kind = Json::Kind::Int;
    j.as_int = v;
    return j;
}

Json json_arr() {
    Json j;
    j.kind = Json::Kind::Array;
    return j;
}

Json json_obj() {
    Json j;
    j.kind = Json::Kind::Object;
    return j;
}

} // namespace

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
    return load_model_bytes(data);
}

Expected<Model> load_model_bytes(const std::string& data) {
    if (data.size() < 4) {
        return fail(XPERT_ERR_MODEL_SCHEMA);
    }

    // Assemble a uint32 byte by byte in little-endian, the way the foc tree's get_u32 does: the byte
    // order is explicit, and a raw copy is what the security scanner flags.
    const std::uint32_t header_len = static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[0])) |
                                     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[1])) << 8U) |
                                     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[2])) << 16U) |
                                     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[3])) << 24U);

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
        attr.m0_frozen = a.contains("m0_frozen") && a.at("m0_frozen").is_bool() && a.at("m0_frozen").as_bool;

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
            const std::byte* src = reinterpret_cast<const std::byte*>(body) + offset;
            if (dtype == "float32") {
                ar.f32.resize(static_cast<std::size_t>(n_elem));
                std::copy_n(src, nbytes, reinterpret_cast<std::byte*>(ar.f32.data()));
            } else if (dtype == "int32") {
                ar.i32.resize(static_cast<std::size_t>(n_elem));
                std::copy_n(src, nbytes, reinterpret_cast<std::byte*>(ar.i32.data()));
            } else {
                return fail(XPERT_ERR_MODEL_SHAPE);
            }
            attr.arrays[name] = std::move(ar);
        }
        model.attributes[attr.target_attribute] = std::move(attr);
    }
    return model;
}

std::string serialize_model(const Model& model) {
    // 1. Build the header JSON: schema_version, model_version, shared, topology_order, and the
    //    recomputed offsets of attributes[].arrays.
    Json h = json_obj();
    h.obj["schema_version"] = json_str(model.schema_version);
    h.obj["model_version"] = json_str(model.model_version);
    h.obj["shared"] = model.shared;
    Json topo = json_arr();
    for (const auto& t : model.topology_order) {
        topo.arr.push_back(json_str(t));
    }
    h.obj["topology_order"] = std::move(topo);

    Json attrs = json_arr();
    std::int64_t offset = 0;
    for (const auto& kv : model.attributes) {
        const Attribute& attr = kv.second;
        Json a = json_obj();
        a.obj["target_attribute"] = json_str(attr.target_attribute);
        a.obj["model_kind"] = json_str(attr.model_kind);
        a.obj["condition_schema"] = attr.condition_schema;
        a.obj["support"] = attr.support;
        a.obj["gate"] = attr.gate;
        a.obj["constraints"] = attr.constraints;
        {
            Json frozen;
            frozen.kind = Json::Kind::Bool;
            frozen.as_bool = attr.m0_frozen;
            a.obj["m0_frozen"] = frozen;
        }

        Json arrs = json_arr();
        for (const auto& akv : attr.arrays) {
            const Array& arr = akv.second;
            const std::int64_t n_elem = arr.nelem();
            Json ar = json_obj();
            ar.obj["name"] = json_str(akv.first);
            ar.obj["dtype"] = json_str(arr.dtype);
            Json shape = json_arr();
            for (const auto s : arr.shape) {
                shape.arr.push_back(json_int(s));
            }
            ar.obj["shape"] = std::move(shape);
            ar.obj["offset_bytes"] = json_int(offset);
            arrs.arr.push_back(std::move(ar));
            offset += n_elem * 4u;
        }
        a.obj["arrays"] = std::move(arrs);
        attrs.arr.push_back(std::move(a));
    }
    h.obj["attributes"] = std::move(attrs);

    const std::string header_str = serialize_json(h);
    const std::uint32_t header_len = static_cast<std::uint32_t>(header_str.size());

    // 2. The body: raw float32 and int32 bytes laid down in attributes/arrays order.
    std::string body;
    body.reserve(static_cast<std::size_t>(offset));
    for (const auto& kv : model.attributes) {
        for (const auto& akv : kv.second.arrays) {
            const Array& arr = akv.second;
            const std::size_t nbytes = static_cast<std::size_t>(arr.nelem()) * 4u;
            if (arr.dtype == "float32") {
                body.append(reinterpret_cast<const char*>(arr.f32.data()), nbytes);
            } else {
                body.append(reinterpret_cast<const char*>(arr.i32.data()), nbytes);
            }
        }
    }

    // 3. header_len as a little-endian uint32, then the header, then the body.
    std::string out;
    out.reserve(4 + header_str.size() + body.size());
    out.push_back(static_cast<char>(header_len & 0xFFU));
    out.push_back(static_cast<char>((header_len >> 8U) & 0xFFU));
    out.push_back(static_cast<char>((header_len >> 16U) & 0xFFU));
    out.push_back(static_cast<char>((header_len >> 24U) & 0xFFU));
    out += header_str;
    out += body;
    return out;
}

} // namespace xpert::bayes
