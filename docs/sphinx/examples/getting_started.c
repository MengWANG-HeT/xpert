#include <stdio.h>
#include "xpert/api/xpert_api.h"
#include "xpert/examples/washing_machine/washing_api.h"

int main(void) {
    xpert_washing_request_t request = {0};
    request.item_count = 1;
    request.items[0].materials = 1u;       /* cotton */
    request.items[0].category = 0;         /* top */
    request.items[0].dry_weight_g = 1000.0f;
    request.items[0].soil_level = 0;       /* light */
    request.items[0].lint_giver = 1;       /* no */
    request.items[0].lint_taker = 1;       /* no */
    request.items[0].constructions = 1u;  /* ordinary */
    request.items[0].bulk_or_fill = 0;
    request.items[0].special_finish = 0u;
    request.items[0].stain_type = 1u;     /* no visible stain */
    request.color_strategy = 1;           /* mixed colours */
    request.color_group = -1;

    xpert_washing_result_t result = {0};
    int32_t err = xpert_washing_evaluate(&request, &result);
    if (err != XPERT_OK) {
        fprintf(stderr, "evaluation error: %s\n", xpert_err_str((xpert_err_t)err));
        return 1;
    }
    if (result.status != 0) {
        fprintf(stderr, "no recommendation: status=%d\n", (int)result.status);
        return 1;
    }
    printf("temperature=%d C, spin=%d rpm, duration=%d min\n",
           (int)result.temperature_c, (int)result.spin_rpm, (int)result.wash_duration_min);
    return 0;
}
