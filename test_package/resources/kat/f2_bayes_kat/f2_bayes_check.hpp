#pragma once

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/update.hpp"

namespace xpert::test {

struct BayesCase {
    const char* field0;
    const char* value0;
    const char* field1;
    const char* value1;
    const char* target;
    const char* preferred;
};

inline constexpr BayesCase kBayesCases[] = {
    {"fabric", "wool", "load_size", "small", "temperature", "high"},
    {"ware", "steel", "soil", "heavy", "program", "intensive70"},
    {"food", "produce", "ambient", "cold", "level", "normal"},
    {"mode", "heat", "room_temp", "hot", "mode", "dry"},
    {"use", "shower", "inlet", "cold", "heat_level", "store60"},
    {"soil", "dry", "weather", "clear", "plan", "long"},
    {"soc", "high", "window", "overnight", "plan", "defer"},
    {"condition", "nominal", "criticality", "supporting", "action", "monitor"},
    {"impact", "single", "blocking", "cosmetic", "priority", "deferred"},
};

inline bayes::Json string_value(const char* value) {
    bayes::Json result;
    result.kind = bayes::Json::Kind::Str;
    result.as_str = value;
    return result;
}

inline bayes::Json modality(const char* value) {
    bayes::Json result;
    result.kind = bayes::Json::Kind::Object;
    result.obj["value"] = string_value(value);
    result.obj["available"].kind = bayes::Json::Kind::Int;
    result.obj["available"].as_int = 1;
    return result;
}

inline bool uniform(const bayes::Json& dist) {
    const auto& probs = dist.at("probs").arr;
    if (probs.empty()) {
        return false;
    }
    const double expected = 1.0 / static_cast<double>(probs.size());
    for (const auto& p : probs) {
        if (p.get_float() < expected - 1e-5 || p.get_float() > expected + 1e-5) {
            return false;
        }
    }
    return true;
}

template <typename Pack> int check_bayes_domain(const BayesCase& test) {
    auto model = Pack::make_uniform_model();
    const auto attr = model.attributes.find(test.target);
    if (attr == model.attributes.end()) {
        return 1;
    }
    const auto& categories = attr->second.support.at("categories").arr;
    if (categories.size() < 2) {
        return 2;
    }
    bool preferred_found = false;
    for (const auto& category : categories) {
        preferred_found = preferred_found || category.get_string() == test.preferred;
    }
    if (!preferred_found || categories[0].get_string() == test.preferred) {
        return 3;
    }

    bayes::Json observed;
    observed.kind = bayes::Json::Kind::Object;
    observed.obj[test.field0] = modality(test.value0);
    observed.obj[test.field1] = modality(test.value1);
    bayes::Json unknown;
    unknown.kind = bayes::Json::Kind::Object;

    {
        const auto initial = bayes::infer(model, observed);
        if (!initial.has_value() || !uniform(initial.value().dists.at(test.target)) ||
            initial.value().values.at(test.target).get_string() != categories[0].get_string()) {
            return 4;
        }
    }
    bayes::BayesFeedback feedback;
    feedback.observed = observed;
    feedback.selections.kind = bayes::Json::Kind::Object;
    feedback.selections.obj[test.target] = string_value(test.preferred);
    for (int i = 0; i < 12; ++i) {
        if (bayes::apply_feedback(model, feedback) != XPERT_OK) {
            return 5;
        }
    }
    {
        const auto learned = bayes::infer(model, observed);
        const auto fallback = bayes::infer(model, unknown);
        if (!learned.has_value() || learned.value().values.at(test.target).get_string() != test.preferred ||
            uniform(learned.value().dists.at(test.target))) {
            return 6;
        }
        if (!fallback.has_value() || !uniform(fallback.value().dists.at(test.target)) ||
            fallback.value().values.at(test.target).get_string() != categories[0].get_string()) {
            return 7;
        }
    }

    const std::string bytes = bayes::serialize_model(model);
    const auto restored = bayes::load_model_bytes(bytes);
    if (!restored.has_value()) {
        return 8;
    }
    const auto learned = bayes::infer(restored.value(), observed);
    const auto fallback = bayes::infer(restored.value(), unknown);
    if (!learned.has_value() || learned.value().values.at(test.target).get_string() != test.preferred ||
        !fallback.has_value() || !uniform(fallback.value().dists.at(test.target)) ||
        fallback.value().values.at(test.target).get_string() != categories[0].get_string()) {
        return 9;
    }
    return 0;
}

} // namespace xpert::test
