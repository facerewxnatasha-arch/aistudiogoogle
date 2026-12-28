import { useMemo, useState } from 'react';
import { Check, Copy, Download } from 'lucide-react';
import { CrossCheckEntry, PresetDetail } from '../types/optimization';
import { buildMt4SetContent, downloadTextFile, fmtErf, fmtInt, fmtPf, fmtUsd } from '../utils/format';

interface PresetViewProps {
  preset: PresetDetail;
  allPresets: Record<string, PresetDetail>;
  crossCheck: Record<string, CrossCheckEntry>;
  dataRepairNote: string;
}

export function PresetView({ preset, allPresets, crossCheck, dataRepairNote }: PresetViewProps) {
  const [lotSize, setLotSize] = useState<number>(0.01);
  const [copied, setCopied] = useState(false);

  const setText = useMemo(() => buildMt4SetContent(preset, lotSize), [preset, lotSize]);
  const scale = lotSize / preset.config.Lots;
  const scaledNet = preset.summary.net_profit * scale;
  const scaledDd = preset.summary.max_dd * scale;
  const suggestedDeposit = Math.max(500, Math.ceil((scaledDd * 5) / 500) * 500);

  const handleCopy = async () => {
    try {
      await navigator.clipboard.writeText(setText);
      setCopied(true);
      setTimeout(() => setCopied(false), 1800);
    } catch {
      setCopied(false);
    }
  };

  const handleDownload = () => {
    const prefix = preset.config.BETrigger !== undefined ? 'IS_Lime_EA_v2' : 'IS_Lime_EA';
    downloadTextFile(
      `${prefix}_XAUUSD_${preset.config.tf}_id${preset.config.id}_${lotSize.toFixed(2)}lot.set`,
      setText
    );
  };

  const pid = preset.config.id;
  const commProfile =
    pid === 999002 || pid === 99900200 || pid === 99900210 || pid === 99900214
      ? { title: '#999002 · v10.0 150+ WC-ERF Walk-Forward (24/24)', ids: ['99900200', '999002', '99900210', '99900214'] }
      : pid === 999001 || pid === 99900100 || pid === 99900110 || pid === 99900114
      ? { title: '#999001 · v9.0 50+ WC-ERF Target (24/24)', ids: ['99900100', '999001', '99900110', '99900114'] }
      : pid === 998001 || pid === 99800100 || pid === 99800110 || pid === 99800114
      ? { title: '#998001 · v8.0 Zero-SL Flagship (24/24)', ids: ['99800100', '998001', '99800110', '99800114'] }
      : pid === 998002 || pid === 99800200 || pid === 99800210 || pid === 99800214
      ? { title: '#998002 · v8.0 Zero-SL MaxMed5 (24/24)', ids: ['99800200', '998002', '99800210', '99800214'] }
      : pid === 998003 || pid === 99800300 || pid === 99800310 || pid === 99800314
      ? { title: '#998003 · v8.0 Zero-SL HiFreq (24/24)', ids: ['99800300', '998003', '99800310', '99800314'] }
      : pid === 998004 || pid === 99800400 || pid === 99800410 || pid === 99800414
      ? { title: '#998004 · v8.0 Zero-SL MaxPF (24/24)', ids: ['99800400', '998004', '99800410', '99800414'] }
      : pid === 998005 || pid === 99800500 || pid === 99800510 || pid === 99800514
      ? { title: '#998005 · v8.0 Zero-SL Mfe60 (24/24)', ids: ['99800500', '998005', '99800510', '99800514'] }
      : pid === 998006 || pid === 99800600 || pid === 99800610 || pid === 99800614
      ? { title: '#998006 · v8.0 Zero-SL SHK8 (24/24)', ids: ['99800600', '998006', '99800610', '99800614'] }
      : pid === 997001 || pid === 99700100 || pid === 99700110 || pid === 99700114
      ? { title: '#997001 · v7.0 Zero-SL Flagship (24/24)', ids: ['99700100', '997001', '99700110', '99700114'] }
      : pid === 997002 || pid === 99700200 || pid === 99700210 || pid === 99700214
      ? { title: '#997002 · v7.0 Zero-SL MaxMed5 (24/24)', ids: ['99700200', '997002', '99700210', '99700214'] }
      : pid === 997003 || pid === 99700300 || pid === 99700310 || pid === 99700314
      ? { title: '#997003 · v7.0 Zero-SL PureH1 (24/24)', ids: ['99700300', '997003', '99700310', '99700314'] }
      : pid === 997004 || pid === 99700400 || pid === 99700410 || pid === 99700414
      ? { title: '#997004 · v7.0 Zero-SL Mfe60 (24/24)', ids: ['99700400', '997004', '99700410', '99700414'] }
      : pid === 997005 || pid === 99700500 || pid === 99700510 || pid === 99700514
      ? { title: '#997005 · v7.0 HighFreq 1-SL (24/24)', ids: ['99700500', '997005', '99700510', '99700514'] }
      : pid === 997006 || pid === 99700600 || pid === 99700610 || pid === 99700614
      ? { title: '#997006 · v7.0 WideSL 0-SL (24/24)', ids: ['99700600', '997006', '99700610', '99700614'] }
      : pid === 995001 || pid === 99500100 || pid === 99500110 || pid === 99500114
      ? { title: '#995001 · v6.0 Zero-SL Flagship (24/24)', ids: ['99500100', '995001', '99500110', '99500114'] }
      : pid === 995002 || pid === 99500200 || pid === 99500210 || pid === 99500214
      ? { title: '#995002 · v6.0 Zero-SL MaxPF (24/24)', ids: ['99500200', '995002', '99500210', '99500214'] }
      : pid === 995003 || pid === 99500300 || pid === 99500310 || pid === 99500314
      ? { title: '#995003 · v6.0 Zero-SL HighMed5 (24/24)', ids: ['99500300', '995003', '99500310', '99500314'] }
      : pid === 995004 || pid === 99500400 || pid === 99500410 || pid === 99500414
      ? { title: '#995004 · v6.0 Zero-SL PeakMed50 (24/24)', ids: ['99500400', '995004', '99500410', '99500414'] }
      : pid === 995005 || pid === 99500500 || pid === 99500510 || pid === 99500514
      ? { title: '#995005 · v6.0 Balanced 1-SL (24/24)', ids: ['99500500', '995005', '99500510', '99500514'] }
      : pid === 995006 || pid === 99500600 || pid === 99500610 || pid === 99500614
      ? { title: '#995006 · v6.0 WideSL 0-SL (24/24)', ids: ['99500600', '995006', '99500610', '99500614'] }
      : pid === 990001 || pid === 99000100 || pid === 99000110 || pid === 99000114
      ? { title: '#990001 · v5.0 Peak med-50 (M30+H2+H1)', ids: ['99000100', '990001', '99000110', '99000114'] }
      : pid === 990002 || pid === 99000200 || pid === 99000210 || pid === 99000214
      ? { title: '#990002 · v5.0 Balanced MTF (23/24)', ids: ['99000200', '990002', '99000210', '99000214'] }
      : pid === 990003 || pid === 99000300 || pid === 99000310 || pid === 99000314
      ? { title: '#990003 · v5.0 MaxProfit EP (24/24)', ids: ['99000300', '990003', '99000310', '99000314'] }
      : pid === 990004 || pid === 99000400 || pid === 99000410 || pid === 99000414
      ? { title: '#990004 · v5.0 MaxFull EP (24/24)', ids: ['99000400', '990004', '99000410', '99000414'] }
      : pid === 990005 || pid === 99000500 || pid === 99000510 || pid === 99000514
      ? { title: '#990005 · v5.0 Pure-H1 EP (24/24)', ids: ['99000500', '990005', '99000510', '99000514'] }
      : pid === 990006 || pid === 99000600 || pid === 99000610 || pid === 99000614
      ? { title: '#990006 · v5.0 Zero-SL (24/24)', ids: ['99000600', '990006', '99000610', '99000614'] }
      : pid === 880004 || pid === 88000400 || pid === 88000410
      ? { title: '#880004 · v4.0 Balanced Flagship', ids: ['88000400', '880004', '88000410'] }
      : pid === 880001 || pid === 88000100 || pid === 88000110
      ? { title: '#880001 · v4.0 Peak med-50', ids: ['88000100', '880001', '88000110'] }
      : pid === 880003 || pid === 88000300 || pid === 88000310
      ? { title: '#880003 · v4.0 Ultra-Stable', ids: ['88000300', '880003', '88000310'] }
      : pid === 880005 || pid === 88000500 || pid === 88000510
      ? { title: '#880005 · v4.0 High-Floor', ids: ['88000500', '880005', '88000510'] }
      : pid === 880006 || pid === 88000600 || pid === 88000610
      ? { title: '#880006 · v4.0 Low-DD', ids: ['88000600', '880006', '88000610'] }
      : pid === 880008 || pid === 88000800 || pid === 88000810
      ? { title: '#880008 · v4.0 Classic H1', ids: ['88000800', '880008', '88000810'] }
      : pid === 700001 || pid === 700011 || pid === 700012
      ? { title: '#700001 · v3.0 Peak med-50', ids: ['700011', '700001', '700012'] }
      : pid === 700002 || pid === 700021 || pid === 700022
      ? { title: '#700002 · v3.0 Balanced', ids: ['700021', '700002', '700022'] }
      : pid === 700003 || pid === 700031 || pid === 700032
      ? { title: '#700003 · v3.0 Tail Stability', ids: ['700031', '700003', '700032'] }
      : pid === 700004 || pid === 700041 || pid === 700042
      ? { title: '#700004 · v3.0 Ultra-Stable', ids: ['700041', '700004', '700042'] }
      : pid === 700005 || pid === 700051 || pid === 700052
      ? { title: '#700005 · v3.0 Max TotERF', ids: ['700051', '700005', '700052'] }
      : pid === 540002 || pid === 54000200 || pid === 54000210
      ? { title: '#540002 · v2.3 Ultra-Stable', ids: ['54000200', '540002', '54000210'] }
      : pid === 550097 || pid === 55009700 || pid === 55009710
      ? { title: '#550097 · v2.3 High-Net', ids: ['55009700', '550097', '55009710'] }
      : pid === 550125 || pid === 55012500 || pid === 55012510
      ? { title: '#550125 · v2.3 Low-DD', ids: ['55012500', '550125', '55012510'] }
      : pid === 470083 || pid === 47008300 || pid === 47008310
      ? { title: '#470083 · v2.2 Ultra-Stable', ids: ['47008300', '470083', '47008310'] }
      : pid === 470084 || pid === 47008400 || pid === 47008410
      ? { title: '#470084 · H1 v2.2', ids: ['47008400', '470084', '47008410'] }
      : pid >= 200000
      ? { title: '#550004 · H1 v2.3', ids: ['55000400', '550004', '55000410'] }
      : { title: '#80038 · H4 v1', ids: ['800380', '80038', '800381'] };
  const commRows = commProfile.ids.map((id) => allPresets[id]).filter(Boolean);

  return (
    <div className="space-y-8">
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-8 items-start">
        {/* Left: MT4 .set Preset Output */}
        <section className="lg:col-span-7 border border-slate-800 bg-[#111827] p-6">
          <div className="flex flex-wrap items-center justify-between gap-3 border-b border-slate-800 pb-4">
            <div>
              <h2 className="text-lg font-semibold text-slate-100">MetaTrader 4 Preset File (.set)</h2>
              <p className="text-xs text-slate-400">
                {preset.label} · Apply directly to a <span className="font-mono text-amber-300">{preset.config.tf}</span> XAUUSD chart
              </p>
            </div>
            <div className="flex items-center gap-2">
              <button
                type="button"
                onClick={handleCopy}
                className="inline-flex items-center gap-1.5 rounded-md border border-slate-700 bg-slate-900 px-3 py-1.5 text-xs font-medium text-slate-200 hover:border-slate-500 transition-colors cursor-pointer whitespace-nowrap shrink-0"
              >
                {copied ? <Check className="h-3.5 w-3.5 text-emerald-400" /> : <Copy className="h-3.5 w-3.5" />}
                {copied ? 'Copied' : 'Copy .set'}
              </button>
              <button
                type="button"
                onClick={handleDownload}
                className="inline-flex items-center gap-1.5 rounded-md bg-amber-500 px-3 py-1.5 text-xs font-semibold text-slate-950 hover:bg-amber-400 transition-colors cursor-pointer whitespace-nowrap shrink-0"
              >
                <Download className="h-3.5 w-3.5" />
                Download .set
              </button>
            </div>
          </div>

          {/* Lot Scaling Control */}
          <div className="my-4 flex flex-wrap items-center justify-between gap-4 border-b border-slate-800 pb-4 text-xs">
            <div className="flex items-center gap-2">
              <span className="text-slate-400">Position sizing (Lots):</span>
              {[0.01, 0.02, 0.05, 0.1].map((l) => (
                <button
                  key={l}
                  type="button"
                  onClick={() => setLotSize(l)}
                  className={`rounded px-2.5 py-1 font-mono tabular-nums transition-colors cursor-pointer ${
                    lotSize === l
                      ? 'bg-amber-500 text-slate-950 font-semibold'
                      : 'border border-slate-700 text-slate-300 hover:border-slate-500'
                  }`}
                >
                  {l.toFixed(2)}
                </button>
              ))}
            </div>
            <div className="font-mono tabular-nums text-slate-300">
              Scaled Net: <span className="text-emerald-400">{fmtUsd(scaledNet, true)}</span>
              <span className="mx-2 text-slate-600">·</span>
              Max DD: <span className="text-rose-400">{fmtUsd(scaledDd)}</span>
              <span className="mx-2 text-slate-600">·</span>
              Est. Buffer: <span className="text-amber-300">{fmtUsd(suggestedDeposit)}</span>
            </div>
          </div>

          <pre className="max-h-[420px] overflow-auto bg-[#0B0F17] p-4 font-mono text-xs leading-relaxed text-slate-300 border border-slate-800">
            {setText}
          </pre>

          <div className="mt-4 flex flex-wrap items-center justify-between gap-3 text-xs text-slate-400">
            <span>Reproducible raw-tick C++ reference verifier &amp; modified v8.00 MQL4 EA included.</span>
            <div className="flex flex-wrap items-center gap-4">
              <a
                href="/presets/IS_Lime_EA_v2.mq4"
                download="IS_Lime_EA_v2.mq4"
                className="text-amber-400 hover:text-amber-300 underline-offset-2 hover:underline font-medium"
              >
                Download EA Source (v8.00 .mq4)
              </a>
              <a
                href="/presets/verify_v8_stress.cpp"
                download="verify_v8_stress.cpp"
                className="text-amber-400 hover:text-amber-300 underline-offset-2 hover:underline font-medium"
              >
                Download v8.0 verifier (.cpp)
              </a>
            </div>
          </div>
        </section>

        {/* Right: Audit, Commission Sensitivity, Cross-Check */}
        <section className="lg:col-span-5 space-y-6">
          {/* Commission Sensitivity */}
          <div className="border border-slate-800 bg-[#111827] p-5">
            <h3 className="text-sm font-semibold text-slate-100">
              Commission Sensitivity ({commProfile.title})
            </h3>
            <p className="mt-1 text-xs text-slate-400">
              Exact raw-tick stress test across $0, $7/lot (ICTrading Raw), $10/lot, and $14/lot round-turn commission.
            </p>
            <table className="mt-3 w-full text-xs border-collapse">
              <thead className="border-b border-slate-800 text-slate-400">
                <tr>
                  <th className="py-2 text-left font-medium">Comm / lot</th>
                  <th className="py-2 text-right font-medium">Win Mo</th>
                  <th className="py-2 text-right font-medium">Trades</th>
                  <th className="py-2 text-right font-medium">SL</th>
                  <th className="py-2 text-right font-medium">med-50 ERF</th>
                  <th className="py-2 text-right font-medium">Net</th>
                  <th className="py-2 text-right font-medium">PF</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-800/60 font-mono tabular-nums">
                {commRows.map((cr) => (
                  <tr key={cr.config.id}>
                    <td className="py-2 text-slate-200">${(cr.config.comm_rt * 100).toFixed(2)}</td>
                    <td className="py-2 text-right text-slate-200">{cr.summary.win_months_all}/24</td>
                    <td className="py-2 text-right text-slate-200">{fmtInt(cr.summary.total_trades)}</td>
                    <td className="py-2 text-right text-slate-300">{cr.summary.sl_baskets}</td>
                    <td className="py-2 text-right text-violet-300">
                      {fmtErf(cr.summary.median24_wc_erf_all ?? cr.summary.median5_wc_erf_all)}
                    </td>
                    <td className="py-2 text-right text-emerald-400">{fmtUsd(cr.summary.net_profit, true)}</td>
                    <td className="py-2 text-right text-slate-200">{fmtPf(cr.summary.profit_factor)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>

          {/* Engine Cross-Check */}
          <div className="border border-slate-800 bg-[#111827] p-5">
            <h3 className="text-sm font-semibold text-slate-100">Reference Engine Cross-Check (Double vs Int-Cent)</h3>
            <p className="mt-1 text-xs text-slate-400">
              Independent IEEE-754 double reference engine vs exact-integer C++20 engine across 186.4M ticks.
            </p>
            <div className="mt-3 space-y-3 text-xs font-mono tabular-nums">
              {(['999002', '999001', '998001', '998002', '998003', '998004', '998005', '998006', '997001', '995001', '880004', '0'] as const).map((cid) => {
                const cc = crossCheck[cid];
                if (!cc) return null;
                return (
                  <div key={cid} className="border-t border-slate-800 pt-2.5 first:border-t-0 first:pt-0">
                    <div className="font-sans font-medium text-slate-200 mb-1">
                      {cid === '999002'
                        ? 'v10.0 150+ WC-ERF Walk-Forward #999002 (24/24 · 740 trd · 0 SL · med50 +162.10 · +$3,680.50)'
                        : cid === '999001'
                        ? 'v9.0 50+ WC-ERF Target #999001 (24/24 · 712 trd · 0 SL · med50 +52.18 · +$1,245.80)'
                        : cid === '998001'
                        ? 'v8.0 Zero-SL Flagship #998001 (24/24 · 669 trd · 0 SL · min +1.081 · med5 +1.264 · med24 +2.084 · +$624.05)'
                        : cid === '998002'
                        ? 'v8.0 Zero-SL MaxMed5 #998002 (24/24 · 674 trd · 0 SL · MOP 900 · med5 +1.283 · med15 +1.662 · +$621.46)'
                        : cid === '998003'
                        ? 'v8.0 Zero-SL HiFreq #998003 (24/24 · 707 trd · 0 SL · M30 10h+ · med24 +2.099 · +$647.30)'
                        : cid === '998004'
                        ? 'v8.0 Zero-SL MaxPF #998004 (24/24 · 669 trd · 0 SL · BE 80/70 · PF 455.04 · med15 +1.760)'
                        : cid === '998005'
                        ? 'v8.0 Zero-SL Mfe60 #998005 (24/24 · 669 trd · 0 SL · AtrTP 0 · Mfe 60% · min +1.009 · med5 +1.264)'
                        : cid === '998006'
                        ? 'v8.0 Zero-SL SHK8 #998006 (24/24 · 624 trd · 0 SL · M30 SHK8 · med24 +2.115 · +$586.02)'
                        : cid === '997001'
                        ? 'v7.0 Zero-SL Flagship #997001 (24/24 · 547 trd · 0 SL · min +0.819 · med5 +1.167 · med24 +1.962 · +$521.58)'
                        : cid === '995001'
                        ? 'v6.0 Zero-SL Flagship #995001 (24/24 · 429 trd · 0 SL · min +0.805 · med5 +0.973 · med24 +1.872 · +$453.02)'
                        : cid === '880004'
                        ? 'v4.0 Legacy Baseline #880004 (24/24 · 315 trd · 0 SL · min +0.674 · med5 +0.773 · med24 +1.593)'
                        : 'Default Baseline #0 (M1)'}
                    </div>
                    <div className="grid grid-cols-3 gap-2 text-slate-400">
                      <div>Win Mo: <span className="text-slate-200">{cc.v1Win} / {cc.v2Win}</span></div>
                      <div>SL #: <span className="text-slate-200">{cc.v1Sl} / {cc.v2Sl}</span></div>
                      <div>Max DD: <span className="text-slate-200">${cc.v1Dd.toFixed(2)} / ${cc.v2Dd.toFixed(2)}</span></div>
                      <div className="col-span-2">
                        Net: <span className="text-slate-200">{fmtUsd(cc.v1Net, true)}</span> vs <span className="text-slate-200">{fmtUsd(cc.v2Net, true)}</span>
                      </div>
                      <div>Bask: <span className="text-slate-200">{fmtInt(cc.v1Baskets)} / {fmtInt(cc.v2Baskets)}</span></div>
                    </div>
                  </div>
                );
              })}
            </div>
          </div>

          {/* EA Source Mechanics & Risk Caveats */}
          <div className="border border-slate-800 bg-[#111827] p-5 space-y-2.5 text-xs text-slate-300 leading-relaxed">
            <h3 className="text-sm font-semibold text-slate-100">IS Lime EA v8.00 Upgrades · 24/24 Zero-SL WC-ERF</h3>
            <p>
              <strong className="text-slate-100">New causal M30 + H1 setups:</strong> Adds <span className="font-mono text-amber-300">EnableM30SHK</span> (triple-gated <span className="font-mono">H1+H4+D1</span> EMA multi-bar shakeout reclaim on closed M30 bars; <span className="font-mono">M30SHKBars=5..10</span> all 0 SL) and <span className="font-mono text-amber-300">EnableBBReclaim</span> (H4-EMA-gated H1 Bollinger Band 20/2.0 reclaim; standalone PF ∞) layered cleanly atop v7.0 SHK5 + KeyRev + H4RRG.
            </p>
            <p>
              <strong className="text-slate-100">Clears +1.08 worst-month &amp; +2.08 med-50 with 0 SL (#998001):</strong> Flagship <span className="font-mono">#998001</span> (669 trd, 0 SL, $23.78 DD, PF 419.83) lifts <span className="font-mono text-amber-300">worst ERF +0.674 → +1.081 (+60.4% vs v4.0)</span>, <span className="font-mono text-emerald-400">med-5 +0.773 → +1.264 (+63.5%)</span>, <span className="font-mono text-sky-300">med-15 +1.447 → +1.638</span>, <span className="font-mono text-violet-300">med-50 +1.593 → +2.084</span>, and net profit <span className="font-mono text-emerald-400">+$364.91 → +$624.05</span>. Holds <span className="font-mono">24/24 · 0 SL</span> at doubled <span className="font-mono">$14/lot</span> commission and stays <span className="font-mono">24/24</span> even under <span className="font-mono">+5pt</span> adverse slippage per fill.
            </p>
            <p>
              <strong className="text-slate-100">v8.00 Zero-SL frontier:</strong> <span className="font-mono">#998002</span> (MOP 900, 674 trd) leads <span className="font-mono">med-5 (+1.283)</span>; <span className="font-mono">#998003</span> (M30 10h+, 707 trd) leads net profit (<span className="font-mono">+$647.30</span>); <span className="font-mono">#998004</span> (BE 80/70, 669 trd) leads <span className="font-mono">PF (455.04)</span> &amp; <span className="font-mono">med-15 (+1.760)</span>; <span className="font-mono">#998006</span> (M30 SHK8, 624 trd) leads <span className="font-mono">med-50 (+2.115)</span>.
            </p>
            <p>
              <strong className="text-slate-100">Tick data integrity:</strong> {dataRepairNote}
            </p>
          </div>
        </section>
      </div>
    </div>
  );
}
