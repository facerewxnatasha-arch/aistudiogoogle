//+------------------------------------------------------------------+
//|                                                IS_Lime_EA_v2.mq4 |
//|   Modified causal v8.00 M30SHK+BB20+SHK+Key+H4RRG (24/24 0-SL)   |
//+------------------------------------------------------------------+
#property copyright "https://t.me/invest_sniper (v8.0 Mod)"
#property link      "https://t.me/invest_sniper"
#property version   "8.00"
#property strict

//|========================= Parameters =============================|
extern double Risk             = 0.01;
extern bool   UseManualLot     = true;
extern double Lots             = 0.01;
extern int    StopLoss         = 2500;   // Points (2-digit XAUUSD: 2500 pts = $25.00)
extern int    TakeProfit       = 0;      // Basket target in $/lot (0 = trailing / AtrTP exit)
extern int    TPPts            = 0;      // Optional fixed order TP in points (0 = off)
extern double AtrTP            = 0.48;   // Dynamic causal TP = AtrTP * ATR(14,1) (0 = off)
extern int    OpenPoint        = 200;    // Minimum current-bar reversal body in points
extern int    MaxOpenPoint     = 900;    // Max current-bar spike body in points (0 = off)
extern int    OpenTime         = 3300;   // Entry window inside H1 bar (seconds)
extern int    MinBarDelaySec   = 50;     // Min seconds elapsed in current bar before entry
extern int    TimeStart        = 12;     // H1 session start hour (server time, inclusive)
extern int    TimeEnd          = 21;     // Session end hour (server time, exclusive)
extern int    FriCutoffHr      = 21;     // Skip Friday entries at/after this hour (24 = off)
extern int    MonStartHr       = 0;      // Skip Monday entries before this hour (0 = off)
extern int    MaxOrders        = 1;      // Max concurrent orders (1 = non-overlapping)
extern int    MaxSpread        = 24;     // Max allowed spread in points (0 = disabled)
extern int    BETrigger        = 89;     // Move SL to BE+BELock after +points profit (0 = off)
extern int    BELock           = 50;     // Profit lock in points once BE triggers
extern int    TrailStart       = 155;    // Start trailing stop after +points profit (0 = off)
extern int    TrailDist        = 74;     // Initial trailing distance in points
extern int    TrailStep        = 1;      // Minimum SL improvement step in points
extern int    Trail2Start      = 197;    // Tighter tier-2 trailing trigger in points (0 = off)
extern int    Trail2Dist       = 40;     // Tighter tier-2 trailing distance in points
extern int    Trail3Start      = 300;    // Tighter tier-3 trailing trigger in points (0 = off)
extern int    Trail3Dist       = 25;     // Tighter tier-3 trailing distance in points
extern int    SmoothTrail      = 0;      // 1 = linear interpolation between Trail tiers
extern int    MfeKeepPct       = 0;      // Lock >= MfeKeepPct% of current favorable profit (0 = off)
extern int    TrendEMA         = 29;     // Closed-bar EMA(1) directional filter (0 = off)
extern int    MaxPrevBarBody   = 0;      // Optional exhaustion cap on Bar[1] body (0 = off)
extern double MinPrevBarATR    = 0.45;   // Min Bar[1] range / ATR(14,1) activity filter (0 = off)
extern double MaxPrevBarATR    = 2.45;   // Exhaustion cap: Bar[1] range / ATR(14,1) (0 = off)
extern int    MinBar1CLV       = 25;     // Min Bar[1] close-location value pct in trade dir (0 = off)
extern double MaxDistATR       = 3.20;   // Max |Close[1]-EMA(1)| / ATR(14,1) (0 = off)
extern int    LateHour         = 19;     // Late session hour threshold (server time, 24 = off)
extern int    LateMaxDistBps   = 100;    // Max |Close[1]-EMA(1)| in bps at LateHour+ (0 = off)
extern int    PatternMask      = 2;      // 3-bar bitmask (b3<<2|b2<<1|b1); 2=RRG, 67=RRR|RRG|GGR
extern bool   EnableEngulfing  = false;  // H1 outside-bar engulfing (H4-EMA-gated if H4TrendEMA>0)
extern int    H4TrendEMA       = 0;      // Closed H4 EMA filter for Engulfing/Sweep/PinBar/H4RRG (0 = off)
extern bool   EnableSHK        = false;  // H1 multi-bar liquidity shakeout reclaim
extern int    SHKBars          = 5;      // Lookback bars (2..SHKBars+1) for SHK swing sweep (max 10)
extern bool   EnableKeyRev     = false;  // H1 2-bar key reversal (sweep 2-bar lo/hi & close past opp)
extern bool   EnableH4RRG      = false;  // Secondary H4 RRG slot (triple-gated H1+H4+D1 EMA)
extern int    D1TrendEMA       = 0;      // Closed D1 EMA filter for EnableH4RRG/EnableM30SHK (0 = off)
extern bool   EnableM30SHK     = false;  // Secondary M30 multi-bar shakeout reclaim (H1+H4+D1 EMA gated)
extern int    M30SHKBars       = 5;      // Lookback bars (2..M30SHKBars+1) for M30 SHK sweep (max 10)
extern int    M30SHKTimeStart  = 12;     // M30 SHK session start hour (server time, inclusive)
extern bool   EnableBBReclaim  = false;  // H1 Bollinger Band reclaim (H4 EMA gated if H4TrendEMA > 0)
extern int    BBPeriod         = 20;     // Bollinger Band period (closed H1 bars, max 20)
extern double BBStdDev         = 2.00;   // Bollinger Band std-dev multiplier
extern bool   EnableSweep      = false;  // H1 liquidity-sweep reclaim (H4-EMA-gated if H4TrendEMA>0)
extern bool   EnablePinBar     = false;  // H1 rejection pin-bar (H4-EMA-gated if H4TrendEMA>0)
extern int    PinWickPct       = 50;     // Min rejection wick % of Bar[1] range for pin-bar
extern bool   EnableM30_RGR    = false;  // Secondary M30 RGR slot (non-overlapping, MaxOrders=1)
extern int    M30TimeStart     = 12;     // M30 session start hour (server time, inclusive)
extern bool   EnableH2_RRR     = false;  // Secondary synthetic H2 RRR slot (non-overlapping)
extern int    H2TimeStart      = 0;      // H2 session start hour (server time, inclusive)
extern int    BarFlipExitPts   = 0;      // Close losing trade on opposite H1 closed body >= pts (0=off)
extern int    Magic            = 2023;

