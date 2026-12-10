#pragma once

/**
 * @ingroup group_api
 * @file xpert_api.h
 *
 * @brief [en] The C ABI: identity, engine handles, and the four entry points that take a pack id.
 * @brief [zh] C ABI：版本与错误码描述、引擎句柄，以及四个按 pack id 调用的入口。
 * @warning [en] Seven entry points write into a caller-supplied output buffer and only `xpert_bayes_uniform_export` can say how large it must be, by taking a null `out_buf`; the other six refuse a short one and never report the size that would have sufficed -- sharpest in `xpert_bayes_export`, whose `out_len` is filled only after the buffer already fits.
 * @warning [zh] 有七个入口往调用方给的输出缓冲区里写，而只有 `xpert_bayes_uniform_export` 能说出它需要多大——传入 `out_buf = NULL` 即可；其余六个缓冲不够时直接拒绝，却从不报告本该多大的尺寸。`xpert_bayes_export` 最典型：它的 `out_len` 要等缓冲区已经够大之后才写入。
 * @warning [en] `xpert_version_string` returns a literal written into the source, not a value derived from the release metadata, and no gate compares the two, so a release that bumps one and not the other ships a library reporting a version it is not.
 * @warning [zh] `xpert_version_string` 返回的是写死在源码里的字面量，而不是从发布元数据推导出来的值，也没有任何门禁比对两者，所以只改一边的发布会让库报告一个它并不是的版本。
 * @note [en] The declarations are C but the library behind them is C++, so a C caller still links the C++ runtime; `xpert_bayes_model_t` is an incomplete type here, and only `xpert_bayes_free` releases one.
 * @note [zh] 这些声明是 C，但它们背后的库是 C++，所以 C 调用方仍需链接 C++ 运行期；`xpert_bayes_model_t` 在本头文件里是不完整类型，只有 `xpert_bayes_free` 能释放它。
 * @since 0.1.0
 */

#include "xpert/api/xpert_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief [en] Returns the ABI version compiled into the library, equal to `XPERT_ABI_VERSION`.
 * @brief [zh] 返回编译进库的 ABI 版本（== XPERT_ABI_VERSION）。
 */
uint32_t xpert_abi_version(void);

/**
 * @brief [en] Returns the library version string: a static literal, for example "0.1.0".
 * @brief [zh] 返回库版本字符串（静态字面量，如 "0.1.0"）。
 */
const char *xpert_version_string(void);

/**
 * @brief [en] Returns the static description of an error code; a value the library does not declare answers "unknown error".
 * @brief [zh] 返回错误码的静态描述；未声明的值得到 "unknown error"。
 */
const char *xpert_err_str(xpert_err_t err);

/* ---- Bayesian engine C ABI: load_model / infer / adapt / free ---- */

/**
 * @brief [en] An opaque Bayesian model handle.
 * @brief [zh] 不透明贝叶斯模型句柄。
 */
typedef struct xpert_bayes_model xpert_bayes_model_t;

/**
 * @brief [en] Reads model.bin into a model handle; on failure returns NULL and writes `*err`.
 * @brief [zh] 读 model.bin → 模型句柄；失败返回 NULL 并写入 *err。
 */
xpert_bayes_model_t *xpert_bayes_load_model(const char *path, xpert_err_t *err);

/**
 * @brief [en] Releases a model handle.
 * @brief [zh] 释放模型句柄。
 */
void xpert_bayes_free(xpert_bayes_model_t *model);

/**
 * @brief [en] Inference: `request_json` carries the observation and the recommendation comes back as JSON.
 * @brief [zh] 推理：request_json（观测条件）→ 推荐值 JSON；out_json 需预留 out_cap 字节。
 *
 * @note [en] `out_json` must have room for `out_cap` bytes, terminator included, and the call does not report the size it would have needed.
 * @note [zh] `out_json` 需预留 `out_cap` 字节（含结尾），而本次调用不会报告它本该需要多大。
 */
xpert_err_t xpert_bayes_infer(xpert_bayes_model_t *model, const char *request_json, char *out_json, uint32_t out_cap);

/**
 * @brief [en] Inference with the distribution: `request_json` in, one JSON per target attribute out.
 * @brief [zh] 完整分布推理：request_json → 每属性完整输出域分布 JSON（target -> {"values","probs"}）。
 *
 * @note [en] Each attribute is written as `{"values": [...], "probs": [...]}`, which is what a caller needs to show why the recommendation won.
 * @note [zh] 每个属性写成 `{"values": [...], "probs": [...]}`，调用方要解释推荐为什么胜出，靠的就是这份分布。
 */
xpert_err_t xpert_bayes_infer_full(xpert_bayes_model_t *model, const char *request_json, char *out_json,
                                   uint32_t out_cap);

/**
 * @brief [en] Applies feedback: `feedback_json` carries `observed` and `selections`.
 * @brief [zh] 反馈更新：feedback_json 含 observed + selections。
 */
xpert_err_t xpert_bayes_adapt(xpert_bayes_model_t *model, const char *feedback_json);

/**
 * @brief [en] Exports the current posterior as a model.bin-format byte stream, so it survives a power cut.
 * @brief [zh] 导出当前后验 → model.bin 格式字节流（掉电保持）；out_buf 需预留 out_cap 字节。
 */
xpert_err_t xpert_bayes_export(xpert_bayes_model_t *model, char *out_buf, uint32_t out_cap, uint32_t *out_len);

/**
 * @brief [en] Restores the posterior from a model.bin-format byte stream, as written by `xpert_bayes_export`.
 * @brief [zh] 从 model.bin 格式字节流恢复后验（掉电恢复）。
 */
