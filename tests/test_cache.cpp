#include <gtest/gtest.h>
#include "bondcore/batch.hpp"
#include "bondcore/cache.hpp"

using namespace bondcore;

static BatchRequest flat_request(int n, double yield, PricingCache* cache) {
    BatchRequest req;
    req.settlement = Date(2026,1,15);
    req.mode = BatchMode::FlatYield;
    req.flat_yield = yield;
    req.cache = cache;
    for (int i = 0; i < n; ++i) {
        Bond b;
        b.id = "K-" + std::to_string(i);
        b.issue_date = Date(2024,1,15);
        b.maturity_date = Date(2030,1,15);
        b.coupon_rate = 0.05;
        req.bonds.push_back(b);
    }
    return req;
}

TEST(Cache, SecondRunHits) {
    PricingCache cache;
    auto req = flat_request(20, 0.05, &cache);
    auto first = price_batch(req, 2);
    EXPECT_EQ(first.cache_hits, 0u);
    EXPECT_EQ(first.cache_misses, 20u);
    auto second = price_batch(req, 2);
    EXPECT_EQ(second.cache_hits, 20u);
    // Values identical.
    for (size_t i = 0; i < 20; ++i)
        EXPECT_EQ(first.results[i].dirty, second.results[i].dirty);
}

TEST(Cache, YieldChangeMisses) {
    PricingCache cache;
    price_batch(flat_request(10, 0.05, &cache), 1);
    auto out = price_batch(flat_request(10, 0.06, &cache), 1);
    EXPECT_EQ(out.cache_hits, 0u);
    EXPECT_EQ(out.cache_misses, 10u);
}

TEST(Cache, SettlementChangeMisses) {
    PricingCache cache;
    price_batch(flat_request(10, 0.05, &cache), 1);
    auto req = flat_request(10, 0.05, &cache);
    req.settlement = Date(2026,1,16);
    auto out = price_batch(req, 1);
    EXPECT_EQ(out.cache_hits, 0u);
}

TEST(Cache, TermSheetChangeMisses) {
    PricingCache cache;
    price_batch(flat_request(10, 0.05, &cache), 1);
    auto req = flat_request(10, 0.05, &cache);
    req.bonds[3].coupon_rate = 0.07;  // one term sheet changes
    auto out = price_batch(req, 1);
    EXPECT_EQ(out.cache_hits, 9u);
    EXPECT_EQ(out.cache_misses, 1u);
}

TEST(Cache, BoundedCapacity) {
    PricingCache cache(100);
    price_batch(flat_request(500, 0.05, &cache), 1);
    EXPECT_LE(cache.size(), 100u);
}
