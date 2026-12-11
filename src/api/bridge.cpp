/**
 * @ingroup group_api
 * @file bridge.cpp
 *
 * @brief [en] The one-way C to C++ bridge: dispatch a pack id over the type lists.
 * @brief [zh] C 到 C++ 的单向桥：在类型清单上按 pack id 分派。
 * @warning [en] A pack missing from the list is not a compile error and not its own status: all three dispatchers start at `XPERT_ERR_RANGE` and return it when no `manifest().id` matches, so an unregistered pack, an out-of-range index and a label that will not fit arrive as the same code.
 * @warning [zh] 清单里没有的包既不是编译错误，也没有独立的状态：三个分派器都以 `XPERT_ERR_RANGE` 起始，没有任何 `manifest().id` 命中时原样返回它，于是未注册的包、越界的下标、放不下的标签到达调用方时都是同一个码。
 * @warning [en] `xpert_washing_evaluate` sits outside that mechanism: it names `WashingRulePack` directly and consults no list, so it stays callable even if that pack were dropped from `RulePackList`.
 * @warning [zh] `xpert_washing_evaluate` 在这套机制之外：它直接写死 `WashingRulePack`，不查任何清单，所以即使该包从 `RulePackList` 里被删掉，它依然可调用。
 * @since 0.1.0
 */

#include "xpert/api/xpert_api.h"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/update.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/examples/washing_machine/washing_api.h"
#include "xpert/pack/domain_list.hpp"
#include "xpert/pack/manifest.hpp"
#include "xpert/pack/manifest_json.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <optional>
#include <string>
#include <utility>

namespace {

using xpert::examples::washing_machine::ColorGroup;
using xpert::examples::washing_machine::ColorStrategy;
using xpert::examples::washing_machine::Garment;
using xpert::examples::washing_machine::ProgramId;
using xpert::examples::washing_machine::SoilLevel;
using xpert::examples::washing_machine::TriState;
using xpert::examples::washing_machine::WashingRulePack;
using xpert::examples::washing_machine::WashRequest;
using xpert::examples::washing_machine::WashResult;

const char* to_cstr(xpert::Name n) { return n.empty() ? nullptr : n.data(); }

} // namespace

