// BondCore - business-day calendar with configurable holidays and
// business-day adjustment conventions.
#ifndef BONDCORE_CALENDAR_HPP
#define BONDCORE_CALENDAR_HPP

#include "bondcore/date.hpp"
#include <set>
#include <string>
#include <vector>

namespace bondcore {

enum class BusinessDayConvention {
    Unadjusted,
    Following,
    ModifiedFollowing,
    Preceding
};

BusinessDayConvention bdc_from_string(const std::string& s);  // throws DateError on unknown
std::string bdc_to_string(BusinessDayConvention c);

// A calendar is a weekend rule (Saturday/Sunday) plus an explicit holiday set.
// Calendars are value objects: cheap to copy, safe to share read-only.
class Calendar {
public:
    Calendar() = default;
    explicit Calendar(std::string name) : name_(std::move(name)) {}

    static Calendar weekends_only(const std::string& name = "WeekendsOnly");

    const std::string& name() const { return name_; }

    void add_holiday(Date d) { holidays_.insert(d.serial()); }
    bool is_holiday(Date d) const { return holidays_.count(d.serial()) != 0; }
    bool is_business_day(Date d) const { return !d.is_weekend() && !is_holiday(d); }

    Date adjust(Date d, BusinessDayConvention c) const;
    Date advance(Date d, int n_business_days) const;  // signed business-day shift

    const std::set<int64_t>& holidays() const { return holidays_; }

private:
    std::string name_ = "WeekendsOnly";
    std::set<int64_t> holidays_;  // serial day numbers; sorted, lookup O(log n)
};

} // namespace bondcore

#endif
