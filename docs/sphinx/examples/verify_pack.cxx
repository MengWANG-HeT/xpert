// What actually proves a domain pack, printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `verify_pack.expected` and
// its `--csv` output with `verify_pack.csv`.  Both files are generated from here.
//
// The program asks three questions of every registered rule pack and one of every
// registered Bayesian pack, and it asks them of the library rather than re-deriving them:
//
//   conform   `xpert::check_rule_pack<Pack>()` / `check_bayes_pack<Pack>()` -- the report
//             the conformance framework produces.  `ok()` is `failures.empty()`.
//   table     `HasRuleDecisionTable` and `HasRuleConservative`, the two capability probes
//             `check_rule_pack` gates the decision-table section on.  When they are false
//             the section never runs, and the report says nothing about the table.
//   c-abi     `xpert_rule_shape(id, ...)`.  This is the shipped dispatch over
//             `RulePackList`, so a `XPERT_OK` here means the C entry point reached the
//             pack -- a stronger statement than "the trait accepts it".
//
// The frozen vectors are not re-implemented either: `rule_kat_check.hpp` is the header the
// QEMU and Renode drivers compile, so `check_cases()` below is literally the board's
// comparison loop, and its return value has the board's meaning (0 = all agree, otherwise
// the 1-based index of the first vector that does not).
//
// Nothing here includes a translation unit from `src/`: the gate compiles those alongside
// this program, and including one as well would define its symbols twice.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>

#include "xpert/api/xpert_api.h"
#include "xpert/pack/conformance.hpp"
#include "xpert/pack/domain_list.hpp"

#include "../../../test_package/resources/kat/rule_kat/rule_kat_check.hpp"

namespace {

// [questions]
/// The questions, in the order the decision table's columns use them.
const char* const kQuestions[] = {"conform", "table", "c-abi"};

struct Verdict {
    bool conform = false;
    bool table = false;
    bool c_abi = false;
};

/// One pack's three answers.  `manifest_claims` is printed beside them because it is the
/// only part of the conformance report a reference-aligned pack ever reaches: the fidelity
/// gate at `conformance.hpp:154` returns before the decision-table section, and the
/// resulting report is indistinguishable from a fully checked one.
template <typename Pack> Verdict rule_verdict(const char* id) {
    Verdict v;
    const xpert::ConformanceReport report = xpert::check_rule_pack<Pack>();
    v.conform = report.failures.empty();
    v.table = xpert::HasRuleDecisionTable<Pack>::value && xpert::HasRuleConservative<Pack>::value;
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    v.c_abi = xpert_rule_shape(id, shape, 8, &dims) == XPERT_OK;
    return v;
}

// [/questions]

template <typename Pack> void print_rule() {
    const std::string id(Pack::manifest().id);
    const xpert::ConformanceReport report = xpert::check_rule_pack<Pack>();
    const Verdict v = rule_verdict<Pack>(id.c_str());
    const bool skeleton = Pack::manifest().fidelity == xpert::Fidelity::Skeleton;
    printf("rule  %-18s fidelity=%-8s failures=%zu skipped=%zu table=%d c-abi=%d\n", id.c_str(),
           skeleton ? "Skeleton" : "Frozen", report.failures.size(), report.skipped.size(), v.table ? 1 : 0,
           v.c_abi ? 1 : 0);
}

template <typename Pack> void print_bayes() {
    const std::string id(Pack::manifest().id);
    const xpert::ConformanceReport report = xpert::check_bayes_pack<Pack>();
    printf("bayes %-18s failures=%zu skipped=%zu\n", id.c_str(), report.failures.size(), report.skipped.size());
}

int emit_csv() {
    std::string packs;
    // The pack ids are needed before the first row, because the axis labels are the `#`
    // header lines and the drawer reads them before it reads the body.
    xpert::for_each_type(xpert::RulePackList{}, [&packs](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const std::string id(Pack::manifest().id);
        packs += packs.empty() ? id : "|" + id;
    });
    printf("# xpert decision table v1\n# domain=verify_pack\n");
    printf("# dims=pack:%zu,question:%zu\n", xpert::RulePackList::size, std::size_t{3});
    printf("# values=pack:%s\n", packs.c_str());
    printf("# values=question:%s|%s|%s\n", kQuestions[0], kQuestions[1], kQuestions[2]);
    printf("# labels=yes|no\n");
    printf("case,d0,d1,label\n");
    std::size_t case_index = 0;
    // Re-derived here rather than kept from the run above, so the table is true on its own.
    xpert::for_each_type(xpert::RulePackList{}, [&case_index](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const std::string id(Pack::manifest().id);
        const Verdict v = rule_verdict<Pack>(id.c_str());
        const bool answers[3] = {v.conform, v.table, v.c_abi};
        for (std::size_t q = 0; q < 3; ++q) {
            printf("%zu,%zu,%zu,%s\n", case_index, case_index / 3, q, answers[q] ? "yes" : "no");
            case_index += 1;
        }
    });
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    printf("verify_pack: %zu rule pack(s), %zu bayes pack(s)\n", xpert::RulePackList::size,
           xpert::BayesPackList::size);
    printf("             table = the decision-table section of the report actually ran\n");
    xpert::for_each_type(xpert::RulePackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        print_rule<Pack>();
    });
    xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        print_bayes<Pack>();
    });

    const std::uint32_t failed = check_cases();
    printf("kat   rule vectors=%u first_differing=%u\n", kRuleKatCount, failed);
    printf("      the vectors are the ones test_package/qemu and test_package/renode compile\n");

    // Two counts, side by side, because the page's claim is about their difference: every
    // registered rule pack passes the report, and one of them was never asked about a table.
    std::size_t conforming = 0;
    std::size_t enumerated = 0;
    xpert::for_each_type(xpert::RulePackList{}, [&conforming, &enumerated](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const std::string id(Pack::manifest().id);
        const Verdict v = rule_verdict<Pack>(id.c_str());
        conforming += v.conform ? 1 : 0;
        enumerated += v.table ? 1 : 0;
    });
    printf("summary %zu of %zu conform, %zu of %zu had their table enumerated\n", conforming,
           xpert::RulePackList::size, enumerated, xpert::RulePackList::size);
    return 0;
}
