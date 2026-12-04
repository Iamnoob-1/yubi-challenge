#include <gtest/gtest.h>
#include "bondcore/day_count.hpp"

using namespace bondcore;

TEST(DayCount, Actual360) {
    // 2026-01-01 to 2026-07-01 is 181 actual days.
    EXPECT_EQ(day_count(DayCount::Actual360, Date(2026,1,1), Date(2026,7,1)), 181);
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::Actual360, Date(2026,1,1), Date(2026,7,1)),
                     181.0 / 360.0);
}

TEST(DayCount, Actual365F) {
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::Actual365F, Date(2026,1,1), Date(2027,1,1)),
                     365.0 / 365.0);
    // Leap year still divides by 365 (that is the "Fixed").
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::Actual365F, Date(2024,1,1), Date(2025,1,1)),
                     366.0 / 365.0);
}

TEST(DayCount, ActualActualISDA) {
    // Jun 1 2023 -> Jun 1 2025 spans a leap year: 214/365 + 366/366 + 151/365 = 2.
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::ActualActualISDA, Date(2023,6,1), Date(2025,6,1)), 2.0);
    // Within a single non-leap year.
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::ActualActualISDA, Date(2026,1,1), Date(2026,7,1)),
                     181.0 / 365.0);
    // Within a single leap year.
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::ActualActualISDA, Date(2024,1,1), Date(2024,3,1)),
                     60.0 / 366.0);
    // Symmetry: negative when reversed.
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::ActualActualISDA, Date(2025,6,1), Date(2023,6,1)), -2.0);
}

TEST(DayCount, Thirty360US) {
    EXPECT_DOUBLE_EQ(year_fraction(DayCount::Thirty360US, Date(2026,1,15), Date(2026,4,15)), 0.25);
    // 31st day-of-month rolls to 30: Jan 31 -> Feb 28 = 28 adjusted days.
    EXPECT_EQ(day_count(DayCount::Thirty360US, Date(2026,1,31), Date(2026,2,28)), 28);
    // Feb 29 -> Mar 31: D1 becomes 30 via the Feb-EOM rule, but D2 (31st) only
    // clamps when D1 was ORIGINALLY 30/31, so D2 stays 31: 30 + 1 = 31 days.
    // (Matches QuantLib Thirty360::USA.)
    EXPECT_EQ(day_count(DayCount::Thirty360US, Date(2024,2,29), Date(2024,3,31)), 31);
    // Both ends last day of Feb: D2 clamps to 30.
    EXPECT_EQ(day_count(DayCount::Thirty360US, Date(2024,2,29), Date(2026,2,28)), 720);
    // Full year is 360.
    EXPECT_EQ(day_count(DayCount::Thirty360US, Date(2026,1,15), Date(2027,1,15)), 360);
}

TEST(DayCount, ThirtyE360) {
    // European: both 31sts clamp to 30.
    EXPECT_EQ(day_count(DayCount::ThirtyE360, Date(2026,1,31), Date(2026,2,28)), 28);
    EXPECT_EQ(day_count(DayCount::ThirtyE360, Date(2026,3,31), Date(2026,4,30)), 30);
    EXPECT_EQ(day_count(DayCount::ThirtyE360, Date(2026,1,15), Date(2027,1,15)), 360);
    // US and European differ on Feb month-end pairs.
    EXPECT_NE(day_count(DayCount::ThirtyE360, Date(2026,2,28), Date(2026,3,31)),
              day_count(DayCount::Thirty360US, Date(2026,2,28), Date(2026,3,31)));
}

TEST(DayCount, RejectsUnknownNames) {
    EXPECT_THROW(day_count_from_string("ACT/ACT ICMA"), DateError);
    EXPECT_THROW(day_count_from_string(""), DateError);
    EXPECT_EQ(day_count_to_string(day_count_from_string("30/360")), "30/360 US");
}
