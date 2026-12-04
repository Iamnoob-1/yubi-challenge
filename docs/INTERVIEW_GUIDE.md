# Interview Defense Guide

Everything below describes the code as it exists in this repository. Read the
referenced file before defending a claim.

## End-to-end execution flow

`bondcore price` → JSON parse + schema validation (`src/json_io.cpp`) → each
term sheet validated and made immutable (`src/bond.cpp`) → per bond, the
schedule is generated (`src/schedule.cpp`), remaining cash flows are extracted
(`discountable_flows` in `src/pricer.cpp`), each is discounted at
`(1+y/f)^(f·t)` or with the curve's discount factor → accrued interest is
computed from the current coupon period → results land in pre-allocated slots
→ deterministic JSON output.

## Financial mathematics from first principles

A bond is a vector of dated cash flows. Its value is the sum of present
values. All subtlety is in (a) which dates and amounts the contract implies
(schedule + day count), and (b) which discount function you apply (flat yield
with a compounding convention, or a curve). YTM is the internal rate of return
under one flat rate; it is a quoting convention, not a forecast.

## 50 questions (with answers and follow-ups)

1. **Why backward schedule generation?** Maturity is the fixed contractual
   anchor; generating backward puts any irregularity in the first period
   (short first stub), matching market convention. *Follow-up: what would a
   long-stub bond require?* A rule for merging the first two periods; not
   supported, rejected implicitly by construction.
2. **Why is accrued zero on a coupon date?** Accrual restarts at the boundary;
   we assume cum-dividend. *Follow-up: ex-dividend?* Not modelled; would need
   an ex-dividend window per market.
3. **Dirty vs clean?** Dirty is PV of remaining flows; clean = dirty −
   accrued. Clean is the quoting convention so prices don't sawtooth with
   accrual.
4. **Derive modified duration from the price function.** P(y) = Σ CFᵢ
   (1+y/f)^(−f·tᵢ); dP/dy = −(1/(1+y/f)) Σ tᵢ CFᵢ (1+y/f)^(−f·tᵢ), so
   D_mod = −(1/P) dP/dy = Mac/(1+y/f).
5. **Convexity formula used?** Σ tᵢ(tᵢ+1/f) PVᵢ / (P(1+y/f)²), the exact
   second derivative under f-compounding, not a finite difference.
6. **DV01?** D_mod · P · 1e-4: linearised P&L for a 1bp parallel move.
7. **Why Brent for YTM?** Bracketed, superlinear, guaranteed convergence when
   a sign change exists; price is monotone in yield for positive flows, so a
   bracket always exists for a positive price. *Follow-up: why not Newton?*
   Newton can leave the bracket; we'd need a safeguarded variant — Brent is
   that safeguard with no derivative requirement.
8. **What happens at y → −f?** Discount base → 0⁺, price → ∞; the solver's
   lower bracket sits just above −f, so any positive target price is
   reachable. Tested with a 10,000 price implying y ≈ −0.87.
9. **Convergence failure handling?** Explicit: no sign change after bracket
   expansion → PricingError; non-finite function value → SolverError. Nothing
   returns a partial answer.
10. **Why log-linear DF interpolation?** Positivity of discount factors for
    any rate > −100%, monotone DFs, and piecewise-constant forwards — a
    standard production choice. *Follow-up: downside?* Forward rates jump at
    pillars; smooth curves (monotone cubic on log-DF) would price smoother but
    add failure modes.
11. **Why is ACT/365F used only for curve times?** The curve needs a
    continuous time axis for interpolation; the bond's own day count governs
    accrual. Mixing is standard: day counts are accrual conventions, not time
    axes.
12. **30/360 US Feb rule?** D1 → 30 if 31 or last day of Feb; D2 → 30 only if
    D1 was *originally* 30/31, or both are last day of Feb. Hence
    Feb 29 → Mar 31 counts 31 days. Verified against QuantLib.
13. **Why does a par bond not price at exactly par under ACT/ACT?** Coupon
    periods aren't exactly 0.5y (181/365 vs 184/365), so coupons differ from
    y/f·face. Exact par holds only under 30/360-compatible conventions.
