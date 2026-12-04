#include "bondcore/date.hpp"
#include <cstdio>

namespace bondcore {

int64_t days_from_civil(int64_t y, unsigned m, unsigned d) noexcept {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

void civil_from_days(int64_t z, int64_t& y, unsigned& m, unsigned& d) noexcept {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : static_cast<unsigned>(-9));
    y += (m <= 2);
}

bool is_leap_year(int y) noexcept {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, unsigned m) noexcept {
    static const int dim[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m < 1 || m > 12) return 0;
    if (m == 2 && is_leap_year(y)) return 29;
    return dim[m - 1];
}

int days_in_year(int y) noexcept { return is_leap_year(y) ? 366 : 365; }

Date::Date(int y, unsigned m, unsigned d) {
    if (y < 1900 || y > 2200)
        throw DateError("year out of supported range [1900,2200]: " + std::to_string(y));
    if (m < 1 || m > 12)
        throw DateError("month out of range [1,12]: " + std::to_string(m));
    if (d < 1 || d > static_cast<unsigned>(days_in_month(y, m)))
        throw DateError("day " + std::to_string(d) + " invalid for " +
                        std::to_string(y) + "-" + std::to_string(m));
    serial_ = days_from_civil(y, m, d);
}

Date Date::from_string(const std::string& iso) {
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-')
        throw DateError("expected ISO date YYYY-MM-DD, got: '" + iso + "'");
    int y = 0; unsigned m = 0, d = 0;
    for (int i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) continue;
        char c = iso[i];
        if (c < '0' || c > '9')
            throw DateError("expected ISO date YYYY-MM-DD, got: '" + iso + "'");
        int digit = c - '0';
        if (i < 4) y = y * 10 + digit;
        else if (i < 7) m = m * 10 + digit;
        else d = d * 10 + digit;
    }
    return Date(y, m, d);
}

std::string Date::to_string() const {
    char buf[11];
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02u", year(), month(), day());
    return std::string(buf);
}

int Date::year() const { int64_t y; unsigned m, d; civil_from_days(serial_, y, m, d); return static_cast<int>(y); }
unsigned Date::month() const { int64_t y; unsigned m, d; civil_from_days(serial_, y, m, d); return m; }
unsigned Date::day() const { int64_t y; unsigned m, d; civil_from_days(serial_, y, m, d); return d; }

Date Date::add_months(int months) const {
    int64_t y = year();
    int m = static_cast<int>(month()) + months;
    y += (m - 1) / 12;
    m = (m - 1) % 12 + 1;
    if (m <= 0) { m += 12; y -= 1; }
    unsigned d = day();
    int dim = days_in_month(static_cast<int>(y), static_cast<unsigned>(m));
    if (static_cast<int>(d) > dim) d = static_cast<unsigned>(dim);
    return Date(static_cast<int>(y), static_cast<unsigned>(m), d);
}

} // namespace bondcore
