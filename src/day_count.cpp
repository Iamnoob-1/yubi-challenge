#include "bondcore/day_count.hpp"

namespace bondcore {

DayCount day_count_from_string(const std::string& s) {
    if (s == "ACT/360" || s == "Actual/360") return DayCount::Actual360;
    if (s == "ACT/365F" || s == "Actual/365F") return DayCount::Actual365F;
    if (s == "ACT/ACT ISDA" || s == "Actual/Actual ISDA" || s == "ACT/ACT") return DayCount::ActualActualISDA;
    if (s == "30/360 US" || s == "30/360") return DayCount::Thirty360US;
    if (s == "30E/360") return DayCount::ThirtyE360;
    throw DateError("unknown day count convention: '" + s + "'");
}

std::string day_count_to_string(DayCount dc) {
    switch (dc) {
        case DayCount::Actual360: return "ACT/360";
        case DayCount::Actual365F: return "ACT/365F";
        case DayCount::ActualActualISDA: return "ACT/ACT ISDA";
        case DayCount::Thirty360US: return "30/360 US";
        case DayCount::ThirtyE360: return "30E/360";
    }
    throw DateError("invalid day count enum");
}

static bool is_last_day_of_feb(const Date& d) {
    return d.month() == 2 && d.day() == static_cast<unsigned>(days_in_month(d.year(), 2));
}

int64_t day_count(DayCount dc, const Date& d1, const Date& d2) {
    switch (dc) {
        case DayCount::Actual360:
        case DayCount::Actual365F:
        case DayCount::ActualActualISDA:
            return d2 - d1;
        case DayCount::Thirty360US: {
            // 30/360 US (SIA / Bond basis), matching QuantLib Thirty360::US.
            int dd1 = static_cast<int>(d1.day());
            int dd2 = static_cast<int>(d2.day());
            int mm1 = static_cast<int>(d1.month());
            int mm2 = static_cast<int>(d2.month());
            int yy1 = d1.year();
            int yy2 = d2.year();
            if (dd1 == 31) dd1 = 30;
            if (dd2 == 31 && dd1 == 30) dd2 = 30;
            if (is_last_day_of_feb(d2) && is_last_day_of_feb(d1)) dd2 = 30;
            if (is_last_day_of_feb(d1)) dd1 = 30;
            return 360 * (yy2 - yy1) + 30 * (mm2 - mm1) + (dd2 - dd1);
        }
        case DayCount::ThirtyE360: {
            int dd1 = static_cast<int>(d1.day());
            int dd2 = static_cast<int>(d2.day());
            if (dd1 == 31) dd1 = 30;
            if (dd2 == 31) dd2 = 30;
            return 360 * (d2.year() - d1.year()) +
                   30 * (static_cast<int>(d2.month()) - static_cast<int>(d1.month())) +
                   (dd2 - dd1);
        }
    }
    throw DateError("invalid day count enum");
}

double year_fraction(DayCount dc, const Date& d1, const Date& d2) {
    switch (dc) {
        case DayCount::Actual360:
            return static_cast<double>(d2 - d1) / 360.0;
        case DayCount::Actual365F:
            return static_cast<double>(d2 - d1) / 365.0;
        case DayCount::ActualActualISDA: {
            if (d1 == d2) return 0.0;
            if (d1 > d2) return -year_fraction(dc, d2, d1);
            // ISDA: sum over each calendar-year portion of days/days-in-that-year.
            double sum = 0.0;
            Date cur = d1;
            while (true) {
                int y = cur.year();
                Date next_jan1(y + 1, 1, 1);
                Date end = d2 < next_jan1 ? d2 : next_jan1;
                sum += static_cast<double>(end - cur) / static_cast<double>(days_in_year(y));
                if (end == d2) break;
                cur = next_jan1;
            }
            return sum;
        }
        case DayCount::Thirty360US:
        case DayCount::ThirtyE360:
            return static_cast<double>(day_count(dc, d1, d2)) / 360.0;
    }
    throw DateError("invalid day count enum");
}

} // namespace bondcore
