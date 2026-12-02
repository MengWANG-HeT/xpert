/* xpert C11 ABI → C++ 核心的单向桥（规则侧 + 贝叶斯侧）。 */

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
        g.dry_weight_g = c.dry_weight_g; // NaN 保留为缺失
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

/* ---- 贝叶斯 C ABI ---- */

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
    // 有界拷贝：前已校验 s.size()+1 <= out_cap。用 std::byte 上的 std::copy_n 而非原始 C 拷贝函数（对齐 foc bridge）。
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
    // 有界拷贝：前已校验 s.size()+1 <= out_cap（对齐 foc bridge，见 xpert_bayes_infer）。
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

/* ---- 域包 manifest C ABI（合规页单一事实源，§7.5.5） ---- */

xpert_err_t xpert_pack_manifest_json(const char* pack_id, char* out_json, uint32_t out_cap) {
    if (pack_id == nullptr || out_json == nullptr) {
        return XPERT_ERR_NULL;
    }
    // 先查规则包，再查贝叶斯包（同一 pack id 两侧都注册时，规则包优先）。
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

} // extern "C"
