// BondCore - JSON input/output with explicit schema validation.
// Unknown or malformed fields are rejected with precise error messages;
// nothing is silently defaulted except documented optional fields.
#ifndef BONDCORE_JSON_IO_HPP
#define BONDCORE_JSON_IO_HPP

#include "bondcore/bond.hpp"
#include "bondcore/batch.hpp"
#include "bondcore/yield_curve.hpp"
#include <memory>
#include <string>
#include <vector>

namespace bondcore {

class InputError : public std::runtime_error {
public:
    explicit InputError(const std::string& msg) : std::runtime_error(msg) {}
};

// Bonds file schema (JSON object):
// {
//   "bonds": [ {
//     "id": "UST-5Y",                        // required, string, unique
//     "issue_date": "2024-01-15",            // required, ISO date
//     "maturity_date": "2029-01-15",         // required, ISO date
//     "coupon_rate": 0.0475,                 // required, number >= 0 (decimal)
//     "frequency": 2,                        // optional, 0|1|2|4|12 (default 2)
//     "day_count": "ACT/ACT ISDA",           // optional (default ACT/ACT ISDA)
//     "bdc": "Following",                    // optional (default Following)
//     "calendar": {"name": "T", "holidays": ["2026-07-04"]},  // optional
//     "face_value": 100.0,                   // optional (default 100)
//     "redemption_pct": 100.0,               // optional (default 100)
//     "end_of_month": false                  // optional (default false)
//   } ]
// }
std::vector<Bond> parse_bonds_json(const std::string& text);

// Curve file schema:
// {
//   "reference_date": "2026-01-02",
//   "pillars": [ {"date": "2026-07-02", "rate": 0.0310}, ... ]   // cc zero rates
// }
// version is assigned by the caller.
std::shared_ptr<const YieldCurve> parse_curve_json(const std::string& text, uint64_t version);

// Serialise batch results deterministically (input order, fixed precision).
std::string results_to_json(const BatchSummary& summary, const Date& settlement);

} // namespace bondcore

#endif
