#include <gtest/gtest.h>
#include "bondcore/date.hpp"

using namespace bondcore;

TEST(Date, LeapYearRules) {
    EXPECT_TRUE(is_leap_year(2024));
    EXPECT_TRUE(is_leap_year(2000));
    EXPECT_FALSE(is_leap_year(1900));
    EXPECT_FALSE(is_leap_year(2026));
    EXPECT_EQ(days_in_month(2024, 2), 29);
    EXPECT_EQ(days_in_month(2026, 2), 28);
    EXPECT_EQ(days_in_month(2026, 4), 30);
}

TEST(Date, RejectsInvalidDates) {
    EXPECT_THROW(Date(2026, 2, 29), DateError);   // not a leap year
    EXPECT_THROW(Date(2026, 13, 1), DateError);
    EXPECT_THROW(Date(2026, 0, 1), DateError);
    EXPECT_THROW(Date(2026, 4, 31), DateError);
    EXPECT_THROW(Date(2026, 1, 0), DateError);
    EXPECT_THROW(Date::from_string("2026/01/15"), DateError);
    EXPECT_THROW(Date::from_string("2026-1-5"), DateError);
    EXPECT_THROW(Date::from_string("abcd-ef-gh"), DateError);
    EXPECT_THROW(Date::from_string("2026-02-30"), DateError);
}

TEST(Date, SerialRoundTrip) {
    for (int64_t s : {0, 1, 1000, 20000, -1, 36525}) {
        Date d(s);
        EXPECT_EQ(d.serial(), s);
    }
    Date epoch(1970, 1, 1);
    EXPECT_EQ(epoch.serial(), 0);
    // Known anchor: 2000-02-29 is a real day; 2024-02-29 serial offset.
    Date leap(2024, 2, 29);
    Date next(2024, 3, 1);
    EXPECT_EQ(next - leap, 1);
}

TEST(Date, WeekdayAnchor) {
    EXPECT_EQ(Date(1970, 1, 1).weekday(), 3);       // Thursday
    EXPECT_EQ(Date(2026, 1, 15).weekday(), 3);      // Thursday (verified)
    EXPECT_TRUE(Date(2026, 1, 17).is_weekend());    // Saturday
    EXPECT_TRUE(Date(2026, 1, 18).is_weekend());    // Sunday
    EXPECT_FALSE(Date(2026, 1, 19).is_weekend());   // Monday
}

TEST(Date, AddMonthsClampsToMonthLength) {
    EXPECT_EQ(Date(2026, 1, 31).add_months(1), Date(2026, 2, 28));
    EXPECT_EQ(Date(2024, 1, 31).add_months(1), Date(2024, 2, 29));
    EXPECT_EQ(Date(2026, 8, 31).add_months(-6), Date(2026, 2, 28));
    EXPECT_EQ(Date(2026, 1, 15).add_months(12), Date(2027, 1, 15));
    EXPECT_EQ(Date(2026, 12, 15).add_months(1), Date(2027, 1, 15));
}

TEST(Date, EndOfMonthDetection) {
    EXPECT_TRUE(Date(2024, 2, 29).is_end_of_month());
    EXPECT_TRUE(Date(2026, 2, 28).is_end_of_month());
    EXPECT_FALSE(Date(2026, 2, 27).is_end_of_month());
    EXPECT_TRUE(Date(2026, 1, 31).is_end_of_month());
}

TEST(Date, IsoFormatting) {
    EXPECT_EQ(Date(2026, 1, 5).to_string(), "2026-01-05");
    EXPECT_EQ(Date::from_string("2026-01-05"), Date(2026, 1, 5));
}
