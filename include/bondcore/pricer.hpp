// BondCore - pricing engine: present value, clean/dirty price, accrued
// interest, yield-to-maturity and risk analytics for fixed-rate bullet bonds.
//
// Two pricing modes:
//  1. Flat-yield ("street convention") pricing with compounding at the bond's
//     coupon frequency. Time within the first (possibly partial) coupon period
//     uses the bond's own day-count convention via the standard fractional-
//     period exponent w.
//  2. Curve pricing: cash flows discounted with a YieldCurve snapshot.
//
// A templated kernel supports double (production) and cpp_dec_float_50
// (high-precision reference) arithmetic.
#ifndef BONDCORE_PRICER_HPP
#define BONDCORE_PRICER_HPP

#include "bondcore/bond.hpp"
#include "bondcore/schedule.hpp"
#include "bondcore/yield_curve.hpp"
#include <vector>
#include <stdexcept>

namespace bondcore {

class PricingError : public std::runtime_error {
public:
    explicit PricingError(const std::string& msg) : std::runtime_error(msg) {}
};

struct PriceBreakdown {
    double dirty_price;    // present value of remaining cash flows (in face-value units)
    double accrued;        // accrued interest at settlement
    double clean_price;    // dirty - accrued
    int flows_priced;      // number of remaining cash flows
};

struct RiskAnalytics {
    double ytm;                // yield to maturity (decimal), bond-compounding convention
    double macaulay_duration;  // years
    double modified_duration;  // years
    double convexity;          // years^2 (at the bond's compounding frequency)
    double dv01;               // currency change for a 1bp parallel yield move
};

// One discountable flow after settlement, in street-convention terms:
// exponent = whole coupon periods remaining + fractional first period.
struct DiscountableFlow {
    double amount;
    double exponent;     // number of coupon periods from settlement (can be fractional)
    double tau_years;    // time in years used for duration weighting
    Date payment_date;
};

// Builds the discountable flows for settlement. Throws PricingError if the
// bond is matured or the settlement precedes the issue date.
// Exposed for testing.
std::vector<DiscountableFlow> discountable_flows(const Bond& bond,
                                                 const std::vector<CashFlow>& flows,
                                                 const Date& settlement);

double accrued_interest(const Bond& bond, const std::vector<CashFlow>& flows,
                        const Date& settlement);

// Street-convention dirty price at flat yield (decimal). Frequency from the
// bond; zero-coupon bonds price with annual compounding of a single period.
// Yield must satisfy (1 + y/f) > 0. Throws PricingError otherwise.
double dirty_price_from_yield(const Bond& bond, const std::vector<CashFlow>& flows,
                              const Date& settlement, double yield);

PriceBreakdown price_from_yield(const Bond& bond, const Date& settlement, double yield);

// Curve-based dirty price (sum of CF * DF(payment date)).
double dirty_price_from_curve(const Bond& bond, const std::vector<CashFlow>& flows,
                              const Date& settlement, const YieldCurve& curve);

// Solve for the yield that reproduces target_dirty under the street
// convention. Bracket is searched adaptively over (-f, 10]; throws
// PricingError when no sign change exists (explicit convergence failure).
double yield_to_maturity(const Bond& bond, const Date& settlement, double target_dirty);

// Full analytics at a given yield (dirty price recomputed internally).
RiskAnalytics risk_analytics(const Bond& bond, const Date& settlement, double yield);

// High-precision reference price (50-digit decimal arithmetic) at a flat
// yield. Used to bound the error of the double production path.
long double dirty_price_from_yield_hp(const Bond& bond, const Date& settlement, double yield);

} // namespace bondcore

#endif
