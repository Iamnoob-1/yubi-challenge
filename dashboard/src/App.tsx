import { useEffect, useState } from 'react';
import {
  LineChart, Line, XAxis, YAxis, Tooltip, CartesianGrid, ResponsiveContainer,
  BarChart, Bar, Legend,
} from 'recharts';

interface Flow { accrual_start: string; accrual_end: string; payment_date: string; amount: number; type: string; }
interface GridPoint { yield: number; dirty: number; }
interface BondAnalysis {
  id: string; dirty: number; clean: number; accrued: number; ytm: number;
  macaulay_duration: number; modified_duration: number; convexity: number; dv01: number;
  schedule: Flow[]; price_grid: GridPoint[];
}
interface CurvePoint { date: string; zero_rate_cc: number; discount: number; }
interface Analysis {
  settlement: string; flat_yield: number; bonds: BondAnalysis[];
  curve?: { reference_date: string; points: CurvePoint[] };
}
interface Scenario { shock_pct: number; price: number; quantity: number; qty_change_pct: number; }
interface Elasticity { model: string; q_ref: number; p_ref: number; elasticity: number; scenarios: Scenario[]; }
interface BenchRun {
  size: number; workers: number; cold_total_ms: number; cold_throughput_bps: number;
  steady_median_total_ms: number; steady_throughput_bps: number;
  cold_p50_us: number; cold_p95_us: number; cold_p99_us: number;
}
interface Bench { runs: BenchRun[]; }

const num = (x: number, d = 4) => x.toFixed(d);

