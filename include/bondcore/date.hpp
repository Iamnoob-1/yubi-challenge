// BondCore - proleptic Gregorian date type with serial arithmetic.
// Algorithms: Howard Hinnant's days_from_civil / civil_from_days (public domain).
#ifndef BONDCORE_DATE_HPP
#define BONDCORE_DATE_HPP

#include <cstdint>
#include <string>
#include <stdexcept>

namespace bondcore {

class DateError : public std::runtime_error {
public:
    explicit DateError(const std::string& msg) : std::runtime_error(msg) {}
};

// Days since 1970-01-01 (Unix epoch).
int64_t days_from_civil(int64_t y, unsigned m, unsigned d) noexcept;
void civil_from_days(int64_t z, int64_t& y, unsigned& m, unsigned& d) noexcept;

bool is_leap_year(int y) noexcept;
int days_in_month(int y, unsigned m) noexcept;   // m in 1..12
int days_in_year(int y) noexcept;

class Date {
public:
    Date() : serial_(0) {}                        // 1970-01-01
    Date(int y, unsigned m, unsigned d);          // throws DateError if invalid
    explicit Date(int64_t serial) : serial_(serial) {}

    static Date from_string(const std::string& iso);  // "YYYY-MM-DD", throws DateError
    std::string to_string() const;

    int year() const;
    unsigned month() const;
    unsigned day() const;
    int64_t serial() const { return serial_; }
    int weekday() const noexcept {                  // 0=Mon .. 6=Sun
        int64_t w = (serial_ % 7 + 7) % 7;
        return static_cast<int>((w + 3) % 7);
    }
    bool is_weekend() const noexcept { return weekday() >= 5; }
    bool is_end_of_month() const noexcept {
        return day() == static_cast<unsigned>(days_in_month(year(), month()));
    }

    Date add_months(int months) const;              // clamps day to month length
    Date add_days(int64_t days) const { return Date(serial_ + days); }

    friend bool operator==(const Date& a, const Date& b) { return a.serial_ == b.serial_; }
    friend bool operator!=(const Date& a, const Date& b) { return a.serial_ != b.serial_; }
    friend bool operator<(const Date& a, const Date& b) { return a.serial_ < b.serial_; }
    friend bool operator<=(const Date& a, const Date& b) { return a.serial_ <= b.serial_; }
    friend bool operator>(const Date& a, const Date& b) { return a.serial_ > b.serial_; }
    friend bool operator>=(const Date& a, const Date& b) { return a.serial_ >= b.serial_; }
    friend int64_t operator-(const Date& a, const Date& b) { return a.serial_ - b.serial_; }

private:
    int64_t serial_;
};

} // namespace bondcore

#endif
