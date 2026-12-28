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
    int en_shk, shk_k;
    int en_key;
    int en_h4rrg, d1_ema_n;
    int en_sweep;
    int en_pin, pin_pct;
    int ts_hr, te_hr, op, mop, ot, delay, sl;
    double atr_tp;
    int be_tr, be_lk, tr1_s, tr1_d, tr2_s, tr2_d, tr3_s, tr3_d, smooth, mfe_keep;
    int ema_n;
    double min_b1, max_b1;
    int clv;
    double md_atr;
    int lhr, lbp, fri_hr, mon_hr, max_sp;
    double comm_usd;
    int slip_pts;
};

struct TF {
    int tf_sec;
    DBar b[12]{};
    uint32_t cur_bs=0, next_bs=0, done_bs=UINT32_MAX;
    bool has_ema=false; double ema=0;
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
                for (int i=11; i>=1; i--) b[i] = b[i-1];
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
    TF h1{3600}, h4{14400}, d1{86400};
    bool open=false; int dir=0, open_tf=1;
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
        if (open_tf == 1) h1.done_bs = h1.cur_bs; else h4.done_bs = h4.cur_bs;
        open = false;
    }
    int calc_td(double prof) const {
        if (s.tr3_s>0 && prof>=s.tr3_s) return s.tr3_d;
        if (s.tr2_s>0 && prof>=s.tr2_s) return s.tr2_d;
        return s.tr1_d;
    }
    void step(uint32_t ts, double bid, double ask, bool rec_daily) {
        h1.tick(ts, bid, s.ema_n);
        if (s.h4_ema_n > 0) h4.tick(ts, bid, s.h4_ema_n);
        if (s.en_h4rrg && s.d1_ema_n > 0) d1.tick(ts, bid, s.d1_ema_n);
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
            if (dow == 5 && hr >= s.fri_hr) goto eq;
            if (s.mon_hr > 0 && dow == 1 && hr < s.mon_hr) goto eq;
            if ((ask - bid) > (double)s.max_sp + 1e-9) goto eq;
            bool h1_ema_b = !h1.has_ema || (h1.b[1].c > h1.ema);
            bool h1_ema_s = !h1.has_ema || (h1.b[1].c < h1.ema);
            bool h4_b = (s.h4_ema_n <= 0 || !h4.has_ema) || (h4.b[1].c > h4.ema);
            bool h4_s = (s.h4_ema_n <= 0 || !h4.has_ema) || (h4.b[1].c < h4.ema);
            bool d1_b = (s.d1_ema_n <= 0 || !d1.has_ema) || (d1.b[1].c > d1.ema);
            bool d1_s = (s.d1_ema_n <= 0 || !d1.has_ema) || (d1.b[1].c < d1.ema);

            int sig = 0, otf = 1;
            int el1 = (int)(ts - h1.cur_bs);
            if (h1.b[10].v && h1.done_bs != h1.cur_bs && el1 >= s.delay && el1 <= s.ot) {
                double cb = h1.b[0].c - h1.b[0].o, cs = h1.b[0].o - h1.b[0].c;
                bool b_ok = (cb >= s.op - 1e-9 && (s.mop==0 || cb <= s.mop + 1e-9));
                bool s_ok = (cs >= s.op - 1e-9 && (s.mop==0 || cs <= s.mop + 1e-9));
                if (b_ok || s_ok) {
                    bool gb=false, gs=false;
                    double r1 = std::max(1.0, h1.b[1].h - h1.b[1].l);
                    bool bc1=h1.b[1].c>h1.b[1].o, sc1=h1.b[1].c<h1.b[1].o;
                    if (s.pat_mask && h1.b[3].o!=h1.b[3].c && h1.b[2].o!=h1.b[2].c && h1.b[1].o!=h1.b[1].c) {
                        int bp = ((h1.b[3].c>h1.b[3].o)<<2)|((h1.b[2].c>h1.b[2].o)<<1)|(h1.b[1].c>h1.b[1].o);
                        if (b_ok && ((s.pat_mask>>bp)&1)) gb=true;
                        if (s_ok && ((s.pat_mask>>(7^bp))&1)) gs=true;
                    }
                    if (!gb && !gs && s.en_eng && h1.b[1].h>h1.b[2].h && h1.b[1].l<h1.b[2].l) {
                        if (b_ok && bc1 && h4_b) gb=true;
                        if (s_ok && sc1 && h4_s) gs=true;
                    }
                    if (!gb && !gs && s.en_shk) {
                        double lo=h1.b[2].l, hi=h1.b[2].h;
                        for (int j=3; j<=s.shk_k+1; j++) { lo=std::min(lo,h1.b[j].l); hi=std::max(hi,h1.b[j].h); }
                        if (b_ok && h1.b[1].l<lo && h1.b[1].c>lo && bc1) gb=true;
                        if (s_ok && h1.b[1].h>hi && h1.b[1].c<hi && sc1) gs=true;
                    }
                    if (!gb && !gs && s.en_key) {
                        double lo=std::min(h1.b[2].l,h1.b[3].l), hi=std::max(h1.b[2].h,h1.b[3].h);
                        if (b_ok && h1.b[1].l<lo && h1.b[1].c>hi && bc1) gb=true;
                        if (s_ok && h1.b[1].h>hi && h1.b[1].c<lo && sc1) gs=true;
                    }
                    if (!gb && !gs && s.en_sweep) {
                        if (b_ok && h1.b[1].l<h1.b[2].l && h1.b[1].c>h1.b[2].c && bc1 && h4_b) gb=true;
                        if (s_ok && h1.b[1].h>h1.b[2].h && h1.b[1].c<h1.b[2].c && sc1 && h4_s) gs=true;
                    }
                    if (!gb && !gs && s.en_pin) {
                        double lw=std::min(h1.b[1].o,h1.b[1].c)-h1.b[1].l, uw=h1.b[1].h-std::max(h1.b[1].o,h1.b[1].c);
                        if (b_ok && lw*100.0>=r1*s.pin_pct - 1e-9 && bc1 && h4_b) gb=true;
                        if (s_ok && uw*100.0>=r1*s.pin_pct - 1e-9 && sc1 && h4_s) gs=true;
                    }
                    if (gb || gs) {
                        bool ok = true;
                        if (h1.tr_cnt >= 5 && (r1 < h1.atr*s.min_b1 || r1 > h1.atr*s.max_b1)) ok=false;
                        double cl = gb ? (h1.b[1].c - h1.b[1].l) : (h1.b[1].h - h1.b[1].c);
                        if (cl * 100.0 < r1 * s.clv - 1e-9) ok=false;
                        if (hr >= s.lhr && s.lbp>0 && h1.has_ema && std::abs(h1.b[1].c - h1.ema)*10000.0 > bid*s.lbp) ok=false;
                        if (h1.has_ema && h1.tr_cnt >= 5 && std::abs(h1.b[1].c - h1.ema) > h1.atr*s.md_atr) ok=false;
                        if (h1.has_ema && ((gb && !h1_ema_b) || (gs && !h1_ema_s))) ok=false;
                        if (ok) { sig = gb ? 1 : -1; otf = 1; }
                    }
                }
            }
            if (!sig && s.en_h4rrg) {
                int el4 = (int)(ts - h4.cur_bs);
                if (h4.b[4].v && h4.done_bs != h4.cur_bs && el4 >= s.delay && el4 <= 13200) {
                    double cb4 = h4.b[0].c - h4.b[0].o, cs4 = h4.b[0].o - h4.b[0].c;
                    bool b4ok = (cb4 >= s.op - 1e-9 && (s.mop==0 || cb4 <= s.mop + 1e-9)) && h1_ema_b && h4_b && d1_b;
                    bool s4ok = (cs4 >= s.op - 1e-9 && (s.mop==0 || cs4 <= s.mop + 1e-9)) && h1_ema_s && h4_s && d1_s;
                    if ((b4ok || s4ok) && h4.b[3].o!=h4.b[3].c && h4.b[2].o!=h4.b[2].c && h4.b[1].o!=h4.b[1].c) {
                        int bp = ((h4.b[3].c>h4.b[3].o)<<2)|((h4.b[2].c>h4.b[2].o)<<1)|(h4.b[1].c>h4.b[1].o);
                        int hs = (b4ok && bp==1) ? 1 : ((s4ok && bp==6) ? -1 : 0);
                        if (hs) {
                            double r1 = std::max(1.0, h4.b[1].h - h4.b[1].l);
                            bool ok = true;
                            if (h4.tr_cnt >= 5 && (r1 < h4.atr*s.min_b1 || r1 > h4.atr*s.max_b1)) ok=false;
                            double cl = hs==1 ? (h4.b[1].c - h4.b[1].l) : (h4.b[1].h - h4.b[1].c);
                            if (cl * 100.0 < r1 * s.clv - 1e-9) ok=false;
                            if (hr >= s.lhr && s.lbp>0 && h1.has_ema && std::abs(h1.b[1].c - h1.ema)*10000.0 > bid*s.lbp) ok=false;
                            if (h4.has_ema && h4.tr_cnt >= 5 && std::abs(h4.b[1].c - h4.ema) > h4.atr*s.md_atr) ok=false;
                            if (ok) { sig = hs; otf = 4; }
                        }
                    }
                }
            }
            if (sig) {
                dir = sig; open_tf = otf;
                op_px = dir==1 ? (ask + s.slip_pts) : (bid - s.slip_pts);
                sl_px = dir==1 ? (op_px - s.sl) : (op_px + s.sl);
                tp_px = (s.atr_tp > 0 && h1.tr_cnt >= 5) ? (dir==1 ? (op_px + std::max(1.0, std::round(h1.atr*s.atr_tp))) : (op_px - std::max(1.0, std::round(h1.atr*s.atr_tp)))) : 0.0;
                tr++; m_tr++;
                open = true;
            }
        }
    eq:
        double eqv = bal + opnl(bid, ask);
        if (eqv > peak) peak = eqv;
        if (peak - eqv > mdd) mdd = peak - eqv;
        if (eqv > m_peak) m_peak = eqv;
        if (m_peak - eqv > m_dd) m_dd = m_peak - eqv;
        if (rec_daily) {
            d_eq = eqv;
            double ddd = (peak > eqv) ? (peak - eqv) : 0.0;
            if (ddd > d_dd) d_dd = ddd;
        }
    }
    void end_m(int mi, double eqv) {
        mp[mi] = eqv - m_start; md[mi] = m_dd;
        me[mi] = m_dd > 0.01 ? (mp[mi] / m_dd) : 0.0;
        mgp[mi] = m_gp; mgl[mi] = m_gl; meq[mi] = eqv;
        mtr[mi] = m_tr; mwins[mi] = m_wins;
        m_start = eqv; m_peak = eqv; m_dd = 0.0; m_gp = 0.0; m_gl = 0.0; m_tr = 0; m_wins = 0;
    }
};

