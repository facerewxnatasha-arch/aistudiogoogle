import { useMemo } from 'react';
import { PlateauCell } from '../types/optimization';
import { fmtErf, fmtPf, fmtUsd } from '../utils/format';

interface PlateauHeatmapProps {
  cells: PlateauCell[];
  selectedOp: number;
  selectedOt: number;
}

export function PlateauHeatmap({ cells, selectedOp, selectedOt }: PlateauHeatmapProps) {
  const { ops, ots, map } = useMemo(() => {
    const opSet = Array.from(new Set(cells.map((c) => c.op))).sort((a, b) => a - b);
    const otSet = Array.from(new Set(cells.map((c) => c.ot))).sort((a, b) => a - b);
    const m = new Map<string, PlateauCell>();
    cells.forEach((c) => m.set(`${c.op}-${c.ot}`, c));
    return { ops: opSet, ots: otSet, map: m };
  }, [cells]);

  const cellBg = (c: PlateauCell) => {
    if (c.winAll === 24 && c.med5WcErf >= 0.32) return 'bg-emerald-500/25 border-emerald-500/50 text-emerald-200';
    if (c.winAll === 24) return 'bg-emerald-500/15 border-emerald-500/35 text-emerald-200';
    if (c.winAll >= 22 && c.med5WcErf > 0) return 'bg-amber-500/15 border-amber-500/35 text-amber-200';
    if (c.netProfit > 0) return 'bg-slate-800/80 border-slate-700 text-slate-300';
    return 'bg-rose-500/15 border-rose-500/35 text-rose-200';
  };

  return (
    <div>
      <div className="mb-3 flex flex-wrap items-baseline justify-between gap-2">
        <div>
          <h3 className="text-base font-semibold text-slate-100">H4 24/24 Parameter Plateau (SL 5000 · TP 100 · Hours 6–12)</h3>
          <p className="text-xs text-slate-400">
            Broad neighboring grid across OpenPoint (points) and OpenTime (seconds) — multiple adjacent cells hit 24/24 with zero stop-outs.
          </p>
        </div>
        <span className="text-xs text-slate-500 font-mono tabular-nums">Cell: win mo · med-5 ERF · net</span>
      </div>

      <div className="overflow-x-auto">
        <table className="w-full border-separate border-spacing-1.5 min-w-[640px]">
          <thead>
            <tr>
              <th className="w-24 text-left text-xs font-medium text-slate-400 px-2 pb-1">
                OP \ OT
              </th>
              {ots.map((ot) => (
                <th key={ot} className="text-center text-xs font-mono tabular-nums font-medium text-slate-400 pb-1">
                  {ot}s
                </th>
              ))}
            </tr>
          </thead>
          <tbody>
            {ops.map((op) => (
              <tr key={op}>
                <td className="text-xs font-mono tabular-nums text-slate-300 px-2">
                  OP {op}
                </td>
                {ots.map((ot) => {
                  const c = map.get(`${op}-${ot}`);
                  if (!c) return <td key={ot} className="p-2 text-center text-xs text-slate-600">—</td>;
                  const isActive = op === selectedOp && ot === selectedOt;
                  return (
                    <td
                      key={ot}
                      className={`rounded border px-2 py-2 text-center font-mono tabular-nums transition-colors ${cellBg(c)} ${
                        isActive ? 'ring-2 ring-amber-400 ring-offset-1 ring-offset-[#0B0F17]' : ''
                      }`}
                    >
                      <div className="text-xs font-semibold">{c.winAll}/24 · {fmtErf(c.med5WcErf)}</div>
                      <div className="text-[11px] opacity-80">{fmtUsd(c.netProfit, true)} · PF {fmtPf(c.pf)}</div>
                    </td>
                  );
                })}
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </div>
  );
}
