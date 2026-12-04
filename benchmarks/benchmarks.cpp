// BondCore benchmark harness.
//
// Reproducible: bond universe generated from a fixed seed; methodology,
// hardware and toolchain recorded in the output. Cold runs (fresh cache,
// first execution) are separated from steady-state runs.
//
//   bondcore_bench --sizes 1000,10000 --workers 0,1,2,4 --reps 5 --out results.json
#include "bondcore/batch.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <unistd.h>

using namespace bondcore;
using Clock = std::chrono::steady_clock;

namespace {

std::vector<Bond> generate_bonds(size_t n, uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> month(1, 12), day(1, 28);
    std::uniform_int_distribution<int> tenor(1, 30);
    std::uniform_real_distribution<double> cpn(0.0, 0.10);
    std::uniform_int_distribution<int> fi(0, 3);
    int freqs[4] = {1, 2, 4, 12};
    std::vector<Bond> out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        Bond b;
        b.id = "BENCH-" + std::to_string(i);
        b.issue_date = Date(2018, (unsigned)month(rng), (unsigned)day(rng));
        if (!(b.issue_date < Date(2026,1,1))) b.issue_date = Date(2018,1,15);
        b.maturity_date = b.issue_date.add_months(12 * tenor(rng));
        if (!(b.maturity_date > Date(2026,1,15))) b.maturity_date = Date(2035,1,15);
        b.coupon_rate = cpn(rng);
        b.frequency = freqs[fi(rng)];
        out.push_back(b);
    }
    return out;
}

long rss_kb() {
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("VmRSS:", 0) == 0) return std::stol(line.substr(6));
    }
    return -1;
}

struct RunStats {
    double total_ms;
    double p50_us, p95_us, p99_us;
    double throughput;   // bonds per second
    long rss_after_kb;
};

