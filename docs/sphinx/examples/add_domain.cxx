// What a declared-but-unregistered domain already satisfies, and what only the registry
// can make true.
//
// `docsexamples_gate.py` compares this program's stdout with `add_domain.expected` and its
// `--csv` output with `add_domain.csv`.  Both files are generated from here.
//
// The kettle domain below is declared exactly the way a contributor would declare one: a
// header-shaped pack with a decision table, a manifest, a uniform model and two hooks.  It
// is deliberately NOT added to `include/xpert/pack/domain_list.hpp`, because that is the
// file this page is about -- and because a teaching domain in the registry would be counted
// by `domain-list-derived` as a delivered domain.
//
// Six questions are asked of the new pack and of a delivered one, and every answer comes
// from a library entry point rather than from a re-reading of the contributor's own header:
//
//   conform          `xpert::check_rule_pack<Pack>()` -- the table is exhaustive, every
//                    label is reachable, every unknown input is conservative
//   infer            `bayes::infer(make_uniform_model(), {})` -- the model builds and
//                    answers with no observation at all
//   registry         `xpert::find_rule_manifest(id)` -- the id resolves over RulePackList
//   rule-abi         `xpert_rule_shape(id, ...)` -- the shipped C dispatch reaches it
//   bayes-registry   `xpert::find_bayes_manifest(base + "_bayes")`
//   bayes-abi        `xpert_bayes_uniform_export(id, ...)` -- the shipped C dispatch
//
// Nothing here includes a translation unit from `src/`: the gate compiles those alongside
// this program, and including one as well would define its symbols twice.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>

#include "xpert/api/xpert_api.h"
#include "xpert/core/decision.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/examples/dryer.hpp"
#include "xpert/pack/conformance.hpp"
#include "xpert/pack/domain_list.hpp"
#include "xpert/pack/uniform_model.hpp"

namespace {

// ---------------------------------------------------------------------------
// The new domain.  Two dimensions of three values each, one decision.
// ---------------------------------------------------------------------------

enum class Scale : std::uint8_t { Light, Heavy, Unknown };
enum class Water : std::uint8_t { Soft, Hard, Unknown };
enum class Cycle : std::uint8_t { Normal, Descale };

struct KettleRulePack {
    // The five member type names `is_rule_pack_v` looks for.  They carry no data: the real
    // declarations live in the enums above and in `manifest()`.
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    struct Input {
        Scale scale = Scale::Unknown;
        Water water = Water::Unknown;
    };
    using Output = Cycle;

    static Output evaluate(const Input& in) {
        if (in.scale == Scale::Unknown || in.water == Water::Unknown) {
            return Cycle::Normal; // the gentle cycle is the conservative answer here
        }
        return in.water == Water::Hard ? Cycle::Descale : Cycle::Normal;
    }

    static constexpr std::size_t kScaleCount = 3;
    static constexpr std::size_t kWaterCount = 3;

    static std::size_t input_case_count() { return kScaleCount * kWaterCount; }

    static Input input_case(std::size_t i) {
        Input in;
        in.scale = static_cast<Scale>(i % kScaleCount);
        in.water = static_cast<Water>((i / kScaleCount) % kWaterCount);
        return in;
    }

    static etl::span<const std::size_t> input_dim_sizes() {
        static const std::size_t dims[] = {kScaleCount, kWaterCount};
        return etl::span<const std::size_t>(dims);
    }

    static etl::span<const xpert::Name> output_labels() {
        static constexpr xpert::Name labels[] = {"normal", "descale"};
        return etl::span<const xpert::Name>(labels);
    }

    static xpert::Name output_label(const Output& o) { return o == Cycle::Descale ? "descale" : "normal"; }

    static bool input_is_unknown(const Input& in) {
        return in.scale == Scale::Unknown || in.water == Water::Unknown;
    }

    static bool is_conservative(const Output& o) { return o == Cycle::Normal; }

