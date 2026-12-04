#include <gtest/gtest.h>
#include "bondcore/json_io.hpp"
#include "bondcore/pricer.hpp"
#include "bondcore/solver.hpp"
#include <cmath>
#include <limits>

using namespace bondcore;

static Bond valid() {
    Bond b;
    b.id = "A";
    b.issue_date = Date(2024,1,15);
    b.maturity_date = Date(2030,1,15);
    b.coupon_rate = 0.05;
    return b;
}

TEST(Adversarial, InvalidTermSheetsRejected) {
    {
        Bond b = valid(); b.maturity_date = b.issue_date;
        EXPECT_THROW(b.validate(), BondError);
    }
    {
        Bond b = valid(); b.coupon_rate = -0.01;
        EXPECT_THROW(b.validate(), BondError);
    }
    {
        Bond b = valid(); b.coupon_rate = std::numeric_limits<double>::quiet_NaN();
        EXPECT_THROW(b.validate(), BondError);
    }
    {
        Bond b = valid(); b.frequency = 3;
        EXPECT_THROW(b.validate(), BondError);
    }
    {
        Bond b = valid(); b.face_value = 0.0;
        EXPECT_THROW(b.validate(), BondError);
    }
    {
        Bond b = valid(); b.id = "";
        EXPECT_THROW(b.validate(), BondError);
    }
}

TEST(Adversarial, ExtremeYields) {
    Bond b = valid();
    Date s(2026,1,15);
    // Very high yield: still finite and positive.
    double p = price_from_yield(b, s, 5.0).dirty_price;
    EXPECT_TRUE(std::isfinite(p));
    EXPECT_GT(p, 0.0);
    EXPECT_LT(p, 5.0);  // 500% yield crushes a 6y bond's price
    // NaN yield rejected.
    EXPECT_THROW(price_from_yield(b, s, std::numeric_limits<double>::quiet_NaN()), PricingError);
}

TEST(Adversarial, YieldSolverRejectsNonPositiveOrNaNTarget) {
    Bond b = valid();
    // For positive cash flows every positive dirty price has a unique yield on
    // (-f, inf); non-positive / NaN targets are rejected explicitly.
    EXPECT_THROW(yield_to_maturity(b, Date(2026,1,15), 0.0), PricingError);
    EXPECT_THROW(yield_to_maturity(b, Date(2026,1,15), -5.0), PricingError);
    EXPECT_THROW(yield_to_maturity(b, Date(2026,1,15),
                                   std::numeric_limits<double>::quiet_NaN()), PricingError);
}

TEST(Adversarial, BrentRejectsInvalidBracket) {
    // Same-sign endpoints: explicit failure, never a silent "root".
    EXPECT_THROW(brent_solve([](double x) { return x * x + 1.0; }, 0.0, 1.0),
                 SolverError);
    // Non-finite function values: explicit failure.
    EXPECT_THROW(brent_solve([](double x) { return 1.0 / x; }, -1.0, 1.0),
                 SolverError);
}

TEST(Adversarial, HighPriceImpliesDeeplyNegativeYield) {
    Bond b = valid();
    // A dirty price far above total undiscounted cash flows still has a valid
    // (deeply negative) yield; the solver must find it, and the round trip
    // must reproduce the price.
    double y = yield_to_maturity(b, Date(2026,1,15), 10000.0);
    EXPECT_LT(y, -0.5);   // deeply negative
    EXPECT_GT(y, -2.0);   // above the -f singular point
    double back = price_from_yield(b, Date(2026,1,15), y).dirty_price;
    EXPECT_NEAR(back, 10000.0, 1e-6);
}

TEST(Adversarial, SettlementOnCouponDate) {
    Bond b = valid();
    b.day_count = DayCount::Thirty360US;   // exact-par compatible convention
    Date s(2026,1,15);  // exact coupon boundary
    auto pb = price_from_yield(b, s, 0.05);
    EXPECT_NEAR(pb.dirty_price, 100.0, 1e-9);  // par at coupon == yield
    EXPECT_NEAR(pb.accrued, 0.0, 1e-12);
}

