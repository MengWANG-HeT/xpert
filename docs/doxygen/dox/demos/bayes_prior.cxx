// What an uncalibrated Bayesian pack answers before anyone has taught it anything.
//
// `make_uniform_model()` allocates the same concentration in every cell, so every cell's
// posterior is the flat distribution over the target's values and `argmax` returns the
// conservative value only because that value is declared first. That is the whole content
// of this example: the numbers below are not a prediction about drying clothes, they are
// what an even prior says. The next example shows what one piece of feedback does to it.
#include <cstddef>
#include <cstdio>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/examples/dryer.hpp"

namespace b = xpert::bayes;
using b::Json;
namespace ex = xpert::examples::dryer;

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

/// A condition field as the model expects it: `{"available": 1, "value": "<category>"}`.
static Json wrapped(const std::string& value) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(value);
    return j;
}

/// One request per line of the table: the two condition dimensions, or nothing at all.
static Json request(const char* fabric, const char* load) {
    Json r = jobj();
    r.obj["fabric"] = wrapped(fabric);
    r.obj["load_size"] = wrapped(load);
    return r;
}

/// Print the posterior `infer` returns for `temperature` and the value it picks.
static void report(const b::Model& model, const char* label, const Json& req) {
    const auto rec = b::infer(model, req);
    std::printf("%-22s", label);
    if (!rec.has_value()) {
        std::printf("  refused, err=%d\n", static_cast<int>(rec.error()));
        return;
    }
    const Json& dist = rec.value().dists.at("temperature");
    const Json& values = dist.at("values");
    const Json& probs = dist.at("probs");
    for (std::size_t i = 0; i < values.arr.size(); ++i) {
        std::printf("  %s=%.4f", values.at(i).get_string().c_str(),
                    static_cast<double>(probs.at(i).get_float()));
    }
    std::printf("  -> %s\n", rec.value().values.at("temperature").get_string().c_str());
}

int main() {
    const b::Model model = ex::DryerBayesPack::make_uniform_model();
    std::printf("model %s, %zu target attribute\n\n", model.schema_version.c_str(),
                model.attributes.size());
    std::printf("%-22s  posterior over low/medium/high\n", "condition");
    std::printf("%-22s  -----------------------------\n", "---------");

    report(model, "cotton + large", request("cotton", "large"));
    report(model, "wool + small", request("wool", "small"));
    report(model, "unknown + unknown", request("unknown", "unknown"));

    // A value the vocabulary does not contain is not placed in a nearby cell. This pack
    // declares no hard condition, so the request is accepted and the unplaceable dimension
    // counts as absent -- the same flat answer, because every cell of this model is equal.
    report(model, "nonsense + large", request("nonsense", "large"));
    report(model, "nothing sent", jobj());
    return 0;
}
