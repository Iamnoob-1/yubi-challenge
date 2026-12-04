#include "bondcore/schedule.hpp"
#include "bondcore/day_count.hpp"

namespace bondcore {

std::vector<Date> unadjusted_period_dates(const Bond& bond) {
    std::vector<Date> dates;
    dates.push_back(bond.issue_date);
    if (bond.frequency == 0) {
        dates.push_back(bond.maturity_date);
        return dates;
    }
    const int step = bond.coupon_period_months();
    const bool eom = bond.end_of_month && bond.maturity_date.is_end_of_month();
    // Generate backwards from maturity; final element near the issue date
    // becomes the front stub boundary.
    std::vector<Date> rev;
    Date cur = bond.maturity_date;
    rev.push_back(cur);
    while (true) {
        Date prev = cur.add_months(-step);
        if (eom) {
            int dim = days_in_month(prev.year(), prev.month());
            prev = Date(prev.year(), prev.month(), static_cast<unsigned>(dim));
        }
        if (prev <= bond.issue_date) break;
        rev.push_back(prev);
        cur = prev;
    }
    for (auto it = rev.rbegin(); it != rev.rend(); ++it) dates.push_back(*it);
    return dates;
}

std::vector<CashFlow> build_schedule(const Bond& bond) {
    std::vector<Date> dates = unadjusted_period_dates(bond);
    std::vector<CashFlow> flows;
    const size_t n = dates.size() - 1;
    flows.reserve(n + 1);
    for (size_t i = 0; i < n; ++i) {
        CashFlow cf;
        cf.accrual_start = dates[i];
        cf.accrual_end = dates[i + 1];
        cf.payment_date = bond.calendar.adjust(dates[i + 1], bond.bdc);
        cf.type = FlowType::Coupon;
        if (bond.frequency == 0 || bond.coupon_rate == 0.0) {
            cf.amount = 0.0;
        } else {
            double dcf = year_fraction(bond.day_count, dates[i], dates[i + 1]);
            cf.amount = bond.face_value * bond.coupon_rate * dcf;
        }
        if (cf.amount != 0.0 || bond.frequency > 0)
            flows.push_back(cf);
    }
    CashFlow principal;
    principal.accrual_start = dates.back();
    principal.accrual_end = dates.back();
    principal.payment_date = bond.calendar.adjust(bond.maturity_date, bond.bdc);
    principal.amount = bond.face_value * bond.redemption_pct / 100.0;
    principal.type = FlowType::Principal;
    flows.push_back(principal);
    return flows;
}

} // namespace bondcore
