// BondCore - coupon schedule and cash-flow generation.
//
// Conventions:
//  - Unadjusted period boundaries are generated backwards from maturity, so a
//    non-integral tenor produces a short first (front) stub.
//  - Coupon accrual uses the UNADJUSTED period boundaries.
//  - Payment dates are the adjusted dates (calendar + business-day convention).
//  - End-of-month rule: if the maturity date is a month-end, all unadjusted
//    period boundaries fall on month-ends.
#ifndef BONDCORE_SCHEDULE_HPP
#define BONDCORE_SCHEDULE_HPP

#include "bondcore/bond.hpp"
#include <vector>

namespace bondcore {

enum class FlowType { Coupon, Principal };

struct CashFlow {
    Date accrual_start;   // unadjusted
    Date accrual_end;     // unadjusted
    Date payment_date;    // adjusted per bdc + calendar
    double amount = 0.0;  // currency units for the bond's face value
    FlowType type = FlowType::Coupon;
};

// Full schedule for a bond: coupon flows (zero or more) plus one principal
// redemption flow at maturity. Throws BondError on invalid term sheets.
std::vector<CashFlow> build_schedule(const Bond& bond);

// Unadjusted coupon period boundaries, ascending, including issue and maturity.
std::vector<Date> unadjusted_period_dates(const Bond& bond);

} // namespace bondcore

#endif
