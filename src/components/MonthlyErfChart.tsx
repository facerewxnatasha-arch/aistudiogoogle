import { useMemo, useState } from 'react';
import { MonthResult } from '../types/optimization';
import { fmtErf, fmtMonth, fmtUsd } from '../utils/format';

interface MonthlyErfChartProps {
  months: MonthResult[];
  med5WcErf: number;
  med15WcErf?: number;
  med24WcErf?: number;
}

export function MonthlyErfChart({ months, med5WcErf, med15WcErf, med24WcErf }: MonthlyErfChartProps) {
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);

  const width = 920;
  const height = 270;
  const pad = { top: 24, right: 20, bottom: 48, left: 56 };
  const plotW = width - pad.left - pad.right;
  const plotH = height - pad.top - pad.bottom;

  const { minVal, maxVal, bottom5Set, yOf, zeroY } = useMemo(() => {
    const sorted = [...months].sort((a, b) => a.erf - b.erf);
    const b5 = new Set(sorted.slice(0, 5).map((m) => m.ym));
    const vals = months.map((m) => m.erf);
    const lo = Math.min(-0.8, ...vals, med5WcErf) - 0.15;
    const hi = Math.max(1.5, ...vals, med5WcErf, med24WcErf ?? 0) + 0.18;
    const yFn = (v: number) => pad.top + ((hi - v) / (hi - lo)) * plotH;
    return {
      minVal: lo,
      maxVal: hi,
      bottom5Set: b5,
      yOf: yFn,
      zeroY: yFn(0),
    };
  }, [months, med5WcErf, med24WcErf, plotH]);

  const step = plotW / months.length;
  const barW = Math.max(12, step * 0.68);
  const med5Y = yOf(med5WcErf);
  const med15Y = med15WcErf !== undefined ? yOf(med15WcErf) : null;
  const med24Y = med24WcErf !== undefined ? yOf(med24WcErf) : null;
  const yTicks = useMemo(() => {
    const range = maxVal - minVal;
    const inc = range > 4 ? 1.0 : 0.5;
    const ticks: number[] = [];
    const start = Math.ceil(minVal / inc) * inc;
    for (let v = start; v <= maxVal; v += inc) {
      ticks.push(Number(v.toFixed(2)));
    }
    return ticks;
  }, [minVal, maxVal]);

  const hovered = hoverIdx !== null ? months[hoverIdx] : null;

  return (
    <div className="select-none">
      <div className="mb-2 flex flex-wrap items-center justify-between gap-2 text-xs text-slate-400">
        <div className="flex flex-wrap items-center gap-4">
          <span className="flex items-center gap-2">
            <span className="inline-block h-2.5 w-2.5 bg-emerald-500" />
            Positive month
          </span>
          <span className="flex items-center gap-2">
            <span className="inline-block h-2.5 w-2.5 bg-amber-400" />
            Bottom-5 positive
          </span>
          <span className="flex items-center gap-2">
            <span className="inline-block h-2.5 w-2.5 bg-rose-500" />
            Negative month
          </span>
          <span className="flex items-center gap-2 font-mono tabular-nums text-amber-300">
            <span className="inline-block h-0.5 w-4 border-t border-dashed border-amber-400" />
            med-5 {fmtErf(med5WcErf)}
          </span>
          {med15WcErf !== undefined && (
            <span className="flex items-center gap-2 font-mono tabular-nums text-sky-300">
              <span className="inline-block h-0.5 w-4 border-t border-dashed border-sky-400" />
              med-15 {fmtErf(med15WcErf)}
            </span>
          )}
          {med24WcErf !== undefined && (
            <span className="flex items-center gap-2 font-mono tabular-nums text-violet-300">
              <span className="inline-block h-0.5 w-4 border-t border-dashed border-violet-400" />
              med-50 {fmtErf(med24WcErf)}
            </span>
          )}
        </div>
        {hovered ? (
          <div className="flex items-center gap-3 font-mono tabular-nums text-xs">
            <span className="text-slate-200">{fmtMonth(hovered.ym)}</span>
            <span className={hovered.pnl >= 0 ? 'text-emerald-400' : 'text-rose-400'}>
              {fmtUsd(hovered.pnl, true)}
            </span>
            <span className="text-slate-400">DD {fmtUsd(hovered.max_dd)}</span>
            <span className="text-slate-200">{hovered.trades} trd</span>
            <span className={hovered.erf >= 0 ? 'text-amber-300' : 'text-rose-400'}>
              ERF {fmtErf(hovered.erf)}
            </span>
          </div>
        ) : (
          <span className="text-slate-500">Hover any month bar for PnL, drawdown, trades, and ERF</span>
        )}
      </div>

      <svg
        viewBox={`0 0 ${width} ${height}`}
        className="w-full h-auto block"
        onMouseLeave={() => setHoverIdx(null)}
        role="img"
        aria-label="Monthly equity recovery factor bar chart"
      >
        {/* Horizontal gridlines */}
        {yTicks.map((t) => (
          <g key={t}>
            <line
              x1={pad.left}
              x2={pad.left + plotW}
              y1={yOf(t)}
              y2={yOf(t)}
              stroke={t === 0 ? '#475569' : '#1E293B'}
              strokeWidth={t === 0 ? 1.25 : 1}
            />
            <text
              x={pad.left - 8}
              y={yOf(t) + 3.5}
              textAnchor="end"
              className="fill-slate-500 text-[10px] font-mono tabular-nums"
            >
              {t.toFixed(1)}
            </text>
          </g>
        ))}

        {/* Bars */}
        {months.map((m, i) => {
          const x = pad.left + i * step + (step - barW) / 2;
          const yVal = yOf(m.erf);
          const top = Math.min(zeroY, yVal);
          const barH = Math.max(2, Math.abs(yVal - zeroY));
          const isBottom5 = bottom5Set.has(m.ym);
          const fill = m.pnl < 0 ? '#EF4444' : isBottom5 ? '#F59E0B' : '#10B981';
          const isHover = hoverIdx === i;

          return (
            <g
              key={m.ym}
              onMouseEnter={() => setHoverIdx(i)}
              className="cursor-pointer"
            >
              <rect
                x={pad.left + i * step}
                y={pad.top}
                width={step}
                height={plotH}
                fill={isHover ? 'rgba(148, 163, 184, 0.08)' : 'transparent'}
              />
              <rect
                x={x}
                y={top}
                width={barW}
                height={barH}
                rx="2"
                fill={fill}
                opacity={hoverIdx === null || isHover ? 0.92 : 0.45}
              />
              <text
                x={x + barW / 2}
                y={height - 26}
                textAnchor="middle"
                className="fill-slate-400 text-[9.5px] font-mono tabular-nums"
              >
                {m.ym.slice(2, 4)}/{m.ym.slice(4, 6)}
              </text>
              {m.ym === '202612' && (
                <text
                  x={x + barW / 2}
                  y={height - 13}
                  textAnchor="middle"
                  className="fill-slate-500 text-[8.5px]"
                >
                  4d
                </text>
              )}
            </g>
          );
        })}

        {/* Median-5 WC-ERF dashed reference line */}
        <line
          x1={pad.left}
          x2={pad.left + plotW}
          y1={med5Y}
          y2={med5Y}
          stroke="#FBBF24"
          strokeWidth="1.5"
          strokeDasharray="6 4"
        />
        <text
          x={pad.left + plotW - 4}
          y={med5Y - 6}
          textAnchor="end"
          className="fill-amber-300 text-[10px] font-mono tabular-nums"
        >
          med-5: {fmtErf(med5WcErf)}
        </text>
        {med15WcErf !== undefined && med15Y !== null && (
          <>
            <line
              x1={pad.left}
              x2={pad.left + plotW}
              y1={med15Y}
              y2={med15Y}
              stroke="#38BDF8"
              strokeWidth="1.5"
              strokeDasharray="4 4"
            />
            <text
              x={pad.left + 4}
              y={med15Y - 6}
              textAnchor="start"
              className="fill-sky-300 text-[10px] font-mono tabular-nums"
            >
              med-15: {fmtErf(med15WcErf)}
            </text>
          </>
        )}
        {med24WcErf !== undefined && med24Y !== null && (
          <>
            <line
              x1={pad.left}
              x2={pad.left + plotW}
              y1={med24Y}
              y2={med24Y}
              stroke="#A78BFA"
              strokeWidth="1.5"
              strokeDasharray="5 3"
            />
            <text
              x={pad.left + plotW / 2}
              y={med24Y - 6}
              textAnchor="middle"
              className="fill-violet-300 text-[10px] font-mono tabular-nums"
            >
              med-50: {fmtErf(med24WcErf)}
            </text>
          </>
        )}
      </svg>
    </div>
  );
}
