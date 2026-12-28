#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

struct Tick { uint32_t ts; int32_t bid; int32_t ask; };
struct DBar { double o, h, l, c; bool v; };

static const char* MONTHS[24] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct Spec {
    int id;
    const char* name;
    const char* label;
    const char* file;
    int pat_mask;
    int en_eng, h4_ema_n;
    int en_sweep;
    int en_pin, pin_pct;
    int en_m30, m30_ts, en_h2, h2_ts;
    int ts_hr, te_hr, op, mop, ot, delay, sl;
    double atr_tp;
    int be_tr, be_lk, tr1_s, tr1_d, tr2_s, tr2_d, tr3_s, tr3_d, smooth, mfe_keep;
    int ema_n;
    double min_b1, max_b1;
    int clv;
    double md_atr;
    int lhr, lbp, fri_hr, mon_hr, max_sp, bflip;
    double comm_usd;
    int slip_pts; // adverse slippage per fill (points)
};

struct TF {
    int tf_sec;
    DBar b[5]{};
    uint32_t cur_bs=0, next_bs=0, done_bs=UINT32_MAX;
    bool has_ema=false;
    double ema=0;
    double tr_ring[14]{}, tr_sum=0, atr=0;
    int tr_cnt=0, tr_idx=0;

    bool tick(uint32_t ts, double bid, int ema_n) {
        bool closed = false;
        if (ts >= next_bs) {
            uint32_t bs = (ts / (uint32_t)tf_sec) * (uint32_t)tf_sec;
            if (b[0].v && bs != cur_bs) {
                closed = true;
                if (ema_n > 0) {
                    double a = 2.0 / (ema_n + 1.0);
                    ema = has_ema ? (a * b[0].c + (1.0 - a) * ema) : b[0].c;
                    has_ema = true;
                }
                if (b[1].v) {
                    double tr = std::max({b[0].h - b[0].l, std::abs(b[0].h - b[1].c), std::abs(b[0].l - b[1].c)});
                    if (tr_cnt < 14) { tr_ring[tr_cnt++] = tr; tr_sum += tr; atr = tr_sum / tr_cnt; }
                    else { tr_sum -= tr_ring[tr_idx]; tr_ring[tr_idx] = tr; tr_sum += tr; tr_idx = (tr_idx + 1) % 14; atr = tr_sum / 14.0; }
                }
                for (int i=4; i>=1; i--) b[i] = b[i-1];
            }
            cur_bs = bs; next_bs = bs + (uint32_t)tf_sec;
            b[0] = {bid, bid, bid, bid, true};
        } else {
            if (bid > b[0].h) b[0].h = bid;
            if (bid < b[0].l) b[0].l = bid;
            b[0].c = bid;
        }
        return closed;
    }
};

struct DailyRec { uint32_t day; double eq; double dd; };

struct Eng {
    Spec s;
    TF h1{3600}, h4{14400};
    bool open=false; int dir=0;
    double op_px=0, sl_px=0, tp_px=0;
    double bal=10000, peak=10000, mdd=0, gp=0, gl=0;
    double m_start=10000, m_peak=10000, m_dd=0, m_gp=0, m_gl=0;
    int m_tr=0, m_wins=0, tr=0, wins=0, sl_h=0;
    std::array<double,24> mp{}, md{}, me{}, mgp{}, mgl{}, meq{};
    std::array<int,24> mtr{}, mwins{};
    uint32_t cur_day=UINT32_MAX; double d_eq=10000, d_dd=0;
    std::vector<DailyRec> daily;

