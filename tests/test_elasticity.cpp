#include <gtest/gtest.h>
#include "bondcore/elasticity.hpp"
#include <cmath>

using namespace bondcore;

TEST(Elasticity, IsoelasticMath) {
    IsoelasticDemand m{1000.0, 100.0, 1.5};
    // Q(100) = Q_ref.
    EXPECT_DOUBLE_EQ(m.quantity(100.0), 1000.0);
    // E=1.5: 1% price up -> ~1.5% quantity down (exact: (1.01)^-1.5).
    EXPECT_NEAR(m.quantity(101.0), 1000.0 * std::pow(1.01, -1.5), 1e-9);
    // Constant point elasticity.
    EXPECT_DOUBLE_EQ(m.point_elasticity(), -1.5);
}

TEST(Elasticity, PerfectlyInelasticAtZeroElasticity) {
    IsoelasticDemand m{500.0, 98.0, 0.0};
    EXPECT_DOUBLE_EQ(m.quantity(50.0), 500.0);
    EXPECT_DOUBLE_EQ(m.quantity(200.0), 500.0);
}

TEST(Elasticity, ValidationAndBoundaries) {
    EXPECT_THROW((IsoelasticDemand{0.0, 100.0, 1.0}).validate(), ElasticityError);
    EXPECT_THROW((IsoelasticDemand{100.0, -1.0, 1.0}).validate(), ElasticityError);
    EXPECT_THROW((IsoelasticDemand{100.0, 100.0, -0.5}).validate(), ElasticityError);
    IsoelasticDemand m{100.0, 100.0, 1.0};
    EXPECT_THROW(m.quantity(0.0), ElasticityError);
    EXPECT_THROW(m.quantity(-5.0), ElasticityError);
}

TEST(Elasticity, LinearModelFloorsAtZero) {
    LinearDemand m{100.0, 100.0, 10.0};
    EXPECT_DOUBLE_EQ(m.quantity(100.0), 100.0);
    EXPECT_DOUBLE_EQ(m.quantity(105.0), 50.0);
    EXPECT_DOUBLE_EQ(m.quantity(200.0), 0.0);  // floored
    EXPECT_THROW(m.point_elasticity(200.0), ElasticityError);
    // Elasticity magnitude rises as quantity falls (standard linear-demand fact).
    EXPECT_LT(std::fabs(m.point_elasticity(101.0)), std::fabs(m.point_elasticity(109.0)));
}

TEST(Elasticity, ScenarioAnalysisConsistency) {
    IsoelasticDemand m{1000.0, 100.0, 1.2};
    auto sc = scenario_analysis(m, {-0.05, 0.0, 0.05});
    ASSERT_EQ(sc.size(), 3u);
    EXPECT_NEAR(sc[0].shocked_price, 95.0, 1e-12);
    EXPECT_GT(sc[0].quantity_change_pct, 0.0);  // price down -> demand up
    EXPECT_NEAR(sc[1].quantity_change_pct, 0.0, 1e-12);
    EXPECT_LT(sc[2].quantity_change_pct, 0.0);  // price up -> demand down
    EXPECT_THROW(scenario_analysis(m, {-1.5}), ElasticityError);
}
