// The same feedback, eight times, in three domains: what moves and what cannot.
//
// The page this program belongs to shows two methods. A table can say "the rule is fixed"; it
// cannot show a line that stays put while another climbs. This program prints both, round by
// round, and `--csv` writes the rows the figure is drawn from.
//
// Every lane is a delivered pack, not a model written here: `DishwasherBayesPack`,
// `DryerBayesPack` and `EvChargingBayesPack` supply `make_uniform_model()`, the same objects
// their domain pages use. The rule sides call the packs' own `evaluate()`, and the Bayesian
// sides call the shipped `infer` and `apply_feedback`.
//
// `P(answer = ask)` is the posterior mass the model puts on the value the human keeps asking
// for, read out of `infer`'s `dists` before that round's feedback is applied. The `answer`
// column is the argmax of the same distribution, which is what the engine would return. A rule
// lane has no distribution: its value is a point mass, so its column is 1.0000 when its answer
// is the asked-for value and 0.0000 when it is not.
//
// The fourth lane is the one that does not adapt: no observation at all, and the attribute
// declares `m0_frozen`, so `apply_feedback` skips the `m0_alpha` increment and the answer is
// the same after eight corrections as before the first (`update.hpp`, the `m0_frozen` branch).
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "xpert/engine/bayes/infer.hpp"   // infer, argmax_index
#include "xpert/engine/bayes/update.hpp"  // BayesFeedback, apply_feedback
#include "xpert/examples/dishwasher.hpp"  // DishwasherRulePack, DishwasherBayesPack
#include "xpert/examples/dryer.hpp"       // DryerRulePack, DryerBayesPack
#include "xpert/examples/ev_charging.hpp" // EvChargingRulePack, EvChargingBayesPack

namespace b = xpert::bayes;
using b::Json;
namespace dw = xpert::examples::dishwasher;
namespace dr = xpert::examples::dryer;
namespace ev = xpert::examples::ev_charging;

/// Eight corrections after the measurement at round 0, so a lane holds nine points.
static constexpr int kRounds = 8;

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

static Json wrapped(const std::string& value) {
    Json j = jobj();
    j.obj["available"] = jint(1);
    j.obj["value"] = jstr(value);
    return j;
}

static Json observation(const char* first, const char* a, const char* second, const char* c) {
    Json obs = jobj();
    obs.obj[first] = wrapped(a);
    obs.obj[second] = wrapped(c);
    return obs;
}

static Json selections(const char* target, const Json& value) {
    Json sel = jobj();
    sel.obj[target] = value;
    return sel;
}

/// The rule engines, asked about one fixed input. Calling `evaluate()` again every round is
/// the measurement: the value below is printed once per round, not asserted once per page.
static std::string dishwasher_rule_answer() {
    dw::DishwasherRulePack::Input in;
    in.ware = dw::Ware::Ceramic;
    in.soil = dw::Soil::Medium;
    return std::string(dw::DishwasherRulePack::output_label(dw::DishwasherRulePack::evaluate(in)));
}

static std::string dishwasher_rule_fallback() {
    dw::DishwasherRulePack::Input in; // both dimensions Unknown
    return std::string(dw::DishwasherRulePack::output_label(dw::DishwasherRulePack::evaluate(in)));
}

static std::string dryer_rule_answer() {
    dr::DryerRulePack::Input in;
    in.fabric = dr::Fabric::Cotton;
    in.load = dr::LoadSize::Small;
    return std::string(dr::DryerRulePack::output_label(dr::DryerRulePack::evaluate(in)));
}

static std::string ev_charging_rule_answer() {
    ev::EvChargingRulePack::Input in;
    in.soc = ev::Soc::Low;
    in.window = ev::Window::Short;
    return std::string(ev::EvChargingRulePack::output_label(ev::EvChargingRulePack::evaluate(in)));
}

/// The mass `infer` puts on `value` under the current posterior, or -1 when the request is
/// refused. Read from the distribution, not from the argmax: the two differ while the value is
/// still the second most likely one.
static double mass_on(const b::Model& model, const Json& obs, const char* target, const char* value) {
    const auto rec = b::infer(model, obs);
    if (!rec.has_value()) {
        return -1.0;
    }
    const Json& dist = rec.value().dists.at(target);
    const Json& values = dist.at("values");
    const Json& probs = dist.at("probs");
    for (std::size_t i = 0; i < values.arr.size(); ++i) {
        if (values.arr.at(i).get_string() == value) {
            return probs.arr.at(i).get_float();
        }
    }
    return -1.0;
}

