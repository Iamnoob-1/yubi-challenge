// BondCore - Brent's method root finder with explicit convergence reporting.
// Reference: Brent, "Algorithms for Minimization without Derivatives" (1973).
#ifndef BONDCORE_SOLVER_HPP
#define BONDCORE_SOLVER_HPP

#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>

namespace bondcore {

class SolverError : public std::runtime_error {
public:
    explicit SolverError(const std::string& msg) : std::runtime_error(msg) {}
};

struct SolverResult {
    double root;
    double residual;
    int iterations;
    bool converged;
};

// Find a root of f in [lo, hi]. Requires f(lo) and f(hi) to have opposite signs
// (or be zero at an endpoint). Throws SolverError if the bracket is invalid or
// convergence fails within max_iter. Never returns silently on failure.
SolverResult brent_solve(const std::function<double(double)>& f,
                         double lo, double hi,
                         double x_tol = 1e-14,
                         int max_iter = 200);

} // namespace bondcore

#endif