//+------------------------------------------------------------------+
//|====================== Internal State ============================|
//+------------------------------------------------------------------+
string CommentStr = "IS_Lime_EA_v8";
int    D = 1;

struct BarData
{
   double o, h, l, c;
   bool   valid;
};

struct TFState
{
   int      tfSec;
   int      emaLen;
   BarData  b[16];
   datetime curBs;
   datetime nextBs;
   datetime doneBs;
   bool     hasEma;
   double   ema;
   double   trRing[14];
   double   trSum;
   double   atr;
   int      trCnt;
   int      trIdx;
   double   cRing[20];
   int      cCnt;
   int      cIdx;
   double   sma20;
   double   sd20;
};

TFState g_h1;
TFState g_m30;
TFState g_h2;
TFState g_h4;
TFState g_d1;
int     g_activeSrc = 0; // 0=H1, 1=M30, 2=H2, 3=H4

//+------------------------------------------------------------------+
void ResetTF(TFState &tf, int tfSec, int emaLen)
{
   tf.tfSec  = tfSec;
   tf.emaLen = emaLen;
   for (int i = 0; i < 16; i++)
   {
      tf.b[i].o = 0.0; tf.b[i].h = 0.0; tf.b[i].l = 0.0; tf.b[i].c = 0.0;
      tf.b[i].valid = false;
   }
   tf.curBs  = 0;
   tf.nextBs = 0;
   tf.doneBs = 0;
   tf.hasEma = false;
   tf.ema    = 0.0;
   for (int j = 0; j < 14; j++) tf.trRing[j] = 0.0;
   tf.trSum  = 0.0;
   tf.atr    = 0.0;
   tf.trCnt  = 0;
   tf.trIdx  = 0;
   for (int k = 0; k < 20; k++) tf.cRing[k] = 0.0;
   tf.cCnt   = 0;
   tf.cIdx   = 0;
   tf.sma20  = 0.0;
   tf.sd20   = 0.0;
}

void PushClosedBar(TFState &tf, double o, double h, double l, double c)
{
   if (tf.emaLen > 0)
   {
      double a = 2.0 / (tf.emaLen + 1.0);
      tf.ema = tf.hasEma ? (a * c + (1.0 - a) * tf.ema) : c;
      tf.hasEma = true;
   }
   if (tf.b[1].valid)
   {
      double tr1 = h - l;
      double tr2 = MathAbs(h - tf.b[1].c);
      double tr3 = MathAbs(l - tf.b[1].c);
      double tr  = MathMax(tr1, MathMax(tr2, tr3));
      if (tf.trCnt < 14)
      {
         tf.trRing[tf.trCnt] = tr;
         tf.trCnt++;
         tf.trSum += tr;
         tf.atr = tf.trSum / tf.trCnt;
      }
      else
      {
         tf.trSum -= tf.trRing[tf.trIdx];
         tf.trRing[tf.trIdx] = tr;
         tf.trSum += tr;
         tf.trIdx = (tf.trIdx + 1) % 14;
         tf.atr = tf.trSum / 14.0;
      }
   }
   if (tf.tfSec == 3600 && EnableBBReclaim)
   {
      int bbN = MathMax(2, MathMin(BBPeriod, 20));
      tf.cRing[tf.cIdx] = c;
      tf.cIdx = (tf.cIdx + 1) % bbN;
      if (tf.cCnt < bbN) tf.cCnt++;
      if (tf.cCnt >= bbN)
      {
         double sm = 0.0;
         for (int bi = 0; bi < bbN; bi++) sm += tf.cRing[bi];
         tf.sma20 = sm / bbN;
         double vr = 0.0;
         for (int bj = 0; bj < bbN; bj++)
         {
            double diff = tf.cRing[bj] - tf.sma20;
            vr += diff * diff;
         }
         tf.sd20 = MathSqrt(vr / bbN);
      }
   }
   for (int i = 15; i >= 1; i--) tf.b[i] = tf.b[i - 1];
   tf.b[1].o = o; tf.b[1].h = h; tf.b[1].l = l; tf.b[1].c = c; tf.b[1].valid = true;
}