export default function App() {
  const [analysis, setAnalysis] = useState<Analysis | null>(null);
  const [elasticity, setElasticity] = useState<Elasticity | null>(null);
  const [bench, setBench] = useState<Bench | null>(null);
  const [bench1m, setBench1m] = useState<Bench | null>(null);
  const [bondId, setBondId] = useState<string>('');
  const [error, setError] = useState<string>('');

  useEffect(() => {
    const load = async (p: string) => {
      const r = await fetch(p);
      if (!r.ok) throw new Error(`failed to load ${p}`);
      return r.json();
    };
    (async () => {
      try {
        const [a, e, b, b1] = await Promise.all([
          load('data/analysis.json'), load('data/elasticity.json'),
          load('data/results.json'), load('data/results_1m.json'),
        ]);
        setAnalysis(a); setElasticity(e); setBench(b); setBench1m(b1);
        setBondId(a.bonds[0]?.id ?? '');
      } catch (err) {
        setError(String(err));
      }
    })();
  }, []);

  if (error) return <main><p>Failed to load engine output: {error}</p></main>;
  if (!analysis || !elasticity || !bench) return <main><p>Loading engine output…</p></main>;

  const bond = analysis.bonds.find(b => b.id === bondId) ?? analysis.bonds[0];
  const runs: BenchRun[] = [...bench.runs, ...(bench1m?.runs ?? [])];

  return (
    <>
      <header>
        <h1>BondCore</h1>
        <span>
          High-precision bond pricing engine — settlement {analysis.settlement},
          flat yield {(analysis.flat_yield * 100).toFixed(2)}%.
          All numbers below are produced by the C++ engine (see scripts/gen_dashboard_data.sh).
        </span>
      </header>
      <main>
        <section>
          <h2>Pricing results</h2>
          <table>
            <thead>
              <tr><th>Bond</th><th>Dirty</th><th>Clean</th><th>Accrued</th><th>YTM</th>
                  <th>Mac dur</th><th>Mod dur</th><th>Convexity</th><th>DV01</th></tr>
            </thead>
            <tbody>
              {analysis.bonds.map(b => (
                <tr key={b.id}>
                  <td>{b.id}</td><td>{num(b.dirty)}</td><td>{num(b.clean)}</td>
                  <td>{num(b.accrued)}</td><td>{(b.ytm * 100).toFixed(3)}%</td>
                  <td>{num(b.macaulay_duration, 3)}</td><td>{num(b.modified_duration, 3)}</td>
                  <td>{num(b.convexity, 2)}</td><td>{num(b.dv01, 5)}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </section>

        <div className="grid2">
          <section>
            <h2>Price vs yield</h2>
            <select value={bond.id} onChange={e => setBondId(e.target.value)}>
              {analysis.bonds.map(b => <option key={b.id} value={b.id}>{b.id}</option>)}
            </select>
            <ResponsiveContainer width="100%" height={260}>
              <LineChart data={bond.price_grid}>
                <CartesianGrid stroke="#232a33" />
                <XAxis dataKey="yield" tickFormatter={v => `${(v * 100).toFixed(1)}%`} stroke="#7d8894" />
                <YAxis domain={['auto', 'auto']} stroke="#7d8894" />
                <Tooltip formatter={(v: number) => num(v, 4)}
                         labelFormatter={v => `yield ${(Number(v) * 100).toFixed(2)}%`} />
                <Line type="monotone" dataKey="dirty" stroke="#4da3ff" dot={false} strokeWidth={2} />
              </LineChart>
            </ResponsiveContainer>
            <p className="note">Monotone decreasing in yield — an enforced system invariant.</p>
          </section>

          <section>
            <h2>Yield curve (continuously compounded zero rates)</h2>
            <ResponsiveContainer width="100%" height={260}>
              <LineChart data={analysis.curve?.points ?? []}>
                <CartesianGrid stroke="#232a33" />
                <XAxis dataKey="date" stroke="#7d8894" minTickGap={40} />
                <YAxis tickFormatter={v => `${(v * 100).toFixed(1)}%`} stroke="#7d8894" domain={['auto', 'auto']} />
                <Tooltip formatter={(v: number) => `${(v * 100).toFixed(3)}%`} />
                <Line type="monotone" dataKey="zero_rate_cc" stroke="#63d68a" dot={false} strokeWidth={2} />
              </LineChart>
            </ResponsiveContainer>
            <p className="note">Log-linear discount-factor interpolation between pillars.</p>
          </section>
        </div>

        <section>
          <h2>Cash-flow schedule — {bond.id}</h2>
          <table>
            <thead><tr><th>Accrual start</th><th>Accrual end</th><th>Payment date</th><th>Amount</th><th>Type</th></tr></thead>
            <tbody>
              {bond.schedule.map((f, i) => (
                <tr key={i}>
                  <td>{f.accrual_start}</td><td>{f.accrual_end}</td>
                  <td>{f.payment_date}</td><td>{num(f.amount, 6)}</td><td>{f.type}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </section>

        <div className="grid2">
          <section>
            <h2>Demand elasticity (isoelastic model, E = {elasticity.elasticity})</h2>
            <ResponsiveContainer width="100%" height={260}>
              <LineChart data={elasticity.scenarios}>
                <CartesianGrid stroke="#232a33" />
                <XAxis dataKey="price" stroke="#7d8894" domain={['auto', 'auto']} />
                <YAxis stroke="#7d8894" domain={['auto', 'auto']} />
                <Tooltip formatter={(v: number) => num(v, 2)} />
                <Line type="monotone" dataKey="quantity" stroke="#f2a44a" dot={false} strokeWidth={2} />
              </LineChart>
            </ResponsiveContainer>
            <p className="note">
              Q(P) = Q_ref·(P/P_ref)^(−E), Q_ref={elasticity.q_ref}, P_ref={elasticity.p_ref}.
              Theoretical model with configured parameters; not calibrated to market data.
            </p>
          </section>

          <section>
            <h2>Benchmarks (measured, 1 vCPU)</h2>
            <ResponsiveContainer width="100%" height={260}>
              <BarChart data={runs.filter(r => r.workers === 1)}>
                <CartesianGrid stroke="#232a33" />
                <XAxis dataKey="size" stroke="#7d8894" />
                <YAxis stroke="#7d8894" />
                <Tooltip />
                <Legend />
                <Bar dataKey="cold_throughput_bps" name="cold (bonds/s)" fill="#4da3ff" />
                <Bar dataKey="steady_throughput_bps" name="warm cache (bonds/s)" fill="#63d68a" />
              </BarChart>
            </ResponsiveContainer>
            <table style={{ marginTop: 12 }}>
              <thead><tr><th>Size</th><th>Workers</th><th>Cold ms</th><th>p50 µs</th><th>p95 µs</th><th>p99 µs</th></tr></thead>
              <tbody>
                {runs.map((r, i) => (
                  <tr key={i}><td>{r.size.toLocaleString()}</td><td>{r.workers}</td>
                      <td>{num(r.cold_total_ms, 1)}</td>
                      <td>{r.cold_p50_us ? num(r.cold_p50_us, 1) : '—'}</td>
                      <td>{r.cold_p95_us ? num(r.cold_p95_us, 1) : '—'}</td>
                      <td>{r.cold_p99_us ? num(r.cold_p99_us, 1) : '—'}</td></tr>
                ))}
              </tbody>
            </table>
          </section>
        </div>
      </main>
    </>
  );
}