    static xpert::PackManifest manifest() {
        static constexpr xpert::ClaimDecl kClaims[] = {
            {"conservative fallback", "docs/sphinx/examples/add_domain.cxx",
                     "any dimension that is Unknown must fall back to normal"},
        };
        static constexpr xpert::SourceRef kSources[] = {
            {"docs-assumption", "model_knowledge", "kettle scale/water stand-in", "", "", "",
             "three water hardness bands and three scale bands", "low"},
        };
        xpert::PackManifest m;
        m.id = "kettle_rule";
        m.version = "0.1.0";
        m.safety_class = xpert::SafetyClass::ClassA;
        m.fidelity = xpert::Fidelity::Skeleton;
        m.validity = xpert::ModelValidity::Unverified;
        m.claims = etl::span<const xpert::ClaimDecl>(kClaims);
        m.sources = etl::span<const xpert::SourceRef>(kSources);
        return m;
    }
};

struct KettleBayesPack {
    struct Attributes {};
    struct ConditionSchema {};
    struct Support {};
    struct Gate {};
    struct Constraints {};
    struct TopologyOrder {};
    struct Shared {};

    static xpert::bayes::Model make_uniform_model() {
        return xpert::pack::UniformModelBuilder("kettle-uniform-v1")
            .add_condition("scale", "scale", {"light", "heavy", "unknown"})
            .add_condition("water", "water", {"soft", "hard", "unknown"})
            .add_categorical("cycle", {"normal", "descale"})
            .finish();
    }