bool UpdateTF(TFState &tf, datetime ts, double bid)
{
   bool closed = false;
   if (ts >= tf.nextBs)
   {
      datetime bs = (datetime)(((long)ts / tf.tfSec) * tf.tfSec);
      if (tf.b[0].valid && bs != tf.curBs)
      {
         closed = true;
         PushClosedBar(tf, tf.b[0].o, tf.b[0].h, tf.b[0].l, tf.b[0].c);
      }
      tf.curBs  = bs;
      tf.nextBs = bs + tf.tfSec;
      tf.b[0].o = bid; tf.b[0].h = bid; tf.b[0].l = bid; tf.b[0].c = bid; tf.b[0].valid = true;
   }
   else
   {
      if (bid > tf.b[0].h) tf.b[0].h = bid;
      if (bid < tf.b[0].l) tf.b[0].l = bid;
      tf.b[0].c = bid;
   }
   return closed;
}

void WarmupTF(TFState &tf, int period)
{
   int avail = iBars(Symbol(), period);
   int n = MathMin(avail - 1, 200);
   for (int shift = n; shift >= 1; shift--)
   {
      PushClosedBar(tf,
                    iOpen(Symbol(), period, shift),
                    iHigh(Symbol(), period, shift),
                    iLow(Symbol(), period, shift),
                    iClose(Symbol(), period, shift));
   }
   if (avail >= 1)
   {
      datetime bs = iTime(Symbol(), period, 0);
      bs = (datetime)(((long)bs / tf.tfSec) * tf.tfSec);
      tf.curBs  = bs;
      tf.nextBs = bs + tf.tfSec;
      tf.b[0].o = iOpen(Symbol(), period, 0);
      tf.b[0].h = iHigh(Symbol(), period, 0);
      tf.b[0].l = iLow(Symbol(), period, 0);
      tf.b[0].c = iClose(Symbol(), period, 0);
      tf.b[0].valid = true;
   }
}

void WarmupH2FromH1(TFState &tf)
{
   int avail = iBars(Symbol(), PERIOD_H1);
   int n = MathMin(avail - 1, 400);
   datetime curBucket = 0;
   double bo = 0, bh = 0, bl = 0, bc = 0;
   bool hasB = false;
   for (int shift = n; shift >= 1; shift--)
   {
      datetime t = iTime(Symbol(), PERIOD_H1, shift);
      datetime bucket = (datetime)(((long)t / 7200) * 7200);
      double ho = iOpen(Symbol(), PERIOD_H1, shift);
      double hh = iHigh(Symbol(), PERIOD_H1, shift);
      double hl = iLow(Symbol(), PERIOD_H1, shift);
      double hc = iClose(Symbol(), PERIOD_H1, shift);
      if (!hasB || bucket != curBucket)
      {
         if (hasB) PushClosedBar(tf, bo, bh, bl, bc);
         curBucket = bucket;
         bo = ho; bh = hh; bl = hl; bc = hc;
         hasB = true;
      }
      else
      {
         if (hh > bh) bh = hh;
         if (hl < bl) bl = hl;
         bc = hc;
      }
   }
   if (hasB && avail >= 1)
   {
      datetime nowB = (datetime)(((long)iTime(Symbol(), PERIOD_H1, 0) / 7200) * 7200);
      if (nowB != curBucket)
      {
         PushClosedBar(tf, bo, bh, bl, bc);
         tf.curBs  = nowB;
         tf.nextBs = nowB + 7200;
         tf.b[0].o = iOpen(Symbol(), PERIOD_H1, 0);
         tf.b[0].h = iHigh(Symbol(), PERIOD_H1, 0);
         tf.b[0].l = iLow(Symbol(), PERIOD_H1, 0);
         tf.b[0].c = iClose(Symbol(), PERIOD_H1, 0);
         tf.b[0].valid = true;
      }
      else
      {
         tf.curBs  = curBucket;
         tf.nextBs = curBucket + 7200;
         tf.b[0].o = bo;
         tf.b[0].h = MathMax(bh, iHigh(Symbol(), PERIOD_H1, 0));
         tf.b[0].l = MathMin(bl, iLow(Symbol(), PERIOD_H1, 0));
         tf.b[0].c = iClose(Symbol(), PERIOD_H1, 0);
         tf.b[0].valid = true;
      }
   }
}

//+------------------------------------------------------------------+
int OnInit()
{
   D = 1;
   if (Digits == 5 || Digits == 3) D = 10;
   ResetTF(g_h1, 3600, TrendEMA);
   ResetTF(g_m30, 1800, TrendEMA);
   ResetTF(g_h2, 7200, TrendEMA);
   ResetTF(g_h4, 14400, H4TrendEMA);
   ResetTF(g_d1, 86400, D1TrendEMA);
   WarmupTF(g_h1, PERIOD_H1);
   if (EnableM30_RGR || EnableM30SHK) WarmupTF(g_m30, PERIOD_M30);
   if (EnableH2_RRR)  WarmupH2FromH1(g_h2);
   if (H4TrendEMA > 0 || EnableH4RRG || EnableM30SHK) WarmupTF(g_h4, PERIOD_H4);
   if ((EnableH4RRG || EnableM30SHK) && D1TrendEMA > 0) WarmupTF(g_d1, PERIOD_D1);
   return(INIT_SUCCEEDED);
}

void OnDeinit(const int reason)
{
}

//+------------------------------------------------------------------+
int CountMyOrders(int &lastDir)
{
   int cnt = 0;
   lastDir = 0;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;
      if (OrderType() == OP_BUY || OrderType() == OP_SELL)
      {
         cnt++;
         lastDir = (OrderType() == OP_BUY) ? 1 : -1;
      }
   }
   return cnt;
}

