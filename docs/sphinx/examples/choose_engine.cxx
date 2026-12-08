// The same twenty dishwasher cells decided by both engines, printed for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `choose_engine.expected` and
// its `--csv` output with `choose_engine.csv`.  Both files are generated from here.
//
// The comparison is only meaningful because both halves are the *same* domain declaration:
// `DishwasherRulePack` and `DishwasherBayesPack` live in one header and list the four
// programmes in the same order.  Two programs, one per engine, would let one side drift --
// an enum reordered on the left and the comparison would still print a table.
//
// Nothing here makes the Bayesian half knowledgeable.  `make_uniform_model()` gives every
// cell the same counts, and `argmax` breaks a tie at the lowest index, so the Bayesian column
// is `glass40` twenty times.  That is the point the page makes with it: a model with no
// evidence is not a second opinion, and the only honest prior for a domain nobody measured.
#include <cstddef>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "xpert/core/decision.hpp"
#include "xpert/engine/bayes/infer.hpp"
#include "xpert/examples/dishwasher.hpp"

namespace b = xpert::bayes;
namespace ex = xpert::examples::dishwasher;
using Pack = ex::DishwasherRulePack;
using b::Json;

static const char* const kDimNames[] = {"ware", "soil"};

/// Observations arrive wrapped (`{"available":1,"value":...}`); a feedback selection is the
/// bare value.  The two shapes are not interchangeable and this is the only place either is
/// built, so a wrapped string cannot be passed where the engine expects a category.
static Json jstr(const std::string& s) {
    Json j;
    j.kind = Json::Kind::Str;
    j.as_str = s;
    return j;
}
static Json jint(long long v) {
    Json j;
    j.kind = Json::Kind::Int;
    j.as_int = v;
    return j;
}
static Json jobj() {
    Json j;
    j.kind = Json::Kind::Object;
    return j;
}
static Json wrapped(const std::string& v) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(v);
    return j;
}

/// One row of the comparison: the two labels for one cell, and nothing else.  Indices `d0`
/// and `d1` are positions in `input_dim_sizes()`, which is also the order the CSV columns use.
struct Row {
    std::size_t index = 0;
    std::size_t d0 = 0;
    std::size_t d1 = 0;
    std::string rule;
    std::string bayes;
};

/// Decide every declared case with both engines.  The Bayesian observation is built from the
/// model's own vocabulary, indexed by the rule pack's own dimension index -- the coupling
/// `check_unknown_last()` in `dishwasher.cxx` guards, because nothing in the type system ties
/// a `Ware` enumerator to a vocabulary string.
static std::map<std::string, std::size_t> histogram(const std::vector<Row>& rows, bool rule_side) {
    std::map<std::string, std::size_t> hist;
    for (const auto& row : rows) {
        hist[rule_side ? row.rule : row.bayes] += 1;
    }
    return hist;
}

static std::size_t count_matching(const std::vector<Row>& rows) {
    std::size_t same = 0;
    for (const auto& row : rows) {
        same += (row.rule == row.bayes) ? 1 : 0;
    }
    return same;
}

