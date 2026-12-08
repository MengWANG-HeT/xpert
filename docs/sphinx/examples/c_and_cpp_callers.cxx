// The same sixteen triage cells decided twice: once through the C ABI, once through the
// typed C++ call, printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `c_and_cpp_callers.expected`
// and its `--csv` output with `c_and_cpp_callers.csv`.  Both files are generated from here.
//
// The C half calls the real entry points -- `xpert_rule_shape` then `xpert_rule_decide` --
// so this is the call a C program makes, not a re-implementation of it.  The C++ half calls
// `TriageRulePack::evaluate` with enumerators.  The two must agree on the label, because
// they are one kernel behind two doors.
//
// What they do *not* agree on is what the caller learns.  `xpert_rule_decide` returns a
// label and an error code; `TriageOut` also carries `certainty`, and it is `certainty` that
// separates the seven fallback cells from the one cell the policy table actually decides.
// Both print "immediate".  That asymmetry is the reason this page exists.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "xpert/api/xpert_api.h"
#include "xpert/core/decision.hpp"
#include "xpert/examples/triage.hpp"

namespace ex = xpert::examples::triage;
using Pack = ex::TriageRulePack;

// The typed side's spelling of each index.  Nothing in the language ties `Impact::Single`
// to index 2, so `check_order()` below compares these arrays with the pack's own
// `input_case()` and with the Bayesian half's vocabulary before anything is printed.
static constexpr ex::Impact kImpacts[] = {ex::Impact::Widespread, ex::Impact::Department, ex::Impact::Single,
                                          ex::Impact::Unknown};
static constexpr ex::Blocking kBlockings[] = {ex::Blocking::Blocked, ex::Blocking::Degraded, ex::Blocking::Cosmetic,
                                              ex::Blocking::Unknown};
static constexpr const char* kImpactNames[] = {"widespread", "department", "single", "unknown"};
static constexpr const char* kBlockingNames[] = {"blocked", "degraded", "cosmetic", "unknown"};

/// One vocabulary entry from the Bayesian half's uniform model: the only place in the
/// headers where the four impact values are written as strings.
static std::string vocabulary(const char* domain, std::size_t i) {
    const auto model = ex::TriageBayesPack::make_uniform_model();
    return model.shared.at("vocabularies").at(domain).at(i).get_string();
}

/// Do the three statements of value order agree?  The enums, `input_case()`, and the
/// Bayesian vocabulary are declared in three files and nothing compares them.
static bool check_order() {
    std::size_t agree = 0;
    std::size_t total = 0;
    for (std::size_t i = 0; i < Pack::kImpactCount; ++i) {
        const bool typed = Pack::input_case(i).impact == kImpacts[i];
        const bool spelled = vocabulary("impact", i) == kImpactNames[i];
        agree += (typed && spelled) ? 1 : 0;
        ++total;
    }
    for (std::size_t i = 0; i < Pack::kBlockingCount; ++i) {
        const bool typed = Pack::input_case(i * Pack::kImpactCount).blocking == kBlockings[i];
        const bool spelled = vocabulary("blocking", i) == kBlockingNames[i];
        agree += (typed && spelled) ? 1 : 0;
        ++total;
    }
    printf("order-check: %zu/%zu index, enumerator and vocabulary agree\n", agree, total);
    return agree == total;
}

/// The C++ answer as text.  `output_label` is the pack's own spelling, so the C string and
/// this one come from the same `switch`.
static std::string cpp_label(const ex::TriageOut& out) { return std::string(Pack::output_label(out)); }

static const char* certainty_name(xpert::Certainty c) {
    switch (c) {
    case xpert::Certainty::Deterministic:
        return "deterministic";
    case xpert::Certainty::Confident:
        return "confident";
    case xpert::Certainty::Fallback:
        return "fallback";
    default:
        return "abstain";
    }
}

