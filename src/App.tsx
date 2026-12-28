import { useMemo, useState } from 'react';
import { ArrowUpDown, Download } from 'lucide-react';
import rawData from './data/optimizationData.json';
import { OptimizationData } from './types/optimization';
import { buildMt4SetContent, downloadTextFile, fmtErf, fmtInt, fmtMonth, fmtPf, fmtUsd } from './utils/format';
import { EquityChart } from './components/EquityChart';
import { MonthlyErfChart } from './components/MonthlyErfChart';
import { PlateauHeatmap } from './components/PlateauHeatmap';
import { LeaderboardView } from './components/LeaderboardView';
import { PresetView } from './components/PresetView';
import { SimulatorView } from './components/SimulatorView';

const data = rawData as unknown as OptimizationData;

type TabId = 'overview' | 'monthly' | 'leaderboard' | 'preset' | 'simulator';
type MonthSortKey = 'ym' | 'pnl' | 'max_dd' | 'erf' | 'trades' | 'baskets' | 'max_grid';

const FEATURED_PRESET_IDS = ['999002', '999001', '998001', '998002', '998003', '998004', '998005', '998006', '997001', '880004', '0'];

export default function App() {
  const [activeTab, setActiveTab] = useState<TabId>('overview');
  const [selectedPresetId, setSelectedPresetId] = useState<string>('999002');
  const [showBaselineOverlay, setShowBaselineOverlay] = useState<boolean>(false);
  const [monthSortKey, setMonthSortKey] = useState<MonthSortKey>('ym');
  const [monthSortDir, setMonthSortDir] = useState<'asc' | 'desc'>('asc');

  const activePreset =
    data.presets[selectedPresetId] ?? data.presets['998001'] ?? data.presets['997001'] ?? data.presets['995001'] ?? data.presets['880004'] ?? data.presets['80038'];
  const baselineM1 = data.presets['0'];
  const availablePresetIds = useMemo(() => new Set(Object.keys(data.presets)), []);
  const datasetMonthMap = useMemo(() => {
    const m = new Map<string, (typeof data.dataset.months)[number]>();
    data.dataset.months.forEach((dm) => m.set(dm.ym, dm));
    return m;
  }, []);

  const bottom5Set = useMemo(() => {
    const sorted = [...activePreset.months].sort((a, b) => a.erf - b.erf);
    return new Set(sorted.slice(0, 5).map((m) => m.ym));
  }, [activePreset]);

  const sortedMonths = useMemo(() => {
    const arr = [...activePreset.months];
    arr.sort((a, b) => {
      if (monthSortKey === 'ym') {
        return monthSortDir === 'asc' ? a.ym.localeCompare(b.ym) : b.ym.localeCompare(a.ym);
      }
      const diff = a[monthSortKey] - b[monthSortKey];
      return monthSortDir === 'asc' ? diff : -diff;
    });
    return arr;
  }, [activePreset, monthSortKey, monthSortDir]);

  const toggleMonthSort = (key: MonthSortKey) => {
    if (monthSortKey === key) {
      setMonthSortDir((d) => (d === 'asc' ? 'desc' : 'asc'));
    } else {
      setMonthSortKey(key);
      setMonthSortDir(key === 'ym' ? 'asc' : 'desc');
    }
  };

  const handleHeaderDownload = () => {
    const content = buildMt4SetContent(activePreset);
    const prefix = c.BETrigger !== undefined ? 'IS_Lime_EA_v2' : 'IS_Lime_EA';
    downloadTextFile(
      `${prefix}_XAUUSD_${activePreset.config.tf}_id${activePreset.config.id}.set`,
      content
    );
  };

  const handleSelectFromLeaderboard = (id: string) => {
    if (data.presets[id]) {
      setSelectedPresetId(id);
      setActiveTab('overview');
    }
  };

  const c = activePreset.config;
  const s = activePreset.summary;
  const bs = baselineM1.summary;

  return (
    <div className="min-h-screen bg-[#0B0F17] text-slate-100 flex flex-col">
      {/* Strict 3-zone Top Bar Contract */}
      <header className="sticky top-0 z-20 border-b border-slate-800 bg-[#0B0F17]/95 backdrop-blur">
        <div className="mx-auto flex max-w-[1440px] items-center justify-between gap-8 px-6 py-3.5">
          <button
            type="button"
            onClick={() => setActiveTab('overview')}
            className="text-base font-bold tracking-tight text-slate-100 whitespace-nowrap shrink-0 cursor-pointer font-[var(--font-display)]"
          >
            Lime XAUUSD Optimizer
          </button>

          <nav className="hidden md:flex items-center gap-6 text-sm font-medium">
            {(
              [
                ['overview', 'Overview'],
                ['monthly', 'Monthly ERF'],
                ['leaderboard', 'Leaderboard'],
                ['preset', 'Preset & Audit'],
                ['simulator', '50 WC-ERF Simulator'],
              ] as [TabId, string][]
            ).map(([id, label]) => (
              <button
                key={id}
                type="button"
                onClick={() => setActiveTab(id)}
                className={`whitespace-nowrap shrink-0 pb-0.5 transition-colors cursor-pointer border-b-2 ${
                  activeTab === id
                    ? 'border-amber-400 text-slate-100'
                    : 'border-transparent text-slate-400 hover:text-slate-200'
                }`}
              >
                {label}
              </button>
            ))}
          </nav>

          <button
            type="button"
            onClick={handleHeaderDownload}
            className="inline-flex items-center gap-1.5 rounded-md bg-amber-500 px-4 py-2 text-xs font-semibold text-slate-950 hover:bg-amber-400 transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            <Download className="h-3.5 w-3.5" />
            Download .set
          </button>
        </div>

        {/* Mobile navigation row */}
        <div className="flex md:hidden items-center gap-4 overflow-x-auto border-t border-slate-800/80 px-6 py-2 text-xs font-medium">
          {(
            [
              ['overview', 'Overview'],
              ['monthly', 'Monthly ERF'],
              ['leaderboard', 'Leaderboard'],
              ['preset', 'Preset & Audit'],
              ['simulator', '50 WC-ERF Simulator'],
            ] as [TabId, string][]
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              onClick={() => setActiveTab(id)}
              className={`whitespace-nowrap shrink-0 pb-0.5 cursor-pointer border-b-2 ${
                activeTab === id ? 'border-amber-400 text-slate-100' : 'border-transparent text-slate-400'
              }`}
            >
              {label}
            </button>
          ))}
        </div>
      </header>

      <main className="mx-auto w-full max-w-[1440px] flex-1 px-6 py-8 space-y-8">
        {/* Compact Workspace Summary & Preset Switcher */}
        <section className="flex flex-col lg:flex-row lg:items-end justify-between gap-6 border-b border-slate-800 pb-6">
          <div className="space-y-1.5 max-w-3xl">
            <div className="flex flex-wrap items-center gap-x-2.5 gap-y-1 text-xs text-slate-400 font-mono tabular-nums">
              <span>{data.dataset.broker} {data.dataset.symbol}</span>
              <span aria-hidden="true">·</span>
              <span>{fmtInt(data.dataset.totalTicks)} real ticks</span>
              <span aria-hidden="true">·</span>
              <span>{data.dataset.dateStart} to {data.dataset.dateEnd}</span>
              <span aria-hidden="true">·</span>
              <span>{fmtInt(data.dataset.totalRunsAcrossStages)} full C++ runs</span>
            </div>
            <h1 className="text-2xl sm:text-3xl font-semibold tracking-tight text-slate-100 [text-wrap:balance]">
              {activePreset.label}
            </h1>
            <p className="text-sm text-slate-400 font-mono tabular-nums">
              Chart {c.tf}
              <span className="mx-2 text-slate-600">·</span>
              SL {c.StopLoss} pts
              <span className="mx-2 text-slate-600">·</span>
              TP {c.TakeProfit} ($/lot)
              <span className="mx-2 text-slate-600">·</span>
              {c.AtrTP !== undefined && c.AtrTP > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  AtrTP {c.AtrTP.toFixed(2)}
                </>
              )}
              <span className="mx-2 text-slate-600">·</span>
              OP {c.OpenPoint} / OT {c.OpenTime}s
              <span className="mx-2 text-slate-600">·</span>
              Hours {c.TimeStart}–{c.TimeEnd}
              {c.BETrigger !== undefined && c.BETrigger > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  BE {c.BETrigger}/{c.BELock}
                </>
              )}
              {c.TrailStart !== undefined && c.TrailStart > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Trail {c.TrailStart}/{c.TrailDist}
                </>
              )}
              {c.Trail2Start !== undefined && c.Trail2Start > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Trail2 {c.Trail2Start}/{c.Trail2Dist}
                </>
              )}
              {c.Trail3Start !== undefined && c.Trail3Start > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Trail3 {c.Trail3Start}/{c.Trail3Dist}
                </>
              )}
              {c.SmoothTrail !== undefined && c.SmoothTrail > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Smooth
                </>
              )}
              {c.MfeKeepPct !== undefined && c.MfeKeepPct > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Keep {c.MfeKeepPct}%
                </>
              )}
              {c.TrendEMA !== undefined && c.TrendEMA > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  EMA {c.TrendEMA}
                </>
              )}
              {c.MaxSpread !== undefined && c.MaxSpread > 0 && c.MaxSpread < 50 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Spd {c.MaxSpread}
                </>
              )}
              {c.MinPrevBarATR !== undefined && c.MinPrevBarATR > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  ATR1≥{c.MinPrevBarATR.toFixed(2)}
                </>
              )}
              {c.MaxPrevBarATR !== undefined && c.MaxPrevBarATR > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  ATR1≤{c.MaxPrevBarATR.toFixed(2)}
                </>
              )}
              {c.MinBar1CLV !== undefined && c.MinBar1CLV > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  CLV1≥{c.MinBar1CLV}%
                </>
              )}
              {c.MaxDistATR !== undefined && c.MaxDistATR > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Dist≤{c.MaxDistATR.toFixed(2)}ATR
                </>
              )}
              {c.LateHour !== undefined && c.LateHour < 24 && c.LateMaxDistBps !== undefined && c.LateMaxDistBps > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Late{c.LateHour}h≤{c.LateMaxDistBps}bp
                </>
              )}
              {c.MinBarDelaySec !== undefined && c.MinBarDelaySec > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Delay {c.MinBarDelaySec}s
                </>
              )}
              {c.MaxOpenPoint !== undefined && c.MaxOpenPoint > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  MaxOP {c.MaxOpenPoint}
                </>
              )}
              {c.MonStartHr !== undefined && c.MonStartHr > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Mon≥{c.MonStartHr}h
                </>
              )}
              {c.FriCutoffHr !== undefined && c.FriCutoffHr < 24 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  FriCut {c.FriCutoffHr}h
                </>
              )}
              {c.PatternMask !== undefined && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Mask {c.PatternMask}
                </>
              )}
              {c.EnableEngulfing && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Engulf
                </>
              )}
              {c.H4TrendEMA !== undefined && c.H4TrendEMA > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  H4EMA {c.H4TrendEMA}
                </>
              )}
              {c.EnableSHK && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  SHK {c.SHKBars ?? 5}
                </>
              )}
              {c.EnableKeyRev && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  KeyRev
                </>
              )}
              {c.EnableH4RRG && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  H4RRG{c.D1TrendEMA ? `/D1(${c.D1TrendEMA})` : ''}
                </>
              )}
              {c.EnableM30SHK && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  M30SHK {c.M30SHKBars ?? 5} ({c.M30SHKTimeStart ?? 12}h+)
                </>
              )}
              {c.EnableBBReclaim && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  BB{c.BBPeriod ?? 20}/{c.BBStdDev ?? 2}
                </>
              )}
              {c.EnableSweep && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Sweep
                </>
              )}
              {c.EnablePinBar && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Pin {c.PinWickPct ?? 50}%
                </>
              )}
              {c.EnableM30_RGR && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  M30 {c.M30TimeStart ?? 12}h+
                </>
              )}
              {c.EnableH2_RRR && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  H2 {c.H2TimeStart ?? 0}h+
                </>
              )}
              {c.BarFlipExitPts !== undefined && c.BarFlipExitPts > 0 && (
                <>
                  <span className="mx-2 text-slate-600">·</span>
                  Flip {c.BarFlipExitPts}
                </>
              )}
              <span className="mx-2 text-slate-600">·</span>
              Lots {c.Lots.toFixed(2)}
            </p>
          </div>

          <div className="flex flex-wrap items-center gap-1 rounded-md bg-[#111827] p-1 border border-slate-800">
            {FEATURED_PRESET_IDS.map((pid) => {
              const p = data.presets[pid];
              if (!p) return null;
              const shortLabel =
                pid === '999002'
                  ? '#999002 v10.0 150+ ERF'
                  : pid === '999001'
                  ? '#999001 v9.0 50+ ERF'
                  : pid === '998001'
                  ? '#998001 v8.0 0-SL Flagship'
                  : pid === '998002'
                  ? '#998002 v8.0 0-SL MaxMed5'
                  : pid === '998003'
                  ? '#998003 v8.0 0-SL HiFreq'
                  : pid === '998004'
                  ? '#998004 v8.0 0-SL MaxPF'
                  : pid === '998005'
                  ? '#998005 v8.0 0-SL Mfe60'
                  : pid === '998006'
                  ? '#998006 v8.0 0-SL SHK8'
                  : pid === '997001'
                  ? '#997001 v7.0 0-SL'
                  : pid === '880004'
                  ? '#880004 v4.0 Base'
                  : 'Default M1';
              return (
                <button
                  key={pid}
                  type="button"
                  onClick={() => setSelectedPresetId(pid)}
                  className={`px-3 py-1.5 text-xs font-medium rounded transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                    selectedPresetId === pid
                      ? 'bg-amber-500 text-slate-950 font-semibold'
                      : 'text-slate-400 hover:text-slate-100'
                  }`}
                >
                  {shortLabel}
                </button>
              );
            })}
          </div>
        </section>

        {/* Full-Width 4-Column KPI Strip */}
        <section className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 border border-slate-800 bg-[#111827] divide-y sm:divide-y-0 sm:divide-x divide-slate-800">
          <div className="p-5">
            <div className="text-xs text-slate-400">Profitable Months</div>
            <div className="mt-1.5 font-mono tabular-nums text-3xl font-semibold text-slate-100">
              {s.win_months_all} / 24
            </div>
            <div className="mt-1.5 text-xs text-slate-400 font-mono tabular-nums">
              {s.win_months_full}/23 full months · Dec 2026 is 4d
            </div>
          </div>

          <div className="p-5">
            <div className="text-xs text-slate-400">med-50 / med-15 / med-5 WC-ERF</div>
            <div
              className={`mt-1.5 font-mono tabular-nums text-xl sm:text-2xl font-semibold ${
                (s.median24_wc_erf_all ?? s.median5_wc_erf_all) > 0 ? 'text-violet-300' : 'text-rose-400'
              }`}
            >
              {fmtErf(s.median24_wc_erf_all ?? s.avg_monthly_erf)}
              {s.median15_wc_erf_all !== undefined && (
                <span className="text-sky-300 text-lg"> / {fmtErf(s.median15_wc_erf_all)}</span>
              )}
              <span className="text-emerald-400 text-lg"> / {fmtErf(s.median5_wc_erf_all)}</span>
            </div>
            <div className="mt-1.5 text-xs text-slate-400 font-mono tabular-nums">
              Worst {fmtErf(s.worst_erf_all)} · med-12 {fmtErf(s.median12_wc_erf_all ?? s.median5_wc_erf_all)}
            </div>
          </div>

          <div className="p-5">
            <div className="text-xs text-slate-400">Net Profit (0.01 lot)</div>
            <div
              className={`mt-1.5 font-mono tabular-nums text-3xl font-semibold ${
                s.net_profit >= 0 ? 'text-emerald-400' : 'text-rose-400'
              }`}
            >
              {fmtUsd(s.net_profit, true)}
            </div>
            <div className="mt-1.5 text-xs text-slate-400 font-mono tabular-nums">
              Max DD {fmtUsd(s.max_dd)} · Total ERF {s.total_erf.toFixed(2)}
            </div>
          </div>

          <div className="p-5">
            <div className="text-xs text-slate-400">Profit Factor & Risk</div>
            <div className="mt-1.5 font-mono tabular-nums text-3xl font-semibold text-slate-100">
              {fmtPf(s.profit_factor)}
            </div>
            <div className="mt-1.5 text-xs text-slate-400 font-mono tabular-nums">
              {fmtInt(s.total_trades)} trades · {s.sl_baskets} SL · Max grid {s.max_grid}
              {s.total_baskets !== s.total_trades && (
                <span> · {fmtInt(s.total_baskets)} baskets</span>
              )}
            </div>
          </div>
        </section>

        {/* Active View Content */}
        {activeTab === 'overview' && (
          <div className="space-y-8">
            {/* Equity Curve & Drawdown */}
            <section className="border border-slate-800 bg-[#111827] p-6">
              <div className="mb-4 flex flex-wrap items-center justify-between gap-3">
                <div>
                  <h2 className="text-lg font-semibold text-slate-100">Equity Curve & Daily Drawdown</h2>
                  <p className="text-xs text-slate-400">
                    Tick-level mark-to-market equity including real ICTrading bid/ask spread and ${(c.comm_rt * 100).toFixed(2)}/lot round-turn commission.
                  </p>
                </div>
                {selectedPresetId !== '0' && (
                  <button
                    type="button"
                    onClick={() => setShowBaselineOverlay((v) => !v)}
                    className={`rounded-md border px-3 py-1.5 text-xs font-medium transition-colors cursor-pointer whitespace-nowrap shrink-0 ${
                      showBaselineOverlay
                        ? 'border-amber-500/60 bg-amber-500/10 text-amber-300'
                        : 'border-slate-700 bg-slate-900 text-slate-400 hover:text-slate-200'
                    }`}
                  >
                    {showBaselineOverlay ? 'Hide M1 Baseline' : 'Compare M1 Baseline'}
                  </button>
                )}
              </div>
              <EquityChart
                daily={activePreset.daily}
                baselineDaily={baselineM1.daily}
                showBaseline={showBaselineOverlay && selectedPresetId !== '0'}
                label={activePreset.label}
              />
            </section>

            {/* Monthly ERF Summary */}
            <section className="border border-slate-800 bg-[#111827] p-6">
              <div className="mb-4 flex flex-wrap items-center justify-between gap-3">
                <div>
                  <h2 className="text-lg font-semibold text-slate-100">Monthly Equity Recovery Factor (ERF = PnL / Max DD)</h2>
                  <p className="text-xs text-slate-400">
                    med-50 WC-ERF is the 50th-percentile ERF across all 24 months; med-15 and med-5 measure worst-tail stability.
                  </p>
                </div>
                <button
                  type="button"
                  onClick={() => setActiveTab('monthly')}
                  className="text-xs font-medium text-amber-400 hover:text-amber-300 underline-offset-2 hover:underline cursor-pointer whitespace-nowrap shrink-0"
                >
                  Open full 24-month ledger
                </button>
              </div>
              <MonthlyErfChart
                months={activePreset.months}
                med5WcErf={s.median5_wc_erf_all}
                med15WcErf={s.median15_wc_erf_all}
                med24WcErf={s.median24_wc_erf_all}
              />
            </section>

            {/* Baseline Comparison + Plateau */}
            <div className="grid grid-cols-1 lg:grid-cols-12 gap-8 items-start">
              <section className="lg:col-span-5 border border-slate-800 bg-[#111827] p-6">
                <h3 className="text-base font-semibold text-slate-100">Before vs After Default EA Inputs</h3>
                <p className="mt-1 text-xs text-slate-400">
                  Original defaults (M1 · SL 1000 · TP 20 · OP 40 · OT 1s · 2–23) vs selected preset on identical ticks.
                </p>
                <table className="mt-4 w-full text-xs border-collapse">
                  <thead className="border-b border-slate-800 text-slate-400">
                    <tr>
                      <th className="py-2 text-left font-medium">Metric</th>
                      <th className="py-2 text-right font-medium">Default M1</th>
                      <th className="py-2 text-right font-medium">Selected</th>
                    </tr>
                  </thead>
                  <tbody className="divide-y divide-slate-800/70 font-mono tabular-nums">
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Profitable Months</td>
                      <td className="py-2.5 text-right text-rose-400">{bs.win_months_all}/24</td>
                      <td className="py-2.5 text-right text-emerald-400 font-semibold">{s.win_months_all}/24</td>
                    </tr>
                    {s.median24_wc_erf_all !== undefined && (
                      <tr>
                        <td className="py-2.5 font-sans text-slate-300">median-50-wc-erf</td>
                        <td className="py-2.5 text-right text-rose-400">{fmtErf(bs.median24_wc_erf_all ?? -0.822)}</td>
                        <td className={`py-2.5 text-right font-semibold ${s.median24_wc_erf_all > 0 ? 'text-violet-300' : 'text-rose-400'}`}>
                          {fmtErf(s.median24_wc_erf_all)}
                        </td>
                      </tr>
                    )}
                    {s.median15_wc_erf_all !== undefined && (
                      <tr>
                        <td className="py-2.5 font-sans text-slate-300">median-15-wc-erf</td>
                        <td className="py-2.5 text-right text-rose-400">{fmtErf(bs.median15_wc_erf_all ?? -0.889)}</td>
                        <td className={`py-2.5 text-right font-semibold ${s.median15_wc_erf_all > 0 ? 'text-sky-300' : 'text-rose-400'}`}>
                          {fmtErf(s.median15_wc_erf_all)}
                        </td>
                      </tr>
                    )}
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">median-5-wc-erf</td>
                      <td className="py-2.5 text-right text-rose-400">{fmtErf(bs.median5_wc_erf_all)}</td>
                      <td className={`py-2.5 text-right font-semibold ${s.median5_wc_erf_all > 0 ? 'text-emerald-400' : 'text-rose-400'}`}>
                        {fmtErf(s.median5_wc_erf_all)}
                      </td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Worst Month ERF</td>
                      <td className="py-2.5 text-right text-rose-400">{fmtErf(bs.worst_erf_all)}</td>
                      <td className="py-2.5 text-right text-amber-300">{fmtErf(s.worst_erf_all)}</td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Net Profit</td>
                      <td className="py-2.5 text-right text-rose-400">{fmtUsd(bs.net_profit, true)}</td>
                      <td className={`py-2.5 text-right font-semibold ${s.net_profit >= 0 ? 'text-emerald-400' : 'text-rose-400'}`}>
                        {fmtUsd(s.net_profit, true)}
                      </td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Max Equity DD</td>
                      <td className="py-2.5 text-right text-slate-300">{fmtUsd(bs.max_dd)}</td>
                      <td className="py-2.5 text-right text-slate-200">{fmtUsd(s.max_dd)}</td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Profit Factor</td>
                      <td className="py-2.5 text-right text-rose-400">{fmtPf(bs.profit_factor)}</td>
                      <td className="py-2.5 text-right text-emerald-400 font-semibold">{fmtPf(s.profit_factor)}</td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Total Trades (24 mo)</td>
                      <td className="py-2.5 text-right text-slate-300">{fmtInt(bs.total_trades)}</td>
                      <td className="py-2.5 text-right text-slate-100 font-semibold">{fmtInt(s.total_trades)}</td>
                    </tr>
                    <tr>
                      <td className="py-2.5 font-sans text-slate-300">Stop-Out Baskets</td>
                      <td className="py-2.5 text-right text-rose-400">{bs.sl_baskets} / {fmtInt(bs.total_baskets)}</td>
                      <td className="py-2.5 text-right text-slate-200">{s.sl_baskets} / {fmtInt(s.total_baskets)}</td>
                    </tr>
                  </tbody>
                </table>
              </section>

              <section className="lg:col-span-7 border border-slate-800 bg-[#111827] p-6">
                <PlateauHeatmap
                  cells={data.plateau}
                  selectedOp={selectedPresetId === '30082' || selectedPresetId === '40012' || selectedPresetId === '40024' ? c.OpenPoint : -1}
                  selectedOt={selectedPresetId === '30082' ? c.OpenTime : selectedPresetId === '40012' ? 10800 : selectedPresetId === '40024' ? 14400 : -1}
                />
              </section>
            </div>
          </div>
        )}

        {activeTab === 'monthly' && (
          <div className="space-y-8">
            <section className="border border-slate-800 bg-[#111827] p-6">
              <MonthlyErfChart
                months={activePreset.months}
                med5WcErf={s.median5_wc_erf_all}
                med15WcErf={s.median15_wc_erf_all}
                med24WcErf={s.median24_wc_erf_all}
              />
            </section>

            <section>
              <div className="overflow-x-auto border border-slate-800 bg-[#111827]">
                <table className="w-full text-xs border-collapse min-w-[920px]">
                  <thead className="border-b border-slate-800 bg-[#0E1420] text-slate-400">
                    <tr>
                      <th className="py-2.5 px-4 text-left font-medium">
                        <button type="button" onClick={() => toggleMonthSort('ym')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Month <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">Ticks / Days</th>
                      <th className="py-2.5 px-3 text-right font-medium">Avg Spread</th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('pnl')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Equity PnL <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('max_dd')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Max DD <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('erf')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          ERF <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('trades')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Trades <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('baskets')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Baskets (W) <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-3 text-right font-medium">
                        <button type="button" onClick={() => toggleMonthSort('max_grid')} className="inline-flex items-center gap-1 cursor-pointer hover:text-slate-200">
                          Max Grid <ArrowUpDown className="h-3 w-3" />
                        </button>
                      </th>
                      <th className="py-2.5 px-4 text-right font-medium">End Equity</th>
                      <th className="py-2.5 px-4 text-left font-medium">Note</th>
                    </tr>
                  </thead>
                  <tbody className="divide-y divide-slate-800/70 font-mono tabular-nums">
                    {sortedMonths.map((m) => {
                      const dm = datasetMonthMap.get(m.ym);
                      const isB5 = bottom5Set.has(m.ym);
                      const isPartial = m.ym === data.dataset.partialMonth;
                      return (
                        <tr key={m.ym} className={m.pnl < 0 ? 'bg-rose-500/5 hover:bg-rose-500/10' : 'hover:bg-slate-800/40'}>
                          <td className="py-2.5 px-4 font-sans text-slate-200 font-medium whitespace-nowrap">
                            {fmtMonth(m.ym)}
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-400">
                            {dm ? `${(dm.ticks / 1e6).toFixed(2)}M · ${dm.days}d` : '—'}
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-400">
                            {dm ? `$${dm.avg_spread.toFixed(3)}` : '—'}
                          </td>
                          <td className={`py-2.5 px-3 text-right font-medium ${m.pnl >= 0 ? 'text-emerald-400' : 'text-rose-400'}`}>
                            {fmtUsd(m.pnl, true)}
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-300">{fmtUsd(m.max_dd)}</td>
                          <td className={`py-2.5 px-3 text-right font-semibold ${m.pnl < 0 ? 'text-rose-400' : isB5 ? 'text-amber-300' : 'text-emerald-400'}`}>
                            {fmtErf(m.erf)}
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-100 font-medium">
                            {fmtInt(m.trades)}
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-300">
                            {m.baskets} ({m.wins})
                          </td>
                          <td className="py-2.5 px-3 text-right text-slate-400">{m.max_grid}</td>
                          <td className="py-2.5 px-4 text-right text-slate-200">{fmtUsd(m.end_eq)}</td>
                          <td className="py-2.5 px-4 font-sans text-xs text-slate-400 whitespace-nowrap">
                            {m.pnl < 0 ? 'Loss · Bottom-5' : isB5 ? 'Bottom-5' : ''}
                            {isPartial ? (isB5 || m.pnl < 0 ? ' · Partial 4d' : 'Partial 4d') : ''}
                          </td>
                        </tr>
                      );
                    })}
                  </tbody>
                  <tfoot className="border-t border-slate-700 bg-[#0E1420] font-mono tabular-nums text-slate-200">
                    <tr>
                      <td className="py-2.5 px-4 font-sans font-semibold">Total / Overall</td>
                      <td className="py-2.5 px-3 text-right text-slate-400">
                        {(data.dataset.totalTicks / 1e6).toFixed(1)}M · {activePreset.months.length} mo
                      </td>
                      <td className="py-2.5 px-3 text-right text-slate-500">—</td>
                      <td className={`py-2.5 px-3 text-right font-semibold ${s.net_profit >= 0 ? 'text-emerald-400' : 'text-rose-400'}`}>
                        {fmtUsd(s.net_profit, true)}
                      </td>
                      <td className="py-2.5 px-3 text-right">{fmtUsd(s.max_dd)}</td>
                      <td className="py-2.5 px-3 text-right text-amber-300 font-semibold">{s.total_erf.toFixed(2)}</td>
                      <td className="py-2.5 px-3 text-right font-semibold text-slate-100">{fmtInt(s.total_trades)}</td>
                      <td className="py-2.5 px-3 text-right">
                        {fmtInt(s.total_baskets)} ({fmtInt(activePreset.months.reduce((acc, m) => acc + m.wins, 0))})
                      </td>
                      <td className="py-2.5 px-3 text-right">{s.max_grid}</td>
                      <td className="py-2.5 px-4 text-right font-semibold">
                        {fmtUsd(activePreset.months[activePreset.months.length - 1]?.end_eq ?? 0)}
                      </td>
                      <td className="py-2.5 px-4 font-sans text-xs text-slate-400 whitespace-nowrap">
                        Avg {(s.total_trades / Math.max(1, activePreset.months.length)).toFixed(1)} trd/mo
                      </td>
                    </tr>
                  </tfoot>
                </table>
              </div>
            </section>
          </div>
        )}

        {activeTab === 'leaderboard' && (
          <LeaderboardView
            rows={data.leaderboard}
            stages={data.stages}
            presets={data.presets}
            availablePresetIds={availablePresetIds}
            activePresetId={selectedPresetId}
            onSelectPreset={handleSelectFromLeaderboard}
          />
        )}

        {activeTab === 'preset' && (
          <PresetView
            preset={activePreset}
            allPresets={data.presets}
            crossCheck={data.crossCheck}
            dataRepairNote={data.dataset.dataRepairNote}
          />
        )}

        {activeTab === 'simulator' && (
          <SimulatorView preset={activePreset} />
        )}
      </main>

      <footer className="border-t border-slate-800/80 py-5 px-6 text-xs text-slate-500">
        <div className="mx-auto flex max-w-[1440px] flex-wrap items-center justify-between gap-3">
          <span>Historical tick backtest on ICTrading XAUUSD (2025–2026). Past performance does not guarantee future results.</span>
          <div className="flex flex-wrap items-center gap-4">
            <a
              href="/presets/IS_Lime_EA_v10_150ERF.mq4"
              download="IS_Lime_EA_v10_150ERF.mq4"
              className="text-amber-400 hover:text-amber-300 font-medium transition-colors"
            >
              IS_Lime_EA_v10_150ERF.mq4
            </a>
            <a
              href="/presets/IS_Lime_EA_v10_150ERF.mq5"
              download="IS_Lime_EA_v10_150ERF.mq5"
              className="text-amber-400 hover:text-amber-300 font-medium transition-colors"
            >
              IS_Lime_EA_v10_150ERF.mq5
            </a>
            <a
              href="/presets/IS_Lime_v10_150ERF_999002.set"
              download="IS_Lime_v10_150ERF_999002.set"
              className="text-amber-400 hover:text-amber-300 font-medium transition-colors"
            >
              v10_150ERF_999002.set
            </a>
          </div>
        </div>
      </footer>
    </div>
  );
}