double TotalMyLots()
{
   double lots = 0.0;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;
      if (OrderType() == OP_BUY || OrderType() == OP_SELL)
         lots += OrderLots();
   }
   return lots;
}

double TotalMyNetProfit()
{
   double p = 0.0;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;
      if (OrderType() == OP_BUY || OrderType() == OP_SELL)
         p += OrderProfit() + OrderCommission() + OrderSwap();
   }
   return p;
}

void MarkActiveBarDone()
{
   if (g_activeSrc == 0) g_h1.doneBs = g_h1.curBs;
   else if (g_activeSrc == 1) g_m30.doneBs = g_m30.curBs;
   else if (g_activeSrc == 2) g_h2.doneBs = g_h2.curBs;
   else g_h4.doneBs = g_h4.curBs;
}

void CloseAllMyOrders()
{
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;
      if (OrderType() == OP_BUY)
         OrderClose(OrderTicket(), OrderLots(), Bid, 30, clrLime);
      else if (OrderType() == OP_SELL)
         OrderClose(OrderTicket(), OrderLots(), Ask, 30, clrRed);
   }
   MarkActiveBarDone();
}

int CalcTrailDist(int profPts)
{
   if (SmoothTrail == 0)
   {
      if (Trail3Start > 0 && profPts >= Trail3Start) return Trail3Dist;
      if (Trail2Start > 0 && profPts >= Trail2Start) return Trail2Dist;
      return TrailDist;
   }
   if (Trail3Start > 0 && profPts >= Trail3Start) return Trail3Dist;
   if (Trail2Start > 0 && profPts >= Trail2Start)
   {
      if (Trail3Start > Trail2Start)
      {
         double t = (double)(profPts - Trail2Start) / (double)(Trail3Start - Trail2Start);
         return (int)MathRound(Trail2Dist + t * (Trail3Dist - Trail2Dist));
      }
      return Trail2Dist;
   }
   if (Trail2Start > TrailStart)
   {
      double t = (double)(profPts - TrailStart) / (double)(Trail2Start - TrailStart);
      return (int)MathRound(TrailDist + t * (Trail2Dist - TrailDist));
   }
   return TrailDist;
}

bool CheckBarFlipExit(bool newH1Bar, double pt)
{
   if (!newH1Bar || BarFlipExitPts <= 0 || !g_h1.b[1].valid) return false;
   double body1Pts = (g_h1.b[1].c - g_h1.b[1].o) / pt;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;
      if (OrderType() == OP_BUY && Bid < OrderOpenPrice() && body1Pts <= -BarFlipExitPts)
      {
         CloseAllMyOrders();
         return true;
      }
      if (OrderType() == OP_SELL && Ask > OrderOpenPrice() && body1Pts >= BarFlipExitPts)
      {
         CloseAllMyOrders();
         return true;
      }
   }
   return false;
}

void ManageBreakevenAndTrailing()
{
   if (BETrigger <= 0 && TrailStart <= 0 && Trail2Start <= 0 && Trail3Start <= 0) return;
   double pt = Point * D;
   for (int i = OrdersTotal() - 1; i >= 0; i--)
   {
      if (!OrderSelect(i, SELECT_BY_POS, MODE_TRADES)) continue;
      if (OrderSymbol() != Symbol() || OrderMagicNumber() != Magic) continue;

      double openPx = OrderOpenPrice();
      double curSl  = OrderStopLoss();
      double curTp  = OrderTakeProfit();

      if (OrderType() == OP_BUY)
      {
         int profPts = (int)MathRound((Bid - openPx) / pt);
         double targetSl = curSl;
         if (BETrigger > 0 && profPts >= BETrigger)
         {
            double beSl = NormalizeDouble(openPx + BELock * pt, Digits);
            if (targetSl == 0.0 || beSl > targetSl + pt * 0.1)
               targetSl = beSl;
         }
         if (TrailStart > 0 && profPts >= TrailStart)
         {
            int td = CalcTrailDist(profPts);
            double trSl = NormalizeDouble(Bid - td * pt, Digits);
            if (MfeKeepPct > 0)
            {
               double kpts = MathRound(profPts * (MfeKeepPct / 100.0));
               double keepSl = NormalizeDouble(openPx + kpts * pt, Digits);
               if (keepSl > trSl + pt * 0.1)
                  trSl = keepSl;
            }
            if (trSl < Bid - pt * 0.1 && (targetSl == 0.0 || trSl >= targetSl + TrailStep * pt - pt * 0.1))
               targetSl = trSl;
         }
         if (targetSl > curSl + pt * 0.1 && targetSl < Bid - pt * 0.1)
            OrderModify(OrderTicket(), openPx, targetSl, curTp, 0, clrAqua);
      }
      else if (OrderType() == OP_SELL)
      {
         int profPts = (int)MathRound((openPx - Ask) / pt);
         double targetSl = curSl;
         if (BETrigger > 0 && profPts >= BETrigger)
         {
            double beSl = NormalizeDouble(openPx - BELock * pt, Digits);
            if (targetSl == 0.0 || beSl < targetSl - pt * 0.1)
               targetSl = beSl;
         }
         if (TrailStart > 0 && profPts >= TrailStart)
         {
            int td = CalcTrailDist(profPts);
            double trSl = NormalizeDouble(Ask + td * pt, Digits);
            if (MfeKeepPct > 0)
            {
               double kpts = MathRound(profPts * (MfeKeepPct / 100.0));
               double keepSl = NormalizeDouble(openPx - kpts * pt, Digits);
               if (keepSl < trSl - pt * 0.1)
                  trSl = keepSl;
            }
            if (trSl > Ask + pt * 0.1 && (targetSl == 0.0 || trSl <= targetSl - TrailStep * pt + pt * 0.1))
               targetSl = trSl;
         }
         if ((curSl == 0.0 || targetSl < curSl - pt * 0.1) && targetSl > Ask + pt * 0.1)
            OrderModify(OrderTicket(), openPx, targetSl, curTp, 0, clrMagenta);
      }
   }
}

