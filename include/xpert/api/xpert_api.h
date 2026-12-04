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

/* ---- 通用规则决策 C ABI（19 个规则包共用一条入口） ---- */

/**
 * @brief 规则包维度数与名字：`dim_count` 个维度，`out_shape` 每维取值数。
 *
 * 调用方先用它读出形状，再把下标交给 `xpert_rule_decide`。没有这条入口时，
 * 洗衣机以外的域包只能从 C++ 模板调用，装了库的 C/Python 使用者无法用它们决策。
 *
 * @param pack_id   域包 id（如 "triage_rule"）
 * @param out_shape 长度 >= `shape_cap` 的数组，写入每维取值数
 * @param shape_cap 调用方给出的容量
 * @param out_dims  写入的实际维度数
 * @return XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_rule_shape(const char *pack_id, uint32_t *out_shape, uint32_t shape_cap, uint32_t *out_dims);

/**
 * @brief 按下标决策：`indices` 是每维取值下标（n 必须等于 shape 返回的维度数）。
 *
 * 维度顺序与 `xpert_rule_shape` 一致，且第 0 维变化最快 —— 与每个域包自己的
 * `input_case()` 约定相同。越界返回 XPERT_ERR_RANGE（不静默夹紧：一个被夹紧的下标
 * 会让调用方拿到另一个问题的答案）。
 *
 * @param pack_id   域包 id（"<domain>_rule"）
 * @param indices   每维取值下标
 * @param n         下标个数
 * @param out_label 输出标签缓冲（如 "immediate"），含结尾 '\0'
 * @param label_cap 缓冲容量
 * @return XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_rule_decide(const char *pack_id, const uint16_t *indices, uint16_t n, char *out_label,
                              uint32_t label_cap);

/**
 * @brief 取某个域包的均匀先验模型字节流（model.bin 格式）。
 *
 * F2 域的贝叶斯半边没有训练数据，模型是代码里生成的；没有这条入口时
 * `xpert_bayes_load_model`（只吃文件路径）永远拿不到它，于是这些包在 C ABI 上不可用。
 *
 * @param pack_id 域包 id（"<domain>_bayes"）
 * @param out_buf 输出缓冲；传入 NULL 且 buf_cap=0 时只写入所需长度
 * @param buf_cap 缓冲容量
 * @param out_len 写入实际字节数
 * @return XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_bayes_uniform_export(const char *pack_id, char *out_buf, uint32_t buf_cap, uint32_t *out_len);

/* ---- 域包 manifest C ABI（合规页单一事实源，§7.5.5） ---- */

/** 序列化域包 manifest → JSON（out_json 需预留 out_cap 字节，含结尾 '\0'）。 */
xpert_err_t xpert_pack_manifest_json(const char *pack_id, char *out_json, uint32_t out_cap);

#ifdef __cplusplus
}
#endif