14. **Your discounting convention?** (1+y/f)^(f·t) with t in the bond's day
    count to the contractual date. Identical to the street w-formula under
    30/360; matches QuantLib to ~1e-11 everywhere. This was changed after
    differential testing — see AI log incident 1.
15. **Why discount to contractual, not adjusted, dates?** Street convention
    values contractual cash; adjustment is an operational settlement detail.
    Consistent across flat-yield and curve modes.
16. **Negative yields?** Supported down to y > −f; the curve path supports any
    pillar rate > −100% with positive DFs. Tested.
17. **Macaulay duration of a zero-coupon bond?** Exactly its time to maturity
    (single flow). Test asserts this to 1e-9.
18. **How is YTM quoted?** Decimal, compounded at the bond's frequency —
    matching the price function's compounding so yield↔price round-trips to
    1e-8.
19. **Coupon on a short first stub?** face · rate · dcf(issue, first coupon
    date) — a smaller coupon for a shorter period, using the bond's day count.
20. **Why reject coupon rate > 100%?** Domain guard: pathological inputs more
    likely indicate bad data than a real instrument.

## Systems and concurrency

21. **Thread pool design?** Bounded pool (default hardware concurrency,
    clamped [1, 256]), one mutex-guarded index counter, no futures machinery.
    Pricing cost per bond (~16 µs) dwarfs one lock acquisition (~ns).
22. **Why is parallel output bit-identical to sequential?** Each bond's price
    is a pure function of immutable inputs; results are written to
    pre-allocated per-index slots. No shared accumulator, no reordering.
    Tested at 200 and 2000 bonds.
23. **Race condition candidates and why they're absent?** Shared mutable state
    would be the only source; the batch request and curve snapshot are
    read-only during a run. The cache uses a shared_mutex.
24. **Market data updates mid-run?** `MarketData` swaps a shared_ptr under a
    mutex; a running batch holds its snapshot. Versions strictly increase —
    enforced. Tested with a writer thread flipping curves during reads.
25. **Cache key?** FNV-1a over (canonical term-sheet string, curve version,
    settlement serial, mode, yield bits). Every input that can change the
    price is in the key.
26. **Why is stale-price serving impossible rather than unlikely?** Curves are
    immutable; an update is a new object with a higher version, which changes
    the key. Tested: 0 hits after a version bump.
27. **Cache eviction policy?** Flush-on-full. LRU would add per-read
    bookkeeping to the hottest path; hit-path p50 is 8.5 µs partly because
    reads only take a shared lock.
28. **Deadlock freedom argument?** Lock ordering: index mutex and cache mutex
    are never held simultaneously; no lock is held across pricing.
29. **What is NOT thread-safe and why is that OK?** `Calendar::add_holiday`
    (build-time mutation), `PricingCache::clear`. Both are configuration-time
    operations by design.
30. **How would you scale to 10M bonds?** Streaming batches over
    memory-mapped input, schedule cache keyed by term-sheet hash, SoA
    cash-flow layout for SIMD discounting. Memory first (~4 GB working set).

## Numerical precision

31. **Why double in production?** ~16 significant digits; measured error vs
    the 50-digit path < 1e-12 relative, and it's ~100× faster.
32. **Why Boost cpp_dec_float_50 rather than fixed-point?** Decimal digits
    exact where needed, no scaling bugs, header-only; used only as the
    reference mode.
33. **How do the two modes share a formula?** One templated kernel
    (`pricing_kernel.hpp`); the reference path can't drift from production.
34. **NaN/overflow policy?** Every pricing path validates finiteness before
    returning; invalid yields (NaN, ≤ −f) throw. No silent NaN propagation —
    adversarial tests assert throws.
35. **Where does floating-point error enter most?** `pow` on fractional
    exponents; bounded by the 1e-12 comparison to the 50-digit path.
36. **Why not long double?** x86 80-bit adds ~1-2 digits only; multiprecision
    gives 50, which makes the error bound meaningful.

## Testing methodology

37. **Why fixed seeds in randomised tests?** Reproducibility: a CI failure
    must replay exactly. Seeds 7, 11, 13, 17, 23, 29, 42 are committed.
