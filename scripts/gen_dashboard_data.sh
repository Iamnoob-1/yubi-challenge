#!/usr/bin/env bash
# Regenerates every dataset the dashboard displays, by running the engine.
# The dashboard never ships hardcoded results: it loads these JSON files.
set -euo pipefail
cd "$(dirname "$0")/.."
./build/bondcore analyze --bonds data/sample_bonds.json --settlement 2026-01-15 \
  --yield 0.05 --curve data/sample_curve.json --out dashboard/public/data/analysis.json
# Elasticity scenarios from the engine CLI, converted to JSON.
./build/bondcore elasticity --q-ref 1000 --p-ref 98.5 --elasticity 1.2 \
  --shocks "-0.10,-0.05,-0.02,-0.01,0,0.01,0.02,0.05,0.10" \
  | python3 -c '
import json, sys
rows = []
for line in sys.stdin:
    parts = line.split()
    if len(parts) != 4: continue
    try:
        shock, price, qty, change = map(float, parts)
    except ValueError:
        continue
    rows.append({"shock_pct": shock, "price": price, "quantity": qty,
                 "qty_change_pct": change})
json.dump({"model": "isoelastic", "q_ref": 1000.0, "p_ref": 98.5,
           "elasticity": 1.2, "scenarios": rows}, sys.stdout, indent=1)
print()
' > dashboard/public/data/elasticity.json
cp benchmarks/results.json benchmarks/results_1m.json dashboard/public/data/
echo "dashboard data regenerated"
