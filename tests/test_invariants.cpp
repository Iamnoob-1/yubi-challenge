// System-invariant tests: randomised with FIXED seeds (reproducible).
#include <gtest/gtest.h>
#include "bondcore/batch.hpp"
#include "bondcore/pricer.hpp"
#include <random>

using namespace bondcore;

static Bond random_bond(std::mt19937_64& rng, int i) {
    Bond b;
    b.id = "RND-" + std::to_string(i);
    std::uniform_int_distribution<int> start_year(2015, 2024);
    std::uniform_int_distribution<int> month(1, 12), day(1, 28), tenor_y(1, 30);
    std::uniform_real_distribution<double> cpn(0.0, 0.12);
    std::uniform_int_distribution<int> freq_idx(0, 3);
    int freqs[4] = {1, 2, 4, 12};
    Date issue(start_year(rng), (unsigned)month(rng), (unsigned)day(rng));
    b.issue_date = issue;
    b.maturity_date = issue.add_months(12 * tenor_y(rng));
    b.coupon_rate = cpn(rng);
    b.frequency = freqs[freq_idx(rng)];
    return b;
}

static Date random_settlement(std::mt19937_64& rng, const Bond& b) {
    std::uniform_int_distribution<int64_t> offset(0, (b.maturity_date - b.issue_date) - 2);
    return b.issue_date.add_days(offset(rng) + 1);
}

TEST(Invariants, DeterministicRepeatedPricing) {
    std::mt19937_64 rng(42);
    for (int i = 0; i < 50; ++i) {
        Bond b = random_bond(rng, i);
        Date s = random_settlement(rng, b);
        double y = 0.05;
        double p1 = price_from_yield(b, s, y).dirty_price;
        double p2 = price_from_yield(b, s, y).dirty_price;
        EXPECT_EQ(p1, p2) << "identical inputs must give bit-identical outputs";
    }
}

TEST(Invariants, DirtyCleanAccruedIdentity) {
    std::mt19937_64 rng(7);
    for (int i = 0; i < 100; ++i) {
        Bond b = random_bond(rng, i);
        Date s = random_settlement(rng, b);
        auto pb = price_from_yield(b, s, 0.06);
        EXPECT_NEAR(pb.dirty_price, pb.clean_price + pb.accrued, 1e-9)
            << "bond " << b.id;
        EXPECT_GE(pb.accrued, 0.0);
        EXPECT_LT(pb.accrued, b.face_value * b.coupon_rate * 1.01);
    }
}

TEST(Invariants, MonotoneInYield) {
    std::mt19937_64 rng(11);
    for (int i = 0; i < 30; ++i) {
        Bond b = random_bond(rng, i);
        if (b.coupon_rate == 0.0) b.coupon_rate = 0.01;
        Date s = random_settlement(rng, b);
        double prev = price_from_yield(b, s, 0.0001).dirty_price;
        for (double y = 0.005; y <= 0.30; y += 0.005) {
            double p = price_from_yield(b, s, y).dirty_price;
            EXPECT_LT(p, prev) << "price must strictly decrease in yield, bond " << b.id;
            prev = p;
        }
    }
}

TEST(Invariants, YieldPriceRoundTrip) {
    std::mt19937_64 rng(13);
    std::uniform_real_distribution<double> yd(-0.02, 0.25);
    for (int i = 0; i < 50; ++i) {
        Bond b = random_bond(rng, i);
        Date s = random_settlement(rng, b);
        double y = yd(rng);
        double dirty = price_from_yield(b, s, y).dirty_price;
        double solved = yield_to_maturity(b, s, dirty);
        EXPECT_NEAR(solved, y, 1e-8) << "round trip failed for bond " << b.id;
    }
}

TEST(Invariants, PrincipalRepaidExactlyOnce) {
    std::mt19937_64 rng(17);
    for (int i = 0; i < 100; ++i) {
        Bond b = random_bond(rng, i);
        auto flows = build_schedule(b);
        int n = 0;
        for (const auto& cf : flows) if (cf.type == FlowType::Principal) ++n;
        EXPECT_EQ(n, 1);
    }
}

TEST(Invariants, ParallelEqualsSequential) {
    std::mt19937_64 rng(23);
    BatchRequest req;
    req.settlement = Date(2026,1,15);
    req.mode = BatchMode::FlatYield;
    req.flat_yield = 0.05;
    for (int i = 0; i < 200; ++i) {
        Bond b = random_bond(rng, i);
        if (!(b.issue_date < req.settlement)) b.issue_date = Date(2020,1,1);
        if (!(b.maturity_date > req.settlement)) b.maturity_date = Date(2030,1,1);
        req.bonds.push_back(b);
    }
    auto seq = price_batch(req, 1);
    auto par = price_batch(req, 4);
    ASSERT_EQ(seq.results.size(), par.results.size());
    for (size_t i = 0; i < seq.results.size(); ++i) {
        ASSERT_EQ(seq.results[i].ok, par.results[i].ok);
        if (seq.results[i].ok) {
            // Bit-identical: each bond's math is independent of scheduling.
            EXPECT_EQ(seq.results[i].dirty, par.results[i].dirty);
            EXPECT_EQ(seq.results[i].id, par.results[i].id);
        }
    }
}

TEST(Invariants, BatchOutputOrderMatchesInputOrder) {
    std::mt19937_64 rng(29);
    BatchRequest req;
    req.settlement = Date(2026,1,15);
    req.flat_yield = 0.05;
    for (int i = 0; i < 100; ++i) {
        Bond b = random_bond(rng, i);
        b.issue_date = Date(2020,1,1);
        b.maturity_date = Date(2030,1,1);
        req.bonds.push_back(b);
    }
    auto out = price_batch(req, 8);
    for (size_t i = 0; i < out.results.size(); ++i) {
        EXPECT_EQ(out.results[i].index, i);
        EXPECT_EQ(out.results[i].id, req.bonds[i].id);
    }
}
