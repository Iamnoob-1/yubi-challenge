# BondCore — High-Precision Bond Pricing Engine

Yubi Engineering Campus Challenge, Problem 1: a deterministic, high-throughput
bond pricing engine handling market data, term-sheet conventions, day-count
fractions, cash-flow schedules and price elasticity of demand.

## One-command execution

```
make run
```

Builds the engine (CMake + Make), prices the sample evaluation data
(`data/sample_bonds.json` against `data/sample_curve.json`, settlement
2026-01-15, with the pricing cache enabled), writes
`examples/sample_output.json`, and runs a demand-elasticity scenario demo.
Cold build + run completes in well under three minutes on a single core
(measured: ~25 s build + <1 s run on 1 vCPU; cached rebuilds are seconds).

Docker (fully pinned, builds and tests at image build time):

```
docker build -t bondcore . && docker run --rm bondcore
```

Note: the Dockerfile was statically verified but container execution was not
performed in the development sandbox (no Docker daemon available). This is the
one acceptance item verified by inspection rather than execution.

## What it does

- Fixed-rate bullet bonds: clean/dirty price, accrued interest, YTM (Brent
  solver with explicit convergence failure), Macaulay/modified duration,
  convexity, DV01.
- Day counts: ACT/360, ACT/365F, ACT/ACT ISDA, 30/360 US (SIA), 30E/360.
- Schedules: backward generation from maturity (short first stub), end-of-month
  rule, Following / Modified Following / Preceding / Unadjusted adjustment,
  configurable holiday calendars.
- Market data: immutable, versioned zero-coupon curve snapshots; log-linear
  discount-factor interpolation (piecewise-constant forwards, positive DFs for
  negative rates); atomic snapshot swap for concurrent readers.
- Price elasticity of demand: isoelastic model Q(P) = Q_ref·(P/P_ref)^(−E)
  and a linear model, with scenario analysis. Theoretical reduced-form models
  with user-set parameters — not calibrated to market data, and labelled as
  such.
- Batch engine: bounded thread pool, immutable inputs, deterministic output
  ordering, per-bond error capture, optional pricing cache whose keys bind
  term sheet + market-data version + settlement + mode (stale prices are
  structurally impossible).
- Two precision modes: `double` production path and a Boost.Multiprecision
  50-digit reference path sharing one templated kernel; measured agreement
  < 1e-12 relative.

## Architecture

```
 JSON input ──► strict schema validation ──► immutable Bond term sheets
                                                  │
 curve JSON ──► versioned YieldCurve snapshot      ▼
                                        ┌──────────────────────┐
                                        │  pricing kernel       │  f·t discounting,
                                        │  (double / 50-digit)  │  Brent YTM, analytics
                                        └──────────────────────┘
                                                  │
        bounded thread pool ◄── deterministic slots (input order)
                                                  │
                                          JSON output / cache
```

Module map and rationale: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).
Financial conventions and their exact definitions: [docs/CONVENTIONS.md](docs/CONVENTIONS.md).

## Input / output schemas

Bonds file: `{"bonds": [{"id", "issue_date", "maturity_date", "coupon_rate",
"frequency"?, "day_count"?, "bdc"?, "calendar"?, "face_value"?,
"redemption_pct"?, "end_of_month"?}]}` — required fields have no defaults;
optional fields and their defaults are documented in
`include/bondcore/json_io.hpp`. Unknown conventions, malformed JSON, duplicate
ids and invalid dates are rejected with precise errors.

Curve file: `{"reference_date": "YYYY-MM-DD", "pillars": [{"date", "rate"}]}`
with continuously compounded zero rates.

Output: `{"settlement", "succeeded", "failed", "cache_hits", "cache_misses",
"results": [{"id", "dirty", "clean", "accrued"} | {"id", "error"}]}` in input
order, fixed 10-decimal precision.

## CLI

```
bondcore price --bonds F --settlement D (--yield Y | --curve F) [--workers N] [--cache] [--out F]
bondcore elasticity --q-ref Q --p-ref P --elasticity E [--shocks "-0.05,0.05"]
bondcore_bench --sizes 1000,10000,100000,1000000 --workers 1,4 --reps 5 --out results.json
```