static std::string bayes_answer(const b::Model& model, const Json& obs, const char* target) {
    const auto rec = b::infer(model, obs);
    if (!rec.has_value()) {
        return "?";
    }
    return rec.value().values.at(target).get_string();
}

static xpert_err_t feed(b::Model& model, const Json& obs, const char* target, const Json& value) {
    b::BayesFeedback fb;
    fb.observed = obs;
    fb.selections = selections(target, value);
    return b::apply_feedback(model, fb);
}

/// One lane: a fixed rule, a model that learns from a located cell, or a model whose fallback
/// row is frozen. `rule` lanes never touch `model`; they call `evaluate()` again instead.
struct Lane {
    const char* panel;
    const char* series;
    const char* domain;
    const char* ask;
    const char* input;
    const char* target;
    bool rule;
    Json obs;
    std::string (*rule_answer)();
    b::Model model;
};

struct Point {
    double mass;
    std::string answer;
};

static std::vector<Point> run_lane(Lane& lane) {
    std::vector<Point> points;
    // [curves]
    for (int n = 0; n <= kRounds; ++n) {
        Point point;
        if (lane.rule) {
            // The rule is a pure function of the input. Re-asking it each round is what the
            // flat line is drawn from: nothing between the rounds can reach it.
            point.answer = lane.rule_answer();
            point.mass = point.answer == lane.ask ? 1.0 : 0.0;
        } else {
            point.answer = bayes_answer(lane.model, lane.obs, lane.target);
            point.mass = mass_on(lane.model, lane.obs, lane.target, lane.ask);
        }
        points.push_back(point);
        if (n < kRounds && !lane.rule) {
            // The human corrects the engine towards `ask`; the observation is unchanged, so
            // the same cell is incremented once per round.
            feed(lane.model, lane.obs, lane.target, jstr(lane.ask));
        }
    }
    // [/curves]
    return points;
}

/// The round at which the lane starts answering the ask, or -1 when it never does and -2 when
/// it answered it from round 0 (a pure function never "flips", it was already there).
static int flip_round(const std::vector<Point>& points, const char* ask) {
    for (std::size_t n = 0; n < points.size(); ++n) {
        if (points[n].answer == ask) {
            return n == 0 ? -2 : static_cast<int>(n);
        }
    }
    return -1;
}

/// Index of the first lane carrying this series name; the lanes are declared panel by panel,
/// so a series shown in two panels is declared twice and must be written once.
static std::size_t first_of(const std::vector<Lane>& lanes, std::size_t index) {
    for (std::size_t i = 0; i < index; ++i) {
        if (std::string(lanes[i].series) == lanes[index].series) {
            return i;
        }
    }
    return index;
}

static void print_values(const b::Model& model, const char* target) {
    const Json& cats = model.attributes.at(target).support.at("categories");
    std::printf("%zu values:", cats.arr.size());
    for (const Json& c : cats.arr) {
        std::printf(" %s", c.get_string().c_str());
    }
}

