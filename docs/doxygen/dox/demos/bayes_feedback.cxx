// What one piece of feedback does to a model, and what it takes to change an answer.
//
// The model is the dryer pack's uniform prior, the same object the previous example used.
// `apply_feedback` counts a correction into one cell, so the cell's posterior moves and the
// other cells are untouched: a reader looking for a rule that "learns everywhere" will not
// find one here.
//
// The observation names one cell. A correction sent with no observation at all is a
// different thing: the library accepts it, but it counts into the model's fallback
// distribution rather than into any cell, so the taught cell does not move. The last block
// prints the taught cell again to show exactly that.
#include <cstddef>
#include <cstdio>
#include <string>

#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/model.hpp"
#include "xpert/engine/bayes/update.hpp"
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

static Json wrapped(const std::string& value) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(value);
    return j;
}

static Json observation(const char* fabric, const char* load) {
    Json r = jobj();
    r.obj["fabric"] = wrapped(fabric);
    r.obj["load_size"] = wrapped(load);
    return r;
}

/// One correction: "for this condition, the answer should have been `value`".
static xpert_err_t feed(b::Model& model, const Json& seen, const char* value) {
    b::BayesFeedback fb;
    fb.observed = seen;
    fb.selections = jobj();
    fb.selections.obj["temperature"] = jstr(value);
    return b::apply_feedback(model, fb);
}

/// Print the posterior and the chosen value for `temperature` under `seen`.
static void report(const b::Model& model, const Json& seen, const char* label) {
    const auto rec = b::infer(model, seen);
    std::printf("%-18s", label);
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
    b::Model model = ex::DryerBayesPack::make_uniform_model();
    const Json taught = observation("cotton", "large");
    const Json other = observation("wool", "small");

    std::printf("%-18s  posterior over low/medium/high\n", "state");
    std::printf("%-18s  -----------------------------\n", "-----");
    report(model, taught, "before");
    report(model, other, "before, other cell");

    // Four corrections on the same condition. One is already enough to change the answer:
    // a flat three-value cell starts at 1/3 each, and a single count puts the taught value
    // at 1/2. The later rows show how the mass keeps concentrating.
    std::printf("\napplying feedback \"temperature=high\" on cotton + large\n");
    for (int n = 1; n <= 4; ++n) {
        if (feed(model, taught, "high") != XPERT_OK) {
            std::printf("  feedback %d refused\n", n);
            return 1;
        }
        char label[32];
        std::snprintf(label, sizeof(label), "after %d", n);
        report(model, taught, label);
    }

    // The other cell did not move, so the feedback taught one condition and not a rule.
    report(model, other, "other cell, now");

    // The same correction with no observation: accepted, counted into the fallback
    // distribution, and no cell moves -- the taught cell reads exactly as it did after 4.
    const xpert_err_t err = feed(model, jobj(), "high");
    std::printf("\nno observation: feedback returned %d\n", static_cast<int>(err));
    report(model, taught, "taught cell still");
    return 0;
}