## Dashboard (optional demo UI)

A React + TypeScript dashboard lives in `dashboard/`. It consumes only
genuine engine output: `scripts/gen_dashboard_data.sh` runs the engine
(`bondcore analyze`, `bondcore elasticity`) and the benchmark harness and
writes the JSON files the UI loads.

```
bash scripts/gen_dashboard_data.sh        # regenerate data from the engine
cd dashboard && npm ci && npm run build   # or: npm run dev
```

Shows: pricing results with risk analytics, per-bond price-vs-yield curves,
cash-flow schedules, the yield curve, demand-elasticity scenarios, and the
measured benchmark table. The engine builds, tests, prices and benchmarks with
no dependency on the dashboard, and `make run` does not touch it.

## Screenshots

All captures are genuine runs of this repository.

### Command line

Pricing the sample bond set against the sample curve (`bondcore price`):

![CLI pricing run](docs/screenshots/bondcore_cli_pricing.png)

Test suite (72 tests, GoogleTest):

![Tests passing](docs/screenshots/bondcore_tests.png)

Benchmark harness, real measurements on 1 vCPU (`bondcore_bench`):

![Benchmarks](docs/screenshots/bondcore_benchmarks.png)

### Dashboard walkthrough

Step 1 — build the data from the engine and start the UI:

```
bash scripts/gen_dashboard_data.sh
cd dashboard && npm ci && npm run dev
```

The landing view shows the pricing results for every sample bond (dirty,
clean, accrued, YTM, duration, convexity, DV01), the yield curve the engine
discounted from, and the price-vs-yield curve of the selected bond:

![Dashboard landing view](docs/screenshots/dashboard_top.png)

Step 2 — pick a different bond from the selector above the price-vs-yield
chart. The chart and the cash-flow schedule below it switch to that bond
(here CORP-B-3Y-Q). The curve is monotone decreasing in yield, one of the
enforced system invariants:

![Selecting a bond](docs/screenshots/dashboard_bond.png)

Step 3 — scroll down for the cash-flow schedule of the selected bond, the
demand-elasticity scenarios (quantity response to price shocks), and the
measured benchmark table and bars:

![Schedules, elasticity and benchmarks](docs/screenshots/dashboard_bottom.png)

Every number shown comes from JSON produced by `bondcore analyze`,
`bondcore elasticity` and `bondcore_bench`; regenerate it any time with
`scripts/gen_dashboard_data.sh`.

## Testing

```
make test        # 72 tests: unit, invariant (fixed seeds), concurrency,
                 # cache-invalidation, adversarial input, JSON schema
python3 scripts/quantlib_reference.py   # differential validation vs QuantLib
```

Invariant coverage includes: determinism (bit-identical repeated pricing),
dirty = clean + accrued, price strictly decreasing in yield, exact par under
compatible (30/360) conventions, zero-coupon analytical solution, yield↔price
round trips, principal repaid exactly once, parallel ≡ sequential results
bit-for-bit, and structural cache invalidation on market-data updates.

Independent validation: 24/24 checks against QuantLib 1.34 agree to ~1e-11
absolute on the sample universe (3 yields × 8 bonds; see
`examples/quantlib_validation.json` and `scripts/quantlib_reference.py` for
methodology).

## Benchmarks (real measurements)

Environment: 1 vCPU (Intel Xeon Platinum 8375C @ 2.90GHz), x86_64 Linux,
g++ 11.4.0, `-O2`, single worker unless noted. Flat-yield pricing of randomly
generated bonds (seed 20260115), settlement 2026-01-15. "Cold" = fresh cache,
first execution; "steady" = warm cache (cache-hit path), median of 5 reps.
Per-bond percentiles are recorded on the sequential path only.

