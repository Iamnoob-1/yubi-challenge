#include "bondcore/calendar.hpp"

namespace bondcore {

BusinessDayConvention bdc_from_string(const std::string& s) {
    if (s == "Unadjusted") return BusinessDayConvention::Unadjusted;
    if (s == "Following") return BusinessDayConvention::Following;
    if (s == "ModifiedFollowing") return BusinessDayConvention::ModifiedFollowing;
    if (s == "Preceding") return BusinessDayConvention::Preceding;
    throw DateError("unknown business day convention: '" + s + "'");
}

std::string bdc_to_string(BusinessDayConvention c) {
    switch (c) {
        case BusinessDayConvention::Unadjusted: return "Unadjusted";
        case BusinessDayConvention::Following: return "Following";
        case BusinessDayConvention::ModifiedFollowing: return "ModifiedFollowing";
        case BusinessDayConvention::Preceding: return "Preceding";
    }
    throw DateError("invalid business day convention enum");
}

Calendar Calendar::weekends_only(const std::string& name) { return Calendar(name); }

Date Calendar::adjust(Date d, BusinessDayConvention c) const {
    switch (c) {
        case BusinessDayConvention::Unadjusted:
            return d;
        case BusinessDayConvention::Following: {
            while (!is_business_day(d)) d = d.add_days(1);
            return d;
        }
        case BusinessDayConvention::Preceding: {
            while (!is_business_day(d)) d = d.add_days(-1);
            return d;
        }
        case BusinessDayConvention::ModifiedFollowing: {
            Date f = d;
            while (!is_business_day(f)) f = f.add_days(1);
            if (f.month() == d.month()) return f;
            while (!is_business_day(d)) d = d.add_days(-1);
            return d;
        }
    }
    throw DateError("invalid business day convention enum");
}

Date Calendar::advance(Date d, int n) const {
    int step = n >= 0 ? 1 : -1;
    for (int i = 0; i < (n >= 0 ? n : -n);) {
        d = d.add_days(step);
        if (is_business_day(d)) ++i;
    }
    return d;
}

} // namespace bondcore
