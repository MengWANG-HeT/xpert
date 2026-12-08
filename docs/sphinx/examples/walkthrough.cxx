// One dishwasher load, followed from its two observed fields to the label each engine
// returns, with every number on the page computed here.
//
// `docsexamples_gate.py` compares this program's stdout with `walkthrough.expected` and
// its `--csv` output with `walkthrough.csv`.  Both files are generated from here.
//
// The rule half is reached through `xpert_rule_decide`, the C entry point, not through a
// hand-written call to `DishwasherRulePack::evaluate`.  That distinction is the whole
// reason this page can exist: the C ABI dispatches by pack id over `RulePackList` and
// calls `input_case` / `evaluate` / `output_label` itself, so a transcript from it is a
// transcript of the shipped dispatch path.  `rule::RuleEngine<DishwasherRulePack>` is NOT
// reachable -- the pack declares no `parse` -- and step 7 measures that instead of
// asserting it.
//
// Nothing here includes a translation unit from `src/`: the gate compiles those alongside
// this program, and including one as well would define its symbols twice.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

#include "xpert/api/xpert_api.h"
#include "xpert/core/observation.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/engine/bayes/update.hpp"
#include "xpert/examples/dishwasher.hpp"
#include "xpert/pack/conformance.hpp"
#include "xpert/pack/domain_list.hpp"

namespace b = xpert::bayes;
namespace ex = xpert::examples::dishwasher;
using RulePack = ex::DishwasherRulePack;
using BayesPack = ex::DishwasherBayesPack;

