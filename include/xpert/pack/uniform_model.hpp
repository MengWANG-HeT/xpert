#pragma once

/**
 * @brief F2 均匀先验模型的构建助手（代码共用，数据每域自持）。
 *
 * 每个 F2 域自己声明 schema 与取值顺序（域自治，D-26/G17）；这里只提供「把声明变成
 * `bayes::Model`」的那段代码，避免 9 份复制粘贴，也避免把某个域的取值写进共享层。
 *
 * 两条不变量写在这里，因为它们是 `infer` 的冻结契约而不是域的偏好：
 *  - `support` 的第 0 项就是回退答案（argmax 平局取最小索引），所以调用方必须把
 *    **最保守的取值排在第一个**，助手会写 `conservative_index: 0` 把这件事记录在
 *    决定答案的那份数据里（A2）。
 *  - `alpha` = `base_prior` 全等 ⇒ 空 cell ⇒ 回退 `m0_alpha`（也全等）⇒ 均匀分布。
 *    F2 域没有训练数据，这是**唯一**诚实的先验。
 *
 * @since 0.1
 */

#include <initializer_list>
#include <string>

#include "xpert/engine/bayes/json.hpp"
#include "xpert/engine/bayes/model.hpp"

namespace xpert::pack {

namespace detail {

inline bayes::Json json_str(const char* s) {
    bayes::Json j;
    j.kind = bayes::Json::Kind::Str;
    j.as_str = s;
    return j;
}

inline bayes::Json json_num(double v) {
    bayes::Json j;
    j.kind = bayes::Json::Kind::Float;
    j.as_float = v;
    return j;
}

} // namespace detail

/** 均匀先验模型构建器：一次声明一个属性，`finish()` 交出可推理的 Model。 */
class UniformModelBuilder {
  public:
    /** `schema_version` 进模型头，供 load/serialize 校验。 */
    explicit UniformModelBuilder(const char* schema_version) {
        model_.schema_version = schema_version;
        model_.model_version = schema_version;
        model_.shared.kind = bayes::Json::Kind::Object;
    }

    /** 追加一个 categorical 目标；**第一个取值必须是保守值**。 */
    UniformModelBuilder& add_categorical(const char* target, std::initializer_list<const char*> values) {
        bayes::Json support;
        support.kind = bayes::Json::Kind::Object;
        bayes::Json categories;
        categories.kind = bayes::Json::Kind::Array;
        for (const char* v : values) {
            categories.arr.push_back(detail::json_str(v));
        }
        support.obj["categories"] = categories;
        return add(target, "global_categorical", support, static_cast<std::int64_t>(values.size()));
    }

    /** 追加一个 binned 目标（升序边界）；索引 0 = 最低档，须为保守档。 */
    UniformModelBuilder& add_binned(const char* target, std::initializer_list<double> edges) {
        bayes::Json support;
        support.kind = bayes::Json::Kind::Object;
        bayes::Json be;
        be.kind = bayes::Json::Kind::Array;
        for (double e : edges) {
            be.arr.push_back(detail::json_num(e));
        }
        support.obj["bin_edges"] = be;
        return add(target, "global_binned", support, static_cast<std::int64_t>(edges.size()) - 1);
    }

    [[nodiscard]] bayes::Model finish() const { return model_; }

  private:
    UniformModelBuilder& add(const char* target, const char* kind, const bayes::Json& support, std::int64_t k) {
        bayes::Attribute a;
        a.target_attribute = target;
        a.model_kind = kind;
        a.support.kind = bayes::Json::Kind::Object;
        if (support.contains("categories")) {
            a.support.obj["categories"] = support.at("categories");
        }
        if (support.contains("bin_edges")) {
            a.support.obj["bin_edges"] = support.at("bin_edges");
        }
        bayes::Json ci;
        ci.kind = bayes::Json::Kind::Int;
        ci.as_int = 0;
        a.support.obj["conservative_index"] = ci;

        a.condition_schema.kind = bayes::Json::Kind::Array;
        a.gate = bayes::Json::null();
        a.constraints = bayes::Json::null();

        bayes::Array alpha;
        alpha.dtype = "float32";
        alpha.shape = {1, k};
        alpha.f32.assign(static_cast<std::size_t>(k), kBasePrior);
        a.arrays["alpha"] = alpha;

        bayes::Array m0;
        m0.dtype = "float32";
        m0.shape = {k};
        m0.f32.assign(static_cast<std::size_t>(k), kBasePrior);
        a.arrays["m0_alpha"] = m0;

        model_.topology_order.emplace_back(target);
        model_.attributes[target] = a;
        return *this;
    }

    /** 对称先验常数：F2 域没有任何计数，所有取值等概率。 */
    static constexpr float kBasePrior = 1.0f;

    bayes::Model model_;
};

} // namespace xpert::pack