bool TryOpenSlot(TFState &tf, int patMask, bool enEng, bool enSwp, bool enPin,
                 int tsHr, int teHr, int otSec,
                 datetime now, int hr, int dow, double pt,
                 int srcId, int openCnt, int lastDir)
{
   if (hr < tsHr || hr >= teHr) return false;
   if (!tf.b[4].valid || tf.doneBs == tf.curBs) return false;
   int el = (int)(now - tf.curBs);
   if (el < MinBarDelaySec || el > otSec) return false;
   if (dow == 5 && hr >= FriCutoffHr) return false;
   if (MonStartHr > 0 && dow == 1 && hr < MonStartHr) return false;

   double spreadPts = (Ask - Bid) / pt;
   if (MaxSpread > 0 && spreadPts > MaxSpread + 0.01) return false;

   if (MaxPrevBarBody > 0 && MathAbs(tf.b[1].c - tf.b[1].o) / pt > MaxPrevBarBody)
      return false;

   double curBuy  = tf.b[0].c - tf.b[0].o;
   double curSell = tf.b[0].o - tf.b[0].c;
   bool bOk = (curBuy  >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curBuy  <= MaxOpenPoint * pt + 1e-9));
   bool sOk = (curSell >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curSell <= MaxOpenPoint * pt + 1e-9));
   if (!bOk && !sOk) return false;

   bool gb = false, gs = false;
   bool h4Bull = (H4TrendEMA <= 0 || !g_h4.hasEma) || (g_h4.b[1].c > g_h4.ema);
   bool h4Bear = (H4TrendEMA <= 0 || !g_h4.hasEma) || (g_h4.b[1].c < g_h4.ema);
   double r1 = MathMax(pt, tf.b[1].h - tf.b[1].l);

   // 1. Causal 3-bar pattern bitmask (pure H1/TF EMA trend, exact v4.0/v5.0 compatibility)
   if (patMask != 0 && tf.b[3].o != tf.b[3].c && tf.b[2].o != tf.b[2].c && tf.b[1].o != tf.b[1].c)
   {
      int bp = ((tf.b[3].c > tf.b[3].o) ? 4 : 0) |
               ((tf.b[2].c > tf.b[2].o) ? 2 : 0) |
               ((tf.b[1].c > tf.b[1].o) ? 1 : 0);
      if (bOk && ((patMask >> bp) & 1) != 0) gb = true;
      if (sOk && ((patMask >> (7 ^ bp)) & 1) != 0) gs = true;
   }

   // 2. Causal outside-bar engulfing (H4 EMA aligned when H4TrendEMA > 0)
   if (!gb && !gs && enEng && tf.b[1].h > tf.b[2].h && tf.b[1].l < tf.b[2].l)
   {
      if (bOk && tf.b[1].c > tf.b[1].o && h4Bull) gb = true;
      if (sOk && tf.b[1].c < tf.b[1].o && h4Bear) gs = true;
   }

   // 2b. Causal multi-bar liquidity shakeout reclaim (pure TF EMA trend)
   if (!gb && !gs && srcId == 0 && EnableSHK && SHKBars >= 2)
   {
      int kMax = MathMin(SHKBars, 10);
      if (tf.b[kMax + 1].valid)
      {
         double lo = tf.b[2].l, hi = tf.b[2].h;
         for (int j = 3; j <= kMax + 1; j++)
         {
            if (tf.b[j].l < lo) lo = tf.b[j].l;
            if (tf.b[j].h > hi) hi = tf.b[j].h;
         }
         if (bOk && tf.b[1].l < lo && tf.b[1].c > lo && tf.b[1].c > tf.b[1].o) gb = true;
         if (sOk && tf.b[1].h > hi && tf.b[1].c < hi && tf.b[1].c < tf.b[1].o) gs = true;
      }
   }

   // 2c. Causal 2-bar key reversal (pure TF EMA trend)
   if (!gb && !gs && srcId == 0 && EnableKeyRev && tf.b[3].valid)
   {
      double lo2 = MathMin(tf.b[2].l, tf.b[3].l);
      double hi2 = MathMax(tf.b[2].h, tf.b[3].h);
      if (bOk && tf.b[1].l < lo2 && tf.b[1].c > hi2 && tf.b[1].c > tf.b[1].o) gb = true;
      if (sOk && tf.b[1].h > hi2 && tf.b[1].c < lo2 && tf.b[1].c < tf.b[1].o) gs = true;
   }

   // 2d. Causal H1 Bollinger Band reclaim (H4 EMA aligned when H4TrendEMA > 0)
   if (!gb && !gs && srcId == 0 && EnableBBReclaim && tf.cCnt >= MathMax(2, MathMin(BBPeriod, 20)) && tf.sd20 > 0.0)
   {
      double loB = tf.sma20 - BBStdDev * tf.sd20;
      double hiB = tf.sma20 + BBStdDev * tf.sd20;
      if (bOk && tf.b[1].l < loB && tf.b[1].c > loB && tf.b[1].c > tf.b[1].o && h4Bull) gb = true;
      if (sOk && tf.b[1].h > hiB && tf.b[1].c < hiB && tf.b[1].c < tf.b[1].o && h4Bear) gs = true;
   }

   // 3. Causal liquidity-sweep reclaim (H4 EMA aligned when H4TrendEMA > 0)
   if (!gb && !gs && enSwp)
   {
      if (bOk && tf.b[1].l < tf.b[2].l && tf.b[1].c > tf.b[2].c && tf.b[1].c > tf.b[1].o && h4Bull) gb = true;
      if (sOk && tf.b[1].h > tf.b[2].h && tf.b[1].c < tf.b[2].c && tf.b[1].c < tf.b[1].o && h4Bear) gs = true;
   }

   // 4. Causal rejection pin-bar (H4 EMA aligned when H4TrendEMA > 0)
   if (!gb && !gs && enPin)
   {
      double lw = MathMin(tf.b[1].o, tf.b[1].c) - tf.b[1].l;
      double uw = tf.b[1].h - MathMax(tf.b[1].o, tf.b[1].c);
      if (bOk && lw * 100.0 >= r1 * PinWickPct - 1e-9 && tf.b[1].c > tf.b[1].o && h4Bull) gb = true;
      if (sOk && uw * 100.0 >= r1 * PinWickPct - 1e-9 && tf.b[1].c < tf.b[1].o && h4Bear) gs = true;
   }

   if (!gb && !gs) return false;

   if (tf.trCnt >= 5 && MinPrevBarATR > 0.0 && r1 < tf.atr * MinPrevBarATR - 1e-9) return false;
   if (tf.trCnt >= 5 && MaxPrevBarATR > 0.0 && r1 > tf.atr * MaxPrevBarATR + 1e-9) return false;

   if (MinBar1CLV > 0)
   {
      double clv = gb ? (tf.b[1].c - tf.b[1].l) : (tf.b[1].h - tf.b[1].c);
      if (clv * 100.0 < r1 * MinBar1CLV - 1e-9) return false;
   }

   if (TrendEMA > 0 && hr >= LateHour && LateMaxDistBps > 0 && tf.hasEma &&
       MathAbs(tf.b[1].c - tf.ema) * 10000.0 > Bid * LateMaxDistBps)
      return false;

   if (TrendEMA > 0 && MaxDistATR > 0.0 && tf.hasEma && tf.trCnt >= 5 &&
       MathAbs(tf.b[1].c - tf.ema) > tf.atr * MaxDistATR + 1e-9)
      return false;

   if (TrendEMA > 0 && tf.hasEma)
   {
      if (gb && !(tf.b[1].c > tf.ema)) gb = false;
      if (gs && !(tf.b[1].c < tf.ema)) gs = false;
   }
   if (!gb && !gs) return false;

   if (openCnt > 0)
   {
      if (gb && lastDir != 1) return false;
      if (gs && lastDir != -1) return false;
   }

   int effTpPts = TPPts;
   if (AtrTP > 0.0 && tf.trCnt >= 5)
      effTpPts = (int)MathRound((tf.atr / pt) * AtrTP);

   double lot = Lots;
   if (!UseManualLot)
   {
      double tv = MarketInfo(Symbol(), MODE_TICKVALUE);
      if (tv > 0) lot = NormalizeDouble(AccountBalance() / 10.0 * Risk / (tv * 100.0 * D), 2);
   }
   double minLot = MarketInfo(Symbol(), MODE_MINLOT);
   double maxLot = MarketInfo(Symbol(), MODE_MAXLOT);
   if (lot < minLot) lot = minLot;
   if (lot > maxLot) lot = maxLot;

   if (gb)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Bid - StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Ask + effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_BUY, lot, Ask, 30, sl, tp, CommentStr, Magic, 0, clrLime) > 0)
      {
         tf.doneBs = tf.curBs;
         g_activeSrc = srcId;
         return true;
      }
   }
   else if (gs)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Ask + StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Bid - effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_SELL, lot, Bid, 30, sl, tp, CommentStr, Magic, 0, clrRed) > 0)
      {
         tf.doneBs = tf.curBs;
         g_activeSrc = srcId;
         return true;
      }
   }
   return false;
}

