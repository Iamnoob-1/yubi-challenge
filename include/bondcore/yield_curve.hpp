// BondCore - immutable zero-coupon yield curve with log-linear discount-factor
// interpolation (piecewise-constant instantaneous forwards).
//
// The curve is defined by (pillar date, continuously compounded zero rate)
// pairs. Interpolating log discount factors linearly in time keeps discount
// factors positive for any input rates, including negative ones, and is the
// standard robust choice for production curves.
//
// Snapshots are immutable and carry a monotonically increasing version id;
// pricing caches key on the version so stale results cannot be served.
#ifndef BONDCORE_YIELD_CURVE_HPP
#define BONDCORE_YIELD_CURVE_HPP

#include "bondcore/date.hpp"
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <stdexcept>

namespace bondcore {

class CurveError : public std::runtime_error {
public:
    explicit CurveError(const std::string& msg) : std::runtime_error(msg) {}
};

struct CurvePillar {
    Date date;
    double zero_rate_cc;  // continuously compounded zero rate as decimal
};

class YieldCurve {
public:
    // reference_date: t=0 for the curve. Pillars must be strictly increasing
    // and all after reference_date. Rates must be finite and > -1 (-100%).
    YieldCurve(Date reference_date, std::vector<CurvePillar> pillars, uint64_t version = 0);

    Date reference_date() const { return ref_; }
    uint64_t version() const { return version_; }
    const std::vector<CurvePillar>& pillars() const { return pillars_; }

    // Time in years from reference date (Actual/365F basis for curve math).
    double time_from_reference(Date d) const;

    // Discount factor to date d. Flat-extrapolates the nearest zero rate
    // outside the pillar range (constant zero-rate extrapolation).
    double discount(Date d) const;

    // Continuously compounded zero rate at date d (interpolated in log-DF space).
    double zero_rate(Date d) const;

private:
    Date ref_;
    std::vector<CurvePillar> pillars_;
    std::vector<double> t_;        // pillar times in years
    std::vector<double> log_df_;   // log discount factors at pillars
    uint64_t version_;
};

// A versioned, atomically swappable market-data holder shared by pricers.
// Writers swap in a new snapshot under a lock; readers copy the shared_ptr
// under the same lock, so a reader always sees one consistent curve.
// Version must strictly increase on every update.
class MarketData {
public:
    MarketData() = default;
    explicit MarketData(std::shared_ptr<const YieldCurve> curve);

    std::shared_ptr<const YieldCurve> snapshot() const;
    void update(std::shared_ptr<const YieldCurve> curve);

private:
    mutable std::mutex mutex_;
    std::shared_ptr<const YieldCurve> curve_;
    uint64_t last_version_ = 0;
};

} // namespace bondcore

#endif
