/* 纯 C 消费者验证：C11 ABI 可被 C 主控链接使用（S-3/T-28）。 */

#include <stdio.h>
#include <string.h>

#include "xpert/api/xpert_api.h"
#include "xpert/examples/washing_machine/washing_api.h"

int main(void) {
    /* 版本 / 错误字符串 */
    if (xpert_abi_version() != XPERT_ABI_VERSION) {
        return 1;
    }
    if (xpert_version_string() == NULL) {
        return 2;
    }
    if (xpert_err_str(XPERT_ERR_ROLE) == NULL) {
        return 3;
    }

    /* 洗衣机规则引擎：棉 + 轻污 + 1000g → 日常洗 */
    xpert_washing_request_t req;
    memset(&req, 0, sizeof(req));
    req.item_count = 1;
    req.items[0].materials = 1u;        /* 棉 = bit 0 */
    req.items[0].category = 0;          /* 日常上衣 */
    req.items[0].dry_weight_g = 1000.0f;
    req.items[0].soil_level = 0;        /* 轻污 */
    req.items[0].lint_giver = 1;        /* 否 */
    req.items[0].lint_taker = 1;        /* 否 */
    req.items[0].constructions = 1u;    /* 普通无特殊外观 */
    req.items[0].bulk_or_fill = 0;      /* 无填充 */
    req.items[0].special_finish = 0u;
    req.items[0].stain_type = 1u;       /* 无可见特殊污渍 */
    req.color_strategy = 1;             /* 混色洗 */
    req.color_group = -1;

    xpert_washing_result_t out;
    if (xpert_washing_evaluate(&req, &out) != XPERT_OK) {
        return 4;
    }
    if (out.status != 0) {
        return 5;
    }
    if (out.program != 1) {
        return 6;
    }
    if (out.temperature_c != 30) {
        return 7;
    }
    if (out.spin_rpm != 1000) {
        return 8;
    }
    if (out.wash_duration_min != 51) {
        return 9;
    }
    if (out.rinse_count != 2) {
        return 10;
    }
    if (out.program_name == NULL || strcmp(out.program_name, "日常洗") != 0) {
        return 11;
    }

    printf("c_api_validation ok\n");
    return 0;
}
