// What has to hold before this library can be linked into an MCU image: the static sizes the
// rule path costs, the flags the translation unit was built with, and the RAM budget those
// two imply.  Printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `mcu_and_zero_heap.expected` and
// its `--csv` output with `mcu_and_zero_heap.csv`.  Both files are generated from here.
//
// Every number below is `sizeof` on the host that ran the gate, not a reading from a board.
// Nothing in this repository has run on silicon; `docs/evidence-matrix.md` says so in its own
// words and `framework/mcu-soc.rst` repeats it.  What this program can honestly show is the
// shape of the cost, and the one budget question a build can answer: does the object that
// must be statically allocated fit at all.
//
// The flags are the sharp part.  `__EXCEPTIONS` and `__GXX_RTTI` are 1 here because nothing
// in the build passes `-fno-exceptions`/`-fno-rtti`; only the bare-metal Conan profile adds
// them (`.github/misc/cross_compile_check.py:93`).  So the zero-heap claim is about the
// engine's own code path, and never about the binary that links it.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#include "xpert/api/xpert_api.h"
#include "xpert/core/decision.hpp"
#include "xpert/engine/rule/rule.hpp"
#include "xpert/examples/triage.hpp"
#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/examples/washing_machine/washing_api.h"

namespace ex = xpert::examples::triage;
using Pack = ex::TriageRulePack;
using Engine = xpert::rule::RuleEngine<xpert::examples::washing_machine::WashingRulePack>;

namespace {

/// KiB budgets a Cortex-M image is actually partitioned into, smallest first.
constexpr std::size_t kBudgets[] = {2, 4, 8, 16, 32, 64};
/// Stack, vectors and the caller's own frames: named because a budget that ignores it is a
/// budget that fits every time.
constexpr std::size_t kReserveBytes = 512;
/// The loadouts a caller chooses between.
constexpr const char* kLoadouts[] = {"engine", "engine+request", "engine+request+result"};

std::size_t bytes_for(std::size_t loadout) {
    std::size_t bytes = sizeof(Engine);
    if (loadout >= 1) {
        bytes += sizeof(xpert_washing_request_t);
    }
    if (loadout >= 2) {
        bytes += sizeof(xpert_washing_result_t);
    }
    return bytes;
}

const char* fits(std::size_t loadout, std::size_t budget_kib) {
    return bytes_for(loadout) <= budget_kib * 1024 - kReserveBytes ? "fits" : "over";
}

int emit_csv() {
    constexpr std::size_t kB = sizeof(kBudgets) / sizeof(kBudgets[0]);
    constexpr std::size_t kL = sizeof(kLoadouts) / sizeof(kLoadouts[0]);
    printf("# xpert decision table v1\n# domain=mcu_budget\n# dims=budget_kib:%zu,loadout:%zu\n", kB, kL);
    printf("# values=budget_kib:");
    for (std::size_t i = 0; i < kB; ++i) {
        printf("%s%zu", i == 0 ? "" : "|", kBudgets[i]);
    }
    printf("\n# values=loadout:");
    for (std::size_t i = 0; i < kL; ++i) {
        printf("%s%s", i == 0 ? "" : "|", kLoadouts[i]);
    }
    printf("\n# labels=fits|over\n");
    printf("case,d0,d1,label\n");
    for (std::size_t j = 0; j < kL; ++j) {
        for (std::size_t i = 0; i < kB; ++i) {
            printf("%zu,%zu,%zu,%s\n", i + j * kB, i, j, fits(j, kBudgets[i]));
        }
    }
    return 0;
}

/// `sizeof` is per translation unit; the CSV's x axis is a list of budgets, so the program
/// says once what the model is and the figure cannot imply more than that.
void print_inventory() {
    printf("build flags of this translation unit: __EXCEPTIONS=%d __GXX_RTTI=%d __STDC_HOSTED__=%d\n",
#ifdef __EXCEPTIONS
           1,
#else
           0,
#endif
#ifdef __GXX_RTTI
           1
#else
           0
#endif
           ,
#ifdef __STDC_HOSTED__
           1
#else
           0
#endif
    );
    printf("sizes on this host, not on a target:\n");
    printf("  FieldValue                    %4zu B\n", sizeof(xpert::FieldValue));
    printf("  RuleEngine<WashingRulePack>   %4zu B\n", sizeof(Engine));
    printf("  xpert_washing_item_t          %4zu B\n", sizeof(xpert_washing_item_t));
    printf("  xpert_washing_request_t       %4zu B\n", sizeof(xpert_washing_request_t));
    printf("  xpert_washing_result_t        %4zu B\n", sizeof(xpert_washing_result_t));
    printf("  WashRequest                   %4zu B\n",
           sizeof(xpert::examples::washing_machine::WashRequest));
    printf("  WashResult                    %4zu B\n",
           sizeof(xpert::examples::washing_machine::WashResult));
    printf("  Name (std::string_view)       %4zu B\n", sizeof(xpert::Name));
    // The engine holds exactly one member, `std::array<FieldValue, kMaxOutputFields>`.  If
    // that stops being true this line changes, and every budget below is wrong by the delta.
    printf("  engine == kMaxOutputFields x FieldValue: %s\n",
           sizeof(Engine) == xpert::rule::kMaxOutputFields * sizeof(xpert::FieldValue) ? "yes" : "no");
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--csv") == 0) {
        return emit_csv();
    }

