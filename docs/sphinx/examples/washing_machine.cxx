// The washing-machine decision transcript and its single-garment decision table.
//
// `docsexamples_gate.py` compares this program's stdout with `washing_machine.expected` and
// its `--csv` output with `washing_machine.csv`.  Both files are generated from here, never typed.
//
// This pack declares no enumerable input product the way the two-dimensional domains do: a
// load is up to 32 garments and the decision reads ten fields of each.  The table is therefore
// one declared slice — a single plain garment, material x soil, every other field fixed — and
// `--csv` writes that slice, not "the" input space.  The transcript names each slice field so a
// reader can see what is being held still.
//
// The program calls the C entry point `xpert_washing_evaluate`, because that is the surface the page
// documents; `WashingRulePack` itself declares no `HasRuleSurface` members,
// so `xpert_rule_decide` would answer `XPERT_ERR_RANGE` for every request here.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>

#include "xpert/examples/washing_machine/rule_pack.hpp"
#include "xpert/examples/washing_machine/types.hpp"
#include "xpert/examples/washing_machine/washing_api.h"
#include "xpert/pack/domain_list.hpp"

namespace ex = xpert::examples::washing_machine;

/// One entry per `MaterialBit`, in bit order.  The CSV's `# values=` line is printed from this
/// array, and the count check below fails the build if a material is added without a name here.
static const char* const kMaterials[] = {"cotton",      "linen",           "wool",           "cashmere",
                                         "silk",        "viscose",         "modal",          "lyocell",
                                         "polyester",   "nylon",           "acrylic",        "stretch",
                                         "natural_leather", "artificial_leather", "natural_fur", "artificial_fur",
                                         "other_special", "unknown"};

/// One entry per `SoilLevel`, in declaration order.
static const char* const kSoils[] = {"light", "medium", "heavy", "unknown"};

/// One entry per `ProgramId` from `Daily` (1) upwards; the CSV's `# labels=` line uses these.
static const char* const kPrograms[] = {"daily", "heavy", "wool", "denim", "gentle", "protect20", "protect30", "protect40"};

static_assert(sizeof(kMaterials) / sizeof(kMaterials[0]) == 18, "MaterialBit declares 18 bits");
static_assert(sizeof(kSoils) / sizeof(kSoils[0]) == 4, "SoilLevel declares 4 values");
static_assert(sizeof(kPrograms) / sizeof(kPrograms[0]) == 8, "ProgramId declares 8 programs beside None");

/// The pack's status codes, printed by name so the transcript is readable beside the header.
static const char* status_name(std::int32_t s) {
    switch (s) {
    case 0:
        return "Recommendable";
    case 1:
        return "SuggestSplit";
    case 2:
        return "ReloadReweigh";
    case 3:
        return "RetryInput";
    default:
        return "?";
    }
}

/// `ProgramId` as the CSV label; `None` (no recommendation) is `none`.
static const char* program_tag(std::int32_t p) { return (p >= 1 && p <= 8) ? kPrograms[p - 1] : "none"; }

/// A garment with every uninteresting field at its flat value, so a named load differs from the
/// slice only in what the caller sets afterwards.
static xpert_washing_item_t garment(std::uint32_t materials, std::int32_t category, std::uint32_t constructions,
                                    float weight_g, std::int32_t soil) {
    xpert_washing_item_t g{};
    g.materials = materials;
    g.category = category;
    g.dry_weight_g = weight_g;
    g.soil_level = soil;
    g.lint_giver = static_cast<std::int32_t>(ex::TriState::No);
    g.lint_taker = static_cast<std::int32_t>(ex::TriState::No);
    g.constructions = constructions;
    g.bulk_or_fill = static_cast<std::int32_t>(ex::BulkOrFill::None);
    g.special_finish = 0;
    g.stain_type = ex::kStainDefault;
    return g;
}

/// A request with the colour fields a valid call needs: separate-wash with a known group.
static xpert_washing_request_t request() {
    xpert_washing_request_t r{};
    r.color_strategy = static_cast<std::int32_t>(ex::ColorStrategy::Separate);
    r.color_group = static_cast<std::int32_t>(ex::ColorGroup::Light);
    return r;
}

static xpert_washing_result_t run(const xpert_washing_request_t& req, std::int32_t* code) {
    xpert_washing_result_t out{};
    const std::int32_t rc = xpert_washing_evaluate(&req, &out);
    if (code != nullptr) {
        *code = rc;
    }
    return out;
}

