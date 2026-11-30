#include <gtest/gtest.h>

#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "xpert/examples/washing_machine/rule_pack.hpp"

using namespace xpert::examples::washing_machine;

namespace {

std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ',') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

Garment parse_garment(const std::vector<std::string>& f, std::size_t base) {
    Garment g;
    g.materials = static_cast<MaterialMask>(static_cast<std::uint32_t>(std::stoul(f[base + 0])));
    g.category = static_cast<GarmentCategory>(std::stoi(f[base + 1]));
    const float wt = std::stof(f[base + 2]);
    g.dry_weight_g = (wt < 0.0f) ? std::numeric_limits<float>::quiet_NaN() : wt;
    g.soil_level = static_cast<SoilLevel>(std::stoi(f[base + 3]));
    g.lint_giver = static_cast<TriState>(std::stoi(f[base + 4]));
    g.lint_taker = static_cast<TriState>(std::stoi(f[base + 5]));
    g.constructions = static_cast<ConstructionMask>(static_cast<std::uint32_t>(std::stoul(f[base + 6])));
    g.bulk_or_fill = static_cast<BulkOrFill>(std::stoi(f[base + 7]));
    g.special_finish = static_cast<SpecialFinishMask>(static_cast<std::uint32_t>(std::stoul(f[base + 8])));
    g.stain_type = static_cast<StainTypeMask>(static_cast<std::uint32_t>(std::stoul(f[base + 9])));
    return g;
}

int temp_code(const WashResult& r) {
    if (!r.has_temperature) {
        return -2;
    }
    return r.ambient_water ? -1 : static_cast<int>(r.temperature_c);
}

int retry_code(const WashResult& r) {
    if (r.retry_prompt == messages::kRetryEmpty) {
        return 1;
    }
    if (r.retry_prompt == messages::kRetryWeight) {
        return 2;
    }
    if (r.retry_prompt == messages::kRetryFields) {
        return 3;
    }
    return 0;
}

}  // namespace

TEST(WashingRuleParity, SampleCsvMatchesPythonOracle) {
    const char* base = nullptr;
#ifdef RESOURCES_PATH
    base = RESOURCES_PATH;
#else
    base = "test_package/resources";
#endif
    std::ifstream in(std::string(base) + "/parity_cases.sample.csv");
    ASSERT_TRUE(in.is_open()) << "missing parity sample CSV at " << base;

    std::string line;
    std::getline(in, line);  // header

    std::uint64_t total = 0;
    std::uint64_t mismatches = 0;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        const auto f = split_csv(line);
        ASSERT_GE(f.size(), 32u);

        WashRequest req;
        req.item_count = static_cast<std::uint8_t>(std::stoi(f[0]));
        req.items[0] = parse_garment(f, 1);
        req.items[1] = parse_garment(f, 11);
        req.color_strategy = (std::stoi(f[21]) == 0) ? ColorStrategy::Separate : ColorStrategy::Mixed;
        const int cg = std::stoi(f[22]);
        req.has_color_group = (cg >= 0);
        req.color_group = req.has_color_group ? static_cast<ColorGroup>(cg) : ColorGroup::White;

        const WashResult r = WashingRulePack::evaluate(req);

        const bool ok =
            (static_cast<int>(r.status) == std::stoi(f[23])) &&
            (static_cast<int>(r.program) == std::stoi(f[24])) &&
            (temp_code(r) == std::stoi(f[25])) &&
            ((r.has_spin ? static_cast<int>(r.spin_rpm) : -1) == std::stoi(f[26])) &&
            ((r.has_duration ? static_cast<int>(r.wash_duration_min) : -1) == std::stoi(f[27])) &&
            ((r.has_rinse ? static_cast<int>(r.rinse_count) : -1) == std::stoi(f[28])) &&
            (static_cast<int>(r.split_reasons) == std::stoi(f[29])) &&
            (retry_code(r) == std::stoi(f[30])) &&
            ((r.reload_prompt.empty() ? 0 : 1) == std::stoi(f[31]));

        if (!ok) {
            ++mismatches;
        }

        // 不变式 1 & 2：可推荐 ⟺ has_stages ⟺ program != None；时长 == 阶段和
        const bool recommendable = (r.status == Status::Recommendable);
        ASSERT_EQ(recommendable, r.has_stages);
        ASSERT_EQ(recommendable, r.program != ProgramId::None);
        if (recommendable) {
            ASSERT_EQ(r.wash_duration_min, r.stages.total_min());
        }

        ++total;
    }

    EXPECT_GE(total, 5000u);
    EXPECT_EQ(mismatches, 0u);
}