static int emit_csv() {
    printf("# xpert decision table v1\n# domain=triage_rule\n# dims=impact:%zu,blocking:%zu\n", Pack::kImpactCount,
           Pack::kBlockingCount);
    printf("# values=impact:");
    for (std::size_t i = 0; i < Pack::kImpactCount; ++i) {
        printf("%s%s", i == 0 ? "" : "|", kImpactNames[i]);
    }
    printf("\n# values=blocking:");
    for (std::size_t i = 0; i < Pack::kBlockingCount; ++i) {
        printf("%s%s", i == 0 ? "" : "|", kBlockingNames[i]);
    }
    printf("\n# labels=deterministic|fallback\n");
    printf("case,d0,d1,label\n");
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const auto out = Pack::evaluate(Pack::input_case(i));
        printf("%zu,%zu,%zu,%s\n", i, i % Pack::kImpactCount, (i / Pack::kImpactCount) % Pack::kBlockingCount,
               certainty_name(out.certainty));
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--csv") == 0) {
        return emit_csv();
    }

    // [call] the C door
    // Door one: the C ABI.  `xpert_rule_shape` first, because the header says the caller
    // reads the shape and then hands indices -- the C side has no enum to read it from.
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    const xpert_err_t shaped = xpert_rule_shape("triage_rule", shape, 8, &dims);
    printf("xpert_rule_shape(\"triage_rule\") -> %s, %u dim(s), %u x %u\n", xpert_err_str(shaped), dims, shape[0],
           shape[1]);

    const bool ordered = check_order();

    printf("\n%-5s %-11s %-10s %-11s %-11s %s\n", "case", "impact", "blocking", "C label", "C++ label", "C++ certainty");
    std::size_t agree = 0;
    std::size_t fallback = 0;
    std::size_t immediate = 0;
    std::size_t deterministic_immediate = 0;
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const std::size_t d0 = i % Pack::kImpactCount;
        const std::size_t d1 = (i / Pack::kImpactCount) % Pack::kBlockingCount;
        const std::uint16_t indices[2] = {static_cast<std::uint16_t>(d0), static_cast<std::uint16_t>(d1)};

        char label[64] = {};
        const xpert_err_t err = xpert_rule_decide("triage_rule", indices, static_cast<std::uint16_t>(dims), label,
                                                 sizeof(label));
        if (err != XPERT_OK) {
            printf("%-5zu %-11s %-10s C refused: %s\n", i, kImpactNames[d0], kBlockingNames[d1], xpert_err_str(err));
            continue;
        }

        const auto typed = Pack::evaluate(Pack::Input{kImpacts[d0], kBlockings[d1]});
        const std::string cpp = cpp_label(typed);
        agree += (cpp == label) ? 1 : 0;
        fallback += typed.certainty == xpert::Certainty::Fallback ? 1 : 0;
        if (std::strcmp(label, "immediate") == 0) {
            ++immediate;
            deterministic_immediate += typed.certainty == xpert::Certainty::Deterministic ? 1 : 0;
        }
        printf("%-5zu %-11s %-10s %-11s %-11s %s\n", i, kImpactNames[d0], kBlockingNames[d1], label, cpp.c_str(),
               certainty_name(typed.certainty));
    }

    // [/call]

    printf("\nlabels agree: %zu/%zu\n", agree, Pack::input_case_count());
    printf("fallback cells: %zu/%zu\n", fallback, Pack::input_case_count());
    printf("one C label covers %zu cells: %zu fallback + %zu decided\n", immediate, fallback,
           deterministic_immediate);

    // Door two: the typed call, and the four ways a C caller's request is refused.  Three of
    // them answer the same code, so the caller cannot tell a typo from a short buffer.
    // [typed] the C++ door, and the four ways the C door refuses
    const ex::TriageOut typed_unknown = Pack::evaluate(Pack::Input{ex::Impact::Unknown, ex::Blocking::Blocked});
    printf("\ncpp  TriageOut{Unknown, Blocked} -> %s, %s (the C label cannot say which)\n",
           cpp_label(typed_unknown).c_str(), certainty_name(typed_unknown.certainty));

    char probe_label[64] = {};
    char small[4] = {};
    const std::uint16_t ok_index[2] = {0, 0};
    const std::uint16_t wide_index[2] = {4, 0};
    printf("probe no_such_pack    -> %s\n",
           xpert_err_str(xpert_rule_decide("no_such_pack", ok_index, 2, probe_label, sizeof(probe_label))));
    printf("probe index 4 of 4    -> %s\n",
           xpert_err_str(xpert_rule_decide("triage_rule", wide_index, 2, probe_label, sizeof(probe_label))));
    printf("probe label_cap 4     -> %s\n",
           xpert_err_str(xpert_rule_decide("triage_rule", ok_index, 2, small, sizeof(small))));
    printf("probe washing machine -> %s\n", xpert_err_str(xpert_rule_shape("washing_machine", shape, 8, &dims)));
    printf("probe null pack id    -> %s\n",
           xpert_err_str(xpert_rule_decide(nullptr, ok_index, 2, probe_label, sizeof(probe_label))));

    // [/typed]
    return ordered ? 0 : 1;
}