int main(int argc, char** argv) {
    const b::Model dish_base = dw::DishwasherBayesPack::make_uniform_model();
    const b::Model dryer_base = dr::DryerBayesPack::make_uniform_model();
    const b::Model ev_base = ev::EvChargingBayesPack::make_uniform_model();

    const Json empty_obs = jobj();
    const Json dish_obs = observation("ware", "ceramic", "soil", "medium");
    const Json dryer_obs = observation("fabric", "cotton", "load_size", "small");
    const Json ev_obs = observation("soc", "low", "window", "short");

    std::vector<Lane> lanes;

    // Panel 1: three lanes over one dishwasher cell. The rule cannot move, the located cell
    // learns, and the unlocated one is frozen.
    lanes.push_back({"dishwasher_lanes", "dishwasher/rule", "dishwasher", "normal65",
                     "ware=ceramic soil=medium", "program", true, dish_obs, dishwasher_rule_answer, dish_base});
    lanes.push_back({"dishwasher_lanes", "dishwasher/bayes", "dishwasher", "normal65",
                     "ware=ceramic soil=medium", "program", false, dish_obs, nullptr, dish_base});
    lanes.push_back({"dishwasher_lanes", "dishwasher/bayes-frozen", "dishwasher", "intensive70",
                     "no observation (both dimensions absent)", "program", false, empty_obs, dishwasher_rule_fallback,
                     dish_base});

    // Panel 2: the same shape in three packs whose value counts differ (4, 3 and 4), so the
    // curves start at 1/4, 1/3 and 1/4 rather than at one shared height.
    lanes.push_back({"domain_fan", "dishwasher/rule", "dishwasher", "normal65", "ware=ceramic soil=medium", "program",
                     true, dish_obs, dishwasher_rule_answer, dish_base});
    lanes.push_back({"domain_fan", "dishwasher/bayes", "dishwasher", "normal65", "ware=ceramic soil=medium", "program",
                     false, dish_obs, nullptr, dish_base});
    lanes.push_back({"domain_fan", "dryer/rule", "dryer", "high", "fabric=cotton load_size=small", "temperature", true,
                     dryer_obs, dryer_rule_answer, dryer_base});
    lanes.push_back({"domain_fan", "dryer/bayes", "dryer", "high", "fabric=cotton load_size=small", "temperature",
                     false, dryer_obs, nullptr, dryer_base});
    lanes.push_back({"domain_fan", "ev_charging/rule", "ev_charging", "fast", "soc=low window=short", "plan", true,
                     ev_obs, ev_charging_rule_answer, ev_base});
    lanes.push_back({"domain_fan", "ev_charging/bayes", "ev_charging", "fast", "soc=low window=short", "plan", false,
                     ev_obs, nullptr, ev_base});

    std::vector<std::vector<Point>> curves;
    curves.reserve(lanes.size());
    for (Lane& lane : lanes) {
        curves.push_back(run_lane(lane));
    }

    if (argc > 1 && std::string(argv[1]) == "--csv") {
        std::printf("# xpert adaptation v1\n# kind=curves\n# panel=dishwasher_lanes|domain_fan\n");
        // One declaration per series: a series that appears in two panels is the same
        // measurement shown twice, so its flip round is stated once.
        for (std::size_t i = 0; i < lanes.size(); ++i) {
            if (first_of(lanes, i) == i) {
                std::printf("# series=%s\n", lanes[i].series);
            }
        }
        for (std::size_t i = 0; i < lanes.size(); ++i) {
            if (first_of(lanes, i) != i) {
                continue;
            }
            const int code = flip_round(curves[i], lanes[i].ask);
            if (code > 0) {
                std::printf("# flip=%s:%d\n", lanes[i].series, code);
            } else {
                std::printf("# flip=%s:never\n", lanes[i].series);
            }
        }
        std::printf("round,panel,series,value\n");
        for (std::size_t i = 0; i < lanes.size(); ++i) {
            for (int n = 0; n <= kRounds; ++n) {
                std::printf("%d,%s,%s,%.4f\n", n, lanes[i].panel, lanes[i].series, curves[i][static_cast<std::size_t>(n)].mass);
            }
        }
        return 0;
    }

    std::printf("xpert adaptation v1: %d feedback rounds per lane, uniform priors, uncalibrated packs\n", kRounds);
    std::printf("P(answer=ask) is the posterior mass on the value the human keeps asking for, before that round\n");

    const char* current_panel = nullptr;
    for (std::size_t i = 0; i < lanes.size(); ++i) {
        const Lane& lane = lanes[i];
        if (current_panel == nullptr || std::string(current_panel) != lane.panel) {
            current_panel = lane.panel;
            std::printf("\npanel %s\n", lane.panel);
        }
        std::printf("\n  lane %s  domain %s (", lane.series, lane.domain);
        print_values(lane.model, lane.target);
        std::printf(")\n");
        std::printf("    input %s; the human asks for %s every round\n", lane.input, lane.ask);
        std::printf("    round  answer     P(answer=%s)\n", lane.ask);
        for (int n = 0; n <= kRounds; ++n) {
            const Point& point = curves[i][static_cast<std::size_t>(n)];
            std::printf("    %5d  %-9s  %.4f\n", n, point.answer.c_str(), point.mass);
        }
        const int code = flip_round(curves[i], lane.ask);
        if (code > 0) {
            std::printf("    the answer becomes %s at round %d and stays there\n", lane.ask, code);
        } else if (lane.rule) {
            std::printf("    the answer is %s at all %d rounds: evaluate() reads the input and nothing else\n",
                        lane.ask, kRounds + 1);
        } else {
            std::printf("    the answer never becomes %s: the frozen fallback is not learnable\n", lane.ask);
        }
    }

    std::printf("\nflips:\n");
    for (std::size_t i = 0; i < lanes.size(); ++i) {
        if (first_of(lanes, i) != i) {
            continue;
        }
        const int code = flip_round(curves[i], lanes[i].ask);
        if (code > 0) {
            std::printf("  %-24s round %d\n", lanes[i].series, code);
        } else {
            std::printf("  %-24s never\n", lanes[i].series);
        }
    }
    return 0;
}