/// One aligned line per decision.  `temperature_c` is `-2` when nothing was recommended and `-1`
/// for ambient water, so the two are printed as words rather than as numbers that look like
/// temperatures.  `split` is the raw bitset: naming the bits here would duplicate the vocabulary
/// the header already defines.
static void print_decision(const char* name, const xpert_washing_result_t& r, std::int32_t rc) {
    printf("%-20s rc=%d status=%-14s program=%-10s", name, rc, status_name(r.status), program_tag(r.program));
    if (r.temperature_c == -2) {
        printf(" temp=--     spin=--- min=-- rinse=-");
    } else if (r.temperature_c == -1) {
        printf(" temp=ambient spin=%3d min=%2d rinse=%d", r.spin_rpm, r.wash_duration_min, r.rinse_count);
    } else {
        printf(" temp=%2dC     spin=%3d min=%2d rinse=%d", r.temperature_c, r.spin_rpm, r.wash_duration_min,
               r.rinse_count);
    }
    printf(" split=0x%x", static_cast<unsigned>(r.split_reasons));
    if (r.retry_prompt != nullptr) {
        printf(" retry=%s", r.retry_prompt);
    }
    if (r.reload_prompt != nullptr) {
        printf(" reload=%s", r.reload_prompt);
    }
    printf("\n");
}

/// The declared slice: `case` varies material fastest, the convention the two-dimensional packs
/// also take, so `case = d0 + d1 * 18` and the CSV's `d0` is the material index.
static constexpr std::size_t kMaterialCount = 18;
static constexpr std::size_t kSoilCount = 4;

static xpert_washing_request_t slice_case(std::size_t d0, std::size_t d1) {
    xpert_washing_request_t req = request();
    req.item_count = 1;
    req.items[0] = garment(1u << d0, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 1000.0f,
                           static_cast<std::int32_t>(d1));
    return req;
}

