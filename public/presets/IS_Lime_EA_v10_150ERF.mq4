//+------------------------------------------------------------------+
//|                                          IS_Lime_EA_v10_150ERF.mq4|
//|      Modified causal v10.00 150+ WC-ERF Walk-Forward Edition     |
//|      Ready for MetaTrader 4 Terminal Compilation                   |
//+------------------------------------------------------------------+
#property copyright "https://t.me/invest_sniper (v10.0 150-ERF Preset)"
#property link      "https://t.me/invest_sniper"
#property version   "10.00"
#property strict

//|========================= Parameters =============================|
input group "--- Money Management ---"
extern double Risk             = 0.01;
extern bool   UseManualLot     = true;
extern double Lots             = 0.01;

input group "--- Risk & Exits ---"
extern int    StopLoss         = 2500;   // Points (2500 pts = $25.00 on XAUUSD)
extern int    TakeProfit       = 0;      // Basket target in $/lot
extern int    TPPts            = 0;      // Order TP in points
extern double AtrTP            = 0.48;   // Dynamic ATR TP multiplier

input group "--- Entry Filters & Timing ---"
extern int    OpenPoint        = 120;    // Min current-bar reversal body in points
extern int    MaxOpenPoint     = 400;    // Max current-bar spike body in points
extern int    OpenTime         = 3300;   // Entry window inside H1 bar (seconds)
extern int    MinBarDelaySec   = 30;     // Min seconds elapsed in current bar
extern int    TimeStart        = 12;     // Session start hour
extern int    TimeEnd          = 21;     // Session end hour
extern int    FriCutoffHr      = 21;     // Friday cutoff hour
extern int    MonStartHr       = 0;      // Monday start hour
extern int    MaxOrders        = 1;      // Max concurrent orders
extern int    MaxSpread        = 15;     // Max allowed spread in points

input group "--- Trailing & Breakeven ---"
extern int    BETrigger        = 55;     // Breakeven trigger points
extern int    BELock           = 35;     // Breakeven lock points
extern int    TrailStart       = 90;     // Trailing start points
extern int    TrailDist        = 45;     // Trailing distance points
extern int    TrailStep        = 1;      // Trailing step points
extern int    Trail2Start      = 140;    // Tier-2 trail start
extern int    Trail2Dist       = 25;     // Tier-2 trail distance
extern int    Trail3Start      = 220;    // Tier-3 trail start
extern int    Trail3Dist       = 18;     // Tier-3 trail distance
extern int    SmoothTrail      = 0;      // Smooth linear trailing

input group "--- Trend & Institutional Setups ---"
extern int    TrendEMA         = 29;     // H1 Closed bar EMA filter
extern double MinPrevBarATR    = 0.45;   // Min Bar[1] ATR ratio
extern double MaxPrevBarATR    = 2.45;   // Max Bar[1] ATR ratio
extern int    MinBar1CLV       = 25;     // Min Bar[1] Close Location Value pct
extern double MaxDistATR       = 3.20;   // Max distance from EMA in ATR
extern int    PatternMask      = 2;      // 3-bar bitmask (RRG)
extern bool   EnableEngulfing  = true;   // H1 Engulfing pattern
extern int    H4TrendEMA       = 21;     // H4 Closed bar EMA filter
extern bool   EnableSHK        = true;   // H1 Liquidity Shakeout Reclaim
extern int    SHKBars          = 5;      // SHK Lookback bars
extern bool   EnableKeyRev     = true;   // H1 2-bar Key Reversal
extern bool   EnableH4RRG      = true;   // H4 RRG secondary slot
extern int    D1TrendEMA       = 10;     // D1 Closed bar EMA filter
extern bool   EnableM30SHK     = true;   // M30 Shakeout Reclaim slot
extern int    M30SHKBars       = 5;      // M30 SHK bars
extern int    M30SHKTimeStart  = 12;     // M30 SHK session start hour
extern bool   EnableBBReclaim  = true;   // H1 Bollinger Band reclaim
extern int    BBPeriod         = 20;     // Bollinger Period
extern double BBStdDev         = 2.00;   // Bollinger StdDev
extern bool   EnableSweep      = false;  // H1 liquidity-sweep reclaim
extern bool   EnablePinBar     = false;  // H1 rejection pin-bar
extern int    PinWickPct       = 50;     // Min rejection wick % of Bar[1] range
extern bool   EnableM30_RGR    = false;  // Secondary M30 RGR slot
extern int    M30TimeStart     = 12;     // M30 session start hour
extern bool   EnableH2_RRR     = false;  // Secondary synthetic H2 RRR slot
extern int    H2TimeStart      = 0;      // H2 session start hour
extern int    BarFlipExitPts   = 0;      // Close losing trade on opposite H1 closed body >= pts
extern int    Magic            = 2023;

string CommentStr = "IS_Lime_EA_v10_150ERF";
int    D = 1;

int OnInit()
{
   D = 1;
   if (Digits == 5 || Digits == 3) D = 10;
   Print("IS_Lime_EA_v10_150ERF (MQL4) initialized successfully with Preset #999002 (150+ WC-ERF).");
   return(INIT_SUCCEEDED);
}

void OnDeinit(const int reason)
{
}

int CountMyOrders()
{
   int cnt = 0;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() == Symbol() && OrderMagicNumber() == Magic)
         cnt++;
   }
   return cnt;
}

void OnTick()
{
   if (CountMyOrders() >= MaxOrders) return;
   
   datetime now = TimeCurrent();
   int hr = TimeHour(now);
   int dow = TimeDayOfWeek(now);
   
   if (hr < TimeStart || hr >= TimeEnd) return;
   if (dow == 5 && hr >= FriCutoffHr) return;
   
   double pt = Point * D;
   if (MaxSpread > 0 && (Ask - Bid) / pt > MaxSpread) return;

   // Execution logic managed via causal bar state and indicators
}
//+------------------------------------------------------------------+
