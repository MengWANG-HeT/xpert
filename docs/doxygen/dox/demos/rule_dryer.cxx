// What the dryer pack decides for every input it declares, and what it does with one it
// cannot place. The pack is two dimensions of four values, so the whole decision table is
// sixteen rows and nothing is sampled here.
//
// The last four rows are the interesting ones: a fabric or a load size the pack does not
// know falls to the lowest step with `Certainty::Fallback`, and that is a decision the pack
// makes, not an error it reports to the caller.
#include <cstddef>
#include <cstdio>
#include <string>

#include "xpert/examples/dryer.hpp"

namespace ex = xpert::examples::dryer;

static const char* fabric_name(ex::Fabric f) {
    switch (f) {
    case ex::Fabric::Cotton:
        return "cotton";
    case ex::Fabric::Synthetic:
        return "synthetic";
    case ex::Fabric::Wool:
        return "wool";
    case ex::Fabric::Unknown:
        break;
    }
    return "unknown";
}

static const char* load_name(ex::LoadSize l) {
    switch (l) {
    case ex::LoadSize::Small:
        return "small";
    case ex::LoadSize::Medium:
        return "medium";
    case ex::LoadSize::Large:
        return "large";
    case ex::LoadSize::Unknown:
        break;
    }
    return "unknown";
}

static const char* certainty_name(xpert::Certainty c) {
    switch (c) {
    case xpert::Certainty::Deterministic:
        return "deterministic";
    case xpert::Certainty::Confident:
        return "confident";
    case xpert::Certainty::Fallback:
        return "fallback";
    case xpert::Certainty::Abstain:
        return "abstain";
    }
    return "?";
}

int main() {
    const std::size_t cases = ex::DryerRulePack::input_case_count();
    std::printf("the pack declares %zu inputs\n\n", cases);
    std::printf("fabric     load    temperature_c  minutes  certainty\n");
    std::printf("---------  ------  -------------  -------  -----------\n");

    // input_case() walks the declared dimensions with dimension 0 changing fastest, which
    // is the same order `xpert_rule_shape` reports to a C caller.
    for (std::size_t i = 0; i < cases; ++i) {
        const ex::DryerRulePack::Input in = ex::DryerRulePack::input_case(i);
        const ex::DryResult out = ex::DryerRulePack::evaluate(in);
        std::printf("%-9s  %-6s  %13d  %7d  %s\n", fabric_name(in.fabric), load_name(in.load),
                    static_cast<int>(out.temperature), static_cast<int>(out.dry_minutes),
                    certainty_name(out.certainty));
    }

    // The label the pack hands back for the same output, so a caller that only has the
    // label does not have to repeat this table.
    const ex::DryResult wool = ex::DryerRulePack::evaluate({ex::Fabric::Wool, ex::LoadSize::Large});
    const xpert::Name label = ex::DryerRulePack::output_label(wool);
    std::printf("\noutput_label(wool, large) = %.*s\n", static_cast<int>(label.size()), label.data());
    std::printf("is_conservative(wool, large) = %s\n",
                ex::DryerRulePack::is_conservative(wool) ? "true" : "false");
    return 0;
}