static int emit_csv() {
    const std::size_t dims[2] = {kMaterialCount, kSoilCount};
    printf("# xpert decision table v1\n# domain=washing_machine\n# dims=material:%zu,soil:%zu\n", dims[0], dims[1]);
    printf("# values=material:");
    for (std::size_t i = 0; i < dims[0]; ++i) {
        printf("%s%s", i == 0 ? "" : "|", kMaterials[i]);
    }
    printf("\n# values=soil:");
    for (std::size_t i = 0; i < dims[1]; ++i) {
        printf("%s%s", i == 0 ? "" : "|", kSoils[i]);
    }
    printf("\n# labels=");
    for (std::size_t i = 0; i < sizeof(kPrograms) / sizeof(kPrograms[0]); ++i) {
        printf("%s%s", i == 0 ? "" : "|", kPrograms[i]);
    }
    printf("\ncase,d0,d1,label\n");
    for (std::size_t i = 0; i < dims[0] * dims[1]; ++i) {
        const std::size_t d0 = i % dims[0];
        const std::size_t d1 = (i / dims[0]) % dims[1];
        const xpert_washing_result_t r = run(slice_case(d0, d1), nullptr);
        printf("%zu,%zu,%zu,%s\n", i, d0, d1, program_tag(r.program));
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--csv") {
        return emit_csv();
    }

    // [loads]
    printf("washing_machine: one named load per path the cascade can take\n");
    std::int32_t rc = 0;

    xpert_washing_request_t req = request();
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 1000.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("daily_cotton", run(req, &rc), rc);

    req.items[0].soil_level = static_cast<std::int32_t>(ex::SoilLevel::Heavy);
    print_decision("heavy_cotton", run(req, &rc), rc);

    req.items[0] = garment(ex::kWool, static_cast<std::int32_t>(ex::GarmentCategory::Knitwear), ex::kKnit, 800.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("wool_knit", run(req, &rc), rc);

    req = request();
    req.color_group = static_cast<std::int32_t>(ex::ColorGroup::Dark);
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Denim), ex::kDenimConstruction,
                           900.0f, static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("dark_denim", run(req, &rc), rc);

    req = request();
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kLace, 200.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("lace_top", run(req, &rc), rc);

    req = request();
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::DownJacket), ex::kOrdinary,
                           1200.0f, static_cast<std::int32_t>(ex::SoilLevel::Light));
    req.items[0].bulk_or_fill = static_cast<std::int32_t>(ex::BulkOrFill::DownFill);
    print_decision("down_jacket", run(req, &rc), rc);

    req = request();
    req.item_count = 2;
    req.items[0] = garment(ex::kWool, static_cast<std::int32_t>(ex::GarmentCategory::Knitwear), ex::kKnit, 400.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    req.items[1] = req.items[0];
    req.items[1].soil_level = static_cast<std::int32_t>(ex::SoilLevel::Heavy);
    print_decision("split_soil", run(req, &rc), rc);

    req = request();
    req.item_count = 2;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    req.items[1] = req.items[0];
    req.items[0].lint_giver = static_cast<std::int32_t>(ex::TriState::Yes);
    req.items[1].lint_taker = static_cast<std::int32_t>(ex::TriState::Yes);
    print_decision("split_lint", run(req, &rc), rc);

    req = request();
    req.item_count = 2;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    req.items[1] = req.items[0];
    req.items[1].stain_type = ex::kBioContamination;
    print_decision("split_contamination", run(req, &rc), rc);

    req = request();
    req.item_count = 2;
    req.items[0] = garment(ex::kWool, static_cast<std::int32_t>(ex::GarmentCategory::Knitwear), ex::kKnit, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Heavy));
    req.items[1] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Heavy));
    print_decision("split_temperature", run(req, &rc), rc);

    // Two reasons, one call: the split reasons are a bitset, not a cascade, so a load can carry
    // the soil conflict and the temperature conflict at the same time.
    req = request();
    req.item_count = 2;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    req.items[1] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 500.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Heavy));
    print_decision("split_two_reasons", run(req, &rc), rc);

    req = request();
    req.item_count = 10;
    for (std::uint32_t i = 0; i < req.item_count; ++i) {
        req.items[i] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary,
                               1000.0f, static_cast<std::int32_t>(ex::SoilLevel::Light));
    }
    print_decision("overload", run(req, &rc), rc);

    req = request();
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary,
                           std::numeric_limits<float>::quiet_NaN(), static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("missing_weight", run(req, &rc), rc);

    req = request();
    print_decision("empty_load", run(req, &rc), rc);

    req = request();
    req.color_strategy = 2; // neither Separate nor Mixed
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 1000.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    print_decision("invalid_fields", run(req, &rc), rc);
    // [/loads]

    // [rule]
    printf("washing_machine_rule: %zu single-garment cases over %zu x %zu\n", kMaterialCount * kSoilCount, kMaterialCount,
           kSoilCount);
    std::size_t hist[sizeof(kPrograms) / sizeof(kPrograms[0])] = {0};
    for (std::size_t i = 0; i < kMaterialCount * kSoilCount; ++i) {
        const xpert_washing_result_t r = run(slice_case(i % kMaterialCount, i / kMaterialCount), nullptr);
        if (r.program >= 1 && r.program <= 8) {
            hist[r.program - 1] += 1;
        }
    }
    for (std::size_t i = 0; i < sizeof(kPrograms) / sizeof(kPrograms[0]); ++i) {
        printf("  %-12s %2zu\n", kPrograms[i], hist[i]);
    }
    for (const std::size_t i : {std::size_t(0), kMaterialCount * kSoilCount - 1}) {
        const xpert_washing_result_t r = run(slice_case(i % kMaterialCount, i / kMaterialCount), nullptr);
        printf("case %zu -> %s\n", i, program_tag(r.program));
    }
    // [/rule]

    // [compare]
    req = request();
    req.item_count = 1;
    req.items[0] = garment(ex::kCotton, static_cast<std::int32_t>(ex::GarmentCategory::Top), ex::kOrdinary, 1000.0f,
                           static_cast<std::int32_t>(ex::SoilLevel::Light));
    const xpert_washing_result_t first = run(req, &rc);
    const xpert_washing_result_t second = run(req, &rc);
    const bool identical = first.status == second.status && first.program == second.program &&
                           first.temperature_c == second.temperature_c && first.spin_rpm == second.spin_rpm &&
                           first.wash_duration_min == second.wash_duration_min;
    print_decision("same_input_1", first, rc);
    print_decision("same_input_2", second, rc);
    printf("repeat: identical=%s\n", identical ? "yes" : "no");
    printf("registry: rule=%s bayes=%s\n",
           xpert::find_rule_manifest("washing_machine").has_value() ? "present" : "absent",
           xpert::find_bayes_manifest("washing_machine").has_value() ? "present" : "absent");
    // [/compare]
    return 0;
}