    print_inventory();

    // Two runs over the whole table in one process.  This is the in-process half of the
    // determinism claim; the other half compares two processes, which a doc example cannot.
    constexpr std::size_t kCases = Pack::kImpactCount * Pack::kBlockingCount;
    std::string_view label[2][kCases];
    xpert::Certainty certainty[2][kCases];
    for (std::size_t run = 0; run < 2; ++run) {
        for (std::size_t i = 0; i < kCases; ++i) {
            const auto out = Pack::evaluate(Pack::input_case(i));
            label[run][i] = Pack::output_label(out);
            certainty[run][i] = out.certainty;
        }
    }
    std::size_t differ = 0;
    for (std::size_t i = 0; i < kCases; ++i) {
        differ += (label[0][i] != label[1][i] || certainty[0][i] != certainty[1][i]) ? 1 : 0;
    }
    printf("determinism: %zu cases evaluated twice -> %zu difference(s)\n", kCases, differ);

    // The budget table.  `over` is the honest default for a 2 KiB part: the engine alone is
    // the whole of it, and it does not fit.
    printf("\nbudget, with %zu B held back for stack and vectors:\n", kReserveBytes);
    printf("  %-8s", "KiB");
    for (std::size_t j = 0; j < sizeof(kLoadouts) / sizeof(kLoadouts[0]); ++j) {
        printf(j + 1 == sizeof(kLoadouts) / sizeof(kLoadouts[0]) ? " %s" : " %-21s", kLoadouts[j]);
    }
    printf("\n");
    std::size_t first_all = 0;
    for (std::size_t i = 0; i < sizeof(kBudgets) / sizeof(kBudgets[0]); ++i) {
        printf("  %-8zu", kBudgets[i]);
        for (std::size_t j = 0; j < sizeof(kLoadouts) / sizeof(kLoadouts[0]); ++j) {
            const char* verdict = fits(j, kBudgets[i]);
            printf(j + 1 == sizeof(kLoadouts) / sizeof(kLoadouts[0]) ? " %s" : " %-21s", verdict);
        }
        if (first_all == 0 && std::strcmp(fits(2, kBudgets[i]), "fits") == 0) {
            first_all = kBudgets[i];
        }
        printf("\n");
    }
    printf("\nfirst budget that holds all three loadouts: %zu KiB\n", first_all);
    printf("the engine alone needs %zu B; a 2 KiB part cannot hold it\n", sizeof(Engine));
    return 0;
}
