// xpert manifest dump CLI (project-owned: the compliance mirror is tracked, so the
// tool that produces it must be too).
//
// Emits one manifest JSON per line as `pack_id\tjson`. gen_compliance.py
// compiles and runs this to extract the single source of truth (PackManifest)
// without linking the Bayesian engine (all inputs are header-only).

#include <cstdio>
#include <string>
#include <type_traits>

#include "xpert/pack/domain_list.hpp"
#include "xpert/pack/manifest_json.hpp"

namespace {

void emit(const char* id, const xpert::PackManifest& m) {
    const std::string j = xpert::manifest_to_json(m);
    std::printf("%s\t%s\n", id, j.c_str());
}

} // namespace

// 遍历域清单，单一事实源在 PackManifest。dump key 规则：
//   - 规则包：F1 Frozen → id；F2 Skeleton → id + "_rule"
//   - 贝叶斯包：id + "_bayes"
int main() {
    xpert::for_each_type(xpert::RulePackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::PackManifest m = Pack::manifest();
        const std::string key =
            (m.fidelity == xpert::Fidelity::Frozen) ? std::string(m.id) : std::string(m.id) + "_rule";
        emit(key.c_str(), m);
    });
    xpert::for_each_type(xpert::BayesPackList{}, [](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        const xpert::PackManifest m = Pack::manifest();
        const std::string key = std::string(m.id) + "_bayes";
        emit(key.c_str(), m);
    });
    return 0;
}