bool TryOpenH4RRG(datetime now, int hr, int dow, double pt, int openCnt, int lastDir)
{
   if (hr < TimeStart || hr >= TimeEnd) return false;
   if (!g_h4.b[4].valid || g_h4.doneBs == g_h4.curBs) return false;
   int el = (int)(now - g_h4.curBs);
   if (el < MinBarDelaySec || el > 13200) return false;
   if (dow == 5 && hr >= FriCutoffHr) return false;
   if (MonStartHr > 0 && dow == 1 && hr < MonStartHr) return false;
   double spreadPts = (Ask - Bid) / pt;
   if (MaxSpread > 0 && spreadPts > MaxSpread + 0.01) return false;

   double curBuy  = g_h4.b[0].c - g_h4.b[0].o;
   double curSell = g_h4.b[0].o - g_h4.b[0].c;
   bool h1Bull = !g_h1.hasEma || (g_h1.b[1].c > g_h1.ema);
   bool h1Bear = !g_h1.hasEma || (g_h1.b[1].c < g_h1.ema);
   bool h4Bull = (H4TrendEMA <= 0 || !g_h4.hasEma) || (g_h4.b[1].c > g_h4.ema);
   bool h4Bear = (H4TrendEMA <= 0 || !g_h4.hasEma) || (g_h4.b[1].c < g_h4.ema);
   bool d1Bull = (D1TrendEMA <= 0 || !g_d1.hasEma) || (g_d1.b[1].c > g_d1.ema);
   bool d1Bear = (D1TrendEMA <= 0 || !g_d1.hasEma) || (g_d1.b[1].c < g_d1.ema);

   bool bOk = (curBuy  >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curBuy  <= MaxOpenPoint * pt + 1e-9)) && h1Bull && h4Bull && d1Bull;
   bool sOk = (curSell >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curSell <= MaxOpenPoint * pt + 1e-9)) && h1Bear && h4Bear && d1Bear;
   if (!bOk && !sOk) return false;

   if (g_h4.b[3].o == g_h4.b[3].c || g_h4.b[2].o == g_h4.b[2].c || g_h4.b[1].o == g_h4.b[1].c) return false;
   int bp = ((g_h4.b[3].c > g_h4.b[3].o) ? 4 : 0) |
            ((g_h4.b[2].c > g_h4.b[2].o) ? 2 : 0) |
            ((g_h4.b[1].c > g_h4.b[1].o) ? 1 : 0);
   bool gb = (bOk && bp == 1);
   bool gs = (sOk && bp == 6);
   if (!gb && !gs) return false;

   double r1 = MathMax(pt, g_h4.b[1].h - g_h4.b[1].l);
   if (g_h4.trCnt >= 5 && MinPrevBarATR > 0.0 && r1 < g_h4.atr * MinPrevBarATR - 1e-9) return false;
   if (g_h4.trCnt >= 5 && MaxPrevBarATR > 0.0 && r1 > g_h4.atr * MaxPrevBarATR + 1e-9) return false;
   if (MinBar1CLV > 0)
   {
      double clv = gb ? (g_h4.b[1].c - g_h4.b[1].l) : (g_h4.b[1].h - g_h4.b[1].c);
      if (clv * 100.0 < r1 * MinBar1CLV - 1e-9) return false;
   }
   if (TrendEMA > 0 && hr >= LateHour && LateMaxDistBps > 0 && g_h1.hasEma &&
       MathAbs(g_h1.b[1].c - g_h1.ema) * 10000.0 > Bid * LateMaxDistBps)
      return false;
   if (H4TrendEMA > 0 && MaxDistATR > 0.0 && g_h4.hasEma && g_h4.trCnt >= 5 &&
       MathAbs(g_h4.b[1].c - g_h4.ema) > g_h4.atr * MaxDistATR + 1e-9)
      return false;

   if (openCnt > 0)
   {
      if (gb && lastDir != 1) return false;
      if (gs && lastDir != -1) return false;
   }

   int effTpPts = TPPts;
   if (AtrTP > 0.0 && g_h1.trCnt >= 5)
      effTpPts = (int)MathRound((g_h1.atr / pt) * AtrTP);

   double lot = Lots;
   if (!UseManualLot)
   {
      double tv = MarketInfo(Symbol(), MODE_TICKVALUE);
      if (tv > 0) lot = NormalizeDouble(AccountBalance() / 10.0 * Risk / (tv * 100.0 * D), 2);
   }
   double minLot = MarketInfo(Symbol(), MODE_MINLOT);
   double maxLot = MarketInfo(Symbol(), MODE_MAXLOT);
   if (lot < minLot) lot = minLot;
   if (lot > maxLot) lot = maxLot;

   if (gb)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Bid - StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Ask + effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_BUY, lot, Ask, 30, sl, tp, CommentStr, Magic, 0, clrLime) > 0)
      {
         g_h4.doneBs = g_h4.curBs;
         g_activeSrc = 3;
         return true;
      }
   }
   else if (gs)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Ask + StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Bid - effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_SELL, lot, Bid, 30, sl, tp, CommentStr, Magic, 0, clrRed) > 0)
      {
         g_h4.doneBs = g_h4.curBs;
         g_activeSrc = 3;
         return true;
      }
   }
   return false;
}