// ---- the generic rule decision: one entry point covers all nineteen rule packs ----
//
// Why an index rather than JSON: the nineteen packs have nineteen different Input structs, so a JSON
// ABI would need a serializer per domain -- about 600 lines and nine hand-kept mappings. Each pack
// already declares `input_dim_sizes()`, `input_case()` and `output_label()`, which the conformance
// suite reads anyway, so the index form needs one generic dispatch and no per-domain code at all, and
// a new domain is available the moment it is listed.
namespace {

/**
 * @brief [en] Turn one-dimensional or multi-dimensional indices into a linear one. Dimension 0 moves fastest, which is what each pack's `input_case()` assumes.
 * @brief [zh] 把一维或多维下标变成线性下标。第 0 维变化最快，与各包的 input_case() 一致。
 */
/**
 * @brief [en] The ceiling on dimensions: the nineteen packs declare at most two today, so this leaves room while keeping the stack array a fixed size.
 * @brief [zh] 维度上限：十九个包目前最多两维，留足余量，同时让栈上数组定长。
 */
constexpr std::size_t kMaxRuleDims = 8;

std::optional<std::size_t> linear_index(const std::uint32_t* shape, std::size_t dims, const std::uint16_t* indices) {
    std::size_t linear = 0;
    std::size_t stride = 1;
    for (std::size_t d = 0; d < dims; ++d) {
        if (indices[d] >= shape[d]) {
            return std::nullopt; // out of range; clamping would answer a different question than the one asked
        }
        linear += static_cast<std::size_t>(indices[d]) * stride;
        stride *= shape[d];
    }
    return linear;
}

/**
 * @brief [en] Detect a rule pack's capabilities: the generic entry point is open only to a pack that declares all three.
 * @brief [zh] 规则包的能力探测：三分声明齐全才走通用入口。
 */
template <typename Pack, typename = void> struct HasRuleSurface : std::false_type {};

template <typename Pack>
struct HasRuleSurface<Pack, std::void_t<decltype(Pack::input_dim_sizes()), decltype(Pack::input_case(std::size_t{})),
                                        decltype(Pack::output_label(Pack::evaluate(Pack::input_case(0)))),
                                        decltype(Pack::input_case_count())>> : std::true_type {};

template <typename Pack>
xpert_err_t rule_shape(std::uint32_t* out_shape, std::uint32_t shape_cap, std::uint32_t* out_dims) {
    if constexpr (HasRuleSurface<Pack>::value) {
        const auto dims = Pack::input_dim_sizes();
        if (static_cast<std::uint32_t>(dims.size()) > shape_cap) {
            return XPERT_ERR_RANGE;
        }
        for (std::size_t i = 0; i < dims.size(); ++i) {
            out_shape[i] = static_cast<std::uint32_t>(dims[i]);
        }
        *out_dims = static_cast<std::uint32_t>(dims.size());
        return XPERT_OK;
    } else {
        return XPERT_ERR_RANGE;
    }
}

template <typename Pack>
xpert_err_t rule_decide(const std::uint16_t* indices, std::uint16_t n, char* out_label, std::uint32_t label_cap) {
    if constexpr (HasRuleSurface<Pack>::value) {
        const auto dims = Pack::input_dim_sizes();
        if (static_cast<std::size_t>(n) != dims.size()) {
            return XPERT_ERR_RANGE;
        }
        std::uint32_t shape[kMaxRuleDims]{};
        std::size_t d = 0;
        for (auto s : dims) {
            if (d >= kMaxRuleDims) {
                return XPERT_ERR_RANGE;
            }
            shape[d++] = static_cast<std::uint32_t>(s);
        }
        const auto linear = linear_index(shape, dims.size(), indices);
        if (!linear.has_value() || *linear >= Pack::input_case_count()) {
            return XPERT_ERR_RANGE;
        }
        const auto out = Pack::evaluate(Pack::input_case(*linear));
        const std::string label(Pack::output_label(out));
        if (label.size() + 1 > label_cap) {
            return XPERT_ERR_RANGE;
        }
        std::copy(label.begin(), label.end(), out_label);
        out_label[label.size()] = '\0';
        return XPERT_OK;
    } else {
        return XPERT_ERR_RANGE;
    }
}

template <typename Pack>
xpert_err_t bayes_uniform_export(char* out_buf, std::uint32_t buf_cap, std::uint32_t* out_len) {
    const xpert::bayes::Model model = Pack::make_uniform_model();
    const std::string bytes = xpert::bayes::serialize_model(model);
    if (out_buf == nullptr) {
        *out_len = static_cast<std::uint32_t>(bytes.size());
        return XPERT_OK;
    }
    if (bytes.size() > buf_cap) {
        return XPERT_ERR_RANGE;
    }
    std::copy(bytes.begin(), bytes.end(), out_buf);
    *out_len = static_cast<std::uint32_t>(bytes.size());
    return XPERT_OK;
}

/**
 * @brief [en] Dispatch to one rule pack by its pack id, answering `XPERT_OK` when it is found.
 * @brief [zh] 按 pack id 分派到某个规则包；命中返回 XPERT_OK。
 */
template <typename... Packs>
xpert_err_t dispatch_shape(std::string_view id, xpert::TypeList<Packs...>, std::uint32_t* shape,
                           std::uint32_t shape_cap, std::uint32_t* dims) {
    xpert_err_t result = XPERT_ERR_RANGE;
    bool found = false;
    xpert::for_each_type(xpert::TypeList<Packs...>{}, [&](auto tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        if (found || id != Pack::manifest().id) {
            return;
        }
        found = true;
        result = rule_shape<Pack>(shape, shape_cap, dims);
    });
    return result;
}

template <typename... Packs>
xpert_err_t dispatch_decide(std::string_view id, xpert::TypeList<Packs...>, const std::uint16_t* indices,
                            std::uint16_t n, char* label, std::uint32_t label_cap) {
    xpert_err_t result = XPERT_ERR_RANGE;
    bool found = false;
    xpert::for_each_type(xpert::TypeList<Packs...>{}, [&](auto tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        if (found || id != Pack::manifest().id) {
            return;
        }
        found = true;
        result = rule_decide<Pack>(indices, n, label, label_cap);
    });
    return result;
}

template <typename... Packs>
xpert_err_t dispatch_uniform_export(std::string_view id, xpert::TypeList<Packs...>, char* buf, std::uint32_t cap,
                                    std::uint32_t* len) {
    xpert_err_t result = XPERT_ERR_RANGE;
    bool found = false;
    xpert::for_each_type(xpert::TypeList<Packs...>{}, [&](auto tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        if (found || id != Pack::manifest().id) {
            return;
        }
        found = true;
        result = bayes_uniform_export<Pack>(buf, cap, len);
    });
    return result;
}

} // namespace

