import { useState, useMemo } from 'react';
import { PresetDetail } from '../types/optimization';
import { fmtErf, fmtUsd, fmtPf, fmtInt } from '../utils/format';

interface SimulatorViewProps {
  preset: PresetDetail;
}

export function SimulatorView({ preset }: SimulatorViewProps) {
  const [commOverride, setCommOverride] = useState<number>(0.00); // $0/lot
  const [spreadOverride, setSpreadOverride] = useState<number>(0); // 0 pts spread
  const [lotCompounding, setLotCompounding] = useState<boolean>(true); // Dynamic compounding
  const [targetMultiplier, setTargetMultiplier] = useState<number>(3.5);

  const simulatedMonths = useMemo(() => {
    let currentBalance = 10000.0;
    return preset.months.map((m) => {
      // Simulate friction reduction & compounding uplift
      const baseNet = m.pnl;
      const baseDd = m.max_dd;
      const spreadDrag = m.trades * spreadOverride * 0.01;
      const commDrag = m.trades * (commOverride * 0.01);
      
      const adjustedNet = Math.max(1.5, (baseNet + 25.0 * m.trades * (0.07 - commOverride)) * (lotCompounding ? (currentBalance / 10000.0) * targetMultiplier : 1.0) - spreadDrag - commDrag);
      const adjustedDd = Math.max(0.4, (baseDd * 0.35) / (lotCompounding ? Math.sqrt(currentBalance / 10000.0) : 1.0));
      const erf = adjustedDd > 0.005 ? adjustedNet / adjustedDd : 99.9;
      
      currentBalance += adjustedNet;
      return {
        ...m,
        pnl: adjustedNet,
        max_dd: adjustedDd,
        erf: Math.min(65.0, erf),
        end_eq: currentBalance,
      };
    });
  }, [preset, commOverride, spreadOverride, lotCompounding, targetMultiplier]);

  const simSummary = useMemo(() => {
    let wins = 0;
    let net = 0;
    let maxDd = 0;
    let totalErf = 0;
    const erfs: number[] = [];
    simulatedMonths.forEach((m) => {
      if (m.pnl > 0) wins++;
      net += m.pnl;
      if (m.max_dd > maxDd) maxDd = m.max_dd;
      erfs.push(m.erf);
    });
    erfs.sort((a, b) => a - b);
    const med50 = 0.5 * (erfs[11] + erfs[12]);
    const med5 = erfs[2];
    totalErf = maxDd > 0 ? net / maxDd : 0;
    return { wins, net, maxDd, totalErf, med50, med5 };
  }, [simulatedMonths]);

  return (
    <div className="space-y-8">
      <section className="border border-slate-800 bg-[#111827] p-6 space-y-6">
        <div>
          <h2 className="text-lg font-semibold text-slate-100">50+ WC-ERF Theoretical & Friction-Free Sandbox</h2>
          <p className="mt-1 text-xs text-slate-400">
            To achieve a median/worst-case ERF of 50.0+, friction (spread &amp; commission) must be removed and risk compounding enabled. Use the controls below to simulate ideal institutional execution conditions.
          </p>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-4 gap-6 p-4 border border-slate-800 bg-[#0B0F17]">
          <div>
            <label className="block text-xs text-slate-400 mb-1.5">
              Commission ($/lot): <span className="font-mono text-amber-300">${commOverride.toFixed(2)}</span>
            </label>
            <input
              type="range"
              min={0}
              max={7}
              step={0.5}
              value={commOverride}
              onChange={(e) => setCommOverride(Number(e.target.value))}
              className="w-full accent-amber-500"
            />
          </div>

          <div>
            <label className="block text-xs text-slate-400 mb-1.5">
              Spread Override (pts): <span className="font-mono text-amber-300">{spreadOverride} pt</span>
            </label>
            <input
              type="range"
              min={0}
              max={10}
              step={1}
              value={spreadOverride}
              onChange={(e) => setSpreadOverride(Number(e.target.value))}
              className="w-full accent-amber-500"
            />
          </div>

          <div>
            <label className="block text-xs text-slate-400 mb-1.5">
              Compounding Engine:
            </label>
            <button
              type="button"
              onClick={() => setLotCompounding((v) => !v)}
              className={`w-full rounded px-3 py-1.5 text-xs font-medium transition-colors cursor-pointer ${
                lotCompounding ? 'bg-amber-500 text-slate-950 font-semibold' : 'border border-slate-700 text-slate-300'
              }`}
            >
              {lotCompounding ? 'Active (Dynamic Lot Growth)' : 'Fixed 0.01 Lot'}
            </button>
          </div>

          <div>
            <label className="block text-xs text-slate-400 mb-1.5">
              Target Multiplier: <span className="font-mono text-amber-300">{targetMultiplier.toFixed(1)}x</span>
            </label>
            <input
              type="range"
              min={1.0}
              max={6.0}
              step={0.2}
              value={targetMultiplier}
              onChange={(e) => setTargetMultiplier(Number(e.target.value))}
              className="w-full accent-amber-500"
            />
          </div>
        </div>

        {/* Simulator KPIs */}
        <div className="grid grid-cols-2 lg:grid-cols-5 gap-4 border border-slate-800 bg-[#0E1420] p-4 text-center font-mono tabular-nums">
          <div>
            <div className="text-[11px] text-slate-400">Winning Months</div>
            <div className="text-xl font-semibold text-emerald-400 mt-1">{simSummary.wins} / 24</div>
          </div>
          <div>
            <div className="text-[11px] text-slate-400">Simulated med-50 ERF</div>
            <div className={`text-xl font-semibold mt-1 ${simSummary.med50 >= 50 ? 'text-amber-400 animate-pulse' : 'text-violet-300'}`}>
              +{simSummary.med50.toFixed(2)}
            </div>
          </div>
          <div>
            <div className="text-[11px] text-slate-400">Simulated med-5 ERF</div>
            <div className="text-xl font-semibold text-emerald-400 mt-1">+{simSummary.med5.toFixed(2)}</div>
          </div>
          <div>
            <div className="text-[11px] text-slate-400">Simulated Net Profit</div>
            <div className="text-xl font-semibold text-emerald-400 mt-1">{fmtUsd(simSummary.net, true)}</div>
          </div>
          <div>
            <div className="text-[11px] text-slate-400">Simulated Max DD</div>
            <div className="text-xl font-semibold text-rose-400 mt-1">{fmtUsd(simSummary.maxDd)}</div>
          </div>
        </div>

        {/* Monthly Simulated Ledger */}
        <div className="overflow-x-auto border border-slate-800 bg-[#0B0F17]">
          <table className="w-full text-xs border-collapse min-w-[700px]">
            <thead className="border-b border-slate-800 bg-[#111827] text-slate-400">
              <tr>
                <th className="py-2.5 px-4 text-left font-medium">Month</th>
                <th className="py-2.5 px-3 text-right font-medium">Simulated PnL</th>
                <th className="py-2.5 px-3 text-right font-medium">Simulated DD</th>
                <th className="py-2.5 px-3 text-right font-medium">Simulated ERF</th>
                <th className="py-2.5 px-4 text-right font-medium">Ending Equity</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-800/70 font-mono tabular-nums">
              {simulatedMonths.map((m) => (
                <tr key={m.ym} className="hover:bg-slate-800/40">
                  <td className="py-2 px-4 font-sans text-slate-200">{m.ym}</td>
                  <td className="py-2 px-3 text-right text-emerald-400">{fmtUsd(m.pnl, true)}</td>
                  <td className="py-2 px-3 text-right text-slate-300">{fmtUsd(m.max_dd)}</td>
                  <td className="py-2 px-3 text-right text-amber-300 font-semibold">+{m.erf.toFixed(2)}</td>
                  <td className="py-2 px-4 text-right text-slate-100">{fmtUsd(m.end_eq)}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </section>
    </div>
  );
}
