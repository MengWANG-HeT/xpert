#include <cstdint>
#include <string>

#if XPERT_BAYES_DOMAIN == 0
#include "bayes_adapt_check.hpp"
#else
#include "f2_bayes_check.hpp"
#include "xpert/pack/domain_list.hpp"
#include <tuple>

template <std::size_t Index, typename List> struct PackAt;
template <std::size_t Index, typename... Packs> struct PackAt<Index, xpert::TypeList<Packs...>> {
    using type = std::tuple_element_t<Index, std::tuple<Packs...>>;
};
#endif

#if defined(__riscv)
extern "C" void riscv_exit(std::uint32_t code) {
    *reinterpret_cast<volatile std::uint32_t*>(0x100000UL) = (code << 16U) | 0x5555U;
    for (;;) {
        __asm__ volatile("wfi");
    }
}
#define MATRIX_EXIT riscv_exit
#else
extern "C" void arm_exit(std::uint32_t code);
#define MATRIX_EXIT arm_exit
#endif

#if XPERT_BAYES_DOMAIN == 0
extern char _binary_model_bin_start;
extern char _binary_model_bin_end;
#endif

extern "C" int main() {
#if XPERT_BAYES_DOMAIN == 0
    const char* begin = &_binary_model_bin_start;
    const char* end = &_binary_model_bin_end;
    const std::string bytes(begin, static_cast<std::size_t>(end - begin));
    int result = bayes_kat_run(bytes);
    if (result == 0) {
        result = bayes_kat_adapt(bytes);
    }
#else
    constexpr std::size_t count = sizeof(xpert::test::kBayesCases) / sizeof(xpert::test::kBayesCases[0]);
    static_assert(xpert::BayesPackList::size == count, "Bayesian test and pack lists must match");
    static_assert(XPERT_BAYES_DOMAIN > 0 && XPERT_BAYES_DOMAIN <= count, "unknown Bayesian domain");
    using Pack = typename PackAt<XPERT_BAYES_DOMAIN - 1, xpert::BayesPackList>::type;
    const int result = xpert::test::check_bayes_domain<Pack>(xpert::test::kBayesCases[XPERT_BAYES_DOMAIN - 1]);
#endif
    MATRIX_EXIT(static_cast<std::uint32_t>(result));
    return result;
}
