#include "bondcore/solver.hpp"

namespace bondcore {

SolverResult brent_solve(const std::function<double(double)>& f,
                         double lo, double hi,
                         double x_tol, int max_iter) {
    double a = lo, b = hi;
    double fa = f(a), fb = f(b);
    if (!std::isfinite(fa) || !std::isfinite(fb))
        throw SolverError("function not finite at bracket endpoints");
    if (fa == 0.0) return {a, 0.0, 0, true};
    if (fb == 0.0) return {b, 0.0, 0, true};
    if ((fa > 0.0) == (fb > 0.0))
        throw SolverError("bracket [" + std::to_string(lo) + ", " + std::to_string(hi) +
                          "] does not straddle a root (f(lo)=" + std::to_string(fa) +
                          ", f(hi)=" + std::to_string(fb) + ")");

    double c = a, fc = fa;
    double d = 0.0, e = 0.0;
    for (int iter = 1; iter <= max_iter; ++iter) {
        if ((fb > 0.0) == (fc > 0.0)) {
            c = a; fc = fa;
            d = e = b - a;
        }
        if (std::fabs(fc) < std::fabs(fb)) {
            a = b; b = c; c = a;
            fa = fb; fb = fc; fc = fa;
        }
        const double tol1 = 2.0 * std::numeric_limits<double>::epsilon() * std::fabs(b) + 0.5 * x_tol;
        const double xm = 0.5 * (c - b);
        if (std::fabs(xm) <= tol1 || fb == 0.0)
            return {b, fb, iter, true};
        if (std::fabs(e) >= tol1 && std::fabs(fa) > std::fabs(fb)) {
            double s = fb / fa;
            double p, q;
            if (a == c) {
                p = 2.0 * xm * s;
                q = 1.0 - s;
            } else {
                double r = fc / fa; // note: fc corresponds to a after swap bookkeeping
                q = fa / fc;
                r = fb / fc;
                p = s * (2.0 * xm * q * (q - r) - (b - a) * (r - 1.0));
                q = (q - 1.0) * (r - 1.0) * (s - 1.0);
            }
            if (p > 0.0) q = -q;
            p = std::fabs(p);
            const double min1 = 3.0 * xm * q - std::fabs(tol1 * q);
            const double min2 = std::fabs(e * q);
            if (2.0 * p < (min1 < min2 ? min1 : min2)) {
                e = d; d = p / q;
            } else {
                d = xm; e = d;
            }
        } else {
            d = xm; e = d;
        }
        a = b; fa = fb;
        b += (std::fabs(d) > tol1 ? d : (xm >= 0.0 ? tol1 : -tol1));
        fb = f(b);
        if (!std::isfinite(fb))
            throw SolverError("function not finite during iteration");
    }
    throw SolverError("Brent solver did not converge within " + std::to_string(max_iter) +
                      " iterations");
}

} // namespace bondcore
