export interface PresetConfig {
  id: number;
  tf: string;
  tf_sec: number;
  StopLoss: number;
  TakeProfit: number;
  TPPts?: number;
  AtrTP?: number;
  OpenPoint: number;
  MaxOpenPoint?: number;
  OpenTime: number;
  MinBarDelaySec?: number;
  TimeStart: number;
  TimeEnd: number;
  FriCutoffHr?: number;
  MonStartHr?: number;
  MaxOrders?: number;
  MaxSpread?: number;
  BETrigger?: number;
  BELock?: number;
  TrailStart?: number;
  TrailDist?: number;
  TrailStep?: number;
  Trail2Start?: number;
  Trail2Dist?: number;
  Trail3Start?: number;
  Trail3Dist?: number;
  SmoothTrail?: number;
  MfeKeepPct?: number;
  TrendEMA?: number;
  CooldownSec?: number;
  MaxPrevBarBody?: number;
  MinPrevBarATR?: number;
  MaxPrevBarATR?: number;
  MinBar1CLV?: number;
  MaxDistATR?: number;
  LateHour?: number;
  LateMaxDistBps?: number;
  PatternMask?: number;
  EnableEngulfing?: boolean;
  H4TrendEMA?: number;
  EnableSHK?: boolean;
  SHKBars?: number;
  EnableKeyRev?: boolean;
  EnableH4RRG?: boolean;
  D1TrendEMA?: number;
  EnableM30SHK?: boolean;
  M30SHKBars?: number;
  M30SHKTimeStart?: number;
  EnableBBReclaim?: boolean;
  BBPeriod?: number;
  BBStdDev?: number;
  EnableSweep?: boolean;
  EnablePinBar?: boolean;
  PinWickPct?: number;
  EnableM30_RGR?: boolean;
  M30TimeStart?: number;
  EnableH2_RRR?: boolean;
  H2TimeStart?: number;
  BarFlipExitPts?: number;
  Lots: number;
  comm_rt: number;
}

export interface PresetSummary {
  win_months_all: number;
  win_months_full: number;
  net_profit: number;
  max_dd: number;
  total_erf: number;
  worst_erf_all: number;
  worst_erf_full: number;
  median5_wc_erf_all: number;
  median5_wc_erf_full: number;
  median12_wc_erf_all?: number;
  median15_wc_erf_all?: number;
  median15_wc_erf_full?: number;
  median24_wc_erf_all?: number;
  avg_monthly_erf: number;
  worst_month_pnl: number;
  profit_factor: number;
  win_rate: number;
  total_trades: number;
  total_baskets: number;
  sl_baskets: number;
  tp_baskets: number;
  max_grid: number;
}

export interface MonthResult {
  ym: string;
  pnl: number;
  max_dd: number;
  erf: number;
  trades: number;
  baskets: number;
  wins: number;
  max_grid: number;
  gp: number;
  gl: number;
  end_eq: number;
}

export interface DailyPoint {
  date: string;
  eq: number;
  dd: number;
}

export interface PresetDetail {
  label: string;
  config: PresetConfig;
  summary: PresetSummary;
  months: MonthResult[];
  daily: DailyPoint[];
}

export interface LeaderboardRow {
  id: string;
  stage: string;
  tf: string;
  sl: number;
  tp: number;
  openPoint: number;
  openTime: number;
  timeStart: number;
  timeEnd: number;
  winAll: number;
  winFull: number;
  netProfit: number;
  maxDd: number;
  totalErf: number;
  worstErf: number;
  med5WcErf: number;
  med12WcErf?: number | null;
  med15WcErf?: number | null;
  med24WcErf?: number | null;
  pf: number;
  wr: number;
  baskets: number;
  slBaskets: number;
  maxGrid: number;
  verified?: boolean;
}

export interface PlateauCell {
  op: number;
  ot: number;
  winAll: number;
  med5WcErf: number;
  worstErf: number;
  netProfit: number;
  maxDd: number;
  pf: number;
  slBaskets: number;
}

export interface StageSummary {
  stage: string;
  configs: number;
  bestWinMonths: number;
  bestMed5Erf: number;
  bestTotalErf: number;
}

export interface DatasetMonth {
  ym: string;
  days: number;
  ticks: number;
  bid_min: number;
  ask_max: number;
  avg_spread: number;
  sub_cent: number;
  start_utc: string;
  end_utc: string;
  sec: number;
}

export interface CrossCheckEntry {
  v1Net: number;
  v2Net: number;
  v1Dd: number;
  v2Dd: number;
  v1Med5: number;
  v2Med5: number;
  v1Med24?: number;
  v2Med24?: number;
  v1Win: number;
  v2Win: number;
  v1Baskets: number;
  v2Baskets: number;
  v1Sl: number;
  v2Sl: number;
}

export interface OptimizationData {
  dataset: {
    broker: string;
    symbol: string;
    digits: number;
    point: number;
    totalTicks: number;
    subCentTicks: number;
    months: DatasetMonth[];
    dateStart: string;
    dateEnd: string;
    partialMonth: string;
    partialMonthDays: number;
    dataRepairNote: string;
    totalUniqueEvaluated: number;
    totalRunsAcrossStages: number;
    count24of24?: number;
  };
  presets: Record<string, PresetDetail>;
  leaderboard: LeaderboardRow[];
  plateau: PlateauCell[];
  stages: StageSummary[];
  crossCheck: Record<string, CrossCheckEntry>;
}