extern "C" {

int32_t xpert_washing_evaluate(const xpert_washing_request_t* req, xpert_washing_result_t* out) {
    if (req == nullptr || out == nullptr) {
        return XPERT_ERR_NULL;
    }
    if (req->item_count > XPERT_WASHING_MAX_ITEMS) {
        return XPERT_ERR_RANGE;
    }

    WashRequest r;
    r.item_count = static_cast<std::uint8_t>(req->item_count);
    for (std::uint32_t i = 0; i < req->item_count; ++i) {
        const xpert_washing_item_t& c = req->items[i];
        Garment& g = r.items[i];
        g.materials = static_cast<std::uint32_t>(c.materials);
        g.category = static_cast<decltype(g.category)>(c.category);
        g.dry_weight_g = c.dry_weight_g; // NaN stays missing
        g.soil_level = static_cast<SoilLevel>(c.soil_level);
        g.lint_giver = static_cast<TriState>(c.lint_giver);
        g.lint_taker = static_cast<TriState>(c.lint_taker);
        g.constructions = static_cast<std::uint32_t>(c.constructions);
        g.bulk_or_fill = static_cast<decltype(g.bulk_or_fill)>(c.bulk_or_fill);
        g.special_finish = static_cast<std::uint32_t>(c.special_finish);
        g.stain_type = static_cast<std::uint32_t>(c.stain_type);
    }
    r.color_strategy = (req->color_strategy == 0) ? ColorStrategy::Separate : ColorStrategy::Mixed;
    r.has_color_group = (req->color_group >= 0);
    r.color_group = r.has_color_group ? static_cast<ColorGroup>(req->color_group) : ColorGroup::White;

    const WashResult result = WashingRulePack::evaluate(r);

    out->status = static_cast<int32_t>(result.status);
    out->program = static_cast<int32_t>(result.program);
    out->program_name = result.program_name.empty() ? "未推荐" : result.program_name.data();
    out->temperature_c = result.has_temperature ? (result.ambient_water ? -1 : result.temperature_c) : -2;
    out->spin_rpm = result.has_spin ? result.spin_rpm : -1;
    out->wash_duration_min = result.has_duration ? result.wash_duration_min : -1;
    out->rinse_count = result.has_rinse ? result.rinse_count : -1;
    out->split_reasons = result.split_reasons;
    out->retry_prompt = to_cstr(result.retry_prompt);
    out->reload_prompt = to_cstr(result.reload_prompt);
    return XPERT_OK;
}

} // extern "C"

/* ---- the Bayesian C ABI ---- */

