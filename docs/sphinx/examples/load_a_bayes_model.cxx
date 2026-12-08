// The model.bin contract, exercised through the entry points the library ships:
// `load_model_bytes` for the bytes, `load_model` and `xpert_bayes_load_model` for the file.
// `docsexamples_gate.py` X7 compiles this file *and links the library's translation units*,
// so every call below is the real one. Nothing here re-implements the loader to make the
// page's table true, and nothing here `#include`s a `src/*.cpp`: the gate links it, and a
// second definition would be a duplicate symbol.
//
// `--csv` writes the nine-cell decision table the page's figure is drawn from, read back
// out of the *loaded* model rather than the one this file built, so the figure describes
// what a caller receives and not what the builder intended.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "xpert/api/xpert_api.h"        // xpert_bayes_load_model, xpert_err_t
#include "xpert/engine/bayes/infer.hpp" // infer, is_empty_cell, argmax_index
#include "xpert/engine/bayes/json.hpp"  // Json, parse_json, serialize_json
#include "xpert/engine/bayes/model.hpp" // Model, serialize_model, load_model_bytes
#include "xpert/pack/uniform_model.hpp" // UniformModelBuilder

namespace b = xpert::bayes;
using b::Json;

static const char* const kDimNames[] = {"source", "demand"};
static const char* const kLabels[] = {"hold", "treat", "purge"};
static constexpr std::int64_t kCells = 9;

static Json jstr(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}

static Json jint(long long v) {
    Json j;
    j.kind = Json::Kind::Int;
    j.as_int = v;
    return j;
}

static Json jobj() {
    Json j;
    j.kind = Json::Kind::Object;
    return j;
}

/// model.bin is `header_len as LE uint32 | header JSON | body`, so framing a header by hand
/// is three lines. Everything this program calls "refused" is refused by the loader reading
/// exactly this shape, not by a rule restated here.
static std::string frame(const std::string& header, const std::string& body) {
    const auto n = static_cast<std::uint32_t>(header.size());
    std::string out(4, '\0');
    for (int i = 0; i < 4; ++i) {
        out[static_cast<std::size_t>(i)] = static_cast<char>((n >> (8 * i)) & 0xFFU);
    }
    out += header;
    out += body;
    return out;
}

static std::uint32_t le_u32(const std::string& d) {
    if (d.size() < 4) {
        return 0;
    }
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(d[0])) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(d[1])) << 8U) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(d[2])) << 16U) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(d[3])) << 24U);
}

/// The toy model: three water sources by three demand levels, one target with three values.
/// Counts are written by hand because this page is about the container, not about training.
/// The first declared value, `hold`, is the conservative one the builder documents.
// [build]
static b::Model make_toy() {
    b::Model model = xpert::pack::UniformModelBuilder("load-demo-v1")
                         .add_condition("source", "source", {"mains", "well", "tanker"})
                         .add_condition("demand", "demand", {"low", "normal", "high"})
                         .add_categorical("mode", {"hold", "treat", "purge"})
                         .finish();
    b::Array& alpha = model.attributes.at("mode").arrays.at("alpha");
    // cell = source * 3 + demand. Four cells hold unequal counts, which is what "evidence"
    // means to `is_empty_cell`; the other five stay at the builder's 1.0 and are empty.
    const std::int64_t cells[4] = {0, 1, 4, 8};
    const float counts[4][3] = {{6.0f, 1.0f, 1.0f}, {1.0f, 6.0f, 1.0f}, {1.0f, 6.0f, 1.0f}, {1.0f, 1.0f, 6.0f}};
    for (int r = 0; r < 4; ++r) {
        for (int k = 0; k < 3; ++k) {
            alpha.f32[static_cast<std::size_t>(cells[r] * 3 + k)] = counts[r][k];
        }
    }
    return model;
}

// [/build]

/// One observation in the shape `infer` reads: observed attributes arrive wrapped.
static Json wrapped(const std::string& value) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(value);
    return j;
}

