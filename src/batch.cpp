#include "bondcore/batch.hpp"
#include "bondcore/schedule.hpp"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <queue>
#include <thread>

namespace bondcore {

namespace {

// A bounded pool: N workers pull indices from a shared queue. The pool never
// spawns more than `workers` threads; tasks are cheap, so a plain mutex queue
// beats lock-free machinery here (contention is negligible vs. pricing cost).
class IndexPool {
public:
    IndexPool(size_t n) : next_(0), size_(n) {}
    // Returns false when exhausted.
    bool take(size_t& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (next_ >= size_) return false;
        out = next_++;
        return true;
    }
private:
    std::mutex mutex_;
    size_t next_;
    size_t size_;
};

BondResult price_one(const BatchRequest& req, size_t i, uint64_t bond_hash) {
    BondResult r;
    r.index = i;
    const Bond& b = req.bonds[i];
    r.id = b.id;
    try {
        if (req.cache) {
            CacheKey key;
            key.bond_hash = bond_hash;
            key.settlement_serial = req.settlement.serial();
            if (req.mode == BatchMode::Curve) {
                key.curve_version = req.curve->version();
                key.mode = 0;
                key.yield = 0.0;
            } else {
                key.curve_version = 0;
                key.mode = 1;
                key.yield = req.flat_yield;
            }
            double cached;
            if (req.cache->get(key, cached)) {
                // Cache stores dirty price; clean/accrued recomputed cheaply.
                auto flows = build_schedule(b);
                r.dirty = cached;
                r.accrued = accrued_interest(b, flows, req.settlement);
                r.clean = r.dirty - r.accrued;
                r.ok = true;
                return r;
            }
        }
        auto flows = build_schedule(b);
        if (req.mode == BatchMode::Curve) {
            r.dirty = dirty_price_from_curve(b, flows, req.settlement, *req.curve);
        } else {
            PriceBreakdown pb;
            pb.dirty_price = dirty_price_from_yield(b, flows, req.settlement, req.flat_yield);
            r.dirty = pb.dirty_price;
        }
        r.accrued = accrued_interest(b, flows, req.settlement);
        r.clean = r.dirty - r.accrued;
        r.ok = true;
        if (req.cache) {
            CacheKey key;
            key.bond_hash = bond_hash;
            key.settlement_serial = req.settlement.serial();
            if (req.mode == BatchMode::Curve) {
                key.curve_version = req.curve->version(); key.mode = 0; key.yield = 0.0;
            } else {
                key.curve_version = 0; key.mode = 1; key.yield = req.flat_yield;
            }
            req.cache->put(key, r.dirty);
        }
    } catch (const std::exception& e) {
        r.ok = false;
        r.error = e.what();
    }
    return r;
}

} // namespace

BatchSummary price_batch(const BatchRequest& req, unsigned workers) {
    if (req.mode == BatchMode::Curve && !req.curve)
        throw PricingError("batch: curve mode requires a curve snapshot");
    for (const auto& b : req.bonds) b.validate();

    unsigned hw = std::thread::hardware_concurrency();
    if (hw == 0) hw = 1;
    unsigned n_workers = workers == 0 ? hw : workers;
    n_workers = std::clamp(n_workers, 1u, 256u);
    n_workers = std::min<unsigned>(n_workers, static_cast<unsigned>(std::max<size_t>(req.bonds.size(), 1)));

    const size_t n = req.bonds.size();
    BatchSummary summary;
    summary.results.resize(n);

    // Pre-hash term sheets once (cheap, avoids hashing inside the hot loop).
    std::vector<uint64_t> hashes(n);
    for (size_t i = 0; i < n; ++i) hashes[i] = fnv1a64(req.bonds[i].canonical_key());

    uint64_t hits_before = req.cache ? req.cache->hits() : 0;
    uint64_t misses_before = req.cache ? req.cache->misses() : 0;

    IndexPool pool(n);
    auto worker_fn = [&]() {
        size_t i;
        while (pool.take(i)) {
            summary.results[i] = price_one(req, i, hashes[i]);
        }
    };

    if (n_workers <= 1) {
        worker_fn();
    } else {
        std::vector<std::thread> threads;
        threads.reserve(n_workers);
        for (unsigned t = 0; t < n_workers; ++t) threads.emplace_back(worker_fn);
        for (auto& th : threads) th.join();
    }

    for (const auto& r : summary.results) {
        if (r.ok) ++summary.succeeded; else ++summary.failed;
    }
    if (req.cache) {
        summary.cache_hits = req.cache->hits() - hits_before;
        summary.cache_misses = req.cache->misses() - misses_before;
    }
    return summary;
}

} // namespace bondcore
