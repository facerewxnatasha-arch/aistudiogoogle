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
    int en_m30_shk, m30_shk_k, m30_ts_hr;
    int en_bb_h1, bb_period;
    double bb_sd;
    int en_sweep, en_pin, pin_pct;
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
    DBar b[16]{};
    uint32_t cur_bs=0, next_bs=0, done_bs=UINT32_MAX;
    bool has_ema=false; double ema=0;
    double tr_ring[14]{}, tr_sum=0, atr=0;
    int tr_cnt=0, tr_idx=0;
    double c_ring[20]{}; int c_cnt=0, c_idx=0; double sma20=0, sd20=0;
    bool tick(uint32_t ts, double bid, int ema_n, bool need_bb=false) {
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
                if (need_bb) {
                    c_ring[c_idx] = b[0].c; c_idx = (c_idx + 1) % 20; if (c_cnt < 20) c_cnt++;
                    if (c_cnt >= 20) {
                        double sm=0; for (int i=0;i<20;i++) sm+=c_ring[i]; sma20=sm/20.0;
                        double vr=0; for (int i=0;i<20;i++){ double d=c_ring[i]-sma20; vr+=d*d; } sd20=std::sqrt(vr/20.0);
                    }
                }
                for (int i=15; i>=1; i--) b[i] = b[i-1];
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
    TF m30{1800}, h1{3600}, h4{14400}, d1{86400};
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
        if (open_tf == 1) h1.done_bs = h1.cur_bs;
        else if (open_tf == 4) h4.done_bs = h4.cur_bs;
        else m30.done_bs = m30.cur_bs;
        open = false;
    }
    int calc_td(double prof) const {
        if (s.tr3_s>0 && prof>=s.tr3_s) return s.tr3_d;
        if (s.tr2_s>0 && prof>=s.tr2_s) return s.tr2_d;
        return s.tr1_d;
    }
    void step(uint32_t ts, double bid, double ask, bool rec_daily) {
        if (s.en_m30_shk) m30.tick(ts, bid, 0, false);
        h1.tick(ts, bid, s.ema_n, s.en_bb_h1 != 0);
        if (s.h4_ema_n > 0) h4.tick(ts, bid, s.h4_ema_n, false);
        if (s.d1_ema_n > 0) d1.tick(ts, bid, s.d1_ema_n, false);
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
            int min_hr = s.en_m30_shk ? std::min(s.ts_hr, s.m30_ts_hr) : s.ts_hr;
            if (!(hr >= min_hr && hr < s.te_hr)) goto eq;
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
            if (hr >= s.ts_hr) {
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
                        if (!gb && !gs && s.en_bb_h1 && h1.c_cnt >= 20 && h1.sd20 > 0) {
                            double lo = h1.sma20 - s.bb_sd * h1.sd20, hi = h1.sma20 + s.bb_sd * h1.sd20;
                            if (b_ok && h1.b[1].l < lo && h1.b[1].c > lo && bc1 && h4_b) gb=true;
                            if (s_ok && h1.b[1].h > hi && h1.b[1].c < hi && sc1 && h4_s) gs=true;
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
            }
            if (!sig && s.en_m30_shk && hr >= s.m30_ts_hr) {
                int el3 = (int)(ts - m30.cur_bs);
                if (m30.b[s.m30_shk_k + 2].v && m30.done_bs != m30.cur_bs && el3 >= 40 && el3 <= 1650 && h1.has_ema && h4.has_ema && d1.has_ema) {
                    double cb3 = m30.b[0].c - m30.b[0].o, cs3 = m30.b[0].o - m30.b[0].c;
                    bool b3 = (cb3 >= s.op - 1e-9 && (s.mop==0 || cb3 <= s.mop + 1e-9)) && h1_ema_b && h4_b && d1_b;
                    bool s3 = (cs3 >= s.op - 1e-9 && (s.mop==0 || cs3 <= s.mop + 1e-9)) && h1_ema_s && h4_s && d1_s;
                    if (b3 || s3) {
                        double lo=m30.b[2].l, hi=m30.b[2].h;
                        for (int j=3; j<=s.m30_shk_k+1; j++) { lo=std::min(lo,m30.b[j].l); hi=std::max(hi,m30.b[j].h); }
                        bool bc1=m30.b[1].c>m30.b[1].o, sc1=m30.b[1].c<m30.b[1].o;
                        if (b3 && bc1 && m30.b[1].l < lo && m30.b[1].c > lo) { sig=1; otf=30; }
                        else if (s3 && sc1 && m30.b[1].h > hi && m30.b[1].c < hi) { sig=-1; otf=30; }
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
};

struct Stats {
    int wm, wf, w25, w26;
    double net, dd, tot_erf, min_e, min_ef, m5, m5f, m12, m15, m15f, m24, avg_e, worst_pnl, pf, wr, n25, n26;
};

static Stats calc(const Eng& e) {
    Stats st{};
    std::vector<double> ea, ef;
    for (int i=0; i<24; i++) {
        if (e.mp[i] > 0) { st.wm++; if (i<12) st.w25++; else st.w26++; if (i<23) st.wf++; }
        if (i<12) st.n25 += e.mp[i]; else st.n26 += e.mp[i];
        ea.push_back(e.me[i]);
        if (i<23) ef.push_back(e.me[i]);
        st.avg_e += e.me[i];
        if (i==0 || e.mp[i] < st.worst_pnl) st.worst_pnl = e.mp[i];
    }
    st.avg_e /= 24.0;
    std::sort(ea.begin(), ea.end());
    std::sort(ef.begin(), ef.end());
    st.net = e.bal - 10000.0;
    st.dd = e.mdd;
    st.tot_erf = st.dd > 0.005 ? st.net / st.dd : 0.0;
    st.min_e = ea[0]; st.min_ef = ef[0];
    st.m5 = ea[2]; st.m5f = ef[2];
    st.m12 = ea[5];
    st.m15 = ea[7]; st.m15f = ef[7];
    st.m24 = 0.5*(ea[11]+ea[12]);
    st.pf = e.gl > 0 ? e.gp / e.gl : 9999.0;
    st.wr = e.tr > 0 ? 100.0 * e.wins / e.tr : 0.0;
    return st;
}

static std::string day_str(uint32_t day) {
    time_t t = (time_t)day * 86400;
    struct tm g; gmtime_r(&t, &g);
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", g.tm_year+1900, g.tm_mon+1, g.tm_mday);
    return buf;
}

static void write_preset_json(FILE* fp, const char* key, const Spec& s, const Eng& e, const Stats& st, bool with_daily) {
    fprintf(fp, "\"%s\":{", key);
    fprintf(fp, "\"label\":\"%s\",", s.label);
    fprintf(fp, "\"config\":{\"id\":%d,\"tf\":\"M30+H1+H4\",\"tf_sec\":3600,\"StopLoss\":%d,\"TakeProfit\":0,\"TPPts\":0,\"AtrTP\":%.2f,\"OpenPoint\":%d,\"MaxOpenPoint\":%d,\"OpenTime\":%d,\"MinBarDelaySec\":%d,\"TimeStart\":%d,\"TimeEnd\":%d,\"FriCutoffHr\":%d,\"MonStartHr\":%d,\"MaxOrders\":1,\"MaxSpread\":%d,\"BETrigger\":%d,\"BELock\":%d,\"TrailStart\":%d,\"TrailDist\":%d,\"TrailStep\":1,\"Trail2Start\":%d,\"Trail2Dist\":%d,\"Trail3Start\":%d,\"Trail3Dist\":%d,\"SmoothTrail\":%d,\"MfeKeepPct\":%d,\"TrendEMA\":%d,\"MaxPrevBarBody\":0,\"MinPrevBarATR\":%.2f,\"MaxPrevBarATR\":%.2f,\"MinBar1CLV\":%d,\"MaxDistATR\":%.2f,\"LateHour\":%d,\"LateMaxDistBps\":%d,\"PatternMask\":%d,\"EnableEngulfing\":%s,\"H4TrendEMA\":%d,\"EnableSHK\":%s,\"SHKBars\":%d,\"EnableKeyRev\":%s,\"EnableH4RRG\":%s,\"D1TrendEMA\":%d,\"EnableM30SHK\":%s,\"M30SHKBars\":%d,\"M30SHKTimeStart\":%d,\"EnableBBReclaim\":%s,\"BBPeriod\":%d,\"BBStdDev\":%.2f,\"EnableSweep\":%s,\"EnablePinBar\":%s,\"PinWickPct\":%d,\"EnableM30_RGR\":false,\"M30TimeStart\":12,\"EnableH2_RRR\":false,\"H2TimeStart\":0,\"BarFlipExitPts\":0,\"Lots\":0.01,\"comm_rt\":%.2f},",
            std::atoi(key), s.sl, s.atr_tp, s.op, s.mop, s.ot, s.delay, s.ts_hr, s.te_hr, s.fri_hr, s.mon_hr, s.max_sp,
            s.be_tr, s.be_lk, s.tr1_s, s.tr1_d, s.tr2_s, s.tr2_d, s.tr3_s, s.tr3_d, s.smooth, s.mfe_keep,
            s.ema_n, s.min_b1, s.max_b1, s.clv, s.md_atr, s.lhr, s.lbp, s.pat_mask,
            s.en_eng?"true":"false", s.h4_ema_n, s.en_shk?"true":"false", s.shk_k, s.en_key?"true":"false",
            s.en_h4rrg?"true":"false", s.d1_ema_n, s.en_m30_shk?"true":"false", s.m30_shk_k, s.m30_ts_hr,
            s.en_bb_h1?"true":"false", s.bb_period, s.bb_sd,
            s.en_sweep?"true":"false", s.en_pin?"true":"false", s.pin_pct, s.comm_usd);
    fprintf(fp, "\"summary\":{\"win_months_all\":%d,\"win_months_full\":%d,\"net_profit\":%.2f,\"max_dd\":%.2f,\"total_erf\":%.4f,\"worst_erf_all\":%.4f,\"worst_erf_full\":%.4f,\"median5_wc_erf_all\":%.4f,\"median5_wc_erf_full\":%.4f,\"median12_wc_erf_all\":%.4f,\"median15_wc_erf_all\":%.4f,\"median15_wc_erf_full\":%.4f,\"median24_wc_erf_all\":%.4f,\"avg_monthly_erf\":%.4f,\"worst_month_pnl\":%.2f,\"profit_factor\":%.4f,\"win_rate\":%.4f,\"total_trades\":%d,\"total_baskets\":%d,\"sl_baskets\":%d,\"tp_baskets\":%d,\"max_grid\":1,\"win_2025\":%d,\"win_2026\":%d,\"net_2025\":%.2f,\"net_2026\":%.2f},",
            st.wm, st.wf, st.net, st.dd, st.tot_erf, st.min_e, st.min_ef, st.m5, st.m5f, st.m12, st.m15, st.m15f, st.m24, st.avg_e, st.worst_pnl, st.pf, st.wr, e.tr, e.tr, e.sl_h, e.tr - e.sl_h, st.w25, st.w26, st.n25, st.n26);
    fprintf(fp, "\"months\":[");
    for (int i=0; i<24; i++) {
        fprintf(fp, "%s{\"ym\":\"%s\",\"pnl\":%.2f,\"max_dd\":%.2f,\"erf\":%.4f,\"trades\":%d,\"baskets\":%d,\"wins\":%d,\"max_grid\":1,\"gp\":%.2f,\"gl\":%.2f,\"end_eq\":%.2f}",
                i?",":"", MONTHS[i], e.mp[i], e.md[i], e.me[i], e.mtr[i], e.mtr[i], e.mwins[i], e.mgp[i], e.mgl[i], e.meq[i]);
    }
    fprintf(fp, "],\"daily\":[");
    if (with_daily) {
        for (size_t i=0; i<e.daily.size(); i++) {
            fprintf(fp, "%s{\"date\":\"%s\",\"eq\":%.2f,\"dd\":%.2f}", i?",":"", day_str(e.daily[i].day).c_str(), e.daily[i].eq, e.daily[i].dd);
        }
    }
    fprintf(fp, "]}");
}

int main() {
    std::vector<Spec> base = {
        {998001,"v8_0SL_Flagship","v8.0 Zero-SL Flagship (24/24 · 0 SL · +M30 SHK5 + BB20)","IS_Lime_v8_ZeroSL_Flagship_998001.set",
         2, 1,21, 1,5, 1, 1,10, 1,5,12, 1,20,2.0, 0,0,50, 12,21,200,600,3300,50,2500, 0.48, 80,55,155,74,197,40,300,25,0,0, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
        {998002,"v8_0SL_MaxMed5","v8.0 Zero-SL MaxMed5 (24/24 · 0 SL · MOP 900 · med5 +1.283)","IS_Lime_v8_ZeroSL_MaxMed5_998002.set",
         2, 1,21, 1,5, 1, 1,10, 1,5,12, 1,20,2.0, 0,0,50, 12,21,200,900,3300,50,2500, 0.48, 80,55,155,74,197,40,300,25,0,0, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
        {998003,"v8_0SL_HiFreq10h","v8.0 Zero-SL HiFreq (24/24 · 0 SL · 707 trd · M30 10h+)","IS_Lime_v8_ZeroSL_HiFreq_998003.set",
         2, 1,21, 1,5, 1, 1,10, 1,5,10, 1,20,2.0, 0,0,50, 12,21,200,600,3300,50,2500, 0.48, 80,55,155,74,197,40,300,25,0,0, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
        {998004,"v8_0SL_MaxPF","v8.0 Zero-SL MaxPF (24/24 · 0 SL · BE 80/70 · PF 455.04)","IS_Lime_v8_ZeroSL_MaxPF_998004.set",
         2, 1,21, 1,5, 1, 1,10, 1,5,12, 1,20,2.0, 0,0,50, 12,21,200,600,3300,50,2500, 0.48, 80,70,155,74,197,40,300,25,0,0, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
        {998005,"v8_0SL_Mfe60","v8.0 Zero-SL Mfe60 (24/24 · 0 SL · AtrTP 0 · Mfe 60%)","IS_Lime_v8_ZeroSL_Mfe60_998005.set",
         2, 1,21, 1,5, 1, 1,10, 1,5,12, 1,20,2.0, 0,0,50, 12,21,200,600,3300,50,2500, 0.00, 80,55,155,74,197,40,300,25,0,60, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
        {998006,"v8_0SL_SHK8","v8.0 Zero-SL SHK8 (24/24 · 0 SL · M30 SHK8 · med50 +2.115)","IS_Lime_v8_ZeroSL_SHK8_998006.set",
         2, 1,21, 1,5, 1, 1,10, 1,8,12, 1,20,2.0, 0,0,50, 12,21,200,600,3300,50,2500, 0.48, 80,55,155,74,197,40,300,25,0,0, 29, 0.45,2.45,25,3.20, 19,100,21,0,24, 0.07,0},
    };

    std::vector<Eng> engs;
    std::vector<bool> rec_d;
    std::vector<std::string> keys;
    // 4 commission variants per preset (00, base, 10, 14) + 2 slippage variants (+2pt, +5pt)
    for (const auto& sp : base) {
        for (int ci = 0; ci < 4; ci++) {
            Spec s = sp;
            double comms[4] = {0.00, 0.07, 0.10, 0.14};
            const char* sfxs[4] = {"00", "", "10", "14"};
            s.comm_usd = comms[ci]; s.slip_pts = 0;
            engs.push_back(Eng{s});
            rec_d.push_back(ci == 1);
            keys.push_back(std::to_string(sp.id) + sfxs[ci]);
        }
        for (int slp : {2, 5}) {
            Spec s = sp; s.comm_usd = 0.07; s.slip_pts = slp;
            engs.push_back(Eng{s});
            rec_d.push_back(false);
            keys.push_back(std::to_string(sp.id) + "_s" + std::to_string(slp));
        }
    }

    for (int m=0; m<24; m++) {
        std::string path = std::string("/tmp/tickdata/bin/") + MONTHS[m] + ".bin";
        FILE* f = fopen(path.c_str(), "rb");
        fseek(f, 0, SEEK_END); size_t n = ftell(f) / sizeof(Tick); fseek(f, 0, SEEK_SET);
        std::vector<Tick> tks(n);
        size_t got = fread(tks.data(), sizeof(Tick), n, f); (void)got; fclose(f);
        for (auto& e : engs) { e.m_start=e.bal; e.m_peak=e.bal; e.m_dd=0; e.m_gp=0; e.m_gl=0; e.m_tr=0; e.m_wins=0; }
        for (size_t i=0; i<n; i++) {
            double b = tks[i].bid, a = tks[i].ask; uint32_t ts = tks[i].ts;
            for (size_t k=0; k<engs.size(); k++) engs[k].step(ts, b, a, rec_d[k]);
        }
        for (size_t k=0; k<engs.size(); k++) {
            auto& e = engs[k];
            double pnl = e.bal - e.m_start;
            e.mp[m]=pnl; e.md[m]=e.m_dd; e.me[m]=e.m_dd>0.005?pnl/e.m_dd:(pnl>0?999.0:0.0);
            e.mgp[m]=e.m_gp; e.mgl[m]=e.m_gl; e.mtr[m]=e.m_tr; e.mwins[m]=e.m_wins; e.meq[m]=e.bal;
        }
    }
    for (size_t k=0; k<engs.size(); k++) {
        if (rec_d[k] && engs[k].cur_day != UINT32_MAX) engs[k].daily.push_back({engs[k].cur_day, engs[k].d_eq, engs[k].d_dd});
    }

    printf("%-16s %5s %4s %3s %8s %6s %7s %7s %7s %7s %7s %7s  %s\n",
           "Key","WM","Trd","SL","Net$","DD$","PF","min","med5","med12","med15","med24","25/26");
    FILE* jf = fopen("/tmp/opt/v8_export.json", "w");
    fprintf(jf, "{");
    bool first = true;
    for (size_t k=0; k<engs.size(); k++) {
        Stats st = calc(engs[k]);
        bool is_slip = keys[k].find("_s") != std::string::npos;
        if (!is_slip) {
            if (!first) fprintf(jf, ",");
            first = false;
            write_preset_json(jf, keys[k].c_str(), engs[k].s, engs[k], st, rec_d[k]);
        }
        printf("%-16s %2d/24 %4d %3d %+8.2f %6.2f %7.2f %+7.3f %+7.3f %+7.3f %+7.3f %+7.3f  %.2f/%.2f\n",
               keys[k].c_str(), st.wm, engs[k].tr, engs[k].sl_h, st.net, st.dd, st.pf,
               st.min_e, st.m5, st.m12, st.m15, st.m24, st.n25, st.n26);
    }
    fprintf(jf, "}\n");
    fclose(jf);
    printf("Exported /tmp/opt/v8_export.json\n");
    return 0;
}
