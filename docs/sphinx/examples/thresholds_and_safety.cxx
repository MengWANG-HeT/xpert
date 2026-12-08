// Three threshold roles, four gates, and which of the gates actually answers.
//
// `docsexamples_gate.py` X7 links the library's translation units, so `guard_learnable`,
// `check_rule_pack` and the threshold types below are the shipped ones. The point of the
// table is that three gates refuse or allow and the fourth never says anything: a role in a
// manifest is a declaration, not a check, and this program prints that rather than repeating
// a claim about it.
//
// One instantiation is deliberately absent. `FrozenThreshold<ThresholdRole::Preference, T>`
// is refused at compile time by a `static_assert`, so a program that showed it would not
// build; the "frozen" column says so instead of pretending to have run it.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

#include "xpert/engine/rule/thresholds.hpp"             // ThresholdRole, guard_learnable, the two types
#include "xpert/examples/washing_machine/rule_pack.hpp" // WashingRulePack::manifest()
#include "xpert/pack/conformance.hpp"                   // check_rule_pack
#include "xpert/pack/manifest.hpp"                      // ThresholdDecl, PackManifest

namespace r = xpert::rule;

/// Does `T` have a member `update(v)`? This is how the compile-time half is observed
/// without a failing translation unit: the frozen types simply have no such member.
template <typename T, typename = void> struct has_update : std::false_type {};

template <typename T> struct has_update<T, std::void_t<decltype(std::declval<T&>().update(0))>> : std::true_type {};

/// A pack that declares its thresholds with the wrong `learnable` flags and nothing else,
/// so the conformance report can be asked whether it noticed.
struct RoleProbePack {
    struct Vocabulary {};
    struct Derivation {};
    struct Policy {};
    struct ThresholdRoles {};
    struct Messages {};

    static xpert::PackManifest manifest() {
        static constexpr xpert::ThresholdDecl kThresholds[] = {
            {"scald_limit_c", "Safety", true},    // declared learnable: wrong on purpose
            {"load_tier_g", "Engineering", true}, // declared learnable: wrong on purpose
            {"soil_index", "Preference", false},  // declared frozen: wrong on purpose
        };
        static constexpr xpert::ClaimDecl kClaims[] = {
            {"probe", "docs/sphinx/source/guides/thresholds-and-safety.rst", "no falsifier exists"},
        };
        static constexpr xpert::SourceRef kSources[] = {
            {"probe", "model_knowledge", "a probe, not a domain", "", "", "", "", "low"},
        };
        xpert::PackManifest m;
        m.id = "role_probe";
        m.version = "0.1.0";
        m.fidelity = xpert::Fidelity::Skeleton;
        m.thresholds = etl::span<const xpert::ThresholdDecl>(kThresholds);
        m.claims = etl::span<const xpert::ClaimDecl>(kClaims);
        m.sources = etl::span<const xpert::SourceRef>(kSources);
        return m;
    }
};

static const char* role_name(r::ThresholdRole role) {
    switch (role) {
    case r::ThresholdRole::Safety:
        return "Safety";
    case r::ThresholdRole::Engineering:
        return "Engineering";
    default:
        return "Preference";
    }
}

// [gates]
/// The compile-time gate: `FrozenThreshold<Role, T>` instantiates for Safety and Engineering
/// and `static_assert`s against Preference, so that cell is a refusal we cannot execute.
static const char* frozen_cell(r::ThresholdRole role) {
    return role == r::ThresholdRole::Preference ? "refused" : "allowed";
}

/// The update gate. `ExternalThreshold` carries no role parameter, so this column says "the
/// frozen type has no update member", not "a Safety value cannot be updated" -- the program
/// demonstrates the difference two lines later.
static const char* update_cell(r::ThresholdRole role) {
    if (role == r::ThresholdRole::Safety) {
        return has_update<r::SafetyThreshold<int>>::value ? "allowed" : "refused";
    }
    if (role == r::ThresholdRole::Engineering) {
        return has_update<r::EngineeringThreshold<int>>::value ? "allowed" : "refused";
    }
    return has_update<r::ExternalThreshold<int>>::value ? "allowed" : "refused";
}

