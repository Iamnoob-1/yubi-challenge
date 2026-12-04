// BondCore - thread-safe pricing cache.
//
// Keys bind together: the bond's canonical term-sheet key, the market-data
// version, the settlement date, and the pricing mode. Because a YieldCurve is
// immutable and every market-data update strictly increases its version, a
// market-data change always changes the key: stale prices cannot be served.
#ifndef BONDCORE_CACHE_HPP
#define BONDCORE_CACHE_HPP

#include "bondcore/pricer.hpp"
#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace bondcore {

struct CacheKey {
    uint64_t bond_hash;
    uint64_t curve_version;   // 0 = flat-yield pricing (no curve)
    int64_t settlement_serial;
    uint32_t mode;            // 0 = curve, 1 = flat yield
    double yield;             // used when mode == 1

    bool operator==(const CacheKey& o) const {
        return bond_hash == o.bond_hash && curve_version == o.curve_version &&
               settlement_serial == o.settlement_serial && mode == o.mode &&
               yield == o.yield;
    }
};

struct CacheKeyHash {
    size_t operator()(const CacheKey& k) const noexcept {
        // FNV-1a combine.
        uint64_t h = 1469598103934665603ULL;
        auto mix = [&h](uint64_t v) {
            for (int i = 0; i < 8; ++i) { h ^= (v >> (i * 8)) & 0xFF; h *= 1099511628211ULL; }
        };
        mix(k.bond_hash);
        mix(k.curve_version);
        mix(static_cast<uint64_t>(k.settlement_serial));
        mix(k.mode);
        mix(static_cast<uint64_t>(__builtin_bit_cast(uint64_t, k.yield)));
        return static_cast<size_t>(h);
    }
};

uint64_t fnv1a64(const std::string& s) noexcept;

class PricingCache {
public:
    explicit PricingCache(size_t capacity = 1 << 20) : capacity_(capacity) {}

    // Returns true and sets out on a hit.
    bool get(const CacheKey& key, double& out) const {
        std::shared_lock lock(mutex_);
        auto it = map_.find(key);
        if (it == map_.end()) { ++misses_; return false; }
        out = it->second;
        ++hits_;
        return true;
    }

    void put(const CacheKey& key, double value) {
        std::unique_lock lock(mutex_);
        if (map_.size() >= capacity_) map_.clear();  // simple bounded policy: flush
        map_.emplace(key, value);
    }

    void clear() {
        std::unique_lock lock(mutex_);
        map_.clear();
    }

    size_t size() const {
        std::shared_lock lock(mutex_);
        return map_.size();
    }

    uint64_t hits() const { std::shared_lock l(mutex_); return hits_; }
    uint64_t misses() const { std::shared_lock l(mutex_); return misses_; }

private:
    size_t capacity_;
    mutable std::shared_mutex mutex_;
    std::unordered_map<CacheKey, double, CacheKeyHash> map_;
    mutable uint64_t hits_ = 0;
    mutable uint64_t misses_ = 0;
};

} // namespace bondcore

#endif