    static xpert::PackManifest manifest() {
        xpert::PackManifest m;
        m.id = "kettle_bayes";
        m.version = "0.1.0";
        m.safety_class = xpert::SafetyClass::ClassA;
        m.fidelity = xpert::Fidelity::Skeleton;
        m.validity = xpert::ModelValidity::Unverified;
        m.claims = etl::span<const xpert::ClaimDecl>(KettleRulePack::manifest().claims);
        m.sources = etl::span<const xpert::SourceRef>(KettleRulePack::manifest().sources);
        return m;
    }
};

// ---------------------------------------------------------------------------
// The six questions, asked of any rule/Bayes pair.
// ---------------------------------------------------------------------------

/// The C ABI's own names, so a transcript says `XPERT_ERR_RANGE` where the header does
/// rather than an integer the reader has to look up.
const char* err_name(xpert_err_t e) {
    switch (e) {
    case XPERT_OK:
        return "XPERT_OK";
    case XPERT_ERR_NULL:
        return "XPERT_ERR_NULL";
    case XPERT_ERR_RANGE:
        return "XPERT_ERR_RANGE";
    case XPERT_ERR_STATE:
        return "XPERT_ERR_STATE";
    case XPERT_ERR_MODEL_SCHEMA:
        return "XPERT_ERR_MODEL_SCHEMA";
    case XPERT_ERR_MODEL_VERSION:
        return "XPERT_ERR_MODEL_VERSION";
    case XPERT_ERR_MODEL_SHAPE:
        return "XPERT_ERR_MODEL_SHAPE";
    case XPERT_ERR_STATE_VERSION:
        return "XPERT_ERR_STATE_VERSION";
    case XPERT_ERR_STATE_CORRUPT:
        return "XPERT_ERR_STATE_CORRUPT";
    case XPERT_ERR_FEEDBACK_INCONSISTENT:
        return "XPERT_ERR_FEEDBACK_INCONSISTENT";
    case XPERT_ERR_FEEDBACK_RANGE:
        return "XPERT_ERR_FEEDBACK_RANGE";
    default:
        return "XPERT_ERR_OTHER";
    }
}

// [surfaces]
const char* const kSurfaces[] = {"conform", "infer", "registry", "rule-abi", "bayes-registry", "bayes-abi"};
constexpr std::size_t kSurfaceCount = 6;

struct Answers {
    bool surface[kSurfaceCount] = {false, false, false, false, false, false};
};

/// `<domain>_bayes` is the naming `domain.json` declares and `domain_gate.py` derives the
/// domain from.  Stripping the engine suffix is how the page talks about a domain rather
/// than about a pack.
std::string base_of(const std::string& pack_id) {
    const std::string suffix("_rule");
    if (pack_id.size() > suffix.size() && pack_id.compare(pack_id.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return pack_id.substr(0, pack_id.size() - suffix.size());
    }
    return pack_id;
}

template <typename RulePack, typename BayesPack> Answers ask() {
    const std::string id(RulePack::manifest().id);
    Answers a;
    a.surface[0] = xpert::check_rule_pack<RulePack>().failures.empty();
    a.surface[1] = xpert::bayes::infer(BayesPack::make_uniform_model(), xpert::bayes::Json{}).has_value();
    a.surface[2] = xpert::find_rule_manifest(id).has_value();
    std::uint32_t shape[8] = {};
    std::uint32_t dims = 0;
    a.surface[3] = xpert_rule_shape(id.c_str(), shape, 8, &dims) == XPERT_OK;
    a.surface[4] = xpert::find_bayes_manifest(base_of(id) + "_bayes").has_value();
    std::uint32_t needed = 0;
    const std::string bayes_id = base_of(id) + "_bayes";
    a.surface[5] = xpert_bayes_uniform_export(bayes_id.c_str(), nullptr, 0, &needed) == XPERT_OK;
    return a;
}

// [/surfaces]

void report(const char* label, const Answers& a) {
    printf("        %s:", label);
    for (std::size_t s = 0; s < kSurfaceCount; ++s) {
        printf(" %s=%s", kSurfaces[s], a.surface[s] ? "yes" : "no");
    }
    printf("\n");
}

int emit_csv() {
    const Answers fresh = ask<KettleRulePack, KettleBayesPack>();
    const Answers shipped = ask<xpert::examples::dryer::DryerRulePack, xpert::examples::dryer::DryerBayesPack>();
    printf("# xpert decision table v1\n# domain=add_domain\n");
    printf("# dims=surface:%zu,pack:2\n", kSurfaceCount);
    printf("# values=surface:");
    for (std::size_t s = 0; s < kSurfaceCount; ++s) {
        printf("%s%s", s == 0 ? "" : "|", kSurfaces[s]);
    }
    printf("\n# values=pack:declared|registered\n");
    printf("# labels=yes|no\n");
    printf("case,d0,d1,label\n");
    for (std::size_t s = 0; s < kSurfaceCount; ++s) {
        printf("%zu,%zu,0,%s\n", s * 2, s, fresh.surface[s] ? "yes" : "no");
        printf("%zu,%zu,1,%s\n", s * 2 + 1, s, shipped.surface[s] ? "yes" : "no");
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    // The two packs are the same six questions over two answers: one declared in this
    // program and in no list, and one declared in a header and registered at the end of
    // `RulePackList` / `BayesPackList`.
    const Answers fresh = ask<KettleRulePack, KettleBayesPack>();
    const Answers shipped = ask<xpert::examples::dryer::DryerRulePack, xpert::examples::dryer::DryerBayesPack>();

    printf("add_domain: kettle_rule is declared in this program and in no list\n");
    printf("            dryer_rule is declared in a header and registered in domain_list.hpp\n");
    report("declared", fresh);
    report("registered", shipped);

    // The two ids the contributor's own header names are the two the registry does not know.
    printf("lookup  find_rule_manifest(\"kettle_rule\")=%s find_bayes_manifest(\"kettle_bayes\")=%s\n",
           xpert::find_rule_manifest("kettle_rule").has_value() ? "found" : "absent",
           xpert::find_bayes_manifest("kettle_bayes").has_value() ? "found" : "absent");
    printf("lookup  find_rule_manifest(\"dryer_rule\")=%s find_bayes_manifest(\"dryer_bayes\")=%s\n",
           xpert::find_rule_manifest("dryer_rule").has_value() ? "found" : "absent",
           xpert::find_bayes_manifest("dryer_bayes").has_value() ? "found" : "absent");

    // The model is not the problem.  This is the sentence the figure exists for: the
    // unregistered Bayesian half builds, infers and exports bytes on its own -- only the
    // by-id dispatch cannot reach it.
    const auto model = KettleBayesPack::make_uniform_model();
    const auto rec = xpert::bayes::infer(model, xpert::bayes::Json{});
    printf("model   kettle-uniform-v1 builds with %zu attribute(s); infer({}) -> %s\n", model.attributes.size(),
           rec.has_value() ? "answered" : "refused");
    std::uint32_t needed = 0;
    const xpert_err_t export_err = xpert_bayes_uniform_export("kettle_bayes", nullptr, 0, &needed);
    printf("export  xpert_bayes_uniform_export(\"kettle_bayes\") -> %s\n", err_name(export_err));
    return 0;
}
