// What one feedback does to a model, and what it does not do.
//
// The model is a delivered F2 pack, not one written here: `DishwasherBayesPack::make_uniform_model`
// is the same object the domain page and the conformance check use. `docsexamples_gate.py` X7
// links the library's translation units, so `apply_feedback`, `inject_direct_prior` and `infer`
// below are the shipped implementations.
//
// Four scenarios over one cell, because the same call means four different things depending on
// how the attribute was declared: no expert prior, an expert prior, no observation at all, and
// no observation with the fallback unfrozen. `--csv` writes the three of them that differ.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"   // infer, argmax_index
#include "xpert/engine/bayes/prior.hpp"   // inject_direct_prior
#include "xpert/engine/bayes/update.hpp"  // BayesFeedback, apply_feedback
#include "xpert/examples/dishwasher.hpp"  // DishwasherBayesPack

namespace b = xpert::bayes;
using b::Json;
namespace ex = xpert::examples::dishwasher;

static constexpr std::int64_t kCell = 0; // ceramic * 4 + light
static constexpr int kLabels = 4;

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

static Json observation(const char* ware, const char* soil) {
    Json obs = jobj();
    obs.obj["ware"] = wrapped(ware);
    obs.obj["soil"] = wrapped(soil);
    return obs;
}

static Json selections(const char* target, const Json& value) {
    Json sel = jobj();
    sel.obj[target] = value;
    return sel;
}

/// The value `infer` returns for this model under this observation, or "?" when it refuses.
static std::string verdict(const b::Model& model, const Json& obs) {
    const auto rec = b::infer(model, obs);
    if (!rec.has_value()) {
        return "?";
    }
    return rec.value().values.at("program").get_string();
}

/// One line per state: what the row holds and what `infer` answers given it.
static void row_line(const char* tag, int n, const b::Array& a, std::int64_t cell, const b::Model& model,
                     const Json& obs) {
    std::printf("  %-6s n=%d [", tag, n);
    for (int k = 0; k < kLabels; ++k) {
        std::printf("%s%.0f", k == 0 ? "" : " ", static_cast<double>(a.f2(cell, k)));
    }
    std::printf("] -> %s\n", verdict(model, obs).c_str());
}

static void m0_line(const char* tag, int n, const b::Array& a, const b::Model& model, const Json& obs) {
    std::printf("  %-6s n=%d [", tag, n);
    for (int k = 0; k < kLabels; ++k) {
        std::printf("%s%.0f", k == 0 ? "" : " ", static_cast<double>(a.f1(k)));
    }
    std::printf("] -> %s\n", verdict(model, obs).c_str());
}

/// One feedback with a bare selection, from an observation that locates the cell.
static xpert_err_t feed(b::Model& model, const Json& obs, const char* target, const Json& value) {
    b::BayesFeedback fb;
    fb.observed = obs;
    fb.selections = selections(target, value);
    return b::apply_feedback(model, fb);
}

