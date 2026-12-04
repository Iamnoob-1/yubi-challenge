#include <gtest/gtest.h>
#include "bondcore/pricer.hpp"
#include <cmath>

using namespace bondcore;

static Bond std_bond() {
    Bond b;
    b.id = "T";
    b.issue_date = Date(2025,1,15);
    b.maturity_date = Date(2030,1,15);
    b.coupon_rate = 0.05;
    b.frequency = 2;
    return b;
}

TEST(Pricer, ParBondPricesAtParOnCouponDate) {
    // Exact par requires compatible conventions: 30/360 gives exact 0.5y
    // periods, so coupon per period == y/f * face exactly.
    Bond b = std_bond();
    b.day_count = DayCount::Thirty360US;
    auto pb = price_from_yield(b, Date(2026,1,15), 0.05);
    EXPECT_NEAR(pb.dirty_price, 100.0, 1e-9);
    EXPECT_NEAR(pb.accrued, 0.0, 1e-12);
    EXPECT_NEAR(pb.clean_price, 100.0, 1e-9);

    // Under ACT/ACT ISDA coupon periods are 181/365 != 0.5, so a par-yield
    // bond prices marginally off par. QuantLib shows the same effect.
    Bond b2 = std_bond();
    auto pb2 = price_from_yield(b2, Date(2026,1,15), 0.05);
    EXPECT_NEAR(pb2.dirty_price, 100.0, 0.01);
}

TEST(Pricer, ZeroCouponMatchesAnalytical) {
    Bond b;
    b.id = "ZC";
    b.issue_date = Date(2025,1,15);
    b.maturity_date = Date(2030,1,15);
    b.coupon_rate = 0.0;
    b.frequency = 0;
    Date settle(2026,1,15);
    double t = year_fraction(b.day_count, settle, b.maturity_date);
    double expected = 100.0 / std::pow(1.05, t);
    auto pb = price_from_yield(b, settle, 0.05);
    EXPECT_NEAR(pb.dirty_price, expected, 1e-9);
    EXPECT_DOUBLE_EQ(pb.accrued, 0.0);
}

TEST(Pricer, DirtyEqualsCleanPlusAccrued) {
    Bond b = std_bond();
    auto pb = price_from_yield(b, Date(2026,3,10), 0.06);
    EXPECT_NEAR(pb.dirty_price, pb.clean_price + pb.accrued, 1e-10);
    EXPECT_GT(pb.accrued, 0.0);
}

TEST(Pricer, AccruedAtHalfPeriod) {
    Bond b = std_bond();
    b.day_count = DayCount::Thirty360US;
    auto flows = build_schedule(b);
    // 30/360: 3 months into a 6-month period -> half the coupon.
    double acc = accrued_interest(b, flows, Date(2026,4,15));
    EXPECT_DOUBLE_EQ(acc, 100.0 * 0.05 * 0.25);
}

TEST(Pricer, PriceDecreasesAsYieldIncreases) {
    Bond b = std_bond();
    Date s(2026,3,10);
    double p4 = price_from_yield(b, s, 0.04).dirty_price;
    double p5 = price_from_yield(b, s, 0.05).dirty_price;
    double p6 = price_from_yield(b, s, 0.06).dirty_price;
    EXPECT_GT(p4, p5);
    EXPECT_GT(p5, p6);
}

TEST(Pricer, YieldRoundTrip) {
    Bond b = std_bond();
    Date s(2026,3,10);
    for (double y : {0.001, 0.03, 0.05, 0.08, 0.20}) {
        double dirty = price_from_yield(b, s, y).dirty_price;
        double solved = yield_to_maturity(b, s, dirty);
        EXPECT_NEAR(solved, y, 1e-10);
    }
}

TEST(Pricer, NegativeYieldSupported) {
    Bond b = std_bond();
    Date s(2026,3,10);
    double dirty = price_from_yield(b, s, -0.01).dirty_price;
    EXPECT_TRUE(std::isfinite(dirty));
    EXPECT_GT(dirty, 100.0);  // negative yield prices above par
    double solved = yield_to_maturity(b, s, dirty);
    EXPECT_NEAR(solved, -0.01, 1e-10);
}

TEST(Pricer, YieldFloorEnforced) {
    Bond b = std_bond();
    // y <= -frequency gives a non-positive discount base: must throw.
    EXPECT_THROW(price_from_yield(b, Date(2026,3,10), -2.0), PricingError);
    EXPECT_THROW(price_from_yield(b, Date(2026,3,10), -3.5), PricingError);
}

TEST(Pricer, DurationAndConvexitySanity) {
    Bond b = std_bond();
    Date s(2026,1,15);  // coupon date, exact 4y remaining
    auto ra = risk_analytics(b, s, 0.05);
    // At par: Macaulay duration of a 4y 5% s.a. bond ~ 3.60-3.75.
    EXPECT_NEAR(ra.macaulay_duration, 3.62, 0.1);
    EXPECT_NEAR(ra.modified_duration, ra.macaulay_duration / 1.025, 1e-12);
    EXPECT_GT(ra.convexity, 0.0);
    // DV01 = modified duration * price * 1e-4.
    EXPECT_NEAR(ra.dv01, ra.modified_duration * 100.0 * 1e-4, 1e-6);
}

TEST(Pricer, ZeroCouponDurationEqualsTime) {
    Bond b;
    b.id = "ZC";
    b.issue_date = Date(2025,1,15);
    b.maturity_date = Date(2030,1,15);
    b.frequency = 0;
    Date s(2026,1,15);
    auto ra = risk_analytics(b, s, 0.05);
    double t = year_fraction(b.day_count, s, b.maturity_date);
    EXPECT_NEAR(ra.macaulay_duration, t, 1e-9);
}

TEST(Pricer, HighPrecisionMatchesDoubleWithinTolerance) {
    Bond b = std_bond();
    Date s(2026,3,10);
    for (double y : {0.01, 0.05, 0.09}) {
        double d = price_from_yield(b, s, y).dirty_price;
        long double hp = dirty_price_from_yield_hp(b, s, y);
        long double rel = std::fabs((static_cast<long double>(d) - hp) / hp);
        EXPECT_LT(rel, 1e-12L) << "double path deviates from 50-digit reference";
    }
}

TEST(Pricer, CurvePricingFlatCurveMatchesStreetAtMatchingRate) {
    // A flat continuously-compounded curve does NOT equal street compounding;
    // verify against the analytical continuous-discounting value instead.
    Bond b = std_bond();
    Date ref(2026,1,15);
    std::vector<CurvePillar> pillars = {
        {Date(2027,1,15), 0.05}, {Date(2031,1,15), 0.05}
    };
    YieldCurve curve(ref, pillars, 1);
    auto flows = build_schedule(b);
    double pv = 0.0;
    for (const auto& cf : flows) {
        if (cf.payment_date <= ref) continue;
        double t = static_cast<double>(cf.accrual_end - ref) / 365.0;
        pv += cf.amount * std::exp(-0.05 * t);
    }
    double got = dirty_price_from_curve(b, flows, ref, curve);
    EXPECT_NEAR(got, pv, 1e-9);
}

TEST(Pricer, MaturedBondRejected) {
    Bond b = std_bond();
    EXPECT_THROW(price_from_yield(b, Date(2030,1,15), 0.05), PricingError);
    EXPECT_THROW(price_from_yield(b, Date(2031,1,15), 0.05), PricingError);
}

TEST(Pricer, SettlementBeforeIssueRejected) {
    Bond b = std_bond();
    EXPECT_THROW(price_from_yield(b, Date(2024,1,15), 0.05), PricingError);
}