static std::string day_str(uint32_t day) {
    time_t t = (time_t)day * 86400;
    struct tm* g = gmtime(&t);
    char b[16]; snprintf(b, sizeof(b), "%04d-%02d-%02d", g->tm_year+1900, g->tm_mon+1, g->tm_mday);
    return b;
}

static void write_json_entry(FILE* jf, const Eng& e, int out_id, const char* lbl, bool first) {
    auto v = e.me; std::sort(v.begin(), v.end());
    int wm=0, wf=0, w25=0, w26=0; double n25=0, n26=0, sum_e=0;
    for (int i=0; i<24; i++) {
        if (e.mp[i]>0) { wm++; if (i<23) wf++; if (i<12) w25++; else w26++; }
        if (i<12) n25+=e.mp[i]; else n26+=e.mp[i];
        sum_e += e.me[i];
    }
    auto vf = e.me; std::sort(vf.begin(), vf.begin()+23);
    double net = e.bal - 10000.0;
    double pf = e.gl>0 ? e.gp/e.gl : 9999.0;
    double wr = e.tr>0 ? (e.wins*100.0/e.tr) : 0.0;
    double wm_pnl = *std::min_element(e.mp.begin(), e.mp.end());
    const auto& s = e.s;
    if (!first) fprintf(jf, ",\n");
    fprintf(jf, "\"%d\":{\"label\":\"%s\",\"config\":{\"id\":%d,\"tf\":\"%s\",\"tf_sec\":3600,"
        "\"StopLoss\":%d,\"TakeProfit\":0,\"TPPts\":0,\"AtrTP\":%.2f,\"OpenPoint\":%d,\"MaxOpenPoint\":%d,"
        "\"OpenTime\":%d,\"MinBarDelaySec\":%d,\"TimeStart\":%d,\"TimeEnd\":%d,\"FriCutoffHr\":%d,\"MonStartHr\":%d,"
        "\"MaxOrders\":1,\"MaxSpread\":%d,\"BETrigger\":%d,\"BELock\":%d,\"TrailStart\":%d,\"TrailDist\":%d,"
        "\"TrailStep\":1,\"Trail2Start\":%d,\"Trail2Dist\":%d,\"Trail3Start\":%d,\"Trail3Dist\":%d,"
        "\"SmoothTrail\":%d,\"MfeKeepPct\":%d,\"TrendEMA\":%d,\"MaxPrevBarBody\":0,\"MinPrevBarATR\":%.2f,"
        "\"MaxPrevBarATR\":%.2f,\"MinBar1CLV\":%d,\"MaxDistATR\":%.2f,\"LateHour\":%d,\"LateMaxDistBps\":%d,"
        "\"PatternMask\":%d,\"EnableEngulfing\":%s,\"H4TrendEMA\":%d,\"EnableSHK\":%s,\"SHKBars\":%d,"
        "\"EnableKeyRev\":%s,\"EnableH4RRG\":%s,\"D1TrendEMA\":%d,\"EnableSweep\":%s,\"EnablePinBar\":%s,"
        "\"PinWickPct\":%d,\"EnableM30_RGR\":false,\"M30TimeStart\":12,\"EnableH2_RRR\":false,\"H2TimeStart\":0,"
        "\"BarFlipExitPts\":0,\"Lots\":0.01,\"comm_rt\":%.2f},",
        out_id, lbl, out_id, s.en_h4rrg ? "H1+H4" : "H1",
        s.sl, s.atr_tp, s.op, s.mop, s.ot, s.delay, s.ts_hr, s.te_hr, s.fri_hr, s.mon_hr,
        s.max_sp, s.be_tr, s.be_lk, s.tr1_s, s.tr1_d, s.tr2_s, s.tr2_d, s.tr3_s, s.tr3_d,
        s.smooth, s.mfe_keep, s.ema_n, s.min_b1, s.max_b1, s.clv, s.md_atr, s.lhr, s.lbp,
        s.pat_mask, s.en_eng?"true":"false", s.h4_ema_n, s.en_shk?"true":"false", s.shk_k,
        s.en_key?"true":"false", s.en_h4rrg?"true":"false", s.d1_ema_n,
        s.en_sweep?"true":"false", s.en_pin?"true":"false", s.pin_pct, s.comm_usd);

    fprintf(jf, "\"summary\":{\"win_months_all\":%d,\"win_months_full\":%d,\"net_profit\":%.2f,\"max_dd\":%.2f,"
        "\"total_erf\":%.4f,\"worst_erf_all\":%.4f,\"worst_erf_full\":%.4f,\"median5_wc_erf_all\":%.4f,"
        "\"median5_wc_erf_full\":%.4f,\"median12_wc_erf_all\":%.4f,\"median15_wc_erf_all\":%.4f,"
        "\"median15_wc_erf_full\":%.4f,\"median24_wc_erf_all\":%.4f,\"avg_monthly_erf\":%.4f,"
        "\"worst_month_pnl\":%.2f,\"profit_factor\":%.4f,\"win_rate\":%.4f,\"total_trades\":%d,"
        "\"total_baskets\":%d,\"sl_baskets\":%d,\"tp_baskets\":%d,\"max_grid\":1,"
        "\"win_2025\":%d,\"win_2026\":%d,\"net_2025\":%.2f,\"net_2026\":%.2f},\"months\":[",
        wm, wf, net, e.mdd, e.mdd>0?net/e.mdd:0, v[0], vf[0], v[2], vf[2], v[5], v[7], vf[7],
        (v[11]+v[12])*0.5, sum_e/24.0, wm_pnl, pf, wr, e.tr, e.tr, e.sl_h, e.tr - e.sl_h,
        w25, w26, n25, n26);

    for (int i=0; i<24; i++) {
        if (i) fprintf(jf, ",");
        fprintf(jf, "{\"ym\":\"%s\",\"pnl\":%.2f,\"max_dd\":%.2f,\"erf\":%.4f,\"trades\":%d,\"baskets\":%d,"
            "\"wins\":%d,\"max_grid\":1,\"gp\":%.2f,\"gl\":%.2f,\"end_eq\":%.2f}",
            MONTHS[i], e.mp[i], e.md[i], e.me[i], e.mtr[i], e.mtr[i], e.mwins[i], e.mgp[i], e.mgl[i], e.meq[i]);
    }
    fprintf(jf, "],\"daily\":[");
    for (size_t i=0; i<e.daily.size(); i++) {
        if (i) fprintf(jf, ",");
        fprintf(jf, "{\"date\":\"%s\",\"eq\":%.2f,\"dd\":%.2f}", day_str(e.daily[i].day).c_str(), e.daily[i].eq, e.daily[i].dd);
    }
    fprintf(jf, "]}");
}