TEST(Adversarial, SettlementOneDayBeforeMaturity) {
    Bond b = valid();
    Date s(2030,1,14);
    auto pb = price_from_yield(b, s, 0.05);
    EXPECT_TRUE(std::isfinite(pb.dirty_price));
    EXPECT_GT(pb.dirty_price, 100.0);   // final coupon + redemption, minimal discounting
    EXPECT_LT(pb.dirty_price, 103.0);
}

TEST(Adversarial, MalformedJsonRejected) {
    EXPECT_THROW(parse_bonds_json("not json"), InputError);
    EXPECT_THROW(parse_bonds_json("[]"), InputError);
    EXPECT_THROW(parse_bonds_json("{}"), InputError);
    EXPECT_THROW(parse_bonds_json("{\"bonds\": \"nope\"}"), InputError);
    EXPECT_THROW(parse_bonds_json("{\"bonds\": [{}]}"), InputError);
    EXPECT_THROW(parse_bonds_json(
        "{\"bonds\": [{\"id\":\"X\",\"issue_date\":\"2024-01-15\","
        "\"maturity_date\":\"2030-01-15\",\"coupon_rate\":\"5%\"}]}"), InputError);
    // duplicate ids
    EXPECT_THROW(parse_bonds_json(
        "{\"bonds\": ["
        "{\"id\":\"X\",\"issue_date\":\"2024-01-15\",\"maturity_date\":\"2030-01-15\",\"coupon_rate\":0.05},"
        "{\"id\":\"X\",\"issue_date\":\"2024-01-15\",\"maturity_date\":\"2030-01-15\",\"coupon_rate\":0.05}"
        "]}"), InputError);
    // invalid date string
    EXPECT_THROW(parse_bonds_json(
        "{\"bonds\": [{\"id\":\"X\",\"issue_date\":\"2024-13-15\","
        "\"maturity_date\":\"2030-01-15\",\"coupon_rate\":0.05}]}"), InputError);
}

TEST(Adversarial, MalformedCurveRejected) {
    EXPECT_THROW(parse_curve_json("{}", 1), InputError);
    // non-increasing pillars
    EXPECT_THROW(parse_curve_json(
        "{\"reference_date\":\"2026-01-01\",\"pillars\":["
        "{\"date\":\"2027-01-01\",\"rate\":0.05},"
        "{\"date\":\"2026-06-01\",\"rate\":0.05}]}", 1), InputError);
    // pillar before reference
    EXPECT_THROW(parse_curve_json(
        "{\"reference_date\":\"2026-01-01\",\"pillars\":["
        "{\"date\":\"2025-01-01\",\"rate\":0.05}]}", 1), InputError);
    // rate <= -100%
    EXPECT_THROW(parse_curve_json(
        "{\"reference_date\":\"2026-01-01\",\"pillars\":["
        "{\"date\":\"2027-01-01\",\"rate\":-1.5}]}", 1), InputError);
    // empty pillars
    EXPECT_THROW(parse_curve_json(
        "{\"reference_date\":\"2026-01-01\",\"pillars\":[]}", 1), InputError);
}

TEST(Adversarial, VeryLongMaturityHandled) {
    Bond b = valid();
    b.maturity_date = Date(2124,1,15);  // 100 years
    b.frequency = 2;                     // 200 coupons
    auto pb = price_from_yield(b, Date(2026,1,15), 0.05);
    EXPECT_TRUE(std::isfinite(pb.dirty_price));
    EXPECT_NEAR(pb.dirty_price, 100.0, 0.5);  // long par bond stays near par
}

TEST(Adversarial, NoSilentNaNPropagation) {
    // Any numerical failure must throw, never return a NaN "price".
    Bond b = valid();
    b.coupon_rate = 1.0;  // 100% coupon, extreme but valid domain edge
    auto pb = price_from_yield(b, Date(2026,1,15), 0.05);
    EXPECT_TRUE(std::isfinite(pb.dirty_price));
}
