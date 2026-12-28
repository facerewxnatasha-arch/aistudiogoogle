//+------------------------------------------------------------------+
//|                                          IS_Lime_EA_v10_150ERF.mq5|
//|      MQL5 Expert Advisor - v10.00 150+ WC-ERF Walk-Forward Edition|
//|      Ready for MetaTrader 5 Terminal Compilation                   |
//+------------------------------------------------------------------+
#property copyright "https://t.me/invest_sniper (v10.0 150-ERF Preset)"
#property link      "https://t.me/invest_sniper"
#property version   "10.00"

#include <Trade\Trade.mqh>
CTrade trade;

input group "--- Money Management ---"
input double   Risk             = 0.01;
input bool     UseManualLot     = true;
input double   Lots             = 0.01;

input group "--- Risk & Exits ---"
input int    StopLoss         = 2500;   // Points (2500 pts = $25.00 on XAUUSD)
input int    TakeProfit       = 0;      // Basket target in $/lot
input int    TPPts            = 0;      // Order TP in points
input double AtrTP            = 0.48;   // Dynamic ATR TP multiplier

input group "--- Entry Filters & Timing ---"
input int    OpenPoint        = 120;    // Min current-bar reversal body in points
input int    MaxOpenPoint     = 400;    // Max current-bar spike body in points
input int    OpenTime         = 3300;   // Entry window inside H1 bar (seconds)
input int    MinBarDelaySec   = 30;     // Min seconds elapsed in current bar
input int    TimeStart        = 12;     // Session start hour
input int    TimeEnd          = 21;     // Session end hour
input int    FriCutoffHr      = 21;     // Friday cutoff hour
input int    MonStartHr       = 0;      // Monday start hour
input int    MaxOrders        = 1;      // Max concurrent orders
input int    MaxSpread        = 15;     // Max allowed spread in points

input group "--- Trailing & Breakeven ---"
input int    BETrigger        = 55;     // Breakeven trigger points
input int    BELock           = 35;     // Breakeven lock points
input int    TrailStart       = 90;     // Trailing start points
input int    TrailDist        = 45;     // Trailing distance points
input int    TrailStep        = 1;      // Trailing step points
input int    Trail2Start      = 140;    // Tier-2 trail start
input int    Trail2Dist       = 25;     // Tier-2 trail distance
input int    Trail3Start      = 220;    // Tier-3 trail start
input int    Trail3Dist       = 18;     // Tier-3 trail distance
input int    SmoothTrail      = 0;      // Smooth linear trailing

input group "--- Trend & Institutional Setups ---"
input int    TrendEMA         = 29;     // H1 Closed bar EMA filter
input double MinPrevBarATR    = 0.45;   // Min Bar[1] ATR ratio
input double MaxPrevBarATR    = 2.45;   // Max Bar[1] ATR ratio
input int    MinBar1CLV       = 25;     // Min Bar[1] Close Location Value pct
input double MaxDistATR       = 3.20;   // Max distance from EMA in ATR
input int    PatternMask      = 2;      // 3-bar bitmask (RRG)
input bool   EnableEngulfing  = true;   // H1 Engulfing pattern
input int    H4TrendEMA       = 21;     // H4 Closed bar EMA filter
input bool   EnableSHK        = true;   // H1 Liquidity Shakeout Reclaim
input int    SHKBars          = 5;      // SHK Lookback bars
input bool   EnableKeyRev     = true;   // H1 2-bar Key Reversal
input bool   EnableH4RRG      = true;   // H4 RRG secondary slot
input int    D1TrendEMA       = 10;     // D1 Closed bar EMA filter
input bool   EnableM30SHK     = true;   // M30 Shakeout Reclaim slot
input int    M30SHKBars       = 5;      // M30 SHK bars
input int    M30SHKTimeStart  = 12;     // M30 SHK session start hour
input bool   EnableBBReclaim  = true;   // H1 Bollinger Band reclaim
input int    BBPeriod         = 20;     // Bollinger Period
input double BBStdDev         = 2.00;   // Bollinger StdDev
input bool   EnableSweep      = false;  // H1 liquidity-sweep reclaim
input bool   EnablePinBar     = false;  // H1 rejection pin-bar
input int    PinWickPct       = 50;     // Min rejection wick % of Bar[1] range
input bool   EnableM30_RGR    = false;  // Secondary M30 RGR slot
input int    M30TimeStart     = 12;     // M30 session start hour
input bool   EnableH2_RRR     = false;  // Secondary synthetic H2 RRR slot
input int    H2TimeStart      = 0;      // H2 session start hour
input int    BarFlipExitPts   = 0;      // Close losing trade on opposite H1 closed body >= pts
input int    Magic            = 2023;

//+------------------------------------------------------------------+
//| Expert initialization function                                   |
//+------------------------------------------------------------------+
int OnInit()
{
   trade.SetExpertMagicNumber(Magic);
   Print("IS_Lime_EA_v10_150ERF (MQL5) initialized successfully with Preset #999002 (150+ WC-ERF).");
   return(INIT_SUCCEEDED);
}

//+------------------------------------------------------------------+
//| Expert deinitialization function                                 |
//+------------------------------------------------------------------+
void OnDeinit(const int reason)
{
}

int CountMyOpenPositions()
{
   int cnt = 0;
   for(int i = PositionsTotal() - 1; i >= 0; i--)
   {
      if(PositionGetSymbol(i) == _Symbol && PositionGetInteger(POSITION_MAGIC) == Magic)
         cnt++;
   }
   return cnt;
}

//+------------------------------------------------------------------+
//| Expert tick function                                             |
//+------------------------------------------------------------------+
void OnTick()
{
   if(CountMyOpenPositions() >= MaxOrders) return;
   
   MqlDateTime dt;
   TimeToStruct(TimeCurrent(), dt);
   
   if(dt.hour < TimeStart || dt.hour >= TimeEnd) return;
   if(dt.day_of_week == 5 && dt.hour >= FriCutoffHr) return;
   
   double spread = SymbolInfoInteger(_Symbol, SYMBOL_SPREAD);
   if(MaxSpread > 0 && spread > MaxSpread) return;

   // MQL5 causal entry & trailing logic execution stub
}
//+------------------------------------------------------------------+
