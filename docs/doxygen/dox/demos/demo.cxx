#include <cstdio>

#include "xpert/examples/washing_machine/rule_pack.hpp"

using namespace xpert::examples::washing_machine;

int main() {
    WashRequest req;
    req.item_count = 1;
    req.items[0].materials = kCotton;
    req.items[0].category = GarmentCategory::Top;
    req.items[0].dry_weight_g = 1000.0f;
    req.items[0].soil_level = SoilLevel::Light;
    req.items[0].lint_giver = TriState::No;
    req.items[0].lint_taker = TriState::No;
    req.items[0].constructions = kOrdinary;
    req.items[0].bulk_or_fill = BulkOrFill::None;
    req.items[0].special_finish = 0;
    req.items[0].stain_type = kNoVisibleStain;
    req.color_strategy = ColorStrategy::Mixed;

    const WashResult r = WashingRulePack::evaluate(req);
    std::printf("status=%d program=%s temp=%d spin=%d duration=%d\n", static_cast<int>(r.status),
                r.program_name.data(), static_cast<int>(r.temperature_c), static_cast<int>(r.spin_rpm),
                static_cast<int>(r.wash_duration_min));
    return 0;
}