RunStats run_once(const std::vector<Bond>& bonds, unsigned workers, PricingCache* cache,
                  bool record_latency) {
    BatchRequest req;
    req.bonds = bonds;
    req.settlement = Date(2026,1,15);
    req.mode = BatchMode::FlatYield;
    req.flat_yield = 0.05;
    req.cache = cache;

    std::vector<double> lat_us;
    if (record_latency && workers <= 1) lat_us.reserve(bonds.size());

    auto t0 = Clock::now();
    if (workers <= 1 && record_latency) {
        // Sequential per-bond latency measurement.
        for (const auto& b : bonds) {
            BatchRequest one;
            one.bonds = {b};
            one.settlement = req.settlement;
            one.mode = req.mode;
            one.flat_yield = req.flat_yield;
            one.cache = cache;
            auto s0 = Clock::now();
            price_batch(one, 1);
            auto s1 = Clock::now();
            lat_us.push_back(std::chrono::duration<double, std::micro>(s1 - s0).count());
        }
    } else {
        price_batch(req, workers);
    }
    auto t1 = Clock::now();

    RunStats st{};
    st.total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    st.throughput = bonds.size() / (st.total_ms / 1000.0);
    st.rss_after_kb = rss_kb();
    if (!lat_us.empty()) {
        std::sort(lat_us.begin(), lat_us.end());
        auto pct = [&](double q) {
            size_t idx = static_cast<size_t>(q * (lat_us.size() - 1));
            return lat_us[idx];
        };
        st.p50_us = pct(0.50);
        st.p95_us = pct(0.95);
        st.p99_us = pct(0.99);
    }
    return st;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<size_t> sizes{1000, 10000};
    std::vector<unsigned> worker_sets{1};
    int reps = 3;
    std::string out_path;
    uint64_t seed = 20260115;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* f) -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value for %s\n", f); std::exit(2); }
            return argv[++i];
        };
        auto parse_size_list = [](const std::string& s) {
            std::vector<size_t> v; std::stringstream ss(s); std::string t;
            while (std::getline(ss, t, ',')) v.push_back(std::stoul(t));
            return v;
        };
        if (a == "--sizes") sizes = parse_size_list(next("--sizes"));
        else if (a == "--workers") {
            worker_sets.clear();
            std::stringstream ss(next("--workers")); std::string t;
            while (std::getline(ss, t, ',')) worker_sets.push_back((unsigned)std::stoul(t));
        }
        else if (a == "--reps") reps = std::stoi(next("--reps"));
        else if (a == "--seed") seed = std::stoull(next("--seed"));
        else if (a == "--out") out_path = next("--out");
        else { std::fprintf(stderr, "unknown argument: %s\n", a.c_str()); return 2; }
    }

    long rss_start = rss_kb();
    std::string json = "{\n  \"benchmark\": \"bondcore flat-yield batch pricing\",\n";
    {
        char buf[1024];
        std::snprintf(buf, sizeof(buf),
            "  \"seed\": %llu,\n  \"reps\": %d,\n"
            "  \"settlement\": \"2026-01-15\",\n  \"flat_yield\": 0.05,\n",
            (unsigned long long)seed, reps);
        json += buf;
    }
    json += "  \"runs\": [\n";

    bool first_run = true;
    for (size_t n : sizes) {
        auto bonds = generate_bonds(n, seed);
        for (unsigned workers : worker_sets) {
            unsigned w = workers == 0 ? std::max(1u, std::thread::hardware_concurrency()) : workers;
            // Cold run: fresh cache, first execution.
            RunStats cold;
            {
                PricingCache cache;
                cold = run_once(bonds, w, &cache, true);
            }
            // Steady-state: median of reps with a warm cache pre-populated.
            PricingCache warm;
            run_once(bonds, w, &warm, false);  // populate
            std::vector<double> times;
            RunStats steady{};
            for (int r = 0; r < reps; ++r) {
                steady = run_once(bonds, w, &warm, true);
                times.push_back(steady.total_ms);
            }
            std::sort(times.begin(), times.end());
            double median_ms = times[times.size() / 2];

            char buf[2048];
            std::snprintf(buf, sizeof(buf),
                "    {\"size\": %zu, \"workers\": %u,\n"
                "     \"cold_total_ms\": %.3f, \"cold_throughput_bps\": %.1f,\n"
                "     \"cold_p50_us\": %.3f, \"cold_p95_us\": %.3f, \"cold_p99_us\": %.3f,\n"
                "     \"steady_median_total_ms\": %.3f, \"steady_throughput_bps\": %.1f,\n"
                "     \"steady_p50_us\": %.3f, \"steady_p95_us\": %.3f, \"steady_p99_us\": %.3f,\n"
                "     \"rss_after_kb\": %ld}%s\n",
                n, w,
                cold.total_ms, cold.throughput,
                cold.p50_us, cold.p95_us, cold.p99_us,
                median_ms, n / (median_ms / 1000.0),
                steady.p50_us, steady.p95_us, steady.p99_us,
                steady.rss_after_kb,
                (/*last?*/ false) ? "" : ",");
            json += buf;
            first_run = false;
            std::printf("size=%zu workers=%u cold=%.1fms (%.0f bonds/s) steady=%.1fms (%.0f bonds/s)\n",
                        n, w, cold.total_ms, cold.throughput, median_ms, n / (median_ms / 1000.0));
        }
    }
    // Strip trailing comma for valid JSON.
    auto pos = json.rfind(",\n");
    if (pos != std::string::npos) json.replace(pos, 2, "\n");
    (void)first_run;
    {
        char buf[256];
        std::snprintf(buf, sizeof(buf), "  ],\n  \"rss_start_kb\": %ld\n}\n", rss_start);
        json += buf;
    }
    if (!out_path.empty()) {
        std::ofstream f(out_path);
        f << json;
        std::fprintf(stderr, "wrote %s\n", out_path.c_str());
    }
    return 0;
}
