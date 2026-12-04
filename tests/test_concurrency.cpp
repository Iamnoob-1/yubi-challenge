#include <gtest/gtest.h>
#include "bondcore/batch.hpp"
#include <atomic>
#include <thread>

using namespace bondcore;

static std::shared_ptr<const YieldCurve> flat_curve(Date ref, double r, uint64_t v) {
    return std::make_shared<const YieldCurve>(
        ref, std::vector<CurvePillar>{{Date(2027,1,15), r}, {Date(2035,1,15), r}}, v);
}

static BatchRequest curve_request(int n_bonds, std::shared_ptr<const YieldCurve> curve,
                                  PricingCache* cache) {
    BatchRequest req;
    req.settlement = Date(2026,1,15);
    req.mode = BatchMode::Curve;
    req.curve = curve;
    req.cache = cache;
    for (int i = 0; i < n_bonds; ++i) {
        Bond b;
        b.id = "C-" + std::to_string(i);
        b.issue_date = Date(2024,1,15);
        b.maturity_date = Date(2030 + (i % 5), 1, 15);
        b.coupon_rate = 0.03 + 0.001 * (i % 40);
        b.frequency = 2;
        req.bonds.push_back(b);
    }
    return req;
}

TEST(Concurrency, CurveParallelMatchesSequential) {
    auto curve = flat_curve(Date(2026,1,15), 0.05, 1);
    auto req = curve_request(500, curve, nullptr);
    auto seq = price_batch(req, 1);
    auto par = price_batch(req, 8);
    for (size_t i = 0; i < seq.results.size(); ++i) {
        ASSERT_EQ(seq.results[i].ok, par.results[i].ok);
        EXPECT_EQ(seq.results[i].dirty, par.results[i].dirty);
    }
}

TEST(Concurrency, MarketDataUpdateNeverServesStaleCacheEntries) {
    auto c1 = flat_curve(Date(2026,1,15), 0.05, 1);
    auto c2 = flat_curve(Date(2026,1,15), 0.07, 2);
    PricingCache cache;
    {
        auto req = curve_request(50, c1, &cache);
        auto out = price_batch(req, 4);
        ASSERT_EQ(out.failed, 0u);
    }
    {
        auto req = curve_request(50, c2, &cache);
        auto out = price_batch(req, 4);
        ASSERT_EQ(out.failed, 0u);
        // Every entry must have missed: version bump changes every key.
        EXPECT_EQ(out.cache_hits, 0u);
        EXPECT_EQ(out.cache_misses, 50u);
    }
    // And the two runs must actually differ in price.
    auto req1 = curve_request(1, c1, nullptr);
    auto req2 = curve_request(1, c2, nullptr);
    EXPECT_NE(price_batch(req1, 1).results[0].dirty, price_batch(req2, 1).results[0].dirty);
}

TEST(Concurrency, SnapshotConsistencyUnderConcurrentUpdates) {
    // Readers holding a snapshot must keep pricing against that snapshot even
    // while another thread installs newer curves.
    MarketData md(flat_curve(Date(2026,1,15), 0.05, 1));
    std::atomic<bool> stop{false};
    std::atomic<int> violations{0};

    std::thread writer([&]() {
        uint64_t v = 2;
        double r = 0.05;
        while (!stop.load()) {
            r = r == 0.05 ? 0.06 : 0.05;
            md.update(flat_curve(Date(2026,1,15), r, v++));
        }
    });

    std::vector<std::thread> readers;
    for (int t = 0; t < 4; ++t) {
        readers.emplace_back([&]() {
            for (int iter = 0; iter < 200; ++iter) {
                auto snap = md.snapshot();
                uint64_t v1 = snap->version();
                auto req = curve_request(10, snap, nullptr);
                auto out = price_batch(req, 1);
                // The snapshot's version must not change mid-pricing.
                if (snap->version() != v1) ++violations;
                if (out.failed != 0) ++violations;
            }
        });
    }
    for (auto& r : readers) r.join();
    stop.store(true);
    writer.join();
    EXPECT_EQ(violations.load(), 0);
}

TEST(Concurrency, CurveVersionMustIncrease) {
    MarketData md(flat_curve(Date(2026,1,15), 0.05, 5));
    EXPECT_THROW(md.update(flat_curve(Date(2026,1,15), 0.06, 5)), CurveError);
    EXPECT_THROW(md.update(flat_curve(Date(2026,1,15), 0.06, 3)), CurveError);
    EXPECT_NO_THROW(md.update(flat_curve(Date(2026,1,15), 0.06, 6)));
}

TEST(Concurrency, StressManyWorkers) {
    auto curve = flat_curve(Date(2026,1,15), 0.05, 1);
    auto req = curve_request(2000, curve, nullptr);
    auto seq = price_batch(req, 1);
    auto par = price_batch(req, 32);  // more workers than cores is fine
    ASSERT_EQ(seq.succeeded, par.succeeded);
    for (size_t i = 0; i < seq.results.size(); ++i)
        EXPECT_EQ(seq.results[i].dirty, par.results[i].dirty);
}