| bonds | workers | cold total | cold throughput | cold p50/p95/p99 (µs) | steady total | steady throughput |
|------:|--------:|-----------:|----------------:|----------------------:|-------------:|------------------:|
| 1,000 | 1 | 25.3 ms | 39,591 bonds/s | 15.4 / 91.1 / 122.5 | 11.2 ms | 89,070 bonds/s |
| 10,000 | 1 | 247.2 ms | 40,456 bonds/s | 15.4 / 88.0 / 124.4 | 112.8 ms | 88,657 bonds/s |
| 100,000 | 1 | 2,468 ms | 40,523 bonds/s | 15.7 / 85.3 / 124.5 | 1,151 ms | 86,887 bonds/s |
| 1,000,000 | 1 | 26,269 ms | 38,067 bonds/s | 16.0 / 89.2 / 130.3 | 11,587 ms | 86,302 bonds/s |
| 100,000 | 4 | 2,312 ms | 43,258 bonds/s | not recorded (parallel path) | 944 ms | 105,965 bonds/s |

Observations: throughput is flat in workload size (linear scaling, no
algorithmic cliff); p99/p50 ≈ 8× on the cold path reflects schedule build cost
for longer-dated bonds; 4 workers on 1 core helps only on the cache-hit path
(lock-handoff overlap), which is why we do not claim a parallel speedup for
compute-bound pricing on this hardware. RSS after 1M bonds: 431 MB (includes
the 1M term sheets and the full result vector).

Raw data: `benchmarks/results.json`, `benchmarks/results_1m.json`.

## Repository layout

```
yubi-challenge/
├── README.md  SUBMISSION.md  AI_ASSISTANCE_LOG.md  Dockerfile  CMakeLists.txt  Makefile
├── include/bondcore/   # headers (one per module)
├── src/                # engine + CLI
├── tests/              # GoogleTest suite
├── benchmarks/         # benchmark harness + measured results
├── examples/           # sample outputs, QuantLib validation report
├── data/               # sample evaluation data
├── scripts/            # fetch_deps.sh, quantlib_reference.py, gen_benchmark_data.py
├── docs/               # ARCHITECTURE, CONVENTIONS, INTERVIEW_GUIDE, REVIEW
└── third_party/json/   # vendored nlohmann/json v3.11.3 (pinned)
```

## Dependency pinning

- nlohmann/json v3.11.3: vendored single header (`third_party/`), version macro
  verified by `scripts/fetch_deps.sh`.
- GoogleTest v1.14.0: CMake FetchContent with pinned SHA-256.
- Boost (header-only Multiprecision) ≥ 1.74: system package or `BOOST_ROOT`;
  Docker pins `libboost-dev=1.74.0.3ubuntu7`.
- QuantLib 1.34 (pip, validation oracle only; never linked into the engine).
- Docker base `ubuntu:22.04` with every apt package version-pinned.

## Limitations and assumptions

- Fixed-rate bullet bonds only: no floaters, callables, sinks, or ex-dividend
  periods. Settlement on a coupon date implies zero accrued (cum-dividend
  assumption); matured bonds and settlement before issue are rejected
  explicitly.
- Discounting uses contractual (unadjusted) cash-flow dates; business-day
  adjustment shifts the reported payment date only. Documented in
  docs/CONVENTIONS.md.
- The engine's curve time basis is ACT/365F for interpolation only.
- Demand-elasticity parameters are illustrative; no market calibration is
  claimed.
- Benchmarks above are from a 1-vCPU sandbox; parallel scaling claims are
  limited accordingly (see SUBMISSION.md §7).
- Docker build not executed in the sandbox (no daemon); statically verified.
- The dashboard is a static viewer of engine-generated JSON (no live pricing
  server): refresh data with `scripts/gen_dashboard_data.sh` after changing
  inputs. Node dependencies are pinned via `dashboard/package-lock.json`.

## Submission freeze procedure

A git commit cannot contain its own SHA, so the hash is supplied externally:

1. The final commit contains the fully populated SUBMISSION.md (name,
   institution/roll, repository URL). Its header states that the exact Target
   Commit Hash is given in the submission form/message, not in the file.
2. That final commit's SHA is the frozen target submitted to the campus
   coordinator in the submission message itself, verbatim.

Per the assignment PDF: submit the repo link and frozen SHA to the campus
coordinator before Sunday 5:00 PM IST; the repo must be public, or private
with access granted to the designated reviewer handles; no commits to the
submitted branch after the cutoff.
