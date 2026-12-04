// BondCore - batch pricing engine: bounded thread pool over immutable inputs,
// deterministic output ordering, optional caching.
//
// Design notes:
//  - Inputs (bonds, curve snapshot, settlement) are read-only during a batch.
//  - Results are written into pre-allocated slots indexed by input position,
//    so output order equals input order regardless of completion order.
//  - Per-bond errors are captured, never thrown across threads.
#ifndef BONDCORE_BATCH_HPP
#define BONDCORE_BATCH_HPP

#include "bondcore/bond.hpp"
#include "bondcore/cache.hpp"
#include "bondcore/pricer.hpp"
#include "bondcore/yield_curve.hpp"
#include <memory>
#include <vector>

namespace bondcore {

enum class BatchMode { FlatYield, Curve };

struct BatchRequest {
    std::vector<Bond> bonds;                    // validated before dispatch
    Date settlement;
    BatchMode mode = BatchMode::FlatYield;
    double flat_yield = 0.05;                   // when mode == FlatYield
    std::shared_ptr<const YieldCurve> curve;    // when mode == Curve (required)
    PricingCache* cache = nullptr;              // optional
};

struct BondResult {
    size_t index = 0;
    std::string id;
    bool ok = false;
    double dirty = 0.0, clean = 0.0, accrued = 0.0;
    std::string error;   // populated when !ok
};

struct BatchSummary {
    std::vector<BondResult> results;  // input order
    size_t succeeded = 0;
    size_t failed = 0;
    uint64_t cache_hits = 0;
    uint64_t cache_misses = 0;
};

// workers == 0 selects a bounded default (hardware concurrency, min 1).
// workers is clamped to [1, 256].
BatchSummary price_batch(const BatchRequest& req, unsigned workers = 0);

} // namespace bondcore

#endif
