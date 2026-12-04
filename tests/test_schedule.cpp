#include <gtest/gtest.h>
#include "bondcore/schedule.hpp"

using namespace bondcore;

static Bond make_bond(Date issue, Date maturity, int freq = 2) {
    Bond b;
    b.id = "T";
    b.issue_date = issue;
    b.maturity_date = maturity;
    b.coupon_rate = 0.05;
    b.frequency = freq;
    return b;
}

TEST(Schedule, SemiAnnualAligned) {
    Bond b = make_bond(Date(2026,1,15), Date(2028,1,15));
    auto dates = unadjusted_period_dates(b);
    ASSERT_EQ(dates.size(), 5u);
    EXPECT_EQ(dates[0], Date(2026,1,15));
    EXPECT_EQ(dates[1], Date(2026,7,15));
    EXPECT_EQ(dates[4], Date(2028,1,15));
}

TEST(Schedule, ShortFirstStub) {
    // 2.25-year tenor, semi-annual: front stub of ~3 months.
    Bond b = make_bond(Date(2026,1,15), Date(2028,4,15));
    auto dates = unadjusted_period_dates(b);
    ASSERT_EQ(dates.size(), 6u);
    EXPECT_EQ(dates[0], Date(2026,1,15));
    EXPECT_EQ(dates[1], Date(2026,4,15));   // stub: 3 months
    EXPECT_EQ(dates[2], Date(2026,10,15));
    EXPECT_EQ(dates[5], Date(2028,4,15));
}

TEST(Schedule, EndOfMonthRule) {
    Bond b = make_bond(Date(2025,8,31), Date(2026,8,31));
    b.end_of_month = true;
    auto dates = unadjusted_period_dates(b);
    ASSERT_EQ(dates.size(), 3u);
    EXPECT_EQ(dates[1], Date(2026,2,28));   // EOM: month-end, not Feb 31->clamped 28 same, but check leap case
    Bond leap = make_bond(Date(2023,8,31), Date(2024,8,31));
    leap.end_of_month = true;
    auto ldates = unadjusted_period_dates(leap);
    EXPECT_EQ(ldates[1], Date(2024,2,29));
}

TEST(Schedule, BusinessDayAdjustment) {
    // 2026-01-17 is a Saturday; Following -> Monday 2026-01-19.
    Bond b = make_bond(Date(2025,7,17), Date(2026,1,17));
    b.frequency = 2;
    auto flows = build_schedule(b);
    ASSERT_GE(flows.size(), 2u);
    EXPECT_EQ(flows[0].accrual_end, Date(2026,1,17));
    EXPECT_EQ(flows[0].payment_date, Date(2026,1,19));
}

TEST(Schedule, ModifiedFollowingStaysInMonth) {
    // 2026-01-31 is a Saturday. Following would land Feb 2 (next month);
    // Modified Following must fall back to Friday Jan 30.
    Calendar cal;
    EXPECT_EQ(cal.adjust(Date(2026,1,31), BusinessDayConvention::Following), Date(2026,2,2));
    EXPECT_EQ(cal.adjust(Date(2026,1,31), BusinessDayConvention::ModifiedFollowing), Date(2026,1,30));
    EXPECT_EQ(cal.adjust(Date(2026,1,31), BusinessDayConvention::Preceding), Date(2026,1,30));
}

TEST(Schedule, PrincipalRepaidExactlyOnce) {
    Bond b = make_bond(Date(2026,1,15), Date(2031,1,15));
    auto flows = build_schedule(b);
    int principal_count = 0;
    double principal_amount = 0.0;
    for (const auto& cf : flows) {
        if (cf.type == FlowType::Principal) { ++principal_count; principal_amount = cf.amount; }
    }
    EXPECT_EQ(principal_count, 1);
    EXPECT_DOUBLE_EQ(principal_amount, 100.0);
}

TEST(Schedule, ZeroCouponHasSingleCashFlow) {
    Bond b = make_bond(Date(2026,1,15), Date(2031,1,15), 0);
    auto flows = build_schedule(b);
    // Coupon legs with amount 0 are suppressed; only principal remains.
    ASSERT_EQ(flows.size(), 1u);
    EXPECT_EQ(flows[0].type, FlowType::Principal);
}

TEST(Schedule, CouponAmountUsesDayCount) {
    Bond b = make_bond(Date(2026,1,15), Date(2027,1,15), 2);
    b.day_count = DayCount::Thirty360US;
    auto flows = build_schedule(b);
    ASSERT_GE(flows.size(), 2u);
    // 30/360 semi-annual periods are exactly 0.5y -> coupon = 100 * 0.05 * 0.5.
    EXPECT_DOUBLE_EQ(flows[0].amount, 2.5);
}

TEST(Schedule, HolidayCalendarShiftsPayment) {
    Bond b = make_bond(Date(2025,7,4), Date(2026,1,4));
    b.frequency = 2;
    // 2026-01-04 is a Sunday already; add the following Monday as a holiday.
    b.calendar.add_holiday(Date(2026,1,5));
    auto flows = build_schedule(b);
    EXPECT_EQ(flows[0].accrual_end, Date(2026,1,4));
    EXPECT_EQ(flows[0].payment_date, Date(2026,1,6));
}
