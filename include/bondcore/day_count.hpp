// BondCore - day-count conventions.
// Supported: Actual/360, Actual/365F, Actual/Actual ISDA, 30/360 US (SIA), 30E/360.
// Reference: ISDA 2006 definitions; QuantLib daycounter implementations used as oracle.
#ifndef BONDCORE_DAY_COUNT_HPP
#define BONDCORE_DAY_COUNT_HPP

#include "bondcore/date.hpp"
#include <string>

namespace bondcore {

enum class DayCount {
    Actual360,
    Actual365F,
    ActualActualISDA,
    Thirty360US,
    ThirtyE360
};

DayCount day_count_from_string(const std::string& s);  // throws DateError on unknown
std::string day_count_to_string(DayCount dc);

// Year fraction between d1 (inclusive) and d2 (exclusive of accrual end day),
// per the convention's definition. Act/Act ISDA splits at year boundaries.
double year_fraction(DayCount dc, const Date& d1, const Date& d2);

// Day count as defined by the convention (for 30/360 variants this is the
// adjusted 30/360 day count, not the calendar day count).
int64_t day_count(DayCount dc, const Date& d1, const Date& d2);

} // namespace bondcore

#endif
