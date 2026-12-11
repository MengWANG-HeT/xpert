#pragma once

/**
 * @ingroup group_pack
 * @file uniform_model.hpp
 *
 * @brief [en] The uniform-prior model builder: declare dimensions, then one target per attribute.
 * @brief [zh] 均匀先验模型构建器：先声明条件维度，再逐个声明目标属性。
 * @warning [en] `cell_count()` multiplies the declared dimension sizes in a `std::int64_t` with no overflow check, so a long enough `add_condition` list makes that product undefined before `alpha` is allocated at all; the builder returns `*this` and has no status to report it with.
 * @warning [zh] `cell_count()` 在 `std::int64_t` 里累乘所声明的维度尺寸，没有溢出检查，所以 `add_condition` 列得足够长时，那个乘积在 `alpha` 分配之前就已经是未定义行为；而构建器返回 `*this`，没有任何状态可用来报告它。
 * @note [en] Every attribute it emits carries `m0_frozen = true`, `conservative_index = 0` and `alpha` starting at `1.0f` in every cell, so the uniform prior's frozen invariants are set by this builder rather than declared by the domain.
 * @note [zh] 它产出的每个属性都带 `m0_frozen = true`、`conservative_index = 0`，且 `alpha` 每个 cell 都从 `1.0f` 起算，所以均匀先验的冻结不变量由这个构建器落定，而不是由域自己声明。
 * @since 0.1.0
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

/**
 * @brief [en] The uniform-prior model builder: declare the conditioning dimensions, then each target attribute, and `finish()` hands over a `Model` that can be inferred with.
 * @brief [zh] 均匀先验模型构建器：先声明条件维度，再逐个声明目标属性，finish() 交出可推理的 Model。
 */
class UniformModelBuilder {
  public:
    /**
     * @brief [en] `schema_version` goes into the model header, which is what load and serialize check against.
     * @brief [zh] schema_version 写进模型头，供 load 与 serialize 校验。
     */
    explicit UniformModelBuilder(const char* schema_version) {
        model_.schema_version = schema_version;
        model_.model_version = schema_version;
        model_.shared.kind = bayes::Json::Kind::Object;
        bayes::Json vocabularies;
        vocabularies.kind = bayes::Json::Kind::Object;
        model_.shared.obj["vocabularies"] = vocabularies;
        bayes::Json binning;
        binning.kind = bayes::Json::Kind::Object;
        model_.shared.obj["condition_binning"] = binning;
    }

    /**
     * @brief [en] Declare a categorical conditioning dimension, which `infer` locates through its observed-field source.
     * @brief [zh] 声明一个 categorical 条件维度；推理侧按它的观测字段来源定位。
     */
    UniformModelBuilder& add_condition(const char* domain, const char* field,
                                       std::initializer_list<const char*> values) {
        bayes::Json list;
        list.kind = bayes::Json::Kind::Array;
        for (const char* v : values) {
            list.arr.push_back(detail::json_str(v));
        }
        model_.shared.obj["vocabularies"].obj[domain] = list;

        bayes::Json dim;
        dim.kind = bayes::Json::Kind::Object;
        // `name` is the key of the inference side's observation index: `infer` uses the dimension's
        // `name` to map an observed position back to a dimension. Without it both dimensions key on
        // the empty string and overwrite each other, so every inference reads the diagonal cell alone
        // -- learning writes to (i, j) while inference reads (i, i), and the model looks trainable
        // while its answer never moves.
        dim.obj["name"] = detail::json_str(field);
        dim.obj["kind"] = detail::json_str("observed");
        dim.obj["value_type"] = detail::json_str("categorical");
        dim.obj["domain"] = detail::json_str(domain);
        // The `observed_attributes.` prefix is part of the contract: `validate_request` recognises
        // that prefix and nothing else, and it is what separates an `observed` dimension from an
        // `upstream` one, which inference produces itself and which never comes from a request.
        bayes::Json source;
        source.kind = bayes::Json::Kind::Str;
        source.as_str = std::string("observed_attributes.") + field;
        dim.obj["source"] = source;
        // A missing observation has to be allowed: an uncalibrated example asks for "unknown input
        // means the safest output", and that path runs through "locating failed, so fall back to the
        // frozen m0_alpha". Leave `missing_rule` out and `validate_request` treats the dimension as
        // physically required and returns XPERT_ERR_FEEDBACK_RANGE at once -- the fallback never gets
        // to run, and the domain compiles while every partial observation is refused.
        dim.obj["missing_rule"] = detail::json_str("m0_fallback");

        dims_.push_back(dim);
        dim_sizes_.push_back(static_cast<std::int64_t>(values.size()));
        return *this;
    }

    /**
 * @brief [en] Append a categorical target. The first value must be the conservative one.
 * @brief [zh] 追加一个 categorical 目标；第一个取值必须是保守值。
 */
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

    /**
 * @brief [en] Append a binned target with ascending edges. Index 0 is the lowest band and has to be the conservative one.
 * @brief [zh] 追加一个 binned 目标，边界升序；索引 0 是最低档，必须是保守档。
 */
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
    /**
     * @brief [en] The total number of cells, which is 1 when there is no conditioning dimension -- the old behaviour, bit for bit.
     * @brief [zh] cell 总数；没有条件维度时是 1，与旧行为逐位兼容。
     */
    [[nodiscard]] std::int64_t cell_count() const {
        std::int64_t n = 1;
        for (auto s : dim_sizes_) {
            n *= s;
        }
        return n;
    }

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
        a.condition_schema.arr = dims_;
        a.gate = bayes::Json::null();
        a.constraints = bayes::Json::null();

        const std::int64_t cells = cell_count();
        const auto cell_count_sz = static_cast<std::size_t>(cells);
        const auto k_sz = static_cast<std::size_t>(k);

        bayes::Array alpha;
        alpha.dtype = "float32";
        alpha.shape = {cells, k};
        alpha.f32.assign(cell_count_sz * k_sz, kBasePrior);
        a.arrays["alpha"] = alpha;

        bayes::Array m0;
        m0.dtype = "float32";
        m0.shape = {k};
        m0.f32.assign(k_sz, kBasePrior);
        a.arrays["m0_alpha"] = m0;

        // The empty-cell fallback is where "unknown input means the safest output" lands. Marking it
        // frozen is what stops `adapt()` from learning "unknown input" into an answer that is not the
        // conservative one. The alpha[cell] a known observation lands on stays learnable, so the loop
        // is still visible.
        a.m0_frozen = true;

        model_.topology_order.emplace_back(target);
        model_.attributes[target] = a;
        return *this;
    }

    /**
 * @brief [en] The symmetric prior constant: an uncalibrated example has no counts at all, so every value is equally likely.
 * @brief [zh] 对称先验常数：未标定的示例没有任何计数，所有取值等概率。
 */
    static constexpr float kBasePrior = 1.0f;

    bayes::Model model_;
    std::vector<bayes::Json> dims_{};
    std::vector<std::int64_t> dim_sizes_{};
};

} // namespace xpert::pack