38. **What makes a test "independent" of the implementation?** Expected values
    come from closed forms (par, zero-coupon, annuity), QuantLib, or
    identities (dirty = clean + accrued, monotonicity, round trips) — never
    from re-running the same code.
39. **Differential testing setup?** `scripts/quantlib_reference.py` prices the
    sample universe in QuantLib at 3 yields and compares to CLI output;
    tolerance 1e-6 per 100, observed ~1e-11.
40. **Adversarial coverage?** Malformed JSON, duplicate ids, invalid dates,
    bad frequencies, NaN inputs, non-increasing curve pillars, rate ≤ −100%,
    extreme yields, settlement edge cases, 100-year maturities.
41. **Concurrency tests?** Parallel ≡ sequential at two sizes, snapshot
    consistency under concurrent updates, version monotonicity, 32-worker
    stress.
42. **What would you test with more time?** Property-based testing with a
    shrinking framework, coverage-guided fuzzing of the JSON parser, and
    differential runs over random universes (not just the sample set).

## Benchmarking methodology

43. **Why a custom harness over Google Benchmark?** We need per-bond latency
    distributions over generated financial universes and cache-hit/miss
    separation; a small purpose-built harness is more honest than forcing
    that into a framework. It's 200 lines, seeded, and writes JSON.
44. **Cold vs steady?** Cold: fresh cache, first execution. Steady: warm
    cache, median of reps. We label the warm path as cache-hit-dominated —
    we do not blend them into one number.
45. **What do p95/p99 capture here?** Per-bond latency on the sequential
    path; p99 ≈ 8× p50 reflects long schedules (30y monthly bonds build 360
    flows).
46. **Why no parallel speedup claim?** This machine has 1 core; we report the
    4-worker numbers as-is and say exactly that. Claiming scaling we didn't
    measure would violate the no-fabrication rule.
47. **Memory accounting?** /proc/self/status VmRSS after the run: 431 MB at
    1M bonds, dominated by term sheets + results, not the cache.

## Design trade-offs

48. **Why no external services/databases?** The mandate says avoid them; the
    engine is a library + CLI with file IO. Reproducibility beats features.
49. **Why vendored json + FetchContent gtest?** Pinning: json is a committed
    single header (v3.11.3); gtest is fetched with a pinned SHA-256. Both
    survive a clean-network rebuild deterministically.
50. **Biggest known limitation?** Bullet bonds only — no callables/floaters;
    and discounting ignores the payment-date shift from business-day
    adjustment (documented, immaterial at day-count granularity).
51. **What would break under adversarial review?** If someone feeds a curve
    whose pillars barely span the bonds, flat extrapolation applies — visible
    in docs, flagged as a modelling choice, not hidden.
52. **If asked to add ex-dividend handling live?** Add an `ex_dividend_days`
    field to `Bond`; in `accrued_interest`, when settlement is within the
    ex-dividend window before a coupon, subtract the full coupon from dirty
    (rebate accrued). Tests: boundary days around the coupon date.
53. **Why is the dashboard a static consumer of JSON instead of a pricing
    server?** The mandate says avoid unnecessary services. `bondcore analyze`
    emits everything the UI needs; the engine stays dependency-free, and a
    reviewer can regenerate every displayed number with one script.
54. **How do you know the dashboard shows genuine engine output?**
    `scripts/gen_dashboard_data.sh` is the only producer of
    `dashboard/public/data/*.json`; the UI has no embedded numbers. Change a
    sample bond, rerun the script, and the UI changes.

## Likely live-modification tasks

- **Add a new day count (e.g. ACT/ACT ICMA):** extend the enum, parser, and
  `year_fraction` (ICMA needs the coupon frequency and period — the signature
  change is the real work; discuss why ISDA avoided it).
- **Add a new business-day convention (Nearest):** one branch in
  `Calendar::adjust` plus tests.
- **Change interpolation to linear zero rates:** replace the interpolation
  block in `YieldCurve::zero_rate`; the DF-positivity argument is lost —
  defend the choice.
- **Add amortising bonds:** schedule gains a per-period principal amount;
  the "principal exactly once" invariant becomes "principal sums to
  redemption"; pricer unchanged because it discounts whatever flows exist.
  This is the designed-for extension point: pricing is flow-agnostic.
