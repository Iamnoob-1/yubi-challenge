// BondCore CLI.
//
//   bondcore price --bonds bonds.json --settlement YYYY-MM-DD
//                  (--yield 0.05 | --curve curve.json)
//                  [--workers N] [--cache] [--out results.json]
//   bondcore elasticity --q-ref 1000 --p-ref 98.5 --elasticity 1.2
//                  [--shocks "-0.05,-0.01,0.01,0.05"]
//   bondcore version
//
// Exit codes: 0 success, 2 usage error, 3 input error, 4 pricing failure.
#include "bondcore/batch.hpp"
#include "bondcore/elasticity.hpp"
#include "bondcore/json_io.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace bondcore;

namespace {

std::string read_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw InputError("cannot open file: " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const char* kUsage =
    "BondCore - high-precision bond pricing engine\n"
    "usage:\n"
    "  bondcore price --bonds F --settlement D (--yield Y | --curve F) [--workers N] [--cache] [--out F]\n"
    "  bondcore elasticity --q-ref Q --p-ref P --elasticity E [--shocks \"s1,s2,...\"]\n"
    "  bondcore version\n";

int cmd_price(int argc, char** argv) {
    std::string bonds_path, curve_path, out_path;
    std::string settlement_s;
    double yield = 0.0;
    bool have_yield = false, use_cache = false;
    unsigned workers = 0;
    for (int i = 0; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* flag) -> std::string {
            if (i + 1 >= argc) throw InputError(std::string("missing value for ") + flag);
            return argv[++i];
        };
        if (a == "--bonds") bonds_path = next("--bonds");
        else if (a == "--curve") curve_path = next("--curve");
        else if (a == "--settlement") settlement_s = next("--settlement");
        else if (a == "--yield") { yield = std::stod(next("--yield")); have_yield = true; }
        else if (a == "--workers") { long w = std::stol(next("--workers")); workers = w < 0 ? 0u : static_cast<unsigned>(w); }
        else if (a == "--cache") use_cache = true;
        else if (a == "--out") out_path = next("--out");
        else throw InputError("unknown argument: " + a);
    }
    if (bonds_path.empty()) throw InputError("--bonds is required");
    if (settlement_s.empty()) throw InputError("--settlement is required");
    if (have_yield == !curve_path.empty())
        throw InputError("exactly one of --yield or --curve is required");

    Date settlement = Date::from_string(settlement_s);
    BatchRequest req;
    req.bonds = parse_bonds_json(read_file(bonds_path));
    req.settlement = settlement;
    if (have_yield) {
        req.mode = BatchMode::FlatYield;
        req.flat_yield = yield;
    } else {
        req.mode = BatchMode::Curve;
        req.curve = parse_curve_json(read_file(curve_path), 1);
    }
    PricingCache cache;
    if (use_cache) req.cache = &cache;

    BatchSummary summary = price_batch(req, workers);
    std::string json_out = results_to_json(summary, settlement);
    if (!out_path.empty()) {
        std::ofstream f(out_path);
        if (!f) throw InputError("cannot write output file: " + out_path);
        f << json_out;
    }
    std::cout << json_out;
    return summary.failed > 0 ? 4 : 0;
}

int cmd_elasticity(int argc, char** argv) {
    IsoelasticDemand m{0, 0, 0};
    bool hq = false, hp = false, he = false;
    std::vector<double> shocks{-0.05, -0.02, -0.01, 0.01, 0.02, 0.05};
    for (int i = 0; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](const char* flag) -> std::string {
            if (i + 1 >= argc) throw InputError(std::string("missing value for ") + flag);
            return argv[++i];
        };
        if (a == "--q-ref") { m.q_ref = std::stod(next("--q-ref")); hq = true; }
        else if (a == "--p-ref") { m.p_ref = std::stod(next("--p-ref")); hp = true; }
        else if (a == "--elasticity") { m.elasticity = std::stod(next("--elasticity")); he = true; }
        else if (a == "--shocks") {
            shocks.clear();
            std::stringstream ss(next("--shocks"));
            std::string tok;
            while (std::getline(ss, tok, ',')) shocks.push_back(std::stod(tok));
        } else throw InputError("unknown argument: " + a);
    }
    if (!hq || !hp || !he)
        throw InputError("--q-ref, --p-ref and --elasticity are all required");
    auto scenarios = scenario_analysis(m, shocks);
    std::printf("%-14s %-14s %-16s %-18s\n", "shock_pct", "price", "quantity", "qty_change_pct");
    for (const auto& s : scenarios)
        std::printf("%-14.4f %-14.6f %-16.6f %-18.6f\n",
                    s.price_shock_pct * 100.0, s.shocked_price, s.shocked_quantity,
                    s.quantity_change_pct * 100.0);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::fputs(kUsage, stderr); return 2; }
    std::string cmd = argv[1];
    try {
        if (cmd == "price") return cmd_price(argc - 2, argv + 2);
        if (cmd == "elasticity") return cmd_elasticity(argc - 2, argv + 2);
        if (cmd == "version") { std::puts("bondcore 1.0.0"); return 0; }
        std::fputs(kUsage, stderr);
        return 2;
    } catch (const InputError& e) {
        std::fprintf(stderr, "input error: %s\n", e.what());
        return 3;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 4;
    }
}