static const char* guard_cell(r::ThresholdRole role) {
    return r::guard_learnable(role) == XPERT_OK ? "allowed" : "refused";
}
// [/gates]

int main(int argc, char** argv) {
    const r::ThresholdRole roles[3] = {r::ThresholdRole::Safety, r::ThresholdRole::Engineering,
                                       r::ThresholdRole::Preference};

    if (argc > 1 && std::string(argv[1]) == "--csv") {
        std::printf("# xpert decision table v1\n# domain=thresholds_and_safety\n");
        std::printf("# dims=gate:4,role:3\n");
        std::printf("# values=gate:frozen|update|guard|manifest\n");
        std::printf("# values=role:Safety|Engineering|Preference\n");
        std::printf("# labels=refused|allowed|unchecked\n");
        std::printf("case,d0,d1,label\n");
        for (int g = 0; g < 4; ++g) {
            for (int i = 0; i < 3; ++i) {
                const char* cell = g == 0 ? frozen_cell(roles[i])
                                   : g == 1 ? update_cell(roles[i])
                                   : g == 2 ? guard_cell(roles[i])
                                            : "unchecked";
                std::printf("%d,%d,%d,%s\n", g * 3 + i, g, i, cell);
            }
        }
        return 0;
    }

    std::printf("thresholds_and_safety: 3 roles x 4 gates\n");
    std::printf("%-12s %-10s %-10s %-8s %s\n", "role", "frozen", "update", "guard", "manifest");
    for (const auto role : roles) {
        std::printf("%-12s %-10s %-10s %-8d %s\n", role_name(role), frozen_cell(role), update_cell(role),
                    static_cast<int>(r::guard_learnable(role)), "unchecked");
    }
    std::printf("  frozen: Safety and Engineering instantiate; Preference is a static_assert, not a run\n");
    std::printf("  guard:  Safety=%d Engineering=%d Preference=%d, and nothing in the library calls it\n",
                static_cast<int>(r::guard_learnable(r::ThresholdRole::Safety)),
                static_cast<int>(r::guard_learnable(r::ThresholdRole::Engineering)),
                static_cast<int>(r::guard_learnable(r::ThresholdRole::Preference)));

    // [borrowed]
    std::printf("the learnable type does not ask what it holds:\n");
    r::ExternalThreshold<int> borrowed{9000}; // a dry-weight safety limit, in the learnable type
    std::printf("  ExternalThreshold<int>{9000}: expected=%d role=%s is_learnable=%d\n", borrowed.expected(),
                role_name(borrowed.role), borrowed.is_learnable ? 1 : 0);
    borrowed.update(9500);
    std::printf("  update(9500) -> %d, reset() -> ", borrowed.expected());
    borrowed.reset();
    std::printf("%d\n", borrowed.expected());

    // [/borrowed]

    const xpert::PackManifest washing = xpert::examples::washing_machine::WashingRulePack::manifest();
    std::printf("washing_machine thresholds, from the pack's own manifest:\n");
    for (std::size_t i = 0; i < washing.thresholds.size(); ++i) {
        const xpert::ThresholdDecl& t = washing.thresholds[i];
        std::printf("  %-26s %-12s learnable=%d\n", std::string(t.name).c_str(), std::string(t.role).c_str(),
                    t.learnable ? 1 : 0);
    }

    const xpert::ConformanceReport report = xpert::check_rule_pack<RoleProbePack>();
    std::printf("probe: Safety and Engineering declared learnable, Preference declared frozen\n");
    std::printf("  check_rule_pack -> ok=%d failures=%zu skipped=%zu\n", report.ok() ? 1 : 0,
                report.failures.size(), report.skipped.size());
    return 0;
}