static int emit_csv() {
    const auto model = ex::DishwasherBayesPack::make_uniform_model();
    const auto dims = Pack::input_dim_sizes();
    printf("# xpert decision table v1\n# domain=choose_engine\n# dims=");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        printf("%s%s:%zu", d == 0 ? "" : ",", kDimNames[d], dims[d]);
    }
    printf("\n");
    const Json& vocab = model.shared.at("vocabularies");
    for (std::size_t d = 0; d < dims.size(); ++d) {
        const Json& v = vocab.at(kDimNames[d]);
        if (v.size() != dims[d]) {
            fprintf(stderr, "%s: vocabulary '%s' has %zu values, the pack declares %zu\n", "choose_engine",
                    kDimNames[d], v.size(), dims[d]);
            return 2;
        }
        printf("# values=%s:", kDimNames[d]);
        for (std::size_t i = 0; i < v.size(); ++i) {
            printf("%s%s", i == 0 ? "" : "|", v.at(i).get_string().c_str());
        }
        printf("\n");
    }
    printf("# labels=same|differs\n");
    printf("case,d0,d1,label\n");
    // The verdict is recomputed here rather than kept from the run above: `--csv` has to be
    // true on its own, so a caller that only reads the table cannot be shown a verdict the
    // program computed once and forgot.
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        const auto dims_again = Pack::input_dim_sizes();
        const std::size_t d0 = i % dims_again[0];
        const std::size_t d1 = (i / dims_again[0]) % dims_again[1];
        const auto rule_label = Pack::output_label(Pack::evaluate(Pack::input_case(i)));
        Json observed = jobj();
        observed.obj["ware"] = wrapped(vocab.at("ware").at(d0).get_string());
        observed.obj["soil"] = wrapped(vocab.at("soil").at(d1).get_string());
        const auto rec = b::infer(model, observed);
        if (!rec.has_value()) {
            fprintf(stderr, "choose_engine: case %zu failed to infer\n", i);
            return 2;
        }
        const std::string bayes_label = rec.value().values.at(model.topology_order.front()).get_string();
        const bool same = std::string(rule_label) == bayes_label;
        printf("%zu,%zu,%zu,%s\n", i, d0, d1, same ? "same" : "differs");
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    // [compare]
    const auto model = ex::DishwasherBayesPack::make_uniform_model();
    const auto dims = Pack::input_dim_sizes();
    const Json& vocab = model.shared.at("vocabularies");
    const std::string target = model.topology_order.front();

    std::vector<Row> rows;
    for (std::size_t i = 0; i < Pack::input_case_count(); ++i) {
        Row row;
        row.index = i;
        row.d0 = i % dims[0];
        row.d1 = (i / dims[0]) % dims[1];
        row.rule = std::string(Pack::output_label(Pack::evaluate(Pack::input_case(i))));

        Json observed = jobj();
        observed.obj["ware"] = wrapped(vocab.at("ware").at(row.d0).get_string());
        observed.obj["soil"] = wrapped(vocab.at("soil").at(row.d1).get_string());
        const auto rec = b::infer(model, observed);
        if (!rec.has_value()) {
            fprintf(stderr, "choose_engine: case %zu failed to infer\n", i);
            return 2;
        }
        row.bayes = rec.value().values.at(target).get_string();
        rows.push_back(row);
    }

    auto rule_hist = histogram(rows, true);
    auto bayes_hist = histogram(rows, false);
    const std::size_t same = count_matching(rows);
    printf("choose_engine: %zu cases over %zu x %zu\n", Pack::input_case_count(), dims[0], dims[1]);

    printf("rule   ");
    for (const auto label : Pack::output_labels()) {
        printf(" %.*s=%zu", static_cast<int>(label.size()), label.data(), rule_hist[std::string(label)]);
    }
    printf("\n");

    // The target's values are not in `shared.vocabularies`: the builder writes its categories
    // into the attribute's own support, so the two halves read the label list from two places
    // and neither place is a copy of the other.
    printf("bayes  ");
    for (const auto& label : model.attributes.at(target).support.at("categories").arr) {
        printf(" %s=%zu", label.get_string().c_str(), bayes_hist[label.get_string()]);
    }
    printf("\n       uniform model: every cell ties and argmax takes the first index\n");

    printf("same %zu  differs %zu\n", same, rows.size() - same);
    for (const auto& row : rows) {
        if (row.rule == row.bayes) {
            continue;
        }
        printf("first differ: case %zu ware=%s soil=%s -> rule %s / bayes %s\n", row.index,
               vocab.at("ware").at(row.d0).get_string().c_str(), vocab.at("soil").at(row.d1).get_string().c_str(),
               row.rule.c_str(), row.bayes.c_str());
        break;
    }
    // [/compare]
    return 0;
}
