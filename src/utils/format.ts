import { PresetDetail } from '../types/optimization';

export function fmtUsd(value: number, signed = false): string {
  const abs = Math.abs(value);
  const formatted = abs.toLocaleString('en-US', {
    minimumFractionDigits: 2,
    maximumFractionDigits: 2,
  });
  if (value < 0) return `−$${formatted}`;
  if (signed && value > 0) return `+$${formatted}`;
  return `$${formatted}`;
}

export function fmtErf(value: number, digits = 3): string {
  const formatted = Math.abs(value).toFixed(digits);
  if (value < 0) return `−${formatted}`;
  if (value > 0) return `+${formatted}`;
  return `0.${'0'.repeat(digits)}`;
}

export function fmtMonth(ym: string): string {
  if (ym.length !== 6) return ym;
  const year = ym.slice(0, 4);
  const monthIdx = Number(ym.slice(4, 6)) - 1;
  const names = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
  return `${names[monthIdx] ?? ym.slice(4, 6)} ${year}`;
}

export function fmtInt(value: number): string {
  return value.toLocaleString('en-US');
}

export function fmtPf(value: number): string {
  return value >= 999 ? '∞' : value.toFixed(2);
}

export function buildMt4SetContent(preset: PresetDetail, lotOverride?: number): string {
  const c = preset.config;
  const s = preset.summary;
  const lots = lotOverride ?? c.Lots;
  const scale = lots / c.Lots;
  const scaledNet = s.net_profit * scale;
  const scaledDd = s.max_dd * scale;

  const isV2 = c.BETrigger !== undefined || c.TrendEMA !== undefined;
  const isV3 = c.MaxPrevBarATR !== undefined || c.LateHour !== undefined;
  const isV4 =
    c.AtrTP !== undefined ||
    c.Trail3Start !== undefined ||
    c.SmoothTrail !== undefined ||
    c.MfeKeepPct !== undefined ||
    c.MinPrevBarATR !== undefined ||
    c.MinBar1CLV !== undefined ||
    c.MonStartHr !== undefined;
  const isV8 =
    c.EnableM30SHK !== undefined ||
    c.M30SHKBars !== undefined ||
    c.M30SHKTimeStart !== undefined ||
    c.EnableBBReclaim !== undefined ||
    c.BBPeriod !== undefined ||
    c.BBStdDev !== undefined;
  const isV7 =
    isV8 ||
    c.EnableSHK !== undefined ||
    c.EnableKeyRev !== undefined ||
    c.EnableH4RRG !== undefined ||
    c.D1TrendEMA !== undefined;
  const isV6 = c.H4TrendEMA !== undefined || c.EnableSweep !== undefined;
  const isV5 =
    c.PatternMask !== undefined ||
    c.EnableEngulfing !== undefined ||
    c.EnablePinBar !== undefined ||
    c.EnableM30_RGR !== undefined ||
    c.EnableH2_RRR !== undefined ||
    c.BarFlipExitPts !== undefined;
  const eaName = isV8
    ? 'IS_Lime_EA_v2.mq4 (v8.00)'
    : isV7
    ? 'IS_Lime_EA_v2.mq4 (v7.00)'
    : isV6
    ? 'IS_Lime_EA_v2.mq4 (v6.00)'
    : isV5
    ? 'IS_Lime_EA_v2.mq4 (v5.00)'
    : isV4
    ? 'IS_Lime_EA_v2.mq4 (v4.00)'
    : isV3
    ? 'IS_Lime_EA_v2.mq4 (v3.00)'
    : isV2
    ? 'IS_Lime_EA_v2.mq4'
    : 'IS Lime EA.mq4';
  const slMin = Math.min(1000, c.StopLoss);
  const slMax = Math.max(15000, c.StopLoss);
  const tpMin = Math.min(20, c.TakeProfit);
  const tpMax = Math.max(800, c.TakeProfit);
  const opMin = Math.min(10, c.OpenPoint);
  const opMax = Math.max(700, c.OpenPoint);
  const otStep = c.OpenTime >= 1800 ? 1800 : 30;
  const otMin = c.OpenTime >= 1800 ? Math.min(3600, c.OpenTime) : Math.min(30, c.OpenTime);
  const otMax = c.OpenTime >= 1800 ? Math.max(14400, c.OpenTime) : Math.max(300, c.OpenTime);
  const med15Part = s.median15_wc_erf_all !== undefined ? ` | med-15: ${fmtErf(s.median15_wc_erf_all)}` : '';
  const med50Part = s.median24_wc_erf_all !== undefined ? ` | med-50-wc-erf: ${fmtErf(s.median24_wc_erf_all)}` : '';

  const lines = [
    `; ${eaName} — Preset #${c.id} (Chart Timeframe: ${c.tf})`,
    `; Dataset: ICTrading XAUUSD Real Ticks (2025-01-02 to 2026-12-04, 186,441,182 ticks, Point=0.01)`,
    `; Commission Modeled: $${(c.comm_rt * 100).toFixed(2)}/lot round-turn`,
    `; Verified: ${s.win_months_all}/24 Winning Months (${s.win_months_full}/23 Full)${med50Part}${med15Part} | med-5: ${fmtErf(s.median5_wc_erf_all)} | Net: ${fmtUsd(scaledNet, true)} | MaxDD: ${fmtUsd(scaledDd)} | PF: ${s.profit_factor >= 999 ? '∞ (0 losses)' : s.profit_factor.toFixed(2)}`,
    `; Caution: Apply to ${c.tf} chart. Max observed basket depth is ${s.max_grid} orders.`,
    `Risk=0.01`,
    `Risk,F=0`,
    `Risk,1=0.01`,
    `Risk,2=0.0`,
    `Risk,3=0.0`,
    `UseManualLot=true`,
    `Lots=${lots.toFixed(2)}`,
    `Lots,F=0`,
    `Lots,1=0.01`,
    `Lots,2=0.0`,
    `Lots,3=0.0`,
    `StopLoss=${c.StopLoss}`,
    `StopLoss,F=1`,
    `StopLoss,1=${slMin}`,
    `StopLoss,2=500`,
    `StopLoss,3=${slMax}`,
    `TakeProfit=${c.TakeProfit}`,
    `TakeProfit,F=1`,
    `TakeProfit,1=${tpMin}`,
    `TakeProfit,2=5`,
    `TakeProfit,3=${tpMax}`,
  ];

  if (isV4) {
    lines.push(
      `TPPts=${c.TPPts ?? 0}`,
      `AtrTP=${(c.AtrTP ?? 0).toFixed(2)}`,
    );
  }

  lines.push(
    `OpenPoint=${c.OpenPoint}`,
    `OpenPoint,F=1`,
    `OpenPoint,1=${opMin}`,
    `OpenPoint,2=10`,
    `OpenPoint,3=${opMax}`,
  );

  if (isV4) {
    lines.push(`MaxOpenPoint=${c.MaxOpenPoint ?? 0}`);
  }

  lines.push(
    `OpenTime=${c.OpenTime}`,
    `OpenTime,F=1`,
    `OpenTime,1=${otMin}`,
    `OpenTime,2=${otStep}`,
    `OpenTime,3=${otMax}`,
  );

  if (isV4) {
    lines.push(`MinBarDelaySec=${c.MinBarDelaySec ?? 0}`);
  }

  lines.push(
    `TimeStart=${c.TimeStart}`,
    `TimeStart,F=0`,
    `TimeStart,1=0`,
    `TimeStart,2=1`,
    `TimeStart,3=23`,
    `TimeEnd=${c.TimeEnd}`,
    `TimeEnd,F=0`,
    `TimeEnd,1=1`,
    `TimeEnd,2=1`,
    `TimeEnd,3=24`,
  );

  if (isV4) {
    lines.push(
      `FriCutoffHr=${c.FriCutoffHr ?? 24}`,
      `MonStartHr=${c.MonStartHr ?? 0}`,
      `MaxOrders=${c.MaxOrders ?? 1}`,
      `MaxSpread=${c.MaxSpread ?? 60}`,
      `BETrigger=${c.BETrigger ?? 0}`,
      `BELock=${c.BELock ?? 0}`,
      `TrailStart=${c.TrailStart ?? 0}`,
      `TrailDist=${c.TrailDist ?? 0}`,
      `TrailStep=${c.TrailStep ?? 1}`,
      `Trail2Start=${c.Trail2Start ?? 0}`,
      `Trail2Dist=${c.Trail2Dist ?? 0}`,
      `Trail3Start=${c.Trail3Start ?? 0}`,
      `Trail3Dist=${c.Trail3Dist ?? 0}`,
      `SmoothTrail=${c.SmoothTrail ?? 0}`,
      `MfeKeepPct=${c.MfeKeepPct ?? 0}`,
      `TrendEMA=${c.TrendEMA ?? 0}`,
      `MaxPrevBarBody=${c.MaxPrevBarBody ?? 0}`,
      `MinPrevBarATR=${(c.MinPrevBarATR ?? 0).toFixed(2)}`,
      `MaxPrevBarATR=${(c.MaxPrevBarATR ?? 0).toFixed(2)}`,
      `MinBar1CLV=${c.MinBar1CLV ?? 0}`,
      `MaxDistATR=${(c.MaxDistATR ?? 0).toFixed(2)}`,
      `LateHour=${c.LateHour ?? 24}`,
      `LateMaxDistBps=${c.LateMaxDistBps ?? 0}`,
    );
    if (isV5 || isV6) {
      lines.push(
        `PatternMask=${c.PatternMask ?? 2}`,
        `EnableEngulfing=${c.EnableEngulfing ? 'true' : 'false'}`,
      );
      if (isV6 || isV7) {
        lines.push(`H4TrendEMA=${c.H4TrendEMA ?? 0}`);
        if (isV7) {
          lines.push(
            `EnableSHK=${c.EnableSHK ? 'true' : 'false'}`,
            `SHKBars=${c.SHKBars ?? 5}`,
            `EnableKeyRev=${c.EnableKeyRev ? 'true' : 'false'}`,
            `EnableH4RRG=${c.EnableH4RRG ? 'true' : 'false'}`,
            `D1TrendEMA=${c.D1TrendEMA ?? 0}`,
          );
          if (isV8) {
            lines.push(
              `EnableM30SHK=${c.EnableM30SHK ? 'true' : 'false'}`,
              `M30SHKBars=${c.M30SHKBars ?? 5}`,
              `M30SHKTimeStart=${c.M30SHKTimeStart ?? 12}`,
              `EnableBBReclaim=${c.EnableBBReclaim ? 'true' : 'false'}`,
              `BBPeriod=${c.BBPeriod ?? 20}`,
              `BBStdDev=${(c.BBStdDev ?? 2.0).toFixed(2)}`,
            );
          }
        }
        lines.push(`EnableSweep=${c.EnableSweep ? 'true' : 'false'}`);
      }
      lines.push(
        `EnablePinBar=${c.EnablePinBar ? 'true' : 'false'}`,
        `PinWickPct=${c.PinWickPct ?? 50}`,
        `EnableM30_RGR=${c.EnableM30_RGR ? 'true' : 'false'}`,
        `M30TimeStart=${c.M30TimeStart ?? 12}`,
        `EnableH2_RRR=${c.EnableH2_RRR ? 'true' : 'false'}`,
        `H2TimeStart=${c.H2TimeStart ?? 0}`,
        `BarFlipExitPts=${c.BarFlipExitPts ?? 0}`,
      );
    }
  } else if (isV2) {
    lines.push(
      `MaxOrders=${c.MaxOrders ?? 1}`,
      `MaxSpread=${c.MaxSpread ?? 60}`,
      `BETrigger=${c.BETrigger ?? 0}`,
      `BELock=${c.BELock ?? 0}`,
      `TrailStart=${c.TrailStart ?? 0}`,
      `TrailDist=${c.TrailDist ?? 0}`,
      `TrailStep=${c.TrailStep ?? 10}`,
      `Trail2Start=${c.Trail2Start ?? 0}`,
      `Trail2Dist=${c.Trail2Dist ?? 0}`,
      `TrendEMA=${c.TrendEMA ?? 0}`,
      `MinBarDelaySec=${c.MinBarDelaySec ?? 0}`,
      `MaxPrevBarBody=${c.MaxPrevBarBody ?? 0}`,
    );
    if (isV3) {
      lines.push(
        `MaxPrevBarATR=${(c.MaxPrevBarATR ?? 0).toFixed(2)}`,
        `MaxDistATR=${(c.MaxDistATR ?? 0).toFixed(2)}`,
        `LateHour=${c.LateHour ?? 24}`,
        `LateMaxDistBps=${c.LateMaxDistBps ?? 0}`,
      );
    }
    lines.push(
      `MaxOpenPoint=${c.MaxOpenPoint ?? 0}`,
      `FriCutoffHr=${c.FriCutoffHr ?? 24}`,
    );
  }

  lines.push(`Magic=2023`);
  return lines.join('\n');
}

export function downloadTextFile(filename: string, content: string): void {
  const blob = new Blob([content], { type: 'text/plain;charset=utf-8' });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename;
  a.rel = 'noopener';
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  setTimeout(() => URL.revokeObjectURL(url), 1500);
}