static Json observation(const std::string& source, const std::string& demand) {
    Json obs = jobj();
    obs.obj["source"] = wrapped(source);
    obs.obj["demand"] = wrapped(demand);
    return obs;
}

/// The mode and its probability for one probe, read from the distribution `infer` returned.
struct Call {
    std::string value;
    double prob = 0.0;
    bool ok = false;
};

static Call ask(const b::Model& model, const Json& obs) {
    Call out;
    const auto rec = b::infer(model, obs);
    if (!rec.has_value()) {
        return out;
    }
    const Json& dist = rec.value().dists.at("mode");
    const Json& probs = dist.at("probs");
    std::vector<float> p;
    p.reserve(probs.arr.size());
    for (const auto& v : probs.arr) {
        p.push_back(static_cast<float>(v.get_float()));
    }
    const auto best = static_cast<std::size_t>(b::argmax_index(p));
    out.value = dist.at("values").at(best).get_string();
    out.prob = static_cast<double>(p[best]);
    out.ok = true;
    return out;
}

/// Load a candidate blob and report the code, or 0 when it loaded.
static int verdict(const std::string& data) {
    const auto model = b::load_model_bytes(data);
    return model.has_value() ? 0 : static_cast<int>(model.error());
}

static void print_header(const b::Model& model) {
    std::printf("schema_version=%s model_version=%s\n", model.schema_version.c_str(),
                model.model_version.c_str());
    std::printf("attributes:");
    for (const auto& kv : model.attributes) {
        std::printf(" \"%s\"", kv.first.c_str());
    }
    std::printf("\n");
    for (const auto& kv : model.attributes) {
        const b::Attribute& a = kv.second;
        const std::int64_t dims = static_cast<std::int64_t>(a.condition_schema.arr.size());
        const Json& cats = a.support.at("categories");
        std::printf("  %s: model_kind=%s dims=%lld support=%zu arrays=", kv.first.c_str(), a.model_kind.c_str(),
                    static_cast<long long>(dims), cats.arr.size());
        bool first = true;
        for (const auto& arr : a.arrays) {
            const b::Array& v = arr.second;
            std::printf("%s%s[", first ? "" : ",", arr.first.c_str());
            first = false;
            for (std::size_t i = 0; i < v.shape.size(); ++i) {
                std::printf("%s%lld", i == 0 ? "" : "x", static_cast<long long>(v.shape[i]));
            }
            std::printf("]");
        }
        std::printf(" m0_frozen=%d\n", a.m0_frozen ? 1 : 0);
    }
}

static void print_table(const b::Model& model) {
    const Json& vocab = model.shared.at("vocabularies");
    std::printf("%-5s %-7s %-7s %-7s %s\n", "case", "source", "demand", "mode", "p(mode)");
    for (std::int64_t cell = 0; cell < kCells; ++cell) {
        const auto source = static_cast<std::size_t>(cell / 3);
        const auto demand = static_cast<std::size_t>(cell % 3);
        const std::string s = vocab.at(kDimNames[0]).at(source).get_string();
        const std::string d = vocab.at(kDimNames[1]).at(demand).get_string();
        const Call call = ask(model, observation(s, d));
        std::printf("%-5lld %-7s %-7s %-7s %.3f\n", static_cast<long long>(cell), s.c_str(), d.c_str(),
                    call.value.c_str(), call.prob);
    }
}

