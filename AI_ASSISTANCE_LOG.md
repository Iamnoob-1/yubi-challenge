# AI Assistance Audit Log

This project was built with an LLM pair-programmer (Instinct agent, Claude
model family) doing design, implementation, testing and documentation, with
the candidate directing scope and reviewing. QuantLib 1.34 served as the
independent numerical oracle. Everything below is a real incident from this
repository's development, with reproduction evidence.

## Tools used

- LLM pair-programmer: architecture, all C++ code, tests, benchmarks, docs.
- QuantLib 1.34 (Python): independent reference validation.
- GoogleTest v1.14.0, CMake, Docker tooling.

## Incident 1 — wrong discounting convention (the substantive one)

**What the AI generated.** The classic textbook "street" formula: discount
cash flow *i* at `(1+y/f)^(w + n_i)`, where `w` is the day-count fraction of
the partial first coupon period and `n_i` counts whole remaining periods.

**How it was caught.** The differential harness
(`scripts/quantlib_reference.py`) flagged deviations vs QuantLib: up to 4.6
per 100 face with a broken harness, and after harness fixes, a residual up to
**0.22 per 100 on ACT/360 quarterly bonds** (CORP-B-3Y-Q at 8%). That residual
was real: the w-formula treats whole periods as exactly 1/f years, but ACT/360
quarters are ~91/360 ≠ 0.25 years, so the error compounds with maturity.

**Diagnosis.** QuantLib (and ISDA-consistent practice) discounts at
`(1+y/f)^(f·t)` with `t` the day-count year fraction to each cash flow. The
two coincide for 30/360 (all periods exactly 0.5y) and diverge for ACT-based
conventions.

**Fix.** `src/pricer.cpp` now discounts at `f·t`. Verification: 24/24 checks
match QuantLib to ~1e-11 absolute (`examples/quantlib_validation.json`), and
the 30/360 exact-par invariant still holds bit-exactly.

**Candidate review flag:** understand why f·t ≡ street formula under 30/360
(exponents are identical) and why they diverge under ACT/360.

## Incident 2 — false invariant: "par bond prices exactly at par under ACT/ACT"

**What the AI asserted.** A test expected a 5% coupon / 5% yield bond to price
at exactly 100.0 under ACT/ACT ISDA.

**How caught.** Test failure: 99.9983.

**Diagnosis.** ACT/ACT semi-annual periods are 181/365 or 184/365, not 0.5, so
the coupon per period is not exactly y/f·face. Exact par requires compatible
conventions (30/360), as the assignment itself states. QuantLib agrees with
the engine here.

**Fix.** The test now asserts exact par under 30/360 and near-par (±0.01)
under ACT/ACT, and the invariant documentation states the applicability
condition.

## Incident 3 — QuantLib harness bugs (AI-written validation code)

Two AI-authored harness defects, caught because the "failures" were
financially impossible (a below-par-coupon bond pricing above par):

1. `ql.Settings.evaluationDate` defaulted to today's date instead of the
   settlement date; QuantLib priced the bonds near maturity.
2. `ql.FixedRateBond(redemption=...)` takes a *percentage* of face, not a
   currency amount; the 1000-face bond was redeemed at 10000.
3. `ql.Period(freq, ql.Years)` built 2-year coupon periods for frequency 2
   instead of semi-annual.

Each was diagnosed by recomputing a cash-flow PV by hand and comparing against
both sides. Fixes verified by the 24/24 clean run.

## Incident 4 — C++20 `std::atomic<std::shared_ptr>` assumption

The AI assumed g++ 11 supports atomic shared_ptr; its libstdc++ rejects it.
Replaced with a mutex-guarded snapshot pointer (simpler, same semantics;
contention is one lock per batch, not per bond).

## Incorrect assumptions corrected along the way

- 30/360 US Feb-29→Mar-31 day count is 31, not 30 (D2 clamps to 30 only when
  D1 was *originally* 30/31; matches QuantLib).
- Any positive dirty price has a valid YTM on (−f, ∞) because price → ∞ as
  y → −f; a "price too high to solve" test was replaced by a deeply-negative-
  yield round-trip test.

## What was NOT delegated to AI

- Definition of acceptance: the assignment PDF and prompt.
- Tolerances and oracle choice: justified in docs/CONVENTIONS.md, not fitted
  to hide errors (differential tolerance is 1e-6 per 100, far above the
  observed ~1e-11 agreement, and zero checks needed the loose bound).
