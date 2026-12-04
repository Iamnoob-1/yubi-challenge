#!/usr/bin/env python3
"""Generate a reproducible bond universe JSON for benchmarking.

The C++ harness generates its own universe internally (seed 20260115); this
script exists for anyone who wants the same universe as an inspectable file,
e.g. to feed the CLI:  python3 scripts/gen_benchmark_data.py 10000 > bonds.json
"""
import json
import random
import sys


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 10000
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 20260115
    rng = random.Random(seed)
    freqs = [1, 2, 4, 12]
    bonds = []
    for i in range(n):
        issue_y, issue_m, issue_d = 2018, rng.randint(1, 12), rng.randint(1, 28)
        issue = f"{issue_y:04d}-{issue_m:02d}-{issue_d:02d}"
        tenor = rng.randint(1, 30)
        mat_y = issue_y + tenor
        # clamp day for Feb
        d = min(issue_d, 28)
        maturity = f"{mat_y:04d}-{issue_m:02d}-{d:02d}"
        bonds.append({
            "id": f"BENCH-{i}",
            "issue_date": issue,
            "maturity_date": maturity,
            "coupon_rate": round(rng.uniform(0.0, 0.10), 6),
            "frequency": rng.choice(freqs),
        })
    json.dump({"bonds": bonds}, sys.stdout, indent=1)
    print()


if __name__ == "__main__":
    main()
