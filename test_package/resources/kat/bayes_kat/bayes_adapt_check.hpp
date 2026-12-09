#pragma once

#include "bayes_kat_check.hpp"
#include "xpert/engine/bayes/update.hpp"

inline int bayes_kat_adapt(const std::string& bytes) {
    auto model = xpert::bayes::load_model_bytes(bytes);
    if (!model.has_value()) {
        return 210;
    }
    constexpr const char* target = "cleaning.cleaning_event";
    auto attribute = model.value().attributes.find(target);
    if (attribute == model.value().attributes.end()) {
        return 211;
    }
    auto alpha = attribute->second.arrays.find("alpha");
    if (alpha == attribute->second.arrays.end() || alpha->second.f32.size() != 2) {
        return 212;
    }
    const float previous = alpha->second.f32[1];
    xpert::bayes::BayesFeedback feedback;
    feedback.observed = bayes_kat_request(kBayesKatCases[0]);
    feedback.selections.kind = xpert::bayes::Json::Kind::Object;
    feedback.selections.obj[target].kind = xpert::bayes::Json::Kind::Int;
    feedback.selections.obj[target].as_int = 1;
    if (xpert::bayes::apply_feedback(model.value(), feedback) != XPERT_OK || alpha->second.f32[1] != previous + 1.0F) {
        return 213;
    }
    const auto restored = xpert::bayes::load_model_bytes(xpert::bayes::serialize_model(model.value()));
    if (!restored.has_value()) {
        return 214;
    }
    const auto restored_attribute = restored.value().attributes.find(target);
    if (restored_attribute == restored.value().attributes.end()) {
        return 215;
    }
    const auto restored_alpha = restored_attribute->second.arrays.find("alpha");
    if (restored_alpha == restored_attribute->second.arrays.end() || restored_alpha->second.f32.size() != 2 ||
        restored_alpha->second.f32[1] != previous + 1.0F) {
        return 216;
    }
    return 0;
}
