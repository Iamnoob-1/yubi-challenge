#include "bondcore/elasticity.hpp"
#include <cmath>

namespace bondcore {

void IsoelasticDemand::validate() const {
    if (!std::isfinite(q_ref) || q_ref <= 0.0)
        throw ElasticityError("isoelastic demand: q_ref must be finite and > 0");
    if (!std::isfinite(p_ref) || p_ref <= 0.0)
        throw ElasticityError("isoelastic demand: p_ref must be finite and > 0");
    if (!std::isfinite(elasticity) || elasticity < 0.0)
        throw ElasticityError("isoelastic demand: elasticity must be finite and >= 0");
}

double IsoelasticDemand::quantity(double p) const {
    validate();
    if (!std::isfinite(p) || p <= 0.0)
        throw ElasticityError("isoelastic demand: price must be finite and > 0");
    return q_ref * std::pow(p / p_ref, -elasticity);
}

void LinearDemand::validate() const {
    if (!std::isfinite(q_ref) || q_ref <= 0.0)
        throw ElasticityError("linear demand: q_ref must be finite and > 0");
    if (!std::isfinite(p_ref) || p_ref <= 0.0)
        throw ElasticityError("linear demand: p_ref must be finite and > 0");
    if (!std::isfinite(slope) || slope < 0.0)
        throw ElasticityError("linear demand: slope must be finite and >= 0");
}

double LinearDemand::quantity(double p) const {
    validate();
    if (!std::isfinite(p) || p <= 0.0)
        throw ElasticityError("linear demand: price must be finite and > 0");
    double q = q_ref - slope * (p - p_ref);
    return q > 0.0 ? q : 0.0;
}

double LinearDemand::point_elasticity(double p) const {
    double q = quantity(p);
    if (q == 0.0)
        throw ElasticityError("linear demand: elasticity undefined where quantity is zero");
    return -(slope * p) / q;
}

std::vector<DemandScenario> scenario_analysis(const IsoelasticDemand& model,
                                              const std::vector<double>& shocks_pct) {
    model.validate();
    std::vector<DemandScenario> out;
    out.reserve(shocks_pct.size());
    for (double s : shocks_pct) {
        if (!std::isfinite(s) || s <= -1.0)
            throw ElasticityError("scenario shock must be finite and > -100%");
        DemandScenario d;
        d.price_shock_pct = s;
        d.shocked_price = model.p_ref * (1.0 + s);
        d.shocked_quantity = model.quantity(d.shocked_price);
        d.quantity_change_pct = d.shocked_quantity / model.q_ref - 1.0;
        out.push_back(d);
    }
    return out;
}

} // namespace bondcore
