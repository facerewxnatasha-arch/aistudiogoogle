import { useMemo, useState } from 'react';
import { DailyPoint } from '../types/optimization';
import { fmtUsd } from '../utils/format';

interface EquityChartProps {
  daily: DailyPoint[];
  baselineDaily?: DailyPoint[];
  showBaseline: boolean;
  label: string;
}

export function EquityChart({ daily, baselineDaily, showBaseline, label }: EquityChartProps) {
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);

  const width = 920;
  const eqHeight = 250;
  const ddHeight = 88;
  const pad = { top: 20, right: 20, bottom: 26, left: 68 };
  const plotW = width - pad.left - pad.right;

  const { eqPath, basePath, ddPath, minEq, maxEq, maxDd, xTicks, eqTicks } = useMemo(() => {
    const allEq = daily.map((d) => d.eq);
    const baseEq = showBaseline && baselineDaily ? baselineDaily.map((d) => d.eq) : [];
    const rawMin = Math.min(...allEq, ...(baseEq.length ? baseEq : [10000]), 10000);
    const rawMax = Math.max(...allEq, ...(baseEq.length ? baseEq : [10000]), 10000);
    const span = Math.max(rawMax - rawMin, 500);
    const lo = rawMin - span * 0.06;
    const hi = rawMax + span * 0.08;
    const mDd = Math.max(...daily.map((d) => d.dd), 100);

    const xOf = (i: number, len: number) => pad.left + (i / Math.max(len - 1, 1)) * plotW;
    const yEq = (v: number) => pad.top + ((hi - v) / (hi - lo)) * (eqHeight - pad.top - 10);
    const yDd = (v: number) => 10 + (v / (mDd * 1.1)) * (ddHeight - 28);

    const makeLine = (pts: { eq: number }[]) =>
      pts
        .map((p, i) => `${i === 0 ? 'M' : 'L'}${xOf(i, pts.length).toFixed(1)},${yEq(p.eq).toFixed(1)}`)
        .join(' ');

    const ddArea = [
      `M${pad.left},10`,
      ...daily.map((d, i) => `L${xOf(i, daily.length).toFixed(1)},${yDd(d.dd).toFixed(1)}`),
      `L${pad.left + plotW},10 Z`,
    ].join(' ');

    const tickIndices = [0, 0.25, 0.5, 0.75, 1].map((t) => Math.round(t * (daily.length - 1)));
    const xT = tickIndices.map((idx) => ({
      x: xOf(idx, daily.length),
      text: daily[idx]?.date?.slice(0, 7) ?? '',
    }));

    const eT = [0, 0.33, 0.67, 1].map((t) => {
      const val = lo + t * (hi - lo);
      return { y: yEq(val), text: `$${Math.round(val).toLocaleString('en-US')}` };
    });

    return {
      eqPath: makeLine(daily),
      basePath: showBaseline && baselineDaily && baselineDaily.length > 1 ? makeLine(baselineDaily) : '',
      ddPath: ddArea,
      minEq: lo,
      maxEq: hi,
      maxDd: mDd,
      xTicks: xT,
      eqTicks: eT,
    };
  }, [daily, baselineDaily, showBaseline, plotW]);

  const xOf = (i: number) => pad.left + (i / Math.max(daily.length - 1, 1)) * plotW;
  const yEq = (v: number) => pad.top + ((maxEq - v) / (maxEq - minEq)) * (eqHeight - pad.top - 10);
  const yDd = (v: number) => 10 + (v / (maxDd * 1.1)) * (ddHeight - 28);

  const handleMove = (e: React.MouseEvent<SVGSVGElement>) => {
    const rect = e.currentTarget.getBoundingClientRect();
    const relX = ((e.clientX - rect.left) / rect.width) * width;
    const ratio = (relX - pad.left) / plotW;
    if (ratio < 0 || ratio > 1) {
      setHoverIdx(null);
      return;
    }
    setHoverIdx(Math.min(daily.length - 1, Math.max(0, Math.round(ratio * (daily.length - 1)))));
  };

  const hovered = hoverIdx !== null ? daily[hoverIdx] : null;
  const hoveredBase =
    hoverIdx !== null && baselineDaily && showBaseline
      ? baselineDaily[Math.min(hoverIdx, baselineDaily.length - 1)]
      : null;

  return (
    <div className="relative select-none">
      <div className="mb-2 flex flex-wrap items-center justify-between gap-2 text-xs text-slate-400">
        <div className="flex items-center gap-4">
          <span className="flex items-center gap-2 text-slate-200">
            <span className="inline-block h-0.5 w-4 bg-amber-400" />
            {label} (equity, $10k start)
          </span>
          {showBaseline && (
            <span className="flex items-center gap-2">
              <span className="inline-block h-0.5 w-4 border-t border-dashed border-slate-500" />
              Default M1 baseline
            </span>
          )}
        </div>
        {hovered ? (
          <div className="flex items-center gap-3 font-mono tabular-nums text-xs">
            <span className="text-slate-300">{hovered.date}</span>
            <span className="text-amber-400">{fmtUsd(hovered.eq)}</span>
            <span className="text-rose-400">DD {fmtUsd(-hovered.dd)}</span>
            {hoveredBase && <span className="text-slate-400">Base {fmtUsd(hoveredBase.eq)}</span>}
          </div>
        ) : (
          <span className="text-slate-500">Hover chart to inspect daily equity and drawdown</span>
        )}
      </div>

      <svg
        viewBox={`0 0 ${width} ${eqHeight + ddHeight}`}
        className="w-full h-auto block cursor-crosshair"
        onMouseMove={handleMove}
        onMouseLeave={() => setHoverIdx(null)}
        role="img"
        aria-label={`Equity curve and drawdown chart for ${label}`}
      >
        {/* Equity horizontal grid */}
        {eqTicks.map((t, i) => (
          <g key={i}>
            <line x1={pad.left} x2={pad.left + plotW} y1={t.y} y2={t.y} stroke="#1E293B" strokeWidth="1" />
            <text
              x={pad.left - 10}
              y={t.y + 4}
              textAnchor="end"
              className="fill-slate-500 text-[10px] font-mono tabular-nums"
            >
              {t.text}
            </text>
          </g>
        ))}

        {/* Baseline reference at $10,000 */}
        <line
          x1={pad.left}
          x2={pad.left + plotW}
          y1={yEq(10000)}
          y2={yEq(10000)}
          stroke="#334155"
          strokeWidth="1"
          strokeDasharray="3 4"
        />

        {/* Default EA baseline comparison line */}
        {basePath && (
          <path d={basePath} fill="none" stroke="#64748B" strokeWidth="1.5" strokeDasharray="4 4" />
        )}

        {/* Active preset equity line */}
        <path d={eqPath} fill="none" stroke="#F59E0B" strokeWidth="2" strokeLinejoin="round" />

        {/* Drawdown subplot */}
        <g transform={`translate(0, ${eqHeight})`}>
          <line x1={pad.left} x2={pad.left + plotW} y1={10} y2={10} stroke="#334155" strokeWidth="1" />
          <path d={ddPath} fill="rgba(239, 68, 68, 0.22)" stroke="#EF4444" strokeWidth="1.25" />
          <text
            x={pad.left - 10}
            y={14}
            textAnchor="end"
            className="fill-slate-500 text-[10px] font-mono tabular-nums"
          >
            $0
          </text>
          <text
            x={pad.left - 10}
            y={ddHeight - 16}
            textAnchor="end"
            className="fill-rose-400 text-[10px] font-mono tabular-nums"
          >
            −${Math.round(maxDd).toLocaleString('en-US')}
          </text>
          <text x={pad.left} y={ddHeight - 4} className="fill-slate-500 text-[10px]">
            Daily Equity Drawdown
          </text>

          {xTicks.map((t, i) => (
            <text
              key={i}
              x={t.x}
              y={ddHeight - 4}
              textAnchor={i === 0 ? 'start' : i === xTicks.length - 1 ? 'end' : 'middle'}
              className="fill-slate-500 text-[10px] font-mono tabular-nums"
            >
              {t.text}
            </text>
          ))}
        </g>

        {/* Interactive hover crosshair */}
        {hoverIdx !== null && hovered && (
          <g>
            <line
              x1={xOf(hoverIdx)}
              x2={xOf(hoverIdx)}
              y1={pad.top}
              y2={eqHeight + ddHeight - 18}
              stroke="#94A3B8"
              strokeWidth="1"
              strokeDasharray="2 3"
            />
            <circle cx={xOf(hoverIdx)} cy={yEq(hovered.eq)} r="4" fill="#F59E0B" stroke="#0B0F17" strokeWidth="1.5" />
            <circle
              cx={xOf(hoverIdx)}
              cy={eqHeight + yDd(hovered.dd)}
              r="3.5"
              fill="#EF4444"
              stroke="#0B0F17"
              strokeWidth="1.5"
            />
          </g>
        )}
      </svg>
    </div>
  );
}