xpert_err_t xpert_bayes_import(xpert_bayes_model_t *model, const char *data, uint32_t data_len);

/* ---- Generic rule-decision C ABI: one entry point shared by the rule packs ---- */

/**
 * @brief [en] A rule pack's dimensions and their sizes: `out_dims` dimensions, each with `out_shape[i]` values.
 * @brief [zh] 规则包维度数与名字：`dim_count` 个维度，`out_shape` 每维取值数。
 *
 * @note [en] A caller reads the shape first and then hands indices to `xpert_rule_decide`. Without this entry point the domains other than the washing machine could only be driven from the C++ template, so a C or Python caller held a library it could not decide with.
 * @note [zh] 调用方先用它读出形状，再把下标交给 `xpert_rule_decide`。没有这条入口时，洗衣机以外的域包只能从 C++ 模板调用，装了库的 C/Python 使用者无法用它们决策。
 *
 * @param pack_id [en] domain pack id (for example "triage_rule")
 * @param pack_id [zh] 域包 id（如 "triage_rule"）
 * @param out_shape [en] an array of at least `shape_cap` entries, written with the size of each dimension
 * @param out_shape [zh] 长度 >= `shape_cap` 的数组，写入每维取值数
 * @param shape_cap [en] the capacity the caller supplies
 * @param shape_cap [zh] 调用方给出的容量
 * @param out_dims [en] the number of dimensions actually written
 * @param out_dims [zh] 写入的实际维度数
 * @return [en] XPERT_OK, XPERT_ERR_NULL, or XPERT_ERR_RANGE for an unknown pack id or a buffer too small
 * @return [zh] XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_rule_shape(const char *pack_id, uint32_t *out_shape, uint32_t shape_cap, uint32_t *out_dims);

/**
 * @brief [en] Decides by index: `indices` holds one value index per dimension, and `n` must equal the dimension count `xpert_rule_shape` reported.
 * @brief [zh] 按下标决策：`indices` 是每维取值下标（n 必须等于 shape 返回的维度数）。
 *
 * @note [en] The dimension order is the one `xpert_rule_shape` reports, with dimension 0 changing fastest, which is the order every pack's own `input_case()` walks. An index out of range answers XPERT_ERR_RANGE rather than clamping: a clamped index hands the caller the answer to a question that was never asked.
 * @note [zh] 维度顺序与 `xpert_rule_shape` 一致，且第 0 维变化最快 —— 与每个域包自己的 `input_case()` 约定相同。越界返回 XPERT_ERR_RANGE（不静默夹紧：一个被夹紧的下标会让调用方拿到另一个问题的答案）。
 *
 * @param pack_id [en] domain pack id, of the form "<domain>_rule"
 * @param pack_id [zh] 域包 id（"<domain>_rule"）
 * @param indices [en] one value index per dimension
 * @param indices [zh] 每维取值下标
 * @param n [en] the number of indices
 * @param n [zh] 下标个数
 * @param out_label [en] the label buffer (for example "immediate"), terminator included
 * @param out_label [zh] 输出标签缓冲（如 "immediate"），含结尾 '\0'
 * @param label_cap [en] the capacity of that buffer
 * @param label_cap [zh] 缓冲容量
 * @return [en] XPERT_OK, XPERT_ERR_NULL, or XPERT_ERR_RANGE for an unknown pack id or a buffer too small
 * @return [zh] XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_rule_decide(const char *pack_id, const uint16_t *indices, uint16_t n, char *out_label,
                              uint32_t label_cap);

/**
 * @brief [en] The uniform-prior model of a domain pack, as a model.bin-format byte stream.
 * @brief [zh] 取某个域包的均匀先验模型字节流（model.bin 格式）。
 *
 * @note [en] An uncalibrated example has no training data, so its Bayesian half is generated in code. Without this entry point `xpert_bayes_load_model`, which only reads a file path, could never reach it, and those packs were unusable through the C ABI.
 * @note [zh] 未标定的示例里，贝叶斯这一半没有训练数据，模型是代码里生成的；没有这条入口时 `xpert_bayes_load_model`（只吃文件路径）永远拿不到它，于是这些包在 C ABI 上不可用。
 *
 * @param pack_id [en] domain pack id, of the form "<domain>_bayes"
 * @param pack_id [zh] 域包 id（"<domain>_bayes"）
 * @param out_buf [en] the output buffer; pass NULL with `buf_cap` 0 to write only the required length
 * @param out_buf [zh] 输出缓冲；传入 NULL 且 buf_cap=0 时只写入所需长度
 * @param buf_cap [en] the capacity of that buffer
 * @param buf_cap [zh] 缓冲容量
 * @param out_len [en] the number of bytes written
 * @param out_len [zh] 写入实际字节数
 * @return [en] XPERT_OK, XPERT_ERR_NULL, or XPERT_ERR_RANGE for an unknown pack id or a buffer too small
 * @return [zh] XPERT_OK / XPERT_ERR_NULL / XPERT_ERR_RANGE（未知 pack id 或缓冲不足）
 */
xpert_err_t xpert_bayes_uniform_export(const char *pack_id, char *out_buf, uint32_t buf_cap, uint32_t *out_len);

/* ---- Domain pack manifest C ABI: the single source the compliance pages mirror ---- */

/**
 * @brief [en] Serializes a domain pack's manifest to JSON; `out_json` must have room for `out_cap` bytes including the terminator.
 * @brief [zh] 序列化域包 manifest → JSON（out_json 需预留 out_cap 字节，含结尾 '\0'）。
 */
xpert_err_t xpert_pack_manifest_json(const char *pack_id, char *out_json, uint32_t out_cap);

#ifdef __cplusplus
}
#endif
