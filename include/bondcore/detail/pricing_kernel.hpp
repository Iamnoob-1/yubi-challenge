// BondCore - templated street-convention pricing kernel.
// Parameterised on the real type so the identical formula runs in double
// (production) and Boost.Multiprecision cpp_dec_float_50 (reference) modes.
#ifndef BONDCORE_PRICING_KERNEL_HPP
#define BONDCORE_PRICING_KERNEL_HPP

#include <vector>
#include <cmath>

namespace bondcore::detail {

template <typename Real>
struct KernelFlow {
    Real amount;
    Real exponent;  // coupon periods from settlement (fractional allowed)
};

// dirty = sum_i amount_i / (1 + y/f)^exponent_i
template <typename Real>
Real street_dirty_price(const std::vector<KernelFlow<Real>>& flows, Real y, int frequency) {
    int f = frequency > 0 ? frequency : 1;
    Real base = Real(1) + y / Real(f);
    if (!(base > 0)) {
        // Caller validates; unreachable in correct use. Return NaN to avoid
        // silently producing a plausible number.
        return Real(std::nan(""));
    }
    Real pv = 0;
    for (const auto& fl : flows) {
        pv += fl.amount / pow(base, fl.exponent);
    }
    return pv;
}

} // namespace bondcore::detail

#endif
