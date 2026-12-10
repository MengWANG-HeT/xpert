// What the conformance check reads, on one pack of each kind.
//
// The check is a template: it probes the members a pack declares and reports what it could
// not verify. The two entry points are header-only, so nothing here needs the library's
// translation units -- only the ETL headers and the pack headers.
//
// A delivered pack reports nothing, which on its own teaches a reader little: the interesting
// output is what a report looks like when a pack is wrong. So the middle report runs the same
// check against a pack written here whose declared size and declared dimensions disagree, and
// the sentence it produces is the check's own text.
//
// The rule pack is an uncalibrated example, so the fidelity gate lets the decision table be
// enumerated; the Bayesian pack walks every cell of its uniform model instead.
#include <cstddef>
#include <cstdio>

#include "xpert/examples/dryer.hpp"
#include "xpert/pack/conformance.hpp"

namespace ex = xpert::examples::dryer;

/// A conforming pack with one defect: it says sixteen inputs and walks fifteen. Nothing else
/// about it is wrong, so the single failure sentence below is the whole difference.
struct OffByOneRulePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    using Input = ex::DryerRulePack::Input;
    using Output = ex::DryerRulePack::Output;

    static xpert::PackManifest manifest();
    static Output evaluate(const Input& in) { return ex::DryerRulePack::evaluate(in); }
    static std::size_t input_case_count() { return 15; }
    static Input input_case(std::size_t i) { return ex::DryerRulePack::input_case(i); }
    static etl::span<const std::size_t> input_dim_sizes() { return ex::DryerRulePack::input_dim_sizes(); }
    static etl::span<const xpert::Name> output_labels() { return ex::DryerRulePack::output_labels(); }
    static xpert::Name output_label(const Output& o) { return ex::DryerRulePack::output_label(o); }
    static bool input_is_unknown(const Input& in) { return ex::DryerRulePack::input_is_unknown(in); }
    static bool is_conservative(const Output& o) { return ex::DryerRulePack::is_conservative(o); }
};

xpert::PackManifest OffByOneRulePack::manifest() {
    xpert::PackManifest m = ex::DryerRulePack::manifest();
    m.id = "off_by_one_rule";
    return m;
}

static void print_report(const char* what, const xpert::ConformanceReport& r) {
    std::printf("%s\n", what);
    std::printf("  pack       %s\n", r.pack.c_str());
    std::printf("  ok()       %s\n", r.ok() ? "true" : "false");
    std::printf("  failures   %zu\n", r.failures.size());
    for (std::size_t i = 0; i < r.failures.size(); ++i) {
        std::printf("    [%zu] %s\n", i, r.failures[i].c_str());
    }
    std::printf("  skipped    %zu\n", r.skipped.size());
    for (std::size_t i = 0; i < r.skipped.size(); ++i) {
        std::printf("    [%zu] %s\n", i, r.skipped[i].c_str());
    }
    std::printf("\n");
}

int main() {
    print_report("rule pack: dryer_rule", xpert::check_rule_pack<ex::DryerRulePack>());
    print_report("rule pack with one defect: off_by_one_rule",
                 xpert::check_rule_pack<OffByOneRulePack>());
    print_report("Bayesian pack: dryer_bayes", xpert::check_bayes_pack<ex::DryerBayesPack>());

    // `ok()` is `failures.empty()` and does not look at `skipped`, so a report that could
    // not run most of its checks still reads as ok. Printing the count is what keeps the
    // two apart for a caller that only asks for the boolean.
    std::printf("ok() is failures.empty(): a report with skipped checks can still be ok\n");
    return 0;
}
