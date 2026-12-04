# Final Engineering Review

Skeptical self-review performed after implementation, as if by a Yubi core
platform engineer. Severity: B (blocker), M (major), m (minor).

## Issues found and fixed during development

| # | Severity | Issue | Evidence | Fix |
|---|----------|-------|----------|-----|
| 1 | B | Discounting used the textbook w-exponent street formula, deviating up to 0.22/100 from QuantLib on ACT/360 quarterly bonds | `scripts/quantlib_reference.py` failures on CORP-B-3Y-Q and STUB-SHORT | Switched to f·t discounting (`src/pricer.cpp`); 24/24 checks now agree to ~1e-11 |
| 2 | M | Test asserted exact par under ACT/ACT ISDA — financially wrong (periods ≠ 0.5y) | `Pricer.ParBondPricesAtParOnCouponDate` failure (99.9983) | Test corrected; invariant restated with its applicability condition |
| 3 | M | Test expected 30/360 US Feb29→Mar31 = 30; the convention (and QuantLib) say 31 | `DayCount.Thirty360US` failure | Test corrected; regression comment added |
| 4 | m | `std::atomic<std::shared_ptr>` unsupported on g++ 11 | build error | Mutex-guarded snapshot in `MarketData` |
| 5 | m | Validation harness itself had 3 bugs (evaluationDate, redemption-as-percent, Period misuse) | impossible prices (below-par-coupon bond above par) | Fixed; hand-computed PV used as arbiter |

## Remaining limitations (accepted, documented)

1. **Bullet bonds only.** No floaters, callables, amortising or ex-dividend.
   Scope decision; the extension point (flow-agnostic pricer) is documented in
   the interview guide. (Accepted)
2. **Business-day adjustment shifts payment reporting, not valuation time.**
   Documented in CONVENTIONS.md; immaterial at day-count granularity and
   consistent with street YTM. (Accepted)
3. **No compute-path parallel speedup measured** — the only available machine
   has 1 vCPU. Parallel numbers are reported as measured with that caveat;
   correctness of parallel execution (bit-identity with sequential) *is*
   verified. (Environment limitation)
4. **Docker build not executed here** (no daemon). The Dockerfile pins every
   package version and was statically verified; first action on a
   Docker-capable machine should be `docker build`. (Environment limitation)
5. **Cache eviction is flush-on-full**, not LRU; documented trade-off.
6. **No ex-dividend window, no ACT/ACT ICMA** (needs per-period frequency
   context). Rejected explicitly rather than approximated.
7. **Tolerances are stated, not derived** from a formal error analysis; the
   empirical bound (double vs 50-digit < 1e-12 relative) is measured on the
   sample universe only.

## Verification checklist against the assignment's mandates

- [x] One-command routine (`make run`): measured end-to-end from a clean
  build in under 3 minutes (build ~90 s on 1 vCPU + run < 1 s).
- [x] Strict dependency pinning: vendored json 3.11.3, FetchContent gtest
  v1.14.0 with SHA-256, apt-pinned Dockerfile, QuantLib pinned 1.34.
- [x] Invariant verification: 72 automated tests; see README list.
- [x] No hardcoded outputs: results computed from inputs; randomised tests use
  committed seeds, not committed answers.
- [x] SUBMISSION.md follows the template, 670 words (< 800).
- [x] AI assistance log with genuine incidents.
- [x] Real benchmarks only; unmeasured items (parallel scaling, Docker) are
  labelled as such.
