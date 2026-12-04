#include "bondcore/yield_curve.hpp"
#include <cmath>

namespace bondcore {

YieldCurve::YieldCurve(Date reference_date, std::vector<CurvePillar> pillars, uint64_t version)
    : ref_(reference_date), pillars_(std::move(pillars)), version_(version) {
    if (pillars_.empty())
        throw CurveError("yield curve requires at least one pillar");
    Date prev = ref_;
    for (const auto& p : pillars_) {
        if (!(p.date > prev))
            throw CurveError("curve pillars must be strictly increasing and after the reference date " +
                             ref_.to_string() + " (offending pillar " + p.date.to_string() + ")");
        if (!std::isfinite(p.zero_rate_cc) || p.zero_rate_cc <= -1.0)
            throw CurveError("curve pillar " + p.date.to_string() +
                             " has invalid zero rate (must be finite and > -100%)");
        prev = p.date;
    }
    t_.reserve(pillars_.size());
    log_df_.reserve(pillars_.size());
    for (const auto& p : pillars_) {
        double t = time_from_reference(p.date);
        t_.push_back(t);
        log_df_.push_back(-p.zero_rate_cc * t);
    }
}

double YieldCurve::time_from_reference(Date d) const {
    return static_cast<double>(d - ref_) / 365.0;
}

double YieldCurve::zero_rate(Date d) const {
    double t = time_from_reference(d);
    if (t <= 0.0) {
        // At or before the reference date the zero rate is undefined in time;
        // use the shortest pillar's rate as the short-end flat extrapolation.
        return pillars_.front().zero_rate_cc;
    }
    double log_df;
    if (t <= t_.front()) {
        // Flat zero-rate extrapolation on the front pillar.
        log_df = -pillars_.front().zero_rate_cc * t;
    } else if (t >= t_.back()) {
        log_df = -pillars_.back().zero_rate_cc * t;
    } else {
        // Log-linear interpolation of discount factors between pillars.
        auto it = std::lower_bound(t_.begin(), t_.end(), t);
        size_t i = static_cast<size_t>(it - t_.begin());
        double t0 = t_[i - 1], t1 = t_[i];
        double w = (t - t0) / (t1 - t0);
        log_df = log_df_[i - 1] + w * (log_df_[i] - log_df_[i - 1]);
    }
    return -log_df / t;
}

double YieldCurve::discount(Date d) const {
    double t = time_from_reference(d);
    if (t <= 0.0) return 1.0;
    return std::exp(-zero_rate(d) * t);
}

MarketData::MarketData(std::shared_ptr<const YieldCurve> curve) {
    curve_ = std::move(curve);
    last_version_ = curve_->version();
}

std::shared_ptr<const YieldCurve> MarketData::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return curve_;
}

void MarketData::update(std::shared_ptr<const YieldCurve> curve) {
    if (!curve) throw CurveError("cannot install a null curve");
    std::lock_guard<std::mutex> lock(mutex_);
    if (curve->version() <= last_version_)
        throw CurveError("curve version must strictly increase on update (have " +
                         std::to_string(last_version_) + ", got " +
                         std::to_string(curve->version()) + ")");
    last_version_ = curve->version();
    curve_ = std::move(curve);
}

} // namespace bondcore
