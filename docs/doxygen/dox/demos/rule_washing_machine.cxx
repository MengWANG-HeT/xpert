// The rule engine on the domain that ships with a frozen reference: one request in, one
// decision out, no allocation on the path and no error to handle.
//
// Three requests, because one would not show the two things a caller depends on. The first
// two differ only in the fabric and land on different programmes, so the rows below are
// decisions and not a constant. The third states a soil level the pack does not have: it is
// not an error and not a guess, it reaches the protection programme -- the pack's answer to
// "I cannot tell how dirty this is" is the gentlest cycle it has, at the lowest temperature
// in the table.
#include <cstddef>
#include <cstdio>

#include "xpert/examples/washing_machine/rule_pack.hpp"

namespace ex = xpert::examples::washing_machine;

/// The pack carries a Chinese display name beside the enumerator. Printed here is the
/// enumerator, because a page that teaches the API must read the same in both languages of
/// the manual; the display name is for an operator's screen, not for a log.
static const char* program_id_name(ex::ProgramId p) {
    switch (p) {
    case ex::ProgramId::Daily:
        return "Daily";
    case ex::ProgramId::Heavy:
        return "Heavy";
    case ex::ProgramId::Wool:
        return "Wool";
    case ex::ProgramId::Denim:
        return "Denim";
    case ex::ProgramId::Gentle:
        return "Gentle";
    case ex::ProgramId::ProtectLow:
        return "ProtectLow";
    case ex::ProgramId::ProtectMedium:
        return "ProtectMedium";
    case ex::ProgramId::ProtectHigh:
        return "ProtectHigh";
    case ex::ProgramId::None:
        break;
    }
    return "None";
}

/// One plain garment. Every field the decision reads is set explicitly, so the row below can
/// be reproduced by reading this function rather than the pack.
static ex::WashRequest garment(ex::MaterialBit material, ex::SoilLevel soil, float grams) {
    ex::WashRequest req;
    req.item_count = 1;
    req.items[0].materials = material;
    req.items[0].category = ex::GarmentCategory::Top;
    req.items[0].dry_weight_g = grams;
    req.items[0].soil_level = soil;
    req.items[0].lint_giver = ex::TriState::No;
    req.items[0].lint_taker = ex::TriState::No;
    req.items[0].constructions = ex::kOrdinary;
    req.items[0].bulk_or_fill = ex::BulkOrFill::None;
    req.items[0].special_finish = 0;
    req.items[0].stain_type = ex::kNoVisibleStain;
    req.color_strategy = ex::ColorStrategy::Mixed;
    return req;
}

int main() {
    struct Row {
        const char* label;
        ex::MaterialBit material;
        ex::SoilLevel soil;
        float grams;
    };
    const Row rows[] = {
        {"cotton, light soil", ex::kCotton, ex::SoilLevel::Light, 1000.0F},
        {"wool, light soil", ex::kWool, ex::SoilLevel::Light, 1000.0F},
        {"cotton, soil unknown", ex::kCotton, ex::SoilLevel::Unknown, 1000.0F},
    };

    std::printf("%-22s  status  program        temp  spin  minutes\n", "request");
    std::printf("%-22s  ------  -------------  ----  ----  -------\n", "-------");

    for (std::size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        const ex::WashResult r = ex::WashingRulePack::evaluate(garment(rows[i].material, rows[i].soil, rows[i].grams));
        std::printf("%-22s  %6d  %-13s  %4d  %4d  %7d\n", rows[i].label, static_cast<int>(r.status),
                    program_id_name(r.program), static_cast<int>(r.temperature_c),
                    static_cast<int>(r.spin_rpm), static_cast<int>(r.wash_duration_min));
    }

    // The status names, so the integers above are readable without the header.
    std::printf("\nstatus: 0 Recommendable, 1 SuggestSplit, 2 ReloadReweigh, 3 RetryInput\n");
    return 0;
}
