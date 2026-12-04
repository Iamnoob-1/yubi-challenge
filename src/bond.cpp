#include "bondcore/bond.hpp"
#include <cmath>
#include <cstdio>

namespace bondcore {

void Bond::validate() const {
    if (id.empty()) throw BondError("bond id must not be empty");
    if (!(issue_date < maturity_date))
        throw BondError("bond '" + id + "': issue date " + issue_date.to_string() +
                        " must be strictly before maturity " + maturity_date.to_string());
    if (!std::isfinite(coupon_rate) || coupon_rate < 0.0)
        throw BondError("bond '" + id + "': coupon rate must be finite and >= 0");
    if (coupon_rate > 1.0)
        throw BondError("bond '" + id + "': coupon rate above 100% is outside the supported domain");
    switch (frequency) {
        case 0: case 1: case 2: case 4: case 12: break;
        default:
            throw BondError("bond '" + id + "': unsupported coupon frequency " +
                            std::to_string(frequency) + " (supported: 0,1,2,4,12)");
    }
    if (!std::isfinite(face_value) || face_value <= 0.0)
        throw BondError("bond '" + id + "': face value must be finite and > 0");
    if (!std::isfinite(redemption_pct) || redemption_pct <= 0.0)
        throw BondError("bond '" + id + "': redemption percentage must be finite and > 0");
    // Guard against schedules so dense they would be pathological (>1200 flows).
    if (frequency > 0) {
        int64_t months = (maturity_date.year() - issue_date.year()) * 12 +
                         (maturity_date.month() - issue_date.month());
        int64_t n = months / coupon_period_months() + 2;
        if (n > 1200)
            throw BondError("bond '" + id + "': schedule would exceed 1200 cash flows");
    }
}

std::string Bond::canonical_key() const {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "%s|%lld|%lld|%.17g|%d|%s|%s|%lld|%.17g|%.17g|%d",
                  id.c_str(),
                  static_cast<long long>(issue_date.serial()),
                  static_cast<long long>(maturity_date.serial()),
                  coupon_rate, frequency,
                  day_count_to_string(day_count).c_str(),
                  bdc_to_string(bdc).c_str(),
                  static_cast<long long>(0), // calendar name hashed below
                  face_value, redemption_pct, end_of_month ? 1 : 0);
    std::string key(buf);
    key += "|cal=" + calendar.name();
    for (int64_t h : calendar.holidays()) key += ":" + std::to_string(static_cast<long long>(h));
    return key;
}

} // namespace bondcore
