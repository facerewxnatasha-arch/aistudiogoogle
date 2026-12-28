import { useMemo, useState } from 'react';
import { ArrowUpDown, Search } from 'lucide-react';
import { LeaderboardRow, PresetDetail, StageSummary } from '../types/optimization';
import { fmtErf, fmtInt, fmtPf, fmtUsd } from '../utils/format';

interface LeaderboardViewProps {
  rows: LeaderboardRow[];
  stages: StageSummary[];
  presets?: Record<string, PresetDetail>;
  availablePresetIds: Set<string>;
  activePresetId: string;
  onSelectPreset: (id: string) => void;
}

type SortKey = 'winAll' | 'trades' | 'med24WcErf' | 'med15WcErf' | 'med5WcErf' | 'worstErf' | 'netProfit' | 'maxDd' | 'totalErf' | 'pf' | 'maxGrid';

export function LeaderboardView({
  rows,
  stages,
  presets,
  availablePresetIds,
  activePresetId,
  onSelectPreset,
}: LeaderboardViewProps) {
  const [tfFilter, setTfFilter] = useState<string>('ALL');
  const [minWins, setMinWins] = useState<number>(20);
  const [search, setSearch] = useState<string>('');
  const [sortKey, setSortKey] = useState<SortKey>('winAll');
  const [sortDir, setSortDir] = useState<'asc' | 'desc'>('desc');

  const toggleSort = (key: SortKey) => {
    if (sortKey === key) {
      setSortDir((d) => (d === 'desc' ? 'asc' : 'desc'));
    } else {
      setSortKey(key);
      setSortDir(key === 'maxDd' || key === 'maxGrid' ? 'asc' : 'desc');
    }
  };

  const filtered = useMemo(() => {
    const q = search.trim().toLowerCase();
    return rows
      .filter((r) => (tfFilter === 'ALL' ? true : r.tf === tfFilter))
      .filter((r) => r.winAll >= minWins)
      .filter((r) => {
        if (!q) return true;
        return (
          r.id.toLowerCase().includes(q) ||
          r.tf.toLowerCase().includes(q) ||
          `${r.timeStart}-${r.timeEnd}`.includes(q) ||
          String(r.sl).includes(q) ||
          String(r.tp).includes(q)
        );
      })
      .sort((a, b) => {
        const av =
          sortKey === 'trades'
            ? (presets?.[a.id]?.summary.total_trades ?? a.baskets)
            : sortKey === 'med24WcErf'
            ? (a.med24WcErf ?? -999)
            : sortKey === 'med15WcErf'
            ? (a.med15WcErf ?? -999)
            : a[sortKey];
        const bv =
          sortKey === 'trades'
            ? (presets?.[b.id]?.summary.total_trades ?? b.baskets)
            : sortKey === 'med24WcErf'
            ? (b.med24WcErf ?? -999)
            : sortKey === 'med15WcErf'
            ? (b.med15WcErf ?? -999)
            : b[sortKey];
        const diff = av - bv;
        if (Math.abs(diff) > 1e-6) return sortDir === 'desc' ? -diff : diff;
        if ((b.med24WcErf ?? -999) !== (a.med24WcErf ?? -999)) return (b.med24WcErf ?? -999) - (a.med24WcErf ?? -999);
        if (b.med5WcErf !== a.med5WcErf) return b.med5WcErf - a.med5WcErf;
        return b.totalErf - a.totalErf;
      });
  }, [rows, tfFilter, minWins, search, sortKey, sortDir]);

  const timeframes = ['ALL', 'M1', 'M5', 'M15', 'M30', 'H1', 'H4'];

  return (
    <div className="space-y-8">
      {/* Stage Progression */}
      <section className="border-b border-slate-800 pb-6">
        <div className="mb-4 flex flex-wrap items-baseline justify-between gap-2">
          <h2 className="text-lg font-semibold text-slate-100">Optimization Progression</h2>
          <span className="text-xs text-slate-400">
            All runs evaluated on raw ICTrading XAUUSD ticks with $7.00/lot round-turn commission
          </span>
        </div>
        <div className="grid grid-cols-2 sm:grid-cols-4 lg:grid-cols-8 gap-3">
          {stages.map((st) => (
            <div key={st.stage} className="border border-slate-800 bg-[#111827] px-3 py-3">
              <div className="text-[11px] text-slate-400 truncate">{st.stage}</div>
              <div className="mt-1 font-mono tabular-nums text-sm font-semibold text-slate-100">
                {st.bestWinMonths}/24 mo
              </div>
              <div className="mt-0.5 font-mono tabular-nums text-[11px] text-amber-300">
                med5 {fmtErf(st.bestMed5Erf)}
              </div>
              <div className="mt-0.5 font-mono tabular-nums text-[11px] text-slate-500">
                {fmtInt(st.configs)} runs
              </div>
            </div>
          ))}
        </div>
      </section>

      {/* Filter Toolbar */}
      <section>
        <div className="mb-4 flex flex-wrap items-center justify-between gap-3">
          <div className="flex flex-wrap items-center gap-3">
            <div className="flex items-center gap-1 rounded-md bg-[#111827] p-1 border border-slate-800">
              {timeframes.map((tf) => (
                <button
                  key={tf}
                  type="button"
                  onClick={() => setTfFilter(tf)}
                  className={`px-2.5 py-1 text-xs font-medium rounded transition-colors whitespace-nowrap shrink-0 cursor-pointer ${
                    tfFilter === tf
                      ? 'bg-amber-500 text-slate-950'
                      : 'text-slate-400 hover:text-slate-100'
                  }`}
                >
                  {tf === 'ALL' ? 'All TF' : tf}
                </button>
              ))}
            </div>

            <label className="flex items-center gap-2 text-xs text-slate-400">
              <span className="whitespace-nowrap">Min win mo:</span>
              <input
                type="range"
                min={0}
                max={24}
                value={minWins}
                onChange={(e) => setMinWins(Number(e.target.value))}
                className="w-24 accent-amber-500"
              />
              <span className="font-mono tabular-nums text-slate-200 w-7">{minWins}</span>
            </label>
          </div>

          <div className="relative">
            <Search className="pointer-events-none absolute left-2.5 top-1/2 h-3.5 w-3.5 -translate-y-1/2 text-slate-500" />
            <input
              type="text"
              value={search}
              onChange={(e) => setSearch(e.target.value)}
              placeholder="Filter ID, SL, TP, hour..."
              className="w-56 rounded-md border border-slate-800 bg-[#111827] py-1.5 pl-8 pr-3 text-xs text-slate-100 placeholder:text-slate-500 focus:border-amber-500 focus:outline-none"
            />
          </div>
        </div>

        {/* High-Density Leaderboard Table */}
        <div className="overflow-x-auto border border-slate-800 bg-[#111827]">
          <table className="w-full text-xs border-collapse min-w-[980px]">
            <thead className="border-b border-slate-800 bg-[#0E1420] text-slate-400">
              <tr>
                <th className="py-2.5 px-3 text-left font-medium">ID / TF</th>
                <th className="py-2.5 px-2 text-right font-medium">SL</th>
                <th className="py-2.5 px-2 text-right font-medium">TP</th>
                <th className="py-2.5 px-2 text-right font-medium">OP / OT</th>
                <th className="py-2.5 px-2 text-center font-medium">Hours</th>
                <SortTh label="Win Mo" active={sortKey === 'winAll'} onClick={() => toggleSort('winAll')} />
                <SortTh label="Trades" active={sortKey === 'trades'} onClick={() => toggleSort('trades')} />
                <SortTh label="med-50 ERF" active={sortKey === 'med24WcErf'} onClick={() => toggleSort('med24WcErf')} />
                <SortTh label="med-15 ERF" active={sortKey === 'med15WcErf'} onClick={() => toggleSort('med15WcErf')} />
                <SortTh label="med-5 ERF" active={sortKey === 'med5WcErf'} onClick={() => toggleSort('med5WcErf')} />
                <SortTh label="Worst ERF" active={sortKey === 'worstErf'} onClick={() => toggleSort('worstErf')} />
                <SortTh label="Net Profit" active={sortKey === 'netProfit'} onClick={() => toggleSort('netProfit')} />
                <SortTh label="Max DD" active={sortKey === 'maxDd'} onClick={() => toggleSort('maxDd')} />
                <SortTh label="Tot ERF" active={sortKey === 'totalErf'} onClick={() => toggleSort('totalErf')} />
                <SortTh label="PF" active={sortKey === 'pf'} onClick={() => toggleSort('pf')} />
                <SortTh label="Grid" active={sortKey === 'maxGrid'} onClick={() => toggleSort('maxGrid')} />
                <th className="py-2.5 px-3 text-right font-medium">Inspect</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-800/70">
              {filtered.map((r) => {
                const canInspect = availablePresetIds.has(r.id);
                const isSelected = r.id === activePresetId;
                return (
                  <tr
                    key={`${r.id}-${r.tf}-${r.sl}-${r.tp}-${r.openPoint}-${r.openTime}-${r.timeStart}-${r.timeEnd}`}
                    className={`transition-colors ${
                      isSelected ? 'bg-amber-500/10' : 'hover:bg-slate-800/40'
                    }`}
                  >
                    <td className="py-2.5 px-3 font-mono tabular-nums whitespace-nowrap">
                      <span className="text-slate-100 font-medium">#{r.id}</span>
                      <span className="mx-1.5 text-slate-600">·</span>
                      <span className="text-slate-300">{r.tf}</span>
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-300">{r.sl}</td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-300">{r.tp}</td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-400">
                      {r.openPoint} / {r.openTime}s
                    </td>
                    <td className="py-2.5 px-2 text-center font-mono tabular-nums text-slate-400">
                      {r.timeStart}–{r.timeEnd}
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-100 font-medium">
                      {r.winAll}/24
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-200">
                      {fmtInt(presets?.[r.id]?.summary.total_trades ?? r.baskets)}
                    </td>
                    <td
                      className={`py-2.5 px-2 text-right font-mono tabular-nums font-medium ${
                        r.med24WcErf === null || r.med24WcErf === undefined
                          ? 'text-slate-600'
                          : r.med24WcErf > 0
                          ? 'text-violet-300'
                          : 'text-rose-400'
                      }`}
                    >
                      {r.med24WcErf === null || r.med24WcErf === undefined ? '—' : fmtErf(r.med24WcErf)}
                    </td>
                    <td
                      className={`py-2.5 px-2 text-right font-mono tabular-nums font-medium ${
                        r.med15WcErf === null || r.med15WcErf === undefined
                          ? 'text-slate-600'
                          : r.med15WcErf > 0
                          ? 'text-sky-300'
                          : 'text-rose-400'
                      }`}
                    >
                      {r.med15WcErf === null || r.med15WcErf === undefined ? '—' : fmtErf(r.med15WcErf)}
                    </td>
                    <td
                      className={`py-2.5 px-2 text-right font-mono tabular-nums font-medium ${
                        r.med5WcErf > 0 ? 'text-emerald-400' : 'text-rose-400'
                      }`}
                    >
                      {fmtErf(r.med5WcErf)}
                    </td>
                    <td
                      className={`py-2.5 px-2 text-right font-mono tabular-nums ${
                        r.worstErf >= 0 ? 'text-emerald-400' : 'text-rose-400'
                      }`}
                    >
                      {fmtErf(r.worstErf)}
                    </td>
                    <td
                      className={`py-2.5 px-2 text-right font-mono tabular-nums ${
                        r.netProfit >= 0 ? 'text-emerald-400' : 'text-rose-400'
                      }`}
                    >
                      {fmtUsd(r.netProfit, true)}
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-300">
                      {fmtUsd(r.maxDd)}
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-200">
                      {r.totalErf.toFixed(2)}
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-200">
                      {fmtPf(r.pf)}
                    </td>
                    <td className="py-2.5 px-2 text-right font-mono tabular-nums text-slate-400">
                      {r.maxGrid}
                    </td>
                    <td className="py-2.5 px-3 text-right whitespace-nowrap">
                      {canInspect ? (
                        <button
                          type="button"
                          onClick={() => onSelectPreset(r.id)}
                          className={`text-xs font-medium transition-colors cursor-pointer ${
                            isSelected ? 'text-amber-300' : 'text-amber-400 hover:text-amber-300 underline-offset-2 hover:underline'
                          }`}
                        >
                          {isSelected ? 'Active' : 'View'}
                        </button>
                      ) : (
                        <span className="text-slate-600">{r.stage.replace('Stage ', 'S')}</span>
                      )}
                    </td>
                  </tr>
                );
              })}
              {filtered.length === 0 && (
                <tr>
                  <td colSpan={17} className="py-8 text-center text-slate-500">
                    No configurations match the current filter criteria. Lower minimum winning months or clear search.
                  </td>
                </tr>
              )}
            </tbody>
          </table>
        </div>
        <p className="mt-2 text-xs text-slate-500">
          Showing {filtered.length} of {rows.length} top deduplicated candidates across v1–v8 optimization stages.
        </p>
      </section>
    </div>
  );
}

function SortTh({ label, active, onClick }: { label: string; active: boolean; onClick: () => void }) {
  return (
    <th className="py-2.5 px-2 text-right font-medium whitespace-nowrap">
      <button
        type="button"
        onClick={onClick}
        className={`inline-flex items-center gap-1 cursor-pointer transition-colors ${
          active ? 'text-amber-400' : 'text-slate-400 hover:text-slate-200'
        }`}
      >
        <span>{label}</span>
        <ArrowUpDown className="h-3 w-3" />
      </button>
    </th>
  );
}