    double opnl(double bid, double ask) const {
        if (!open) return 0.0;
        double px = dir==1 ? (bid - s.slip_pts) : (ask + s.slip_pts);
        return (dir==1 ? (px - op_px) : (op_px - px)) * 0.01 - s.comm_usd;
    }
    void close0(double px, bool is_sl) {
        double eff_px = dir==1 ? (px - s.slip_pts) : (px + s.slip_pts);
        double pnl = (dir==1 ? (eff_px - op_px) : (op_px - eff_px)) * 0.01 - s.comm_usd;
        bal += pnl;
        if (pnl >= 0.0) { gp += pnl; m_gp += pnl; wins++; m_wins++; }
        else { gl += -pnl; m_gl += -pnl; }
        if (is_sl) sl_h++;
        h1.done_bs = h1.cur_bs;
        open = false;
    }
    int calc_td(double prof) const {
        if (!s.smooth) {
            if (s.tr3_s>0 && prof>=s.tr3_s) return s.tr3_d;
            if (s.tr2_s>0 && prof>=s.tr2_s) return s.tr2_d;
            return s.tr1_d;
        }
        if (s.tr3_s>0 && prof>=s.tr3_s) return s.tr3_d;
        if (s.tr2_s>0 && prof>=s.tr2_s) {
            if (s.tr3_s > s.tr2_s) {
                double t = (prof - s.tr2_s) / (double)(s.tr3_s - s.tr2_s);
                return (int)std::llround(s.tr2_d + t * (s.tr3_d - s.tr2_d));
            }
            return s.tr2_d;
        }
        if (s.tr2_s > s.tr1_s) {
            double t = (prof - s.tr1_s) / (double)(s.tr2_s - s.tr1_s);
            return (int)std::llround(s.tr1_d + t * (s.tr2_d - s.tr1_d));
        }
        return s.tr1_d;
    }
    void step(uint32_t ts, double bid, double ask, bool rec_daily) {
        h1.tick(ts, bid, s.ema_n);
        if (s.h4_ema_n > 0) h4.tick(ts, bid, s.h4_ema_n);
        int hr = (int)((ts / 3600u) % 24u);
        int dow = (int)(((ts / 86400u) + 4u) % 7u);
        if (rec_daily) {
            uint32_t day = ts / 86400u;
            if (day != cur_day) {
                if (cur_day != UINT32_MAX) daily.push_back({cur_day, d_eq, d_dd});
                cur_day = day;
                double eq0 = bal + opnl(bid, ask);
                d_eq = eq0; d_dd = (peak > eq0) ? (peak - eq0) : 0.0;
            }
        }
        if (open) {
            if (tp_px != 0.0 && ((dir==1 && bid >= tp_px) || (dir==-1 && ask <= tp_px))) { close0(dir==1?bid:ask, false); goto eq; }
            if (sl_px != 0.0 && ((dir==1 && bid <= sl_px) || (dir==-1 && ask >= sl_px))) { close0(dir==1?bid:ask, dir==1?(sl_px<op_px):(sl_px>op_px)); goto eq; }
            {
                double prof = dir==1 ? (bid - op_px) : (op_px - ask);
                if (dir == 1) {
                    double tgt = sl_px;
                    if (s.be_tr>0 && prof >= s.be_tr) { double x = op_px + s.be_lk; if (tgt==0.0 || x > tgt) tgt = x; }
                    if (s.tr1_s>0 && prof >= s.tr1_s) {
                        double x = bid - calc_td(prof);
                        if (s.mfe_keep>0) { double mk = op_px + std::llround(prof*(s.mfe_keep/100.0)); if (mk > x) x = mk; }
                        if (x < bid && (tgt==0.0 || x >= tgt + 1.0)) tgt = x;
                    }
                    if (tgt > sl_px && tgt < bid) sl_px = tgt;
                } else {
                    double tgt = sl_px;
                    if (s.be_tr>0 && prof >= s.be_tr) { double x = op_px - s.be_lk; if (tgt==0.0 || x < tgt) tgt = x; }
                    if (s.tr1_s>0 && prof >= s.tr1_s) {
                        double x = ask + calc_td(prof);
                        if (s.mfe_keep>0) { double mk = op_px - std::llround(prof*(s.mfe_keep/100.0)); if (mk < x) x = mk; }
                        if (x > ask && (tgt==0.0 || x <= tgt - 1.0)) tgt = x;
                    }
                    if ((sl_px==0.0 || tgt < sl_px) && tgt > ask) sl_px = tgt;
                }
            }
        } else {
            if (!(hr >= s.ts_hr && hr < s.te_hr)) goto eq;
            if (!h1.b[4].v || h1.done_bs == h1.cur_bs) goto eq;
            int el = (int)(ts - h1.cur_bs);
            if (el < s.delay || el > s.ot) goto eq;
            if (dow == 5 && hr >= s.fri_hr) goto eq;
            if (s.mon_hr > 0 && dow == 1 && hr < s.mon_hr) goto eq;
            if ((ask - bid) > (double)s.max_sp + 1e-9) goto eq;
            double cb = h1.b[0].c - h1.b[0].o, cs = h1.b[0].o - h1.b[0].c;
            bool b_ok = (cb >= s.op - 1e-9 && (s.mop==0 || cb <= s.mop + 1e-9));
            bool s_ok = (cs >= s.op - 1e-9 && (s.mop==0 || cs <= s.mop + 1e-9));
            if (!b_ok && !s_ok) goto eq;
            bool gb=false, gs=false;
            double r1 = std::max(1.0, h1.b[1].h - h1.b[1].l);
            bool h4_b = (s.h4_ema_n <= 0 || !h4.has_ema) || (h4.b[1].c > h4.ema);
            bool h4_s = (s.h4_ema_n <= 0 || !h4.has_ema) || (h4.b[1].c < h4.ema);
            bool bc1=h1.b[1].c>h1.b[1].o, sc1=h1.b[1].c<h1.b[1].o;
            if (s.pat_mask && h1.b[3].o!=h1.b[3].c && h1.b[2].o!=h1.b[2].c && h1.b[1].o!=h1.b[1].c) {
                int bp = ((h1.b[3].c>h1.b[3].o)<<2)|((h1.b[2].c>h1.b[2].o)<<1)|(h1.b[1].c>h1.b[1].o);
                if (b_ok && ((s.pat_mask>>bp)&1)) gb=true;
                if (s_ok && ((s.pat_mask>>(7^bp))&1)) gs=true;
            }
            if (s.en_eng && h1.b[1].h>h1.b[2].h && h1.b[1].l<h1.b[2].l) {
                if (b_ok && bc1 && h4_b) gb=true;
                if (s_ok && sc1 && h4_s) gs=true;
            }
            if (s.en_sweep) {
                if (b_ok && h1.b[1].l<h1.b[2].l && h1.b[1].c>h1.b[2].c && bc1 && h4_b) gb=true;
                if (s_ok && h1.b[1].h>h1.b[2].h && h1.b[1].c<h1.b[2].c && sc1 && h4_s) gs=true;
            }
            if (s.en_pin) {
                double lw=std::min(h1.b[1].o,h1.b[1].c)-h1.b[1].l, uw=h1.b[1].h-std::max(h1.b[1].o,h1.b[1].c);
                if (b_ok && lw*100.0>=r1*s.pin_pct - 1e-9 && bc1 && h4_b) gb=true;
                if (s_ok && uw*100.0>=r1*s.pin_pct - 1e-9 && sc1 && h4_s) gs=true;
            }
            if (!gb && !gs) goto eq;
            if (h1.tr_cnt >= 5 && (r1 < h1.atr*s.min_b1 || r1 > h1.atr*s.max_b1)) goto eq;
            double cl = gb ? (h1.b[1].c - h1.b[1].l) : (h1.b[1].h - h1.b[1].c);
            if (cl * 100.0 < r1 * s.clv - 1e-9) goto eq;
            if (hr >= s.lhr && s.lbp>0 && h1.has_ema && std::abs(h1.b[1].c - h1.ema)*10000.0 > bid*s.lbp) goto eq;
            if (h1.has_ema && h1.tr_cnt >= 5 && std::abs(h1.b[1].c - h1.ema) > h1.atr*s.md_atr) goto eq;
            if (h1.has_ema) {
                if (gb && !(h1.b[1].c > h1.ema)) gb=false;
                if (gs && !(h1.b[1].c < h1.ema)) gs=false;
            }
            if (!gb && !gs) goto eq;
            dir = gb ? 1 : -1;
            op_px = gb ? (ask + s.slip_pts) : (bid - s.slip_pts);
            sl_px = s.sl > 0 ? (gb ? bid - s.sl : ask + s.sl) : 0.0;
            double etp = (s.atr_tp > 0 && h1.tr_cnt >= 5) ? std::llround(h1.atr * s.atr_tp) : 0.0;
            tp_px = etp > 0 ? (gb ? op_px + etp : op_px - etp) : 0.0;
            open = true; tr++; m_tr++;
        }
    eq:
        double eq = bal + opnl(bid, ask);
        if (eq > peak) peak = eq;
        double dd = peak - eq;
        if (dd > mdd) mdd = dd;
        if (eq > m_peak) m_peak = eq;
        if (m_peak - eq > m_dd) m_dd = m_peak - eq;
        if (rec_daily) { d_eq = eq; if (dd > d_dd) d_dd = dd; }
    }
    void beg(double b0, double a0) { double eq = bal + opnl(b0, a0); m_start = m_peak = eq; m_dd = 0; m_tr=0; m_wins=0; m_gp=0; m_gl=0; }
    void end(int mi, double b0, double a0) {
        double eq = bal + opnl(b0, a0);
        mp[mi] = eq - m_start; md[mi] = m_dd; me[mi] = mp[mi] / std::max(md[mi], 1.0);
        mtr[mi]=m_tr; mwins[mi]=m_wins; mgp[mi]=m_gp; mgl[mi]=m_gl; meq[mi]=eq;
    }
    void fin_daily() { if (cur_day != UINT32_MAX) daily.push_back({cur_day, d_eq, d_dd}); }
};

