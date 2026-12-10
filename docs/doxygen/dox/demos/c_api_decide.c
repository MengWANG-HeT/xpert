/* The C surface, used from C: ask a pack for its shape, then decide by index.
 *
 * This is the only call path a caller outside C++ has, so the program is written in C
 * on purpose. The library behind these declarations is C++, so the final executable still
 * links the C++ runtime -- that is a build instruction, not a property of this file.
 *
 * `xpert_rule_shape` exists because a caller cannot guess a pack's dimensions from its
 * name. Without it the nine domains other than the washing machine could only be reached
 * from the C++ template, so a C or Python caller had a library it could not use.
 */
#include <stdint.h>
#include <stdio.h>

#include "xpert/api/xpert_api.h"

/* One row per decision, so a reader can check the table against the pack header. */
struct Row {
    const char *label;
    uint16_t indices[2];
};

int main(void) {
    uint32_t shape[4] = {0, 0, 0, 0};
    uint32_t dims = 0;
    xpert_err_t err = xpert_rule_shape("triage_rule", shape, 4, &dims);
    if (err != XPERT_OK) {
        printf("xpert_rule_shape(triage_rule) = %d\n", (int)err);
        return 1;
    }

    printf("pack triage_rule, version %s\n", xpert_version_string());
    printf("dimensions: %u\n", (unsigned)dims);
    for (uint32_t d = 0; d < dims; ++d) {
        printf("  dim %u: %u value(s)\n", (unsigned)d, (unsigned)shape[d]);
    }

    /* Dimension 0 changes fastest, which is the order `input_case()` walks the pack in. */
    const struct Row rows[] = {
        {"widespread + blocked", {0, 0}},
        {"single + blocked", {2, 0}},
        {"widespread + cosmetic", {0, 2}},
        {"single + cosmetic", {2, 2}},
    };

    printf("\n%-22s  label\n", "indices");
    printf("%-22s  -----\n", "-------");
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        char label[32] = {0};
        err = xpert_rule_decide("triage_rule", rows[i].indices, 2, label, (uint32_t)sizeof(label));
        if (err != XPERT_OK) {
            printf("%-22s  refused, err=%d\n", rows[i].label, (int)err);
            continue;
        }
        printf("%-22s  %s\n", rows[i].label, label);
    }

    /* An index past the declared range is refused rather than clamped: a clamped index
     * would answer a question the caller did not ask. */
    {
        char label[32] = {0};
        const uint16_t too_far[2] = {9, 0};
        err = xpert_rule_decide("triage_rule", too_far, 2, label, (uint32_t)sizeof(label));
        printf("\nindex 9 past dim 0: %s\n", err == XPERT_OK ? "accepted" : "refused by xpert_rule_decide");
    }
    return 0;
}