static int emit_csv() {
    const auto loaded = b::load_model_bytes(b::serialize_model(make_toy()));
    if (!loaded.has_value()) {
        std::fprintf(stderr, "load_a_bayes_model: the round trip failed with %d\n",
                     static_cast<int>(loaded.error()));
        return 2;
    }
    const b::Model& model = loaded.value();
    const Json& vocab = model.shared.at("vocabularies");
    std::printf("# xpert decision table v1\n# domain=load_a_bayes_model\n# dims=");
    for (std::size_t i = 0; i < 2; ++i) {
        std::printf("%s%s:%zu", i == 0 ? "" : ",", kDimNames[i], vocab.at(kDimNames[i]).size());
    }
    std::printf("\n");
    for (std::size_t i = 0; i < 2; ++i) {
        const Json& values = vocab.at(kDimNames[i]);
        std::printf("# values=%s:", kDimNames[i]);
        for (std::size_t v = 0; v < values.size(); ++v) {
            std::printf("%s%s", v == 0 ? "" : "|", values.at(v).get_string().c_str());
        }
        std::printf("\n");
    }
    std::printf("# labels=");
    const Json& cats = model.attributes.at("mode").support.at("categories");
    for (std::size_t i = 0; i < cats.size(); ++i) {
        std::printf("%s%s", i == 0 ? "" : "|", cats.at(i).get_string().c_str());
    }
    std::printf("\ncase,d0,d1,label\n");
    for (std::int64_t cell = 0; cell < kCells; ++cell) {
        const auto source = static_cast<std::size_t>(cell / 3);
        const auto demand = static_cast<std::size_t>(cell % 3);
        const Call call = ask(model, observation(vocab.at(kDimNames[0]).at(source).get_string(),
                                                 vocab.at(kDimNames[1]).at(demand).get_string()));
        if (!call.ok) {
            std::fprintf(stderr, "load_a_bayes_model: cell %lld did not infer\n", static_cast<long long>(cell));
            return 2;
        }
        std::printf("%lld,%zu,%zu,%s\n", static_cast<long long>(cell), source, demand, call.value.c_str());
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    const b::Model toy = make_toy();
    const std::string blob = b::serialize_model(toy);
    const std::uint32_t header_len = le_u32(blob);
    const std::string header_bytes = blob.substr(4, header_len);
    const std::string body = blob.substr(4 + header_len);

    std::printf("load_a_bayes_model: blob %zu bytes = 4 + header %u + body %zu\n", blob.size(), header_len,
                body.size());
    std::printf("  body holds %zu float32 values at 4 bytes each\n", body.size() / 4);

    const auto loaded = b::load_model_bytes(blob);
    if (!loaded.has_value()) {
        std::fprintf(stderr, "load_a_bayes_model: the round trip failed with %d\n",
                     static_cast<int>(loaded.error()));
        return 2;
    }
    const b::Model& model = loaded.value();
    print_header(model);

    const Json& vocab = model.shared.at("vocabularies");
    std::printf("shared vocabularies: %s[%zu] %s[%zu]\n", kDimNames[0], vocab.at(kDimNames[0]).size(),
                kDimNames[1], vocab.at(kDimNames[1]).size());

    const b::Array& alpha = model.attributes.at("mode").arrays.at("alpha");
    std::int64_t empty = 0;
    for (std::int64_t cell = 0; cell < kCells; ++cell) {
        empty += b::is_empty_cell(alpha, cell) ? 1 : 0;
    }
    std::printf("%lld = 3 x 3 cells; %lld hold unequal counts, %lld are empty and answer from m0_alpha\n",
                static_cast<long long>(kCells), static_cast<long long>(kCells - empty), static_cast<long long>(empty));

    // "Empty" is equality, not zero: a row that grew in step is discarded as no evidence.
    b::Array grown = alpha;
    for (int k = 0; k < 3; ++k) {
        grown.f32[static_cast<std::size_t>(2 * 3 + k)] = 2.0f;
    }
    std::printf("is_empty_cell: row [1 1 1] -> %d, row [2 2 2] -> %d\n", b::is_empty_cell(alpha, 2) ? 1 : 0,
                b::is_empty_cell(grown, 2) ? 1 : 0);

    print_table(model);

    // One call per candidate, printing the code the loader answered. The label says what
    // was changed; the number is the loader's, not this file's opinion of it.
    const auto show = [](const char* label, const std::string& data) {
        const int code = verdict(data);
        std::printf("  %-38s -> %d (%s)\n", label, code, code == 0 ? "loaded" : "refused");
        return code;
    };

    std::string overlong(4, '\0');
    overlong[1] = static_cast<char>(0x10); // header_len = 4096 in a four-byte file

    // [refuse]
    std::printf("refused by load_model_bytes:\n");
    show("empty byte string", "");
    show("length prefix past the end", overlong);
    show("header that is not JSON", frame("not json", ""));
    show("header without schema_version", frame("{}", ""));
    show("header without attributes", frame(R"({"schema_version":"v1"})", ""));

    Json offset_header = b::parse_json(header_bytes).value();
    offset_header.obj["attributes"].arr.at(0).obj["arrays"].arr.at(0).obj["offset_bytes"] = jint(4096);
    show("array offset past the body", frame(b::serialize_json(offset_header), body));

    Json dtype_header = b::parse_json(header_bytes).value();
    dtype_header.obj["attributes"].arr.at(0).obj["arrays"].arr.at(0).obj["dtype"] = jstr("float64");
    show("dtype the loader does not read", frame(b::serialize_json(dtype_header), body));

    show("a whole blob minus four bytes", blob.substr(0, blob.size() - 4));

    // [/refuse]

    std::printf("not refused:\n");
    Json unnamed = b::parse_json(header_bytes).value();
    unnamed.obj["attributes"].arr.at(0).obj.erase("target_attribute");
    const std::string unnamed_blob = frame(b::serialize_json(unnamed), body);
    const auto unnamed_model = b::load_model_bytes(unnamed_blob);
    const int unnamed_code = show("header without target_attribute", unnamed_blob);
    std::printf("  %-38s    attribute name \"%s\"\n", "",
                unnamed_code == 0 && unnamed_model.has_value()
                    ? unnamed_model.value().attributes.begin()->first.c_str()
                    : "?");

    Json no_arrays = b::parse_json(header_bytes).value();
    no_arrays.obj["attributes"].arr.at(0).obj.erase("arrays");
    const std::string no_arrays_blob = frame(b::serialize_json(no_arrays), "");
    const int no_arrays_code = verdict(no_arrays_blob);
    int infer_code = -1;
    bool value_is_null = false;
    const auto no_arrays_model = b::load_model_bytes(no_arrays_blob);
    if (no_arrays_model.has_value()) {
        const auto rec = b::infer(no_arrays_model.value(), observation("mains", "low"));
        infer_code = rec.has_value() ? 0 : static_cast<int>(rec.error());
        value_is_null = rec.has_value() && rec.value().values.at("mode").is_null();
    }
    std::printf("  %-38s -> load %d, infer %d, value is null: %d\n", "header without arrays", no_arrays_code,
                infer_code, value_is_null ? 1 : 0);

    Json future = b::parse_json(header_bytes).value();
    future.obj["schema_version"] = jstr("load-demo-v9");
    show("a different schema_version", frame(b::serialize_json(future), body));

    Json extra = b::parse_json(header_bytes).value();
    extra.obj["trained_on"] = jstr("nobody");
    show("an unknown extra header key", frame(b::serialize_json(extra), body));

    // The two file entry points. `load_model` is the same parser behind a read; the C ABI
    // wraps it and writes the code through the caller's pointer.
    const auto from_file = b::load_model("/nonexistent/load_a_bayes_model.model.bin");
    xpert_err_t err = XPERT_OK;
    auto* handle = xpert_bayes_load_model("/nonexistent/load_a_bayes_model.model.bin", &err);
    std::printf("load_model on a missing path -> %d; xpert_bayes_load_model -> null:%d err=%d\n",
                from_file.has_value() ? 0 : static_cast<int>(from_file.error()), handle == nullptr ? 1 : 0,
                static_cast<int>(err));
    xpert_bayes_free(handle);
    err = XPERT_OK;
    handle = xpert_bayes_load_model(nullptr, &err);
    std::printf("xpert_bayes_load_model(nullptr) -> null:%d err=%d\n", handle == nullptr ? 1 : 0,
                static_cast<int>(err));
    xpert_bayes_free(handle);
    return 0;
}
