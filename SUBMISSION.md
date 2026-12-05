Submission Header: Problem 1 – High-Precision Bond Pricing Engine
Candidate Name: Rishmeet Singh
Institution & Roll Identifier: [College Name] | 23BCE1494
GitHub Repository Link: https://github.com/Iamnoob-1/yubi-challenge
Target Commit Hash: supplied in the submission form/message to the campus
coordinator, not in this file (a git commit cannot contain its own hash).
The submitted SHA is the final commit of this repository, which contains this
fully populated SUBMISSION.md.

## 1. Problem Definition

Build a deterministic, high-throughput pricing engine for fixed-rate bullet
bonds that is correct under real term-sheet conventions (day counts, business-
day rules, stub periods), consumes market data safely under concurrency, prices
large batches fast, and models price elasticity of demand, all verifiable
against independent references.

## 2. Solution Approach with Use Case

A user supplies a JSON bond universe and either a flat yield or a zero curve;
BondCore returns clean/dirty price, accrued interest, YTM, duration, convexity
and DV01 per bond, in input order, with explicit per-bond errors. A second
command runs demand scenarios. Key trade-offs:

- Double precision in production with a 50-digit Boost.Multiprecision
  reference path from one templated kernel: ~100× slower reference used only
  to bound production error (measured < 1e-12 relative), instead of paying
  multiprecision cost on the hot path.
- Street f·t discounting (frequency-compounded over day-count year fractions)
  chosen over the classic w-exponent formula after differential testing showed
  the latter drifting from QuantLib by up to 0.22 per 100 on ACT/360 quarterly
  bonds.
- Simple bounded thread pool with index slots instead of lock-free queues:
  pricing cost dwarfs queue contention, and slots give deterministic ordering
  for free.

## 3. User Interface Design

CLI (`bondcore price|elasticity|analyze`) plus a React/TypeScript dashboard
(`dashboard/`) that displays pricing results, price-vs-yield curves, cash-flow
schedules, the yield curve, demand scenarios and measured benchmarks. The
dashboard consumes only engine-generated JSON (`scripts/gen_dashboard_data.sh`)
— no hardcoded results — and the engine is fully usable without it.

## 4. System Architecture & Technical Approach

Layered modules: dates/calendars, day counts, schedule generation (backward
from maturity, short first stub, EOM rule), immutable versioned yield curves
(log-linear discount-factor interpolation, i.e. piecewise-constant forwards),
templated pricing kernel, Brent YTM solver, batch engine with bounded pool and
FNV-1a-keyed pricing cache (key = term sheet + market-data version +
settlement + mode). Data structures favour flat vectors sorted by date:
schedule and curve lookups are O(log n) over cache-friendly arrays.

## 5. Invariants, Concurrency & Edge Conditions

Automated invariants (72 tests): identical inputs give bit-identical outputs;
dirty = clean + accrued; price strictly decreasing in yield for positive cash
flows; exact par under compatible 30/360 conventions; zero-coupon price equals
the analytical solution; yield↔price round trips to 1e-8; principal repaid
exactly once; parallel results bit-identical to sequential; cache keys include
the market-data version so stale prices are structurally impossible; invalid
inputs and numerical failures always raise, never return plausible numbers.
Edge coverage: leap years, February month-ends, EOM schedules, stubs, zero and
100% coupons, negative and 500% yields, settlement on coupon dates, one day
before maturity, matured bonds, duplicate ids, malformed JSON, non-increasing
curve pillars, 100-year maturities, concurrent curve updates during pricing.

## 6. Empirical Benchmarks & Performance Metrics

Measured on 1 vCPU (Xeon 8375C @ 2.90GHz), g++ 11.4 -O2, seed-fixed generated
universes: 100,000 bonds price cold in 2.47 s (40.5k bonds/s; p50 15.7 µs,
p95 85.3 µs, p99 124.5 µs); 1,000,000 bonds in 26.3 s. Warm-cache throughput
86–106k bonds/s. Linear scaling in size; RSS 431 MB at 1M bonds. Differential
validation vs QuantLib 1.34: 24/24 checks agree to ~1e-11. Full methodology
and raw data in README and `benchmarks/`.

## 7. Trade-Off Analysis & Scalability Limits

Chose: header-only multiprecision over fixed-point (simpler, exact decimal
digits where needed); index-slot batching over work-stealing (determinism);
flush-on-full cache over LRU (no per-get bookkeeping; measured hit path
8.5 µs p50). At 10× scale (10M bonds) the bottlenecks are memory (~4 GB
working set) and schedule rebuilds per cache miss; remediation: streaming
batches over memory-mapped input, schedule cache keyed by term-sheet hash, and
SIMD/SOA cash-flow layout. On this 1-core sandbox no compute-path parallel
speedup is claimed.

## 8. AI Assistance Audit Log

Tools: an LLM pair-programmer (design, implementation, tests, docs) plus
QuantLib as an independent numerical oracle. Documented flaw: the AI initially
implemented the textbook w-exponent discounting and asserted exact-par pricing
under ACT/ACT; differential testing against QuantLib exposed both as wrong
(ACT/ACT coupon periods are not exactly 0.5y; the w formula deviates up to
0.22 per 100 on ACT/360 quarterly bonds). Diagnosis, the f·t correction, and
two further AI-harness bugs (QuantLib evaluationDate, redemption-as-percent)
are logged with root causes in AI_ASSISTANCE_LOG.md.