static std::string fmt_day(uint32_t day) {
    time_t t = (time_t)day * 86400; struct tm* g = gmtime(&t);
    char buf[16]; std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", g->tm_year+1900, g->tm_mon+1, g->tm_mday);
    return buf;
}

int main() {
    std::vector<Spec> bases = {
        {995001, "v6_ZeroSL_RE_h21",   "H1 · v6.0 Zero-SL Flagship (#995001 · 24/24)", "IS_Lime_v6_ZeroSL_Flagship_995001.set", 2, 1, 21, 0, 0, 50, 0,12,0,0, 12,21,200,900,3300,50,2500,0.48, 89,50,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
        {995002, "v6_ZeroSL_RE_h34",   "H1 · v6.0 Zero-SL MaxPF (#995002 · 24/24)",    "IS_Lime_v6_ZeroSL_MaxPF_995002.set",    2, 1, 34, 0, 0, 50, 0,12,0,0, 12,21,200,900,3300,50,2500,0.48, 89,50,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
        {995003, "v6_ZeroSL_RE_b60",   "H1 · v6.0 Zero-SL HighMed5 (#995003 · 24/24)", "IS_Lime_v6_ZeroSL_HighMed5_995003.set", 2, 1, 21, 0, 0, 50, 0,12,0,0, 12,21,200,900,3300,50,2500,0.48, 89,60,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
        {995004, "v6_ZeroSL_RE_h13",   "H1 · v6.0 Zero-SL PeakMed50 (#995004 · 24/24)","IS_Lime_v6_ZeroSL_PeakMed50_995004.set",2, 1, 13, 0, 0, 50, 0,12,0,0, 12,21,200,900,3300,50,2500,0.48, 89,50,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
        {995005, "v6_RESP_h21_b70",    "H1 · v6.0 Balanced 1-SL (#995005 · 24/24)",    "IS_Lime_v6_Balanced_1SL_995005.set",    2, 1, 21, 1, 1, 50, 0,12,0,0, 12,21,200,900,3300,50,2500,0.48, 89,70,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
        {995006, "v6_RESP_h21_sl4500", "H1 · v6.0 WideSL 0-SL (#995006 · 24/24)",      "IS_Lime_v6_WideSL_0SL_995006.set",      2, 1, 21, 1, 1, 50, 0,12,0,0, 12,21,200,900,3300,50,4500,0.48, 89,50,155,74,197,40,300,25,0, 0, 29,0.45,2.45,25,3.20,19,100,21,0,24,0, 0.07, 0},
    };
    // Expand commission ($0, $7, $10, $14) + slippage (+2, +5 pts at $7/lot)
    std::vector<Spec> specs;
    for (auto& b : bases) {
        Spec s0 = b; s0.id = b.id*100 + 0;  s0.comm_usd = 0.00; specs.push_back(s0);
        specs.push_back(b); // $7/lot base (records daily!)
        Spec s1 = b; s1.id = b.id*100 + 10; s1.comm_usd = 0.10; specs.push_back(s1);
        Spec s2 = b; s2.id = b.id*100 + 14; s2.comm_usd = 0.14; specs.push_back(s2);
        Spec sl2 = b; sl2.id = b.id*100 + 22; sl2.slip_pts = 2; specs.push_back(sl2);
        Spec sl5 = b; sl5.id = b.id*100 + 25; sl5.slip_pts = 5; specs.push_back(sl5);
    }

    std::vector<Eng> eng; eng.reserve(specs.size());
    for (auto& sp : specs) { Eng e; e.s = sp; eng.push_back(e); }

    std::vector<Tick> buf(1 << 17);
    double lb=0, la=0;
    for (int mi = 0; mi < 24; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTHS[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb"); bool st = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f); if (!n) break;
            if (!st) { for (auto& e : eng) e.beg(buf[0].bid, buf[0].ask); st = true; }
            #pragma omp parallel for schedule(static)
            for (size_t i = 0; i < eng.size(); i++) {
                bool rd = (eng[i].s.id >= 995001 && eng[i].s.id <= 995006);
                for (size_t k = 0; k < n; k++) eng[i].step(buf[k].ts, buf[k].bid, buf[k].ask, rd);
            }
            lb = buf[n-1].bid; la = buf[n-1].ask;
        }
        fclose(f);
        for (auto& e : eng) e.end(mi, lb, la);
    }
    for (auto& e : eng) if (e.s.id >= 995001 && e.s.id <= 995006) e.fin_daily();

    std::printf("=== V6.0 STRESS MATRIX (186,441,182 real ticks, exact IEEE-754 double) ===\n");
    std::printf("%-18s %-6s %2s %4s %2s %7s %6s %7s %7s %7s %7s %7s %7s %7s %7s\n",
        "Preset","Stress","WM","Trd","SL","Net$","DD$","PF","min","med5","med12","med15","med24","Net25","Net26");
    for (auto& e : eng) {
        int wm=0; double n25=0, n26=0;
        for (int i=0;i<24;i++){ if(e.mp[i]>0) wm++; if(i<12) n25+=e.mp[i]; else n26+=e.mp[i]; }
        auto v = e.me; std::sort(v.begin(), v.end());
        double net = e.bal+e.opnl(lb,la)-10000;
        double pf = e.gl>0 ? e.gp/e.gl : 999.0;
        char st[16];
        if (e.s.id <= 995006) std::snprintf(st,16,"$7 RT");
        else if (e.s.slip_pts>0) std::snprintf(st,16,"+%dpts",e.s.slip_pts);
        else std::snprintf(st,16,"$%.0f RT",e.s.comm_usd*100);
        std::printf("%-18s %-6s %2d %4d %2d %7.2f %6.2f %7.2f %+7.3f %+7.3f %+7.3f %+7.3f %+7.3f %7.2f %7.2f\n",
            e.s.name, st, wm, e.tr, e.sl_h, net, e.mdd, pf, v[0], v[2], 0.5*(v[5]+v[6]), v[7], 0.5*(v[11]+v[12]), n25, n26);
    }

    // Export JSON for all commission variants ($0, $7, $10, $14)
    FILE* jf = fopen("/tmp/opt/v6_export.json", "w");
    std::fprintf(jf, "{\n");
    bool first = true;
    for (auto& e : eng) {
        auto& s = e.s;
        if (s.slip_pts > 0) continue; // don't bloat presets dict with slippage variants
        if (!first) std::fprintf(jf, ",\n");
        first = false;
        int wm=0, wf=0, w25=0, w26=0;
        double n25=0, n26=0, sum_erf=0, worst_pnl=1e18;
        for (int i=0;i<24;i++){
            if (e.mp[i]>0){ wm++; if(i<23) wf++; if(i<12) w25++; else w26++; }
            if (i<12) n25+=e.mp[i]; else n26+=e.mp[i];
            sum_erf += e.me[i];
            if (e.mp[i] < worst_pnl) worst_pnl = e.mp[i];
        }
        auto v=e.me; std::sort(v.begin(), v.end());
        auto vf=std::vector<double>(e.me.begin(), e.me.begin()+23); std::sort(vf.begin(), vf.end());
        double net = e.bal+e.opnl(lb,la)-10000, dd = e.mdd;
        double tot_erf = net / std::max(dd, 1.0);
        double pf = e.gl>0 ? e.gp/e.gl : 999.0;
        double wr = e.tr>0 ? 100.0*e.wins/e.tr : 0.0;
        double med5=v[2], med5f=vf[2], med12=0.5*(v[5]+v[6]), med15=v[7], med15f=vf[7], med24=0.5*(v[11]+v[12]);
        std::fprintf(jf, "  \"%d\": {\n", s.id);
        std::fprintf(jf, "    \"label\": \"%s\",\n", s.label);
        std::fprintf(jf, "    \"config\": {\"id\":%d,\"tf\":\"H1\",\"tf_sec\":3600,\"StopLoss\":%d,\"TakeProfit\":0,\"TPPts\":0,\"AtrTP\":%.2f,\"OpenPoint\":%d,\"MaxOpenPoint\":%d,\"OpenTime\":%d,\"MinBarDelaySec\":%d,\"TimeStart\":%d,\"TimeEnd\":%d,\"FriCutoffHr\":%d,\"MonStartHr\":0,\"MaxOrders\":1,\"MaxSpread\":%d,\"BETrigger\":%d,\"BELock\":%d,\"TrailStart\":%d,\"TrailDist\":%d,\"TrailStep\":1,\"Trail2Start\":%d,\"Trail2Dist\":%d,\"Trail3Start\":%d,\"Trail3Dist\":%d,\"SmoothTrail\":0,\"MfeKeepPct\":%d,\"TrendEMA\":%d,\"MaxPrevBarBody\":0,\"MinPrevBarATR\":%.2f,\"MaxPrevBarATR\":%.2f,\"MinBar1CLV\":%d,\"MaxDistATR\":%.2f,\"LateHour\":%d,\"LateMaxDistBps\":%d,\"PatternMask\":%d,\"EnableEngulfing\":%s,\"H4TrendEMA\":%d,\"EnableSweep\":%s,\"EnablePinBar\":%s,\"PinWickPct\":%d,\"EnableM30_RGR\":false,\"M30TimeStart\":12,\"EnableH2_RRR\":false,\"H2TimeStart\":0,\"BarFlipExitPts\":0,\"Lots\":0.01,\"comm_rt\":%.2f},\n",
            s.id, s.sl, s.atr_tp, s.op, s.mop, s.ot, s.delay, s.ts_hr, s.te_hr, s.fri_hr, s.max_sp,
            s.be_tr, s.be_lk, s.tr1_s, s.tr1_d, s.tr2_s, s.tr2_d, s.tr3_s, s.tr3_d,
            s.mfe_keep, s.ema_n, s.min_b1, s.max_b1, s.clv, s.md_atr, s.lhr, s.lbp,
            s.pat_mask, s.en_eng?"true":"false", s.h4_ema_n, s.en_sweep?"true":"false", s.en_pin?"true":"false", s.pin_pct, s.comm_usd);
        std::fprintf(jf, "    \"summary\": {\"win_months_all\":%d,\"win_months_full\":%d,\"net_profit\":%.2f,\"max_dd\":%.2f,\"total_erf\":%.4f,\"worst_erf_all\":%.4f,\"worst_erf_full\":%.4f,\"median5_wc_erf_all\":%.4f,\"median5_wc_erf_full\":%.4f,\"median12_wc_erf_all\":%.4f,\"median15_wc_erf_all\":%.4f,\"median15_wc_erf_full\":%.4f,\"median24_wc_erf_all\":%.4f,\"avg_monthly_erf\":%.4f,\"worst_month_pnl\":%.2f,\"profit_factor\":%.4f,\"win_rate\":%.4f,\"total_trades\":%d,\"total_baskets\":%d,\"sl_baskets\":%d,\"tp_baskets\":%d,\"max_grid\":1,\"win_2025\":%d,\"win_2026\":%d,\"net_2025\":%.2f,\"net_2026\":%.2f},\n",
            wm, wf, net, dd, tot_erf, v[0], vf[0], med5, med5f, med12, med15, med15f, med24, sum_erf/24.0, worst_pnl, pf, wr, e.tr, e.tr, e.sl_h, e.tr-e.sl_h, w25, w26, n25, n26);
        std::fprintf(jf, "    \"months\": [");
        for (int i=0;i<24;i++)
            std::fprintf(jf, "{\"ym\":\"%s\",\"pnl\":%.2f,\"max_dd\":%.2f,\"erf\":%.4f,\"trades\":%d,\"baskets\":%d,\"wins\":%d,\"max_grid\":1,\"gp\":%.2f,\"gl\":%.2f,\"end_eq\":%.2f}%s",
                MONTHS[i], e.mp[i], e.md[i], e.me[i], e.mtr[i], e.mtr[i], e.mwins[i], e.mgp[i], e.mgl[i], e.meq[i], i==23?"":",");
        std::fprintf(jf, "],\n    \"daily\": [");
        if (s.id >= 995001 && s.id <= 995006)
            for (size_t k=0;k<e.daily.size();k++)
                std::fprintf(jf, "{\"date\":\"%s\",\"eq\":%.2f,\"dd\":%.2f}%s", fmt_day(e.daily[k].day).c_str(), e.daily[k].eq, e.daily[k].dd, k+1==e.daily.size()?"":",");
        std::fprintf(jf, "]\n  }");
    }
    std::fprintf(jf, "\n}\n");
    fclose(jf);
    return 0;
}