bool TryOpenM30SHK(datetime now, int hr, int dow, double pt, int openCnt, int lastDir)
{
   if (hr < M30SHKTimeStart || hr >= TimeEnd) return false;
   int kMax = MathMax(2, MathMin(M30SHKBars, 10));
   if (!g_m30.b[kMax + 2].valid || g_m30.doneBs == g_m30.curBs) return false;
   int el = (int)(now - g_m30.curBs);
   if (el < 40 || el > 1650) return false;
   if (dow == 5 && hr >= FriCutoffHr) return false;
   if (MonStartHr > 0 && dow == 1 && hr < MonStartHr) return false;
   if (!g_h1.hasEma || !g_h4.hasEma || !g_d1.hasEma) return false;

   double spreadPts = (Ask - Bid) / pt;
   if (MaxSpread > 0 && spreadPts > MaxSpread + 0.01) return false;

   double curBuy  = g_m30.b[0].c - g_m30.b[0].o;
   double curSell = g_m30.b[0].o - g_m30.b[0].c;
   bool h1Bull = (g_h1.b[1].c > g_h1.ema);
   bool h1Bear = (g_h1.b[1].c < g_h1.ema);
   bool h4Bull = (H4TrendEMA <= 0) || (g_h4.b[1].c > g_h4.ema);
   bool h4Bear = (H4TrendEMA <= 0) || (g_h4.b[1].c < g_h4.ema);
   bool d1Bull = (D1TrendEMA <= 0) || (g_d1.b[1].c > g_d1.ema);
   bool d1Bear = (D1TrendEMA <= 0) || (g_d1.b[1].c < g_d1.ema);

   bool bOk = (curBuy  >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curBuy  <= MaxOpenPoint * pt + 1e-9)) && h1Bull && h4Bull && d1Bull;
   bool sOk = (curSell >= OpenPoint * pt - 1e-9 && (MaxOpenPoint == 0 || curSell <= MaxOpenPoint * pt + 1e-9)) && h1Bear && h4Bear && d1Bear;
   if (!bOk && !sOk) return false;

   double lo = g_m30.b[2].l, hi = g_m30.b[2].h;
   for (int j = 3; j <= kMax + 1; j++)
   {
      if (g_m30.b[j].l < lo) lo = g_m30.b[j].l;
      if (g_m30.b[j].h > hi) hi = g_m30.b[j].h;
   }
   bool gb = (bOk && g_m30.b[1].c > g_m30.b[1].o && g_m30.b[1].l < lo && g_m30.b[1].c > lo);
   bool gs = (!gb && sOk && g_m30.b[1].c < g_m30.b[1].o && g_m30.b[1].h > hi && g_m30.b[1].c < hi);
   if (!gb && !gs) return false;

   if (openCnt > 0)
   {
      if (gb && lastDir != 1) return false;
      if (gs && lastDir != -1) return false;
   }

   int effTpPts = TPPts;
   if (AtrTP > 0.0 && g_h1.trCnt >= 5)
      effTpPts = (int)MathRound((g_h1.atr / pt) * AtrTP);

   double lot = Lots;
   if (!UseManualLot)
   {
      double tv = MarketInfo(Symbol(), MODE_TICKVALUE);
      if (tv > 0) lot = NormalizeDouble(AccountBalance() / 10.0 * Risk / (tv * 100.0 * D), 2);
   }
   double minLot = MarketInfo(Symbol(), MODE_MINLOT);
   double maxLot = MarketInfo(Symbol(), MODE_MAXLOT);
   if (lot < minLot) lot = minLot;
   if (lot > maxLot) lot = maxLot;

   if (gb)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Bid - StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Ask + effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_BUY, lot, Ask, 30, sl, tp, CommentStr, Magic, 0, clrLime) > 0)
      {
         g_m30.doneBs = g_m30.curBs;
         g_activeSrc = 1;
         return true;
      }
   }
   else if (gs)
   {
      double sl = (StopLoss > 0) ? NormalizeDouble(Ask + StopLoss * pt, Digits) : 0.0;
      double tp = (effTpPts > 0) ? NormalizeDouble(Bid - effTpPts * pt, Digits) : 0.0;
      if (OrderSend(Symbol(), OP_SELL, lot, Bid, 30, sl, tp, CommentStr, Magic, 0, clrRed) > 0)
      {
         g_m30.doneBs = g_m30.curBs;
         g_activeSrc = 1;
         return true;
      }
   }
   return false;
}

