#pragma once

/**
 * @brief xpert C11 冻结 ABI 入口（版本探测 + 错误字符串）。
 *
 * C 消费者仍需链接 C++ 运行时（与 foc 一致）；本头文件只声明稳定 C 入口。
 *
 * @since 0.1
 */

#include "xpert/api/xpert_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 返回编译进库的 ABI 版本（== XPERT_ABI_VERSION）。 */
uint32_t xpert_abi_version(void);

/** 返回库版本字符串（静态字面量，如 "0.1.0"）。 */
const char *xpert_version_string(void);

/** 返回错误码对应的静态描述（E5）。 */
const char *xpert_err_str(xpert_err_t err);

/* ---- 贝叶斯引擎 C ABI（B4：load_model / infer / adapt / free） ---- */

/** 不透明贝叶斯模型句柄。 */
typedef struct xpert_bayes_model xpert_bayes_model_t;

/** 读 model.bin → 模型句柄；失败返回 NULL 并写入 *err。 */
xpert_bayes_model_t *xpert_bayes_load_model(const char *path, xpert_err_t *err);

/** 释放模型句柄。 */
void xpert_bayes_free(xpert_bayes_model_t *model);

/** 推理：request_json（观测条件）→ 推荐值 JSON；out_json 需预留 out_cap 字节。 */
xpert_err_t xpert_bayes_infer(xpert_bayes_model_t *model, const char *request_json, char *out_json, uint32_t out_cap);

/** 完整分布推理：request_json → 每属性完整输出域分布 JSON（target -> {"values","probs"}）。 */
xpert_err_t xpert_bayes_infer_full(xpert_bayes_model_t *model, const char *request_json, char *out_json,
                                   uint32_t out_cap);

/** 反馈更新：feedback_json 含 observed + selections。 */
xpert_err_t xpert_bayes_adapt(xpert_bayes_model_t *model, const char *feedback_json);

/** 导出当前后验 → model.bin 格式字节流（掉电保持）；out_buf 需预留 out_cap 字节。 */
xpert_err_t xpert_bayes_export(xpert_bayes_model_t *model, char *out_buf, uint32_t out_cap, uint32_t *out_len);

/** 从 model.bin 格式字节流恢复后验（掉电恢复）。 */
xpert_err_t xpert_bayes_import(xpert_bayes_model_t *model, const char *data, uint32_t data_len);

/* ---- 域包 manifest C ABI（合规页单一事实源，§7.5.5） ---- */

/** 序列化域包 manifest → JSON（out_json 需预留 out_cap 字节，含结尾 '\0'）。 */
xpert_err_t xpert_pack_manifest_json(const char *pack_id, char *out_json, uint32_t out_cap);

#ifdef __cplusplus
}
#endif
