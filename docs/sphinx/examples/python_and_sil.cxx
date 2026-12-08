// Six host-loop ticks through the C ABI the Python module is a thin wrapper over, printed
// for the documentation.
//
// `docsexamples_gate.py` compares this program's stdout with `python_and_sil.expected` and
// its `--csv` output with `python_and_sil.csv`.  Both files are generated from here.
//
// `xpert_python.washing_evaluate` does three things and nothing else (api/python_bindings.cpp):
// it copies a Python dict into `xpert_washing_request_t`, it calls `xpert_washing_evaluate`,
// and it copies `xpert_washing_result_t` back out key by key.  This program is the middle
// step plus the same copying on the way out, so every number below is a number a Python
// caller can read -- and every field the Python dict does not carry is visible as absent.
//
// The five fields do not all mean the same thing when they are negative: `temperature_c` is
// -2 for "no recommendation" and -1 for ambient water, and the other three are -1 for "no
// recommendation".  A loop that tests `< 0` cannot tell those apart, which is the point of
// the figure.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

#include "xpert/api/xpert_api.h"
#include "xpert/examples/washing_machine/types.hpp"
#include "xpert/examples/washing_machine/washing_api.h"

namespace wm = xpert::examples::washing_machine;

namespace {

/// One tick of the host loop: the request, and the name the figure uses for it.
struct Tick {
    const char* name;
    xpert_washing_request_t request;
};

/// A garment as the Python dict spells it: `materials` is a bitset, every other care field
/// is an index into the pack's own enum.  `dry_weight_g` is NaN for "not weighed".
xpert_washing_item_t item(std::uint32_t materials, wm::GarmentCategory category, float grams,
                          wm::SoilLevel soil) {
    xpert_washing_item_t it{};
    it.materials = materials;
    it.category = static_cast<std::int32_t>(category);
    it.dry_weight_g = grams;
    it.soil_level = static_cast<std::int32_t>(soil);
    it.lint_giver = static_cast<std::int32_t>(wm::TriState::No);
    it.lint_taker = static_cast<std::int32_t>(wm::TriState::No);
    it.constructions = wm::kOrdinary;
    it.bulk_or_fill = static_cast<std::int32_t>(wm::BulkOrFill::None);
    it.special_finish = 0;
    it.stain_type = wm::kNoVisibleStain;
    return it;
}

Tick tick(const char* name, wm::ColorStrategy strategy, int color_group) {
    Tick t{};
    t.name = name;
    t.request.color_strategy = static_cast<std::int32_t>(strategy);
    t.request.color_group = color_group;
    return t;
}

/// `-2` and `-1` are two different absences; the figure has three classes, not two.
const char* temperature_class(std::int32_t c) {
    if (c == -2) {
        return "sentinel";
    }
    return c == -1 ? "ambient" : "value";
}

const char* sentinel_class(std::int32_t v) { return v == -1 ? "sentinel" : "value"; }

const char* status_name(std::int32_t s) {
    switch (s) {
    case 0:
        return "recommendable";
    case 1:
        return "suggest split";
    case 2:
        return "reload and reweigh";
    default:
        return "retry input";
    }
}

const char* or_null(const char* s) { return s == nullptr ? "null" : s; }

int emit_csv(const Tick* ticks, std::size_t count) {
    const char* const fields[] = {"temperature", "spin", "duration", "rinse"};
    printf("# xpert decision table v1\n# domain=washing_machine\n# dims=tick:%zu,field:%zu\n", count,
           sizeof(fields) / sizeof(fields[0]));
    printf("# values=tick:");
    for (std::size_t i = 0; i < count; ++i) {
        printf("%s%s", i == 0 ? "" : "|", ticks[i].name);
    }
    printf("\n# values=field:temperature|spin|duration|rinse\n# labels=value|ambient|sentinel\n");
    printf("case,d0,d1,label\n");
    for (std::size_t i = 0; i < count; ++i) {
        xpert_washing_result_t out{};
        if (xpert_washing_evaluate(&ticks[i].request, &out) != XPERT_OK) {
            continue;
        }
        printf("%zu,%zu,0,%s\n", i * 4 + 0, i, temperature_class(out.temperature_c));
        printf("%zu,%zu,1,%s\n", i * 4 + 1, i, sentinel_class(out.spin_rpm));
        printf("%zu,%zu,2,%s\n", i * 4 + 2, i, sentinel_class(out.wash_duration_min));
        printf("%zu,%zu,3,%s\n", i * 4 + 3, i, sentinel_class(out.rinse_count));
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const float missing = std::numeric_limits<float>::quiet_NaN();

    // Six ticks: two that recommend, and four that refuse in four different ways.  The
    // refusals are the interesting half -- a Python caller sees them as `status`, not as an
    // exception, because `XPERT_OK` is the only code the wrapper turns into a raise.
    Tick ticks[6] = {
        tick("empty", wm::ColorStrategy::Mixed, -1),
        tick("cotton", wm::ColorStrategy::Mixed, -1),
        tick("nan_weight", wm::ColorStrategy::Mixed, -1),
        tick("overload", wm::ColorStrategy::Mixed, -1),
        tick("split", wm::ColorStrategy::Mixed, -1),
        tick("denim", wm::ColorStrategy::Separate, static_cast<int>(wm::ColorGroup::Dark)),
    };
    ticks[1].request.item_count = 1;
    ticks[1].request.items[0] = item(wm::kCotton, wm::GarmentCategory::Top, 1000.0f, wm::SoilLevel::Light);
    ticks[2].request.item_count = 1;
    ticks[2].request.items[0] = item(wm::kCotton, wm::GarmentCategory::Top, missing, wm::SoilLevel::Light);
    ticks[3].request.item_count = 2;
    ticks[3].request.items[0] = item(wm::kCotton, wm::GarmentCategory::Top, 5000.0f, wm::SoilLevel::Medium);
    ticks[3].request.items[1] = item(wm::kCotton, wm::GarmentCategory::Top, 5000.0f, wm::SoilLevel::Medium);
    ticks[4].request.item_count = 2;
    ticks[4].request.items[0] = item(wm::kCotton, wm::GarmentCategory::Top, 1000.0f, wm::SoilLevel::Light);
    ticks[4].request.items[1] = item(wm::kCotton, wm::GarmentCategory::Top, 1000.0f, wm::SoilLevel::Heavy);
    ticks[5].request.item_count = 1;
    ticks[5].request.items[0] = item(wm::kCotton, wm::GarmentCategory::Denim, 1000.0f, wm::SoilLevel::Light);

    if (argc > 1 && std::strcmp(argv[1], "--csv") == 0) {
        return emit_csv(ticks, 6);
    }

    // The three scalar bindings, and the one that returns bytes instead of a struct.
    std::uint32_t needed = 0;
    const xpert_err_t exported = xpert_bayes_uniform_export("triage_bayes", nullptr, 0, &needed);
    printf("abi_version()=%u  version_string()=%s  err_str(31)=%s\n", xpert_abi_version(), xpert_version_string(),
           xpert_err_str(XPERT_ERR_FEEDBACK_RANGE));
    printf("bayes_uniform_model(\"triage_bayes\") -> %s, %u bytes\n", xpert_err_str(exported), needed);

    std::size_t recommended = 0;
    std::size_t sentinel_fields = 0;
    for (std::size_t i = 0; i < 6; ++i) {
        xpert_washing_result_t out{};
        // The return is `int32_t`, not `xpert_err_t`: it shares the 0-3 range with
        // `out.status`, so this program prints both and trusts only the second.
        const std::int32_t err = xpert_washing_evaluate(&ticks[i].request, &out);
        printf("\ntick %zu  %s\n", i + 1, ticks[i].name);
        printf("  xpert_washing_evaluate -> %d (%s)\n", err, xpert_err_str(static_cast<xpert_err_t>(err)));
        printf("  status=%d (%s)  program=%d  program_name=%s\n", out.status, status_name(out.status), out.program,
               or_null(out.program_name));
        printf("  temperature_c=%d  spin_rpm=%d  wash_duration_min=%d  rinse_count=%d\n", out.temperature_c,
               out.spin_rpm, out.wash_duration_min, out.rinse_count);
        printf("  retry_prompt=%s\n", or_null(out.retry_prompt));
        printf("  reload_prompt=%s\n", or_null(out.reload_prompt));
        recommended += out.status == 0 ? 1 : 0;
        sentinel_fields += out.spin_rpm == -1 ? 1 : 0;
        sentinel_fields += out.wash_duration_min == -1 ? 1 : 0;
        sentinel_fields += out.rinse_count == -1 ? 1 : 0;
        sentinel_fields += out.temperature_c == -2 ? 1 : 0;
    }

    printf("\nrecommendable ticks: %zu/%d\n", recommended, 6);
    printf("sentinel fields: %zu/%d\n", sentinel_fields, 6 * 4);
    printf("program_name is never null: \"%s\" is the placeholder, not an empty string\n",
           "未推荐");
    return 0;
}
