// BondCore - price elasticity of demand model.
//
// Model: isoelastic (constant-elasticity) demand
//     Q(P) = Q_ref * (P / P_ref)^(-E),  E >= 0
// where E is the (absolute) price elasticity of demand. This is the standard
// reduced-form specification in microeconomics: it implies a constant
// elasticity d ln Q / d ln P = -E at every point, and log-linear behaviour
// amenable to scenario analysis.
//
// Also provided: a linear demand model Q(P) = Q_ref - s * (P - P_ref), s >= 0,
// whose elasticity varies along the curve.
//
// These are THEORETICAL demand models with user-configured parameters. They
// are not calibrated to observed market data and make no empirical claim.
#ifndef BONDCORE_ELASTICITY_HPP
#define BONDCORE_ELASTICITY_HPP

#include <string>
#include <vector>
#include <stdexcept>

namespace bondcore {

class ElasticityError : public std::runtime_error {
public:
    explicit ElasticityError(const std::string& msg) : std::runtime_error(msg) {}
};

struct IsoelasticDemand {
    double q_ref;    // reference quantity (e.g. units demanded at p_ref), > 0
    double p_ref;    // reference price, > 0
    double elasticity;  // E >= 0; E=0 perfectly inelastic, E=1 unit elastic

    void validate() const;
    // Quantity demanded at price p (p > 0).
    double quantity(double p) const;
    // Point elasticity d ln Q / d ln P (constant: -E).
    double point_elasticity() const { return -elasticity; }
};

struct LinearDemand {
    double q_ref;   // quantity at p_ref, > 0
    double p_ref;   // reference price, > 0
    double slope;   // s >= 0 (units of quantity per price unit)

    void validate() const;
    // Quantity at price p; floored at 0 (demand cannot be negative).
    double quantity(double p) const;
    // Point elasticity at p: -(s * p) / Q(p). Undefined at Q=0.
    double point_elasticity(double p) const;
};

struct DemandScenario {
    double price_shock_pct;   // e.g. +0.05 = +5% price
    double shocked_price;
    double shocked_quantity;
    double quantity_change_pct;
};

// Scenario grid over symmetric price shocks around p_ref (isoelastic model).
std::vector<DemandScenario> scenario_analysis(const IsoelasticDemand& model,
                                              const std::vector<double>& shocks_pct);

} // namespace bondcore

#endif
