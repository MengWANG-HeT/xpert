// The maintenance decision table and its Bayesian loop, printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `maintenance.expected` and
// its `--csv` output with `maintenance.csv`.  Both files are generated from here, never typed.
//
// `# values=` is read from the pack's own vocabulary, so the CSV's axis labels follow the
// declared value list and nothing checks that list against the `Condition` / `Criticality`
// enums in include/xpert/examples/maintenance.hpp.  `check_unknown_last()` is the only mechanical
// check of that coupling: it requires the last index of each dimension to behave as Unknown,
// so a reordered enum fails the run instead of mislabelling the figure.
#include <cstddef>
#include <cstdio>
#include <map>
#include <string>

#include "xpert/core/decision.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/update.hpp"
#include "xpert/examples/maintenance.hpp"

namespace b = xpert::bayes;
namespace ex = xpert::examples::maintenance;
using Pack = ex::MaintenanceRulePack;
using b::Json;

static const char* const kDimNames[] = {"condition", "criticality"};

/// Observation values arrive wrapped (`{"available":1,"value":...}`); a feedback selection is
/// the bare value.  A wrapped selection is not a category, so apply_feedback answers 31.
static Json jstr(const char* s) { Json j; j.kind = Json::Kind::Str; j.as_str = s; return j; }
static Json jint(long long v) { Json j; j.kind = Json::Kind::Int; j.as_int = v; return j; }
static Json jobj() { Json j; j.kind = Json::Kind::Object; return j; }

static Json wrapped(const char* v) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(v);
    return j;
}

/// DoD 4, one dimension at a time: an input whose only unread field is dimension `d` must
/// come back `Fallback`.  A reordered enum moves the Unknown value off the last index and
/// this is what fails, because nothing else ties the enum to the vocabulary list.
static bool check_unknown_last() {
    const auto dims = Pack::input_dim_sizes();
    bool ok = true;
    printf("unknown-last:");
    for (std::size_t only = 0; only < dims.size(); ++only) {
        std::size_t stride = 1, linear = 0;
        for (std::size_t d = 0; d < dims.size(); ++d) {
            linear += (d == only ? dims[d] - 1 : 0) * stride;
            stride *= dims[d];
        }
        const bool fallback = Pack::evaluate(Pack::input_case(linear)).certainty == xpert::Certainty::Fallback;
        printf(" %s=%s", kDimNames[only], fallback ? "Fallback" : "NOT-Fallback");
        if (!fallback) {
            fprintf(stderr, "%s: last index of '%s' is not the Unknown value\n", "maintenance", kDimNames[only]);
        }
        ok = ok && fallback;
    }
    printf("\n");
    return ok;
}

/// One aligned line per distribution; with `when` null it prints the labels the
/// rows below are read against, which is what makes four columns one glance.
static void print_dist(const char* when, const b::Recommendation& r, const char* target) {
    const Json& d = r.dists.at(target);
    printf("%-14s", when == nullptr ? target : when);
    for (std::size_t i = 0; i < d.at("values").size(); ++i) {
        if (when == nullptr && i + 1 == d.at("values").size()) {
            printf(" %s", d.at("values").at(i).get_string().c_str());
        } else if (when == nullptr) {
            printf(" %-11s", d.at("values").at(i).get_string().c_str());
        } else {
            printf(" %-11.4f", d.at("probs").at(i).as_float);
        }
    }
    printf("%s", when == nullptr ? "\n" : " -> ");
    if (when != nullptr) {
        printf("%s\n", r.values.at(target).get_string().c_str());
    }
}

static int emit_csv() {
    const auto model = ex::MaintenanceBayesPack::make_uniform_model();
    const auto dims = Pack::input_dim_sizes();
    printf("# xpert decision table v1\n# domain=maintenance\n# dims=");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        printf("%s%s:%zu", d == 0 ? "" : ",", kDimNames[d], dims[d]);
    }
    printf("\n");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        const Json& v = model.shared.at("vocabularies").at(kDimNames[d]);
        if (v.size() != dims[d]) {
            fprintf(stderr, "%s: vocabulary '%s' has %zu values, the pack declares %zu\n", "maintenance", kDimNames[d], v.size(), dims[d]);
            return 2;
        }
        printf("# values=%s:", kDimNames[d]);
        for (std::size_t i = 0; i < v.size(); ++i) {
            printf("%s%s", i == 0 ? "" : "|", v.at(i).get_string().c_str());
        }
        printf("\n");
    }
    printf("# labels=");
    const auto labels = Pack::output_labels();
    for (std::size_t i = 0; i < labels.size(); ++i) {
        printf("%s%.*s", i == 0 ? "" : "|", static_cast<int>(labels[i].size()), labels[i].data());
    }
    printf("\ncase,d0,d1,label\n");
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const auto label = Pack::output_label(Pack::evaluate(Pack::input_case(i)));
        printf("%zu,%zu,%zu,%.*s\n", i, i % dims[0], (i / dims[0]) % dims[1], static_cast<int>(label.size()), label.data());
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    // [rule]
    std::map<std::string, int> hist;
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        hist[std::string(Pack::output_label(Pack::evaluate(Pack::input_case(i))))] += 1;
    }
    const auto dims = Pack::input_dim_sizes();
    printf("maintenance_rule: %zu cases over %zu x %zu\n", Pack::input_case_count(), dims[0], dims[1]);
    for (const auto label : Pack::output_labels()) {
        printf("  %-12.*s %2d\n", static_cast<int>(label.size()), label.data(), hist[std::string(label)]);
    }
    for (const std::size_t i : {std::size_t(0), Pack::input_case_count() - 1}) {
        const auto label = Pack::output_label(Pack::evaluate(Pack::input_case(i)));
        printf("case %zu -> %.*s\n", i, static_cast<int>(label.size()), label.data());
    }
    if (!check_unknown_last()) {
        return 2;
    }
    // [/rule]

    // [bayes]
    auto model = ex::MaintenanceBayesPack::make_uniform_model();
    const char* target = model.topology_order.front().c_str();
    Json observed = jobj();
    observed.obj["condition"] = wrapped("degraded");
    observed.obj["criticality"] = wrapped("supporting");
    const Json none = jobj();
    print_dist(nullptr, b::infer(model, observed).value(), target);
    print_dist("prior", b::infer(model, observed).value(), target);
    b::BayesFeedback feedback;
    feedback.observed = observed;
    feedback.selections = jobj();
    feedback.selections.obj[target] = jstr("scheduled");
    printf("apply_feedback -> %d\n", static_cast<int>(b::apply_feedback(model, feedback)));
    print_dist("post", b::infer(model, observed).value(), target);
    print_dist("no observation", b::infer(model, none).value(), target);
    // [/bayes]
    return 0;
}
