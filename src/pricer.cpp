#include "bondcore/pricer.hpp"
#include "bondcore/solver.hpp"
#include "bondcore/detail/pricing_kernel.hpp"
#include <cmath>
#include <boost/multiprecision/cpp_dec_float.hpp>

using boost::multiprecision::cpp_dec_float_50;

namespace bondcore {

std::vector<DiscountableFlow> discountable_flows(const Bond& bond,
                                                 const std::vector<CashFlow>& flows,
                                                 const Date& settlement) {
    if (settlement < bond.issue_date)
        throw PricingError("bond '" + bond.id + "': settlement " + settlement.to_string() +
                           " precedes issue date " + bond.issue_date.to_string());
    if (settlement >= bond.maturity_date)
        throw PricingError("bond '" + bond.id + "': settlement " + settlement.to_string() +
                           " is at or after maturity " + bond.maturity_date.to_string() +
                           " (matured bonds are outside the pricing domain)");

    // Discounting convention (documented in docs/CONVENTIONS.md):
    // each remaining cash flow is discounted at (1 + y/f)^(f*t), where f is
    // the bond's compounding frequency and t is the year fraction from
    // settlement to the flow's CONTRACTUAL date (unadjusted accrual end) in
    // the bond's day-count convention. This is the street convention and
    // matches QuantLib's flat-yield semantics; for 30/360 it coincides with
    // the classic fractional-period formula. Business-day adjustment shifts
    // the reported payment date, not the valuation date of the cash flow.
    const int f = bond.frequency > 0 ? bond.frequency : 1;
    std::vector<DiscountableFlow> out;
    for (const auto& cf : flows) {
        if (cf.payment_date <= settlement) continue;
        double amount = cf.amount;
        if (cf.type == FlowType::Coupon && amount == 0.0) continue;
        double t = year_fraction(bond.day_count, settlement, cf.accrual_end);
        if (t < 0.0)
            throw PricingError("bond '" + bond.id + "': negative time to cash flow");
        out.push_back({amount, static_cast<double>(f) * t, t, cf.payment_date});
    }
    if (out.empty())
        throw PricingError("bond '" + bond.id + "': no remaining cash flows after settlement");
    return out;
}

double accrued_interest(const Bond& bond, const std::vector<CashFlow>& flows,
                        const Date& settlement) {
    if (bond.frequency == 0 || bond.coupon_rate == 0.0) return 0.0;
    if (settlement < bond.issue_date || settlement >= bond.maturity_date)
        throw PricingError("bond '" + bond.id + "': settlement outside accrual window");
    for (const auto& cf : flows) {
        if (cf.type != FlowType::Coupon) continue;
        if (settlement >= cf.accrual_start && settlement < cf.accrual_end) {
            double dcf = year_fraction(bond.day_count, cf.accrual_start, settlement);
            return bond.face_value * bond.coupon_rate * dcf;
        }
    }
    // Settlement exactly on a coupon boundary: accrual restarts, accrued = 0.
    for (const auto& cf : flows) {
        if (cf.type == FlowType::Coupon && settlement == cf.accrual_end) return 0.0;
    }
    throw PricingError("bond '" + bond.id + "': settlement outside all coupon periods");
}

double dirty_price_from_yield(const Bond& bond, const std::vector<CashFlow>& flows,
                              const Date& settlement, double yield) {
    if (!std::isfinite(yield))
        throw PricingError("bond '" + bond.id + "': yield must be finite");
    int f = bond.frequency > 0 ? bond.frequency : 1;
    double base = 1.0 + yield / f;
    if (!(base > 0.0))
        throw PricingError("bond '" + bond.id + "': yield " + std::to_string(yield) +
                           " gives non-positive discount base (requires y > -" +
                           std::to_string(f) + ")");
    auto dflows = discountable_flows(bond, flows, settlement);
    std::vector<detail::KernelFlow<double>> kf;
    kf.reserve(dflows.size());
    for (const auto& d : dflows) kf.push_back({d.amount, d.exponent});
    double pv = detail::street_dirty_price(kf, yield, f);
    if (!std::isfinite(pv))
        throw PricingError("bond '" + bond.id + "': numerical failure in price computation");
    return pv;
}

PriceBreakdown price_from_yield(const Bond& bond, const Date& settlement, double yield) {
    bond.validate();
    auto flows = build_schedule(bond);
    PriceBreakdown out;
    out.dirty_price = dirty_price_from_yield(bond, flows, settlement, yield);
    out.accrued = accrued_interest(bond, flows, settlement);
    out.clean_price = out.dirty_price - out.accrued;
    int n = 0;
    for (const auto& cf : flows) if (cf.payment_date > settlement) ++n;
    out.flows_priced = n;
    return out;
}

double dirty_price_from_curve(const Bond& bond, const std::vector<CashFlow>& flows,
                              const Date& settlement, const YieldCurve& curve) {
    if (settlement < bond.issue_date || settlement >= bond.maturity_date)
        throw PricingError("bond '" + bond.id + "': settlement outside pricing window");
    double pv = 0.0;
    for (const auto& cf : flows) {
        if (cf.payment_date <= settlement) continue;
        pv += cf.amount * curve.discount(cf.accrual_end);
    }
    if (!std::isfinite(pv))
        throw PricingError("bond '" + bond.id + "': numerical failure in curve pricing");
    return pv;
}

double yield_to_maturity(const Bond& bond, const Date& settlement, double target_dirty) {
    bond.validate();
    if (!std::isfinite(target_dirty) || target_dirty <= 0.0)
        throw PricingError("bond '" + bond.id + "': target dirty price must be finite and > 0");
    auto flows = build_schedule(bond);
    int f = bond.frequency > 0 ? bond.frequency : 1;
    auto g = [&](double y) {
        return dirty_price_from_yield(bond, flows, settlement, y) - target_dirty;
    };
    // Price is monotone decreasing in y for positive cash flows on (-f, inf).
    // Grow the upper bracket until a sign change or the hard cap.
    double lo = -0.999999 * f;  // just above the singular point y = -f
    double hi = 0.10;
    double glo, ghi;
    try { glo = g(lo); } catch (const PricingError&) {
        lo = -0.9 * f; glo = g(lo);
    }
    ghi = g(hi);
    int expansions = 0;
    while ((glo > 0.0) == (ghi > 0.0) && expansions < 12) {
        hi = hi * 2.0 + 0.05;
        ghi = g(hi);
        ++expansions;
    }
    if ((glo > 0.0) == (ghi > 0.0))
        throw PricingError("bond '" + bond.id + "': no yield in (-f, " + std::to_string(hi) +
                           "] reproduces dirty price " + std::to_string(target_dirty));
    try {
        SolverResult r = brent_solve(g, lo, hi, 1e-14, 200);
        if (!r.converged)
            throw PricingError("bond '" + bond.id + "': yield solver failed to converge");
        return r.root;
    } catch (const SolverError& e) {
        throw PricingError("bond '" + bond.id + "': yield solver failed: " + e.what());
    }
}

RiskAnalytics risk_analytics(const Bond& bond, const Date& settlement, double yield) {
    bond.validate();
    auto flows = build_schedule(bond);
    auto dflows = discountable_flows(bond, flows, settlement);
    int f = bond.frequency > 0 ? bond.frequency : 1;
    double base = 1.0 + yield / f;
    if (!(base > 0.0))
        throw PricingError("bond '" + bond.id + "': non-positive discount base");

    double pv = 0.0, t_pv = 0.0, tt_pv = 0.0;
    for (const auto& d : dflows) {
        double df = std::pow(base, -d.exponent);
        double p = d.amount * df;
        pv += p;
        t_pv += d.tau_years * p;
        tt_pv += d.tau_years * (d.tau_years + 1.0 / f) * p;
    }
    if (!std::isfinite(pv) || pv <= 0.0)
        throw PricingError("bond '" + bond.id + "': numerical failure in analytics");

    RiskAnalytics out;
    out.ytm = yield;
    out.macaulay_duration = t_pv / pv;
    out.modified_duration = out.macaulay_duration / base;
    out.convexity = tt_pv / (pv * base * base);
    out.dv01 = out.modified_duration * pv * 1e-4;
    return out;
}

long double dirty_price_from_yield_hp(const Bond& bond, const Date& settlement, double yield) {
    bond.validate();
    auto flows = build_schedule(bond);
    auto dflows = discountable_flows(bond, flows, settlement);
    int f = bond.frequency > 0 ? bond.frequency : 1;
    std::vector<detail::KernelFlow<cpp_dec_float_50>> kf;
    kf.reserve(dflows.size());
    for (const auto& d : dflows) {
        kf.push_back({cpp_dec_float_50(d.amount), cpp_dec_float_50(d.exponent)});
    }
    cpp_dec_float_50 pv = detail::street_dirty_price(kf, cpp_dec_float_50(yield), f);
    return static_cast<long double>(pv);
}

} // namespace bondcore