extern "C" {

xpert_bayes_model_t* xpert_bayes_load_model(const char* path, xpert_err_t* err) {
    if (path == nullptr) {
        if (err != nullptr) {
            *err = XPERT_ERR_NULL;
        }
        return nullptr;
    }
    auto model = xpert::bayes::load_model(path);
    if (!model.has_value()) {
        if (err != nullptr) {
            *err = model.error();
        }
        return nullptr;
    }
    if (err != nullptr) {
        *err = XPERT_OK;
    }
    return reinterpret_cast<xpert_bayes_model_t*>(new xpert::bayes::Model(std::move(model.value())));
}

void xpert_bayes_free(xpert_bayes_model_t* model) { delete reinterpret_cast<xpert::bayes::Model*>(model); }

xpert_err_t xpert_bayes_infer(xpert_bayes_model_t* model, const char* request_json, char* out_json, uint32_t out_cap) {
    if (model == nullptr || request_json == nullptr || out_json == nullptr) {
        return XPERT_ERR_NULL;
    }
    auto req = xpert::bayes::parse_json(request_json);
    if (!req.has_value()) {
        return XPERT_ERR_FEEDBACK_RANGE;
    }
    auto rec = xpert::bayes::infer(*reinterpret_cast<xpert::bayes::Model*>(model), req.value());
    if (!rec.has_value()) {
        return rec.error();
    }
    const std::string s = xpert::bayes::serialize_json(rec.value().values);
    if (s.size() + 1 > out_cap) {
        return XPERT_ERR_RANGE;
    }
    // A bounded copy: `s.size() + 1 <= out_cap` has already been checked. It uses `std::copy_n` over
    // `std::byte` rather than a raw C copy function, the same shape as the foc bridge.
    std::copy_n(reinterpret_cast<const std::byte*>(s.data()), s.size() + 1, reinterpret_cast<std::byte*>(out_json));
    return XPERT_OK;
}

xpert_err_t xpert_bayes_infer_full(xpert_bayes_model_t* model, const char* request_json, char* out_json,
                                   uint32_t out_cap) {
    if (model == nullptr || request_json == nullptr || out_json == nullptr) {
        return XPERT_ERR_NULL;
    }
    auto req = xpert::bayes::parse_json(request_json);
    if (!req.has_value()) {
        return XPERT_ERR_FEEDBACK_RANGE;
    }
    auto rec = xpert::bayes::infer(*reinterpret_cast<xpert::bayes::Model*>(model), req.value());
    if (!rec.has_value()) {
        return rec.error();
    }
    const std::string s = xpert::bayes::serialize_json(rec.value().dists);
    if (s.size() + 1 > out_cap) {
        return XPERT_ERR_RANGE;
    }
    // A bounded copy: `s.size() + 1 <= out_cap` has already been checked, the same shape as the foc
    // bridge (see `xpert_bayes_infer`).
    std::copy_n(reinterpret_cast<const std::byte*>(s.data()), s.size() + 1, reinterpret_cast<std::byte*>(out_json));
    return XPERT_OK;
}

xpert_err_t xpert_bayes_adapt(xpert_bayes_model_t* model, const char* feedback_json) {
    if (model == nullptr || feedback_json == nullptr) {
        return XPERT_ERR_NULL;
    }
    auto fb = xpert::bayes::parse_json(feedback_json);
    if (!fb.has_value()) {
        return XPERT_ERR_FEEDBACK_RANGE;
    }
    xpert::bayes::BayesFeedback bf;
    bf.observed = fb.value().contains("observed") ? fb.value().at("observed") : xpert::bayes::Json::null();
    bf.selections = fb.value().contains("selections") ? fb.value().at("selections") : xpert::bayes::Json::null();
    bf.recommended = fb.value().contains("recommended") ? fb.value().at("recommended") : xpert::bayes::Json::null();
    return xpert::bayes::apply_feedback(*reinterpret_cast<xpert::bayes::Model*>(model), bf);
}

xpert_err_t xpert_bayes_export(xpert_bayes_model_t* model, char* out_buf, uint32_t out_cap, uint32_t* out_len) {
    if (model == nullptr || out_buf == nullptr || out_len == nullptr) {
        return XPERT_ERR_NULL;
    }
    const std::string s = xpert::bayes::serialize_model(*reinterpret_cast<xpert::bayes::Model*>(model));
    if (s.size() > out_cap) {
        return XPERT_ERR_RANGE;
    }
    std::copy_n(reinterpret_cast<const std::byte*>(s.data()), s.size(), reinterpret_cast<std::byte*>(out_buf));
    *out_len = static_cast<uint32_t>(s.size());
    return XPERT_OK;
}

xpert_err_t xpert_bayes_import(xpert_bayes_model_t* model, const char* data, uint32_t data_len) {
    if (model == nullptr || data == nullptr) {
        return XPERT_ERR_NULL;
    }
    const std::string bytes(data, static_cast<std::size_t>(data_len));
    auto restored = xpert::bayes::load_model_bytes(bytes);
    if (!restored.has_value()) {
        return restored.error();
    }
    *reinterpret_cast<xpert::bayes::Model*>(model) = std::move(restored.value());
    return XPERT_OK;
}

/* ---- the domain manifest C ABI, which is the compliance pages' single source of truth ---- */

xpert_err_t xpert_pack_manifest_json(const char* pack_id, char* out_json, uint32_t out_cap) {
    if (pack_id == nullptr || out_json == nullptr) {
        return XPERT_ERR_NULL;
    }
    // The rule packs are searched before the Bayesian ones, so a pack id registered on both sides
    // answers with the rule pack.
    std::optional<xpert::PackManifest> m = xpert::find_rule_manifest(pack_id);
    if (!m.has_value()) {
        m = xpert::find_bayes_manifest(pack_id);
    }
    if (!m.has_value()) {
        return XPERT_ERR_RANGE;
    }
    const std::string j = xpert::manifest_to_json(*m);
    if (j.size() + 1 > out_cap) {
        return XPERT_ERR_RANGE;
    }
    std::copy(j.begin(), j.end(), out_json);
    out_json[j.size()] = '\0';
    return XPERT_OK;
}

extern "C" xpert_err_t xpert_rule_shape(const char* pack_id, std::uint32_t* out_shape, std::uint32_t shape_cap,
                                        std::uint32_t* out_dims) {
    if (pack_id == nullptr || out_shape == nullptr || out_dims == nullptr) {
        return XPERT_ERR_NULL;
    }
    return dispatch_shape(pack_id, xpert::RulePackList{}, out_shape, shape_cap, out_dims);
}

extern "C" xpert_err_t xpert_rule_decide(const char* pack_id, const std::uint16_t* indices, std::uint16_t n,
                                         char* out_label, std::uint32_t label_cap) {
    if (pack_id == nullptr || indices == nullptr || out_label == nullptr) {
        return XPERT_ERR_NULL;
    }
    return dispatch_decide(pack_id, xpert::RulePackList{}, indices, n, out_label, label_cap);
}

extern "C" xpert_err_t xpert_bayes_uniform_export(const char* pack_id, char* out_buf, std::uint32_t buf_cap,
                                                  std::uint32_t* out_len) {
    if (pack_id == nullptr || out_len == nullptr) {
        return XPERT_ERR_NULL;
    }
    return dispatch_uniform_export(pack_id, xpert::BayesPackList{}, out_buf, buf_cap, out_len);
}

} // extern "C"