namespace {

const char* const kDimNames[] = {"ware", "soil"};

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

/// Indices of the load this page follows, in `input_dim_sizes()` order.  `Steel` is the
/// fourth `Ware` and `Heavy` the third `Soil`, and nothing in the type system ties those
/// positions to the vocabulary strings the Bayesian side reads -- the program prints both
/// spellings beside each other so a reorder would be visible rather than silent.
constexpr std::size_t kWareIndex = 3; // Steel
constexpr std::size_t kSoilIndex = 2; // Heavy

/// Observations arrive wrapped (`{"available":1,"value":...}`).  A feedback selection is
/// the bare value.  The two shapes are not interchangeable, and this is the only place
/// either one is built.
b::Json jstr(const std::string& s) {
    b::Json j;
    j.kind = b::Json::Kind::Str;
    j.as_str = s;
    return j;
}

b::Json jint(long long v) {
    b::Json j;
    j.kind = b::Json::Kind::Int;
    j.as_int = v;
    return j;
}

b::Json jobj() {
    b::Json j;
    j.kind = b::Json::Kind::Object;
    return j;
}

b::Json wrapped(const std::string& v) {
    b::Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(v);
    return j;
}

/// The observation for the one load, built from the model's own vocabulary.
b::Json load_observation(const b::Model& model) {
    const b::Json& vocab = model.shared.at("vocabularies");
    b::Json observed = jobj();
    observed.obj["ware"] = wrapped(vocab.at("ware").at(kWareIndex).get_string());
    observed.obj["soil"] = wrapped(vocab.at("soil").at(kSoilIndex).get_string());
    return observed;
}

/// The label `infer` returns for the target attribute, or "<none>" if it refused.
std::string label_of(const b::Model& model, const b::Json& observed) {
    const auto rec = b::infer(model, observed);
    if (!rec.has_value()) {
        return "<none>";
    }
    const std::string& target = model.topology_order.front();
    const b::Json& v = rec.value().values.at(target);
    if (v.is_null()) {
        return "<none>";
    }
    return v.get_string();
}

/// One feedback selecting the programme the model did not choose.
xpert_err_t teach(b::Model& model, const b::Json& observed, const std::string& selection) {
    b::BayesFeedback fb;
    fb.observed = observed;
    fb.selections = jobj();
    fb.selections.obj[model.topology_order.front()] = jstr(selection);
    return b::apply_feedback(model, fb);
}

/// `parse` is the hook `rule::RuleEngine::decide` calls first and the one no F2 pack
/// declares.  `write_decision` is the second, and it is present exactly where `parse` is.
/// Probing `parse` therefore separates the single engine-drivable pack from the nine --
/// `is_rule_pack_v` does not, because it asks only about five member type names.
template <typename Pack, typename = void> struct DeclaresParse : std::false_type {};

template <typename Pack>
struct DeclaresParse<Pack, std::void_t<decltype(Pack::parse(std::declval<const xpert::Observation&>()))>>
    : std::true_type {};

/// The ten registered rule packs that declare `parse`, and how many of those domains also
/// register a Bayesian pack under the `<domain>_bayes` naming `domain.json` declares.
struct EngineCoverage {
    std::size_t with_parse = 0;
    std::size_t with_parse_and_bayes = 0;
    std::string who;
};

EngineCoverage engine_coverage() {
    EngineCoverage out;
    xpert::for_each_type(xpert::RulePackList{}, [&out](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        if constexpr (DeclaresParse<Pack>::value) {
            const std::string id(Pack::manifest().id);
            out.with_parse += 1;
            out.who = id;
            const std::string base =
                id.size() > 5 && id.compare(id.size() - 5, 5, "_rule") == 0 ? id.substr(0, id.size() - 5) : id;
            if (xpert::find_bayes_manifest(base + "_bayes").has_value()) {
                out.with_parse_and_bayes += 1;
            }
        }
    });
    return out;
}

/// The programme the C ABI returns for one pair of indices, or "<refused>".
std::string c_abi_label(const char* pack_id, std::uint16_t d0, std::uint16_t d1) {
    const std::uint16_t indices[2] = {d0, d1};
    char label[64] = {};
    const xpert_err_t err = xpert_rule_decide(pack_id, indices, 2, label, sizeof(label));
    if (err != XPERT_OK) {
        return "<refused>";
    }
    return std::string(label);
}

/// Every cell of the model after the same single feedback step 6 performs.  Rebuilt here
/// rather than reused so `--csv` is true on its own: a caller who reads only the table
/// cannot be shown a state the program computed once and forgot.
int emit_csv() {
    b::Model model = BayesPack::make_uniform_model();
    const b::Json observed = load_observation(model);
    // The same feedback step 6 performs, rebuilt from the same C entry point: `--csv` has to
    // be true on its own, so a reader who opens only the table is not shown a state the
    // program computed once and forgot.
    const std::string taught = c_abi_label("dishwasher_rule", static_cast<std::uint16_t>(kWareIndex),
                                           static_cast<std::uint16_t>(kSoilIndex));
    if (taught == "<refused>" || teach(model, observed, taught) != XPERT_OK) {
        fprintf(stderr, "walkthrough: feedback refused\n");
        return 2;
    }

    const auto dims = RulePack::input_dim_sizes();
    printf("# xpert decision table v1\n# domain=walkthrough\n# dims=");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        printf("%s%s:%zu", d == 0 ? "" : ",", kDimNames[d], dims[d]);
    }
    printf("\n");
    const b::Json& vocab = model.shared.at("vocabularies");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        const b::Json& v = vocab.at(kDimNames[d]);
        if (v.size() != dims[d]) {
            fprintf(stderr, "walkthrough: vocabulary '%s' has %zu values, the pack declares %zu\n", kDimNames[d],
                    v.size(), dims[d]);
            return 2;
        }
        printf("# values=%s:", kDimNames[d]);
        for (std::size_t i = 0; i < v.size(); ++i) {
            printf("%s%s", i == 0 ? "" : "|", v.at(i).get_string().c_str());
        }
        printf("\n");
    }
    // The label list is the target's own support, read out of the model rather than retyped:
    // it is also the colour key the figure uses, so a renamed programme would move both.
    const b::Json& categories = model.attributes.at(model.topology_order.front()).support.at("categories");
    printf("# labels=");
    for (std::size_t i = 0; i < categories.size(); ++i) {
        printf("%s%s", i == 0 ? "" : "|", categories.at(i).get_string().c_str());
    }
    printf("\ncase,d0,d1,label\n");
    for (std::size_t i = 0; i < RulePack::input_case_count(); ++i) {
        const std::size_t d0 = i % dims[0];
        const std::size_t d1 = (i / dims[0]) % dims[1];
        b::Json cell = jobj();
        cell.obj["ware"] = wrapped(vocab.at("ware").at(d0).get_string());
        cell.obj["soil"] = wrapped(vocab.at("soil").at(d1).get_string());
        printf("%zu,%zu,%zu,%s\n", i, d0, d1, label_of(model, cell).c_str());
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    const auto dims = RulePack::input_dim_sizes();
    b::Model model = BayesPack::make_uniform_model();
    const b::Json observed = load_observation(model);
    const b::Json& vocab = model.shared.at("vocabularies");
    const std::string target = model.topology_order.front();

    const std::string ware_name = vocab.at("ware").at(kWareIndex).get_string();
    const std::string soil_name = vocab.at("soil").at(kSoilIndex).get_string();
    printf("walkthrough: one dishwasher load, ware=%s soil=%s\n", ware_name.c_str(), soil_name.c_str());

    // [rule]
    // 1 -- the load names two observed fields.
    std::size_t named = 0;
    for (const auto& kv : observed.obj) {
        if (!kv.first.empty()) {
            named += 1;
        }
    }
    printf("step 1  observation  %zu field(s) named: ware=%s soil=%s\n", named, ware_name.c_str(),
           soil_name.c_str());

    // 2 -- the pair is one cell of a grid, and the grid is a product, not a literal.
    printf("step 2  case count   %zu case(s) = ", RulePack::input_case_count());
    for (std::size_t d = 0; d < dims.size(); ++d) {
        printf("%s%zu", d == 0 ? "" : " x ", dims[d]);
    }
    printf("\n");

    // 3 -- the rule path: shape first, then the label, both through the shipped dispatch.
    // `xpert_rule_shape` is what makes the index below interpretable, and its dimension
    // order is the one `xpert_rule_decide` takes.
    std::uint32_t shape[8] = {};
    std::uint32_t shape_dims = 0;
    const xpert_err_t shape_err = xpert_rule_shape("dishwasher_rule", shape, 8, &shape_dims);
    printf("step 3  rule path    xpert_rule_shape -> %s dims=%u", err_name(shape_err), shape_dims);
    for (std::uint32_t d = 0; d < shape_dims; ++d) {
        printf(" [%u]=%u", d, shape[d]);
    }
    std::size_t linear = 0;
    std::size_t stride = 1;
    for (std::uint32_t d = 0; d < shape_dims; ++d) {
        const std::size_t want = (d == 0) ? kWareIndex : kSoilIndex;
        linear += want * stride;
        stride *= shape[d];
    }
    const std::string rule_label = c_abi_label("dishwasher_rule", static_cast<std::uint16_t>(kWareIndex),
                                              static_cast<std::uint16_t>(kSoilIndex));
    printf("\n        {%zu,%zu} is case %zu because dimension 0 varies fastest\n", kWareIndex, kSoilIndex, linear);
    printf("        xpert_rule_decide(\"dishwasher_rule\", {%zu,%zu}) -> %s\n", kWareIndex, kSoilIndex,
           rule_label.c_str());

    // [/rule]

    // 4 -- and the table that answered it was actually enumerated by the conformance check.
    const xpert::ConformanceReport report = xpert::check_rule_pack<RulePack>();
    printf("step 4  conformance  %zu failure(s), %zu skipped, fidelity=%s\n", report.failures.size(),
           report.skipped.size(),
           RulePack::manifest().fidelity == xpert::Fidelity::Skeleton ? "Skeleton" : "Frozen");

    // 5 -- the Bayesian half knows four programmes and nothing else yet.
    const b::Json& support = model.attributes.at(target).support;
    const b::Json& categories = support.at("categories");
    printf("step 5  prior        target=%s, %zu categories:", target.c_str(), categories.size());
    const auto before = b::infer(model, observed);
    if (!before.has_value()) {
        printf(" inference refused\n");
        return 2;
    }
    const b::Json& probs = before.value().dists.at(target).at("probs");
    for (std::size_t i = 0; i < categories.size(); ++i) {
        printf(" %s=%.2f", categories.at(i).get_string().c_str(), probs.at(i).get_float());
    }
    printf("\n        this load before any feedback -> %s\n", label_of(model, observed).c_str());

    // 6 -- one feedback, and the cell it lands in is the only one that moves.
    const std::string taught = rule_label == "<refused>" ? std::string(categories.at(0).get_string()) : rule_label;
    const xpert_err_t err = teach(model, observed, taught);
    printf("step 6  one feedback selecting %s -> %s\n", taught.c_str(), err_name(err));
    std::size_t on_cell = 0;
    std::size_t elsewhere = 0;
    for (std::size_t i = 0; i < RulePack::input_case_count(); ++i) {
        const std::size_t d0 = i % dims[0];
        const std::size_t d1 = (i / dims[0]) % dims[1];
        b::Json cell = jobj();
        cell.obj["ware"] = wrapped(vocab.at("ware").at(d0).get_string());
        cell.obj["soil"] = wrapped(vocab.at("soil").at(d1).get_string());
        if (d0 == kWareIndex && d1 == kSoilIndex) {
            on_cell += 1;
            printf("        this load after the feedback -> %s\n", label_of(model, cell).c_str());
        } else if (label_of(model, cell) == taught) {
            elsewhere += 1;
        }
    }
    printf("        %zu of the other %zu cell(s) moved to %s\n", elsewhere, RulePack::input_case_count() - 1,
           taught.c_str());
    printf("        cells still on the first declared programme: %zu of %zu\n",
           RulePack::input_case_count() - elsewhere - on_cell, RulePack::input_case_count());

    // [coverage]
    // 7 -- the sentence this page cannot avoid: how many domains both engines reach.
    const EngineCoverage coverage = engine_coverage();
    printf("step 7  both engines %zu pack(s) declare parse (%s); of those, %zu register a Bayes pack\n",
           coverage.with_parse, coverage.who.c_str(), coverage.with_parse_and_bayes);
    printf("        is_rule_pack_v<DishwasherRulePack> = %d, and the engine still cannot drive it\n",
           xpert::is_rule_pack_v<RulePack> ? 1 : 0);
    // [/coverage]
    return 0;
}
