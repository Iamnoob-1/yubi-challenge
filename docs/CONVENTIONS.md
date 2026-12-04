# Financial Conventions

Exact definitions of every convention BondCore implements, with applicability
conditions. Anything not listed here is not supported and is rejected rather
than approximated.

## Dates

Proleptic Gregorian calendar, years 1900–2200. Serial arithmetic via Howard
Hinnant's civil-date algorithms. Weekdays derived from the serial day
(1970-01-01 = Thursday).

## Day-count conventions

`dcf = year_fraction(dc, d1, d2)` measures accrual from `d1` (inclusive) to
`d2` (exclusive).

| Name | Definition |
|---|---|
| ACT/360 | actual days / 360 |
| ACT/365F | actual days / 365 (leap years included in the numerator) |
| ACT/ACT ISDA | sum over each calendar year of days-in-portion / days-in-year (365 or 366) |
| 30/360 US (SIA) | 360·(Y2−Y1) + 30·(M2−M1) + (D2'−D1') over 360, with D1' = 30 if D1 = 31 or last day of Feb; D2' = 30 if D2 = 31 and D1 was originally 30/31, or if both dates are last day of Feb |
| 30E/360 | as 30/360 but both 31sts clamp to 30; no Feb special case |

Not supported (rejected with an error): ACT/ACT ICMA, ACT/ACT AFB, BUS/252,
30E+/360.

## Schedules

- Unadjusted period boundaries are generated **backwards from maturity** at
  the coupon frequency (1, 2, 4, 12 per year; 0 = zero-coupon). A non-integral
  tenor therefore produces a **short first (front) stub**. Long stubs and last
  stubs are not generated; an irregular first period is always short.
- End-of-month rule: if `end_of_month` is set and maturity is a month-end,
  every unadjusted boundary lands on a month-end.
- Coupon accrual uses the **unadjusted** period boundaries; coupon amount =
  face · rate · dcf(period).
- Payment dates are the adjusted dates under the bond's business-day
  convention and calendar.
- Principal is repaid exactly once, at maturity, at `redemption_pct` of face.

## Business-day adjustment

Weekends (Sat/Sun) plus an explicit holiday set per bond. Following,
Modified Following (falls back to Preceding when Following crosses a month),
Preceding, Unadjusted.

## Valuation conventions

- **Discounting:** each remaining cash flow discounts at
  `(1 + y/f)^(f·t)`, where `f` is the bond's coupon frequency (1 for
  zero-coupon) and `t = year_fraction(bond.day_count, settlement,
  contractual_date)`. This is identical to the classic fractional-period
  street formula under 30/360 and matches QuantLib's flat-yield semantics for
  every supported day count (verified to ~1e-11 on the sample universe).
- **Contractual dates for valuation:** cash flows are valued as of their
  unadjusted dates. Business-day adjustment moves the reported payment date,
  not the valuation time. The difference is at most a few days of interest and
  this choice matches street YTM practice.
- **Accrued interest:** face · rate · dcf(last coupon boundary, settlement).
  Settlement on a coupon boundary gives zero accrued (cum-dividend assumption;
  no ex-dividend handling).
- **Domain:** settlement must be in [issue, maturity). Matured bonds are
  rejected. Yields must satisfy 1 + y/f > 0.
- **YTM:** Brent's method on the monotone price–yield function over
  (−f, hi], hi expanding to ≥ 0.10·2^12. Convergence to 1e-14 in yield or an
  explicit error — never a silent best-effort number.
- **Analytics:** Macaulay duration Σ tᵢ·PVᵢ / P; modified = Mac / (1+y/f);
  convexity Σ tᵢ(tᵢ+1/f)·PVᵢ / (P·(1+y/f)²); DV01 = modified·P·1e-4.

## Yield curves

Pillars are (date, continuously compounded zero rate). Interpolation is
**log-linear in discount factors** (equivalently piecewise-constant
instantaneous forwards), which keeps discount factors positive for any rate
> −100%, including negative rates. Outside the pillar range the nearest zero
rate is flat-extrapolated. Curve times use ACT/365F. Pillars must be strictly
increasing, after the reference date, with finite rates > −1.

## Numerical tolerances

| Check | Tolerance |
|---|---|
| double vs 50-digit reference | 1e-12 relative |
| vs QuantLib oracle | 1e-6 per 100 face (observed ~1e-11) |
| YTM round trip | 1e-8 absolute in yield |
| dirty = clean + accrued | 1e-9 absolute |
| exact par (30/360) | 1e-9 absolute |

## Demand elasticity

Isoelastic: Q(P) = Q_ref·(P/P_ref)^(−E), constant point elasticity −E.
Linear: Q(P) = max(0, Q_ref − s·(P − P_ref)), point elasticity −s·P/Q.
Both are theoretical reduced-form models with user-supplied parameters. No
calibration to observed market data is performed or claimed; scenario analysis
is symmetric price shocks around P_ref.
