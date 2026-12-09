#include <gtest/gtest.h>

#include <type_traits>

#include "../../resources/kat/f2_bayes_kat/f2_bayes_check.hpp"
#include "xpert/pack/domain_list.hpp"

TEST(F2BayesKat, EachDomainClosesTheLoopAndRestoresState) {
    std::size_t index = 0;
    xpert::for_each_type(xpert::BayesPackList{}, [&index](auto* tag) {
        using Pack = std::remove_pointer_t<decltype(tag)>;
        ASSERT_LT(index, sizeof(xpert::test::kBayesCases) / sizeof(xpert::test::kBayesCases[0]));
        EXPECT_EQ(xpert::test::check_bayes_domain<Pack>(xpert::test::kBayesCases[index]), 0) << Pack::manifest().id;
        ++index;
    });
    EXPECT_EQ(index, sizeof(xpert::test::kBayesCases) / sizeof(xpert::test::kBayesCases[0]));
}

TEST(F2BayesKat, RefusesAnUnknownPreferredValue) {
    auto invalid = xpert::test::kBayesCases[0];
    invalid.preferred = "not-a-category";
    EXPECT_NE(xpert::test::check_bayes_domain<xpert::examples::dryer::DryerBayesPack>(invalid), 0);
}