int main(int argc, char** argv) {
    const Json obs = observation("ceramic", "light");
    const Json empty_obs = jobj();
    const Json eco = jstr("eco50");
    const Json intensive = jstr("intensive70");

    const b::Model base = ex::DishwasherBayesPack::make_uniform_model();
    const Json& cats = base.attributes.at("program").support.at("categories");

    if (argc > 1 && std::string(argv[1]) == "--csv") {
        std::printf("# xpert decision table v1\n# domain=apply_feedback\n");
        std::printf("# dims=feedback:6,cell:3\n");
        std::printf("# values=feedback:0|1|2|3|4|5\n");
        std::printf("# values=cell:no-prior|prior-4|unobserved\n");
        std::printf("# labels=");
        for (std::size_t i = 0; i < cats.size(); ++i) {
            std::printf("%s%s", i == 0 ? "" : "|", cats.at(i).get_string().c_str());
        }
        std::printf("\ncase,d0,d1,label\n");
        // n is the outer loop so the `case` column ascends; the grid the figure draws is
        // keyed by (d0, d1) and does not care, but a reader reading the CSV does.
        b::Model lane[3] = {base, base, base};
        b::inject_direct_prior(lane[1].attributes.at("program").arrays.at("alpha"), kCell, 1, 1.0f, 4.0f);
        for (int n = 0; n < 6; ++n) {
            for (int cell = 0; cell < 3; ++cell) {
                const Json& seen = cell == 2 ? empty_obs : obs;
                std::printf("%d,%d,%d,%s\n", n * 3 + cell, n, cell, verdict(lane[cell], seen).c_str());
                const Json& pick = cell == 0 ? eco : intensive;
                feed(lane[cell], seen, "program", pick);
            }
        }
        return 0;
    }

    std::printf("apply_feedback: 20 cells over 5 x 4, labels ");
    for (std::size_t i = 0; i < cats.size(); ++i) {
        std::printf("%s%s", i == 0 ? "" : "|", cats.at(i).get_string().c_str());
    }
    std::printf("\n");

    // [scenarios]
    // A: no expert prior. One call moves the cell by one count.
    {
        b::Model model = base;
        b::Array& alpha = model.attributes.at("program").arrays.at("alpha");
        std::printf("A no prior, cell 0 = ceramic+light, one feedback selecting eco50\n");
        row_line("before", 0, alpha, kCell, model, obs);
        const int code = static_cast<int>(feed(model, obs, "program", eco));
        std::printf("  apply_feedback -> %d\n", code);
        row_line("after", 1, alpha, kCell, model, obs);
    }

    // B: an expert prior. `prior_strength` is the concentration the +1s have to overcome.
    {
        b::Model model = base;
        b::inject_direct_prior(model.attributes.at("program").arrays.at("alpha"), kCell, 1, 1.0f, 4.0f);
        b::Array& alpha = model.attributes.at("program").arrays.at("alpha");
        std::printf("B prior_strength=4 on eco50, cell 0, five feedbacks selecting intensive70\n");
        for (int n = 0; n <= 5; ++n) {
            row_line("row", n, alpha, kCell, model, obs);
            if (n < 5) {
                feed(model, obs, "program", intensive);
            }
        }
        std::printf("  the prior row is 1 + 4 = 5; the rival needs 6, so five calls, not one\n");
    }

    // C: no observation. The cell cannot be located, and the fallback row is frozen.
    {
        b::Model model = base;
        b::Array& m0 = model.attributes.at("program").arrays.at("m0_alpha");
        std::printf("C no observation, m0_frozen as the builder sets it, five feedbacks selecting intensive70\n");
        for (int n = 0; n <= 5; ++n) {
            m0_line("m0", n, m0, model, empty_obs);
            if (n < 5) {
                feed(model, empty_obs, "program", intensive);
            }
        }
    }

    // D: the same model with the freeze removed. Nothing else changes, and the answer moves.
    {
        b::Model model = base;
        model.attributes.at("program").m0_frozen = false;
        b::Array& m0 = model.attributes.at("program").arrays.at("m0_alpha");
        std::printf("D the same model with m0_frozen=false, three feedbacks selecting intensive70\n");
        for (int n = 0; n <= 3; ++n) {
            m0_line("m0", n, m0, model, empty_obs);
            if (n < 3) {
                feed(model, empty_obs, "program", intensive);
            }
        }
    }

    // [/scenarios]

    std::printf("refused:\n");
    {
        b::Model model = base;
        std::printf("  %-38s -> %d\n", "a selection outside the support",
                    static_cast<int>(feed(model, obs, "program", jstr("sani99"))));
        std::printf("  %-38s -> %d\n", "a selection for an unknown target",
                    static_cast<int>(feed(model, obs, "no_such_field", eco)));
        Json wrapped_selection = jobj();
        wrapped_selection.obj["available"] = jint(1);
        wrapped_selection.obj["value"] = jstr("eco50");
        std::printf("  %-38s -> %d\n", "a selection passed wrapped",
                    static_cast<int>(feed(model, obs, "program", wrapped_selection)));
        Json clash = jobj();
        clash.obj["execution_plan.prewash"] = jint(0);
        clash.obj["execution_plan.soak_minutes"] = jint(30);
        b::BayesFeedback fb;
        fb.observed = obs;
        fb.selections = clash;
        std::printf("  %-38s -> %d\n", "contradictory washing selections",
                    static_cast<int>(b::apply_feedback(model, fb)));
    }

    // No rollback: `program` sorts before `zz_extra`, so it is incremented first and the
    // failure on the later attribute leaves that increment in place.
    {
        b::Model model = base;
        b::Attribute extra;
        extra.target_attribute = "zz_extra";
        extra.model_kind = "global_categorical";
        extra.support = base.attributes.at("program").support;
        extra.condition_schema = base.attributes.at("program").condition_schema;
        extra.m0_frozen = true;
        b::Array alpha;
        alpha.dtype = "float32";
        alpha.shape = {20, 2};
        alpha.f32.assign(40, 1.0f);
        b::Array m0;
        m0.dtype = "float32";
        m0.shape = {2};
        m0.f32.assign(2, 1.0f);
        extra.arrays["alpha"] = alpha;
        extra.arrays["m0_alpha"] = m0;
        model.attributes["zz_extra"] = extra;

        b::BayesFeedback fb;
        fb.observed = obs;
        fb.selections = jobj();
        fb.selections.obj["program"] = eco;
        fb.selections.obj["zz_extra"] = jstr("bogus");
        const b::Array& row = model.attributes.at("program").arrays.at("alpha");
        std::printf("no rollback:\n");
        row_line("before", 0, row, kCell, model, obs);
        const int code = static_cast<int>(b::apply_feedback(model, fb));
        row_line("after", 1, row, kCell, model, obs);
        std::printf("  the call returned %d and the program row already moved\n", code);
    }
    return 0;
}
