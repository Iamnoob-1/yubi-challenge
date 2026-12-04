# BondCore Architecture

## Layering

```
io layer        json_io.cpp        strict schema validation, deterministic output
engine layer    batch.cpp cache.cpp        thread pool, deterministic slots, cache
pricing layer   pricer.cpp solver.cpp      kernels, YTM, analytics
market layer    yield_curve.cpp            immutable versioned curves
domain layer    bond.cpp schedule.cpp      term sheets, cash-flow generation
                day_count.cpp calendar.cpp date.cpp
```

Dependencies point down the list only. The pricing kernel
(`include/bondcore/detail/pricing_kernel.hpp`) is templated on the real type;
`double` and `cpp_dec_float_50` instantiations share one formula, so the
high-precision reference path cannot drift from the production path.

## Module responsibilities

- **date**: serial-day arithmetic; no financial logic.
- **calendar**: weekend + holiday set; adjustment conventions. Value type.
- **day_count**: pure functions on date pairs.
- **bond**: immutable term sheet + validation + canonical key (used for cache
  hashing).
- **schedule**: unadjusted period boundaries (backward from maturity, short
  first stub, EOM), cash-flow vector with adjusted payment dates.
- **yield_curve**: pillar curve, log-linear DF interpolation, version id;
  `MarketData` swaps snapshots under a mutex. Readers hold a shared_ptr to an
  immutable snapshot: a curve can never change underneath a pricing run.
- **pricer**: discountable-flow construction (settlement handling), dirty
  price (flat yield or curve), accrued, YTM (Brent), risk analytics.
- **elasticity**: isoelastic + linear demand, scenario grids.
- **cache**: `PricingCache`, shared_mutex-guarded map keyed by
  (term-sheet hash, market-data version, settlement, mode, yield). Bounded
  with flush-on-full.
- **batch**: bounded pool (clamp [1, 256], default hardware concurrency),
  index-queue, results into pre-allocated slots. Output order = input order.
  Per-bond exceptions captured into the result slot.
- **json_io**: hand-checked schema validation on top of nlohmann/json; every
  rejection names the field and the bond index.

## Concurrency model

Inputs to a batch are read-only: bonds are validated and copied into the
request; the curve is an immutable snapshot. Workers share only an index
counter (one mutex acquisition per bond) and the cache (shared_mutex: shared
for reads, exclusive for inserts). There is no mutable per-bond state, so
parallel results are bit-identical to sequential — enforced by tests.
Deadlock is impossible by lock ordering (index mutex and cache mutex are
never held together).

## Cache correctness argument

A cached value is a function of (term sheet, market data, settlement, mode).
All four are in the key. Term sheets and curves are immutable; market-data
updates strictly increase the curve version, so every update yields fresh keys.
Therefore a hit always returns the value the current inputs would compute.

## Determinism

No hashes in result ordering, no clock- or scheduling-dependent arithmetic:
each bond's price is one pure function evaluated once. Output JSON is
serialised from the ordered result vector with fixed precision, so identical
inputs produce byte-identical output (covered by tests comparing repeated runs
and parallel vs sequential runs).

## Error handling

Typed exceptions per layer (DateError, BondError, CurveError, PricingError,
SolverError, InputError, ElasticityError). The CLI maps input errors to exit
3, pricing failures to exit 4, per-bond failures into the result vector with
the message preserved. No path returns NaN or a partially computed price as if
valid: every numerical step validates finiteness before returning.

## Build

CMake ≥ 3.22, C++20, `-O2 -Wall -Wextra -Wpedantic`. Library `bondcore` +
CLI `bondcore` + `bondcore_bench` + `bondcore_tests`. GoogleTest v1.14.0 via
FetchContent with SHA-256 pinning; nlohmann/json v3.11.3 vendored; Boost
headers system-provided or via `BOOST_ROOT`.