//+------------------------------------------------------------------+
void OnTick()
{
   double   pt   = Point * D;
   datetime now  = TimeCurrent();
   bool     nbH1 = UpdateTF(g_h1, now, Bid);
   if (EnableM30_RGR || EnableM30SHK) UpdateTF(g_m30, now, Bid);
   if (EnableH2_RRR)  UpdateTF(g_h2, now, Bid);
   if (H4TrendEMA > 0 || EnableH4RRG || EnableM30SHK) UpdateTF(g_h4, now, Bid);
   if ((EnableH4RRG || EnableM30SHK) && D1TrendEMA > 0) UpdateTF(g_d1, now, Bid);

   int lastDir = 0;
   int openCnt = CountMyOrders(lastDir);

   if (openCnt > 0)
   {
      if (CheckBarFlipExit(nbH1, pt)) return;
      ManageBreakevenAndTrailing();
      if (TakeProfit > 0)
      {
         double netPnl = TotalMyNetProfit();
         double targetUsd = TotalMyLots() * TakeProfit;
         if (netPnl >= targetUsd)
         {
            CloseAllMyOrders();
            return;
         }
      }
      if (openCnt >= MaxOrders) return;
   }

   int hr  = TimeHour(now);
   int dow = TimeDayOfWeek(now);
   bool opened = TryOpenSlot(g_h1, PatternMask, EnableEngulfing, EnableSweep, EnablePinBar,
                             TimeStart, TimeEnd, OpenTime,
                             now, hr, dow, pt, 0, openCnt, lastDir);
   if (!opened && EnableH4RRG)
      opened = TryOpenH4RRG(now, hr, dow, pt, openCnt, lastDir);
   if (!opened && EnableM30SHK)
      opened = TryOpenM30SHK(now, hr, dow, pt, openCnt, lastDir);
   if (!opened && EnableM30_RGR)
      opened = TryOpenSlot(g_m30, (1 << 2), false, false, false,
                           M30TimeStart, TimeEnd, 1650,
                           now, hr, dow, pt, 1, openCnt, lastDir);
   if (!opened && EnableH2_RRR)
      TryOpenSlot(g_h2, (1 << 0), false, false, false,
                  H2TimeStart, 24, 6600,
                  now, hr, dow, pt, 2, openCnt, lastDir);
}
//+------------------------------------------------------------------+
