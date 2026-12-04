// BondCore - fixed-rate bullet bond domain model (immutable term sheet).
#ifndef BONDCORE_BOND_HPP
#define BONDCORE_BOND_HPP

#include "bondcore/date.hpp"
#include "bondcore/calendar.hpp"
#include "bondcore/day_count.hpp"
#include <string>
#include <stdexcept>

namespace bondcore {

class BondError : public std::runtime_error {
public:
    explicit BondError(const std::string& msg) : std::runtime_error(msg) {}
};

struct Bond {
    std::string id;                 // instrument identifier (must be unique within a batch)
    Date issue_date;                // accrual (dated) date
    Date maturity_date;             // final redemption date
    double coupon_rate = 0.0;       // annual coupon rate as decimal (0.05 = 5%); >= 0
    int frequency = 2;              // coupons per year: 0 (zero-coupon), 1, 2, 4, 12
    DayCount day_count = DayCount::ActualActualISDA;
    BusinessDayConvention bdc = BusinessDayConvention::Following;
    Calendar calendar = Calendar::weekends_only();
    double face_value = 100.0;      // notional per bond, > 0
    double redemption_pct = 100.0;  // redemption as % of face, > 0
    bool end_of_month = false;      // EOM schedule generation rule

    // Validates the term sheet; throws BondError with a precise message.
    void validate() const;

    // Canonical serialization used for cache keys and determinism checks.
    std::string canonical_key() const;

    int coupon_period_months() const { return frequency > 0 ? 12 / frequency : 0; }
};

} // namespace bondcore

#endif