int main() {
    std::vector<Spec> base = {
        {997001, "v7_Flag",  "v7.0 Zero-SL Flagship (24/24 · 0 SL · BE 80/55 · MOP 600)", "IS_Lime_v7_ZeroSL_Flagship_997001.set",
         2, 1,21, 1,5, 1, 1,10, 0, 0,50, 12,21, 200,600, 3300,50, 2500, 0.48, 80,55, 155,74,197,40,300,25, 0,0,  29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
        {997002, "v7_MaxM5", "v7.0 Zero-SL MaxMed5 (24/24 · 0 SL · BE 80/70 · PF 387.52)", "IS_Lime_v7_ZeroSL_MaxMed5_997002.set",
         2, 1,21, 1,5, 1, 1,10, 0, 0,50, 12,21, 200,900, 3300,50, 2500, 0.48, 80,70, 155,74,197,40,300,25, 0,0,  29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
        {997003, "v7_PureH1","v7.0 Zero-SL PureH1 (24/24 · 0 SL · No H4RRG/D1 · BE 89/50)", "IS_Lime_v7_ZeroSL_PureH1_997003.set",
         2, 1,21, 1,5, 1, 0,0,  0, 0,50, 12,21, 200,900, 3300,50, 2500, 0.48, 89,50, 155,74,197,40,300,25, 0,0,  29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
        {997004, "v7_Mfe60", "v7.0 Zero-SL Mfe60 (24/24 · 0 SL · AtrTP 0 · Mfe 60%)", "IS_Lime_v7_ZeroSL_Mfe60_997004.set",
         2, 1,21, 1,5, 1, 1,10, 0, 0,50, 12,21, 200,900, 3300,50, 2500, 0.00, 80,55, 155,74,197,40,300,25, 0,60, 29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
        {997005, "v7_Hi1SL", "v7.0 HighFreq 1-SL (24/24 · 713 trd · +SWP/PIN · SL 2500)", "IS_Lime_v7_HighFreq_1SL_997005.set",
         2, 1,21, 1,5, 1, 1,10, 1, 1,50, 12,21, 200,900, 3300,50, 2500, 0.48, 80,55, 155,74,197,40,300,25, 0,0,  29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
        {997006, "v7_Wide0", "v7.0 WideSL 0-SL (24/24 · 713 trd · 0 SL · SL 4500)", "IS_Lime_v7_WideSL_0SL_997006.set",
         2, 1,21, 1,5, 1, 1,10, 1, 1,50, 12,21, 200,900, 3300,50, 4500, 0.48, 80,55, 155,74,197,40,300,25, 0,0,  29, 0.45,2.45,25,3.20,19,100,21,0,24, 0.07, 0},
    };

    std::vector<Eng> engs;
    std::vector<int> out_ids;
    std::vector<std::string> out_lbls;
    std::vector<bool> rec_d;

    for (auto& sp : base) {
        double comms[4] = {0.0, 0.07, 0.10, 0.14};
        int suf[4] = {0, 7, 10, 14};
        for (int k=0; k<4; k++) {
            Spec sc = sp; sc.comm_usd = comms[k]; sc.slip_pts = 0;
            Eng e; e.s = sc; engs.push_back(std::move(e));
            out_ids.push_back(suf[k]==7 ? sp.id : (sp.id*100 + suf[k]));
            char b[200]; snprintf(b, sizeof(b), "%s [$%d/lot RT]", sp.label, suf[k]);
            out_lbls.push_back(suf[k]==7 ? sp.label : b);
            rec_d.push_back(suf[k]==7);
        }
        // Slippage tests (+2, +5 pts adverse per fill at $7/lot RT)
        for (int slp : {2, 5}) {
            Spec sc = sp; sc.comm_usd = 0.07; sc.slip_pts = slp;
            Eng e; e.s = sc; engs.push_back(std::move(e));
            out_ids.push_back(-1);
            char b[200]; snprintf(b, sizeof(b), "%s [+slip %dpt]", sp.name, slp);
            out_lbls.push_back(b);
            rec_d.push_back(false);
        }
    }

    static Tick buf[1<<18];
    for (int mi = 0; mi < 24; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTHS[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb");
        double lb=0, la=0;
        while (true) {
            size_t n = fread(buf, sizeof(Tick), 1<<18, f);
            if (!n) break;
            for (size_t i=0; i<n; i++) {
                lb = buf[i].bid; la = buf[i].ask;
                for (size_t k=0; k<engs.size(); k++) engs[k].step(buf[i].ts, lb, la, rec_d[k]);
            }
        }
        fclose(f);
        for (auto& e : engs) e.end_m(mi, e.bal + e.opnl(lb, la));
    }
    for (size_t k=0; k<engs.size(); k++) {
        if (rec_d[k] && engs[k].cur_day != UINT32_MAX) engs[k].daily.push_back({engs[k].cur_day, engs[k].d_eq, engs[k].d_dd});
    }

    printf("%-24s %2s %4s %2s %7s %6s %7s | %6s %6s %6s %6s %6s | %6s %6s\n",
           "TEST","WM","TRD","SL","NET$","DD$","PF","min","med5","med12","med15","med24","N25","N26");
    FILE* jf = fopen("/tmp/opt/v7_export.json", "w");
    fprintf(jf, "{\n");
    bool first = true;
    for (size_t k=0; k<engs.size(); k++) {
        auto& e = engs[k];
        auto v = e.me; std::sort(v.begin(), v.end());
        int wm=0; double n25=0, n26=0;
        for (int i=0; i<24; i++) { if (e.mp[i]>0) wm++; if (i<12) n25+=e.mp[i]; else n26+=e.mp[i]; }
        double pf = e.gl>0 ? e.gp/e.gl : 9999.0;
        printf("%-24s %2d %4d %2d %7.2f %6.2f %7.2f | %+6.3f %+6.3f %+6.3f %+6.3f %+6.3f | %6.2f %6.2f\n",
               out_ids[k]==-1 ? out_lbls[k].c_str() : (std::to_string(out_ids[k]) + " " + e.s.name).c_str(),
               wm, e.tr, e.sl_h, e.bal-10000, e.mdd, pf, v[0], v[2], v[5], v[7], (v[11]+v[12])*0.5, n25, n26);
        if (out_ids[k] != -1) {
            write_json_entry(jf, e, out_ids[k], out_lbls[k].c_str(), first);
            first = false;
        }
    }
    fprintf(jf, "\n}\n");
    fclose(jf);
    printf("EXPORTED /tmp/opt/v7_export.json\n");
    return 0;
}
