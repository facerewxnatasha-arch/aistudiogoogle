// Independent IEEE-754 double reference verifier for IS_Lime_EA_v2 v5.00
// Evaluates exact 186,441,182 ICTrading XAUUSD ticks (2025-01..2026-12) at 0.01 lot.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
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
    const char* file;
    int pat_mask;
    int en_eng, en_pin, pin_pct;
    int en_m30, m30_ts;
    int en_h2, h2_ts;
    int ts_hr, te_hr;
    int op, mop, ot, delay;
    int sl; double atr_tp;
    int be_tr, be_lk, tr1_s, tr1_d, tr2_s, tr2_d, tr3_s, tr3_d;
    int mfe_keep;
    int ema_n;
    double min_b1, max_b1;
    int clv;
    double md_atr;
    int lhr, lbp, fri_hr, max_sp;
    int bflip;
    double comm_usd; // round-turn $/0.01 lot (0.07 = $7/lot RT)
};

struct TF {
    int tf_sec;
    DBar b[4]{};
    uint32_t cur_bs = 0, next_bs = 0, done_bs = UINT32_MAX;
    bool has_ema = false;
    double ema = 0.0;
    double tr_ring[14]{}, tr_sum = 0.0, atr = 0.0;
    int tr_cnt = 0, tr_idx = 0;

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
                b[3] = b[2]; b[2] = b[1]; b[1] = b[0];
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

struct RefEng {
    Spec s;
    TF h1{3600}, m30{1800}, h2{7200};
    bool open = false; int dir = 0, src = 0;
    double op_px = 0.0, sl_px = 0.0, tp_px = 0.0;
    double bal = 10000.0, peak = 10000.0, mdd = 0.0, gp = 0.0, gl = 0.0;
    double m_start = 10000.0, m_peak = 10000.0, m_dd = 0.0;
    int tr = 0, wins = 0, sl_h = 0;
    std::array<double,24> m_pnl{}, m_dd_a{}, m_erf{};
    int src_cnt[3]{};

    double opnl(double bid, double ask) const {
        if (!open) return 0.0;
        double px = (dir == 1) ? bid : ask;
        double pts = (dir == 1) ? (px - op_px) : (op_px - px);
        return pts * 0.01 - s.comm_usd;
    }
    void close0(double px, bool is_sl) {
        double pts = (dir == 1) ? (px - op_px) : (op_px - px);
        double pnl = pts * 0.01 - s.comm_usd;
        bal += pnl;
        if (pnl >= 0.0) { gp += pnl; wins++; } else gl += -pnl;
        if (is_sl) sl_h++;
        if (src == 0) h1.done_bs = h1.cur_bs;
        else if (src == 1) m30.done_bs = m30.cur_bs;
        else h2.done_bs = h2.cur_bs;
        open = false;
    }
    bool try_open(TF& tf, int pat_mask, int en_eng, int en_pin, int ts_hr, int te_hr, int ot_sec,
                  uint32_t ts, int hr, int dow, double bid, double ask, int src_id) {
        if (!(hr >= ts_hr && hr < te_hr)) return false;
        if (!tf.b[3].v || tf.done_bs == tf.cur_bs) return false;
        int el = (int)(ts - tf.cur_bs);
        if (el < s.delay || el > ot_sec) return false;
        if (dow == 5 && hr >= s.fri_hr) return false;
        if ((ask - bid) > (double)s.max_sp + 1e-9) return false;
        double cb = tf.b[0].c - tf.b[0].o, cs = tf.b[0].o - tf.b[0].c;
        bool b_ok = (cb >= s.op - 1e-9 && (s.mop == 0 || cb <= s.mop + 1e-9));
        bool s_ok = (cs >= s.op - 1e-9 && (s.mop == 0 || cs <= s.mop + 1e-9));
        if (!b_ok && !s_ok) return false;

        bool gb = false, gs = false;
        double r1 = std::max(1.0, tf.b[1].h - tf.b[1].l);
        if (pat_mask && tf.b[3].o != tf.b[3].c && tf.b[2].o != tf.b[2].c && tf.b[1].o != tf.b[1].c) {
            int bp = ((tf.b[3].c > tf.b[3].o) << 2) | ((tf.b[2].c > tf.b[2].o) << 1) | (tf.b[1].c > tf.b[1].o);
            if (b_ok && ((pat_mask >> bp) & 1)) gb = true;
            if (s_ok && ((pat_mask >> (7 ^ bp)) & 1)) gs = true;
        }
        if (en_eng && tf.b[1].h > tf.b[2].h && tf.b[1].l < tf.b[2].l) {
            if (b_ok && tf.b[1].c > tf.b[1].o) gb = true;
            if (s_ok && tf.b[1].c < tf.b[1].o) gs = true;
        }
        if (en_pin) {
            double lw = std::min(tf.b[1].o, tf.b[1].c) - tf.b[1].l;
            double uw = tf.b[1].h - std::max(tf.b[1].o, tf.b[1].c);
            if (b_ok && lw * 100.0 >= r1 * s.pin_pct - 1e-9 && tf.b[1].c > tf.b[1].o) gb = true;
            if (s_ok && uw * 100.0 >= r1 * s.pin_pct - 1e-9 && tf.b[1].c < tf.b[1].o) gs = true;
        }
        if (!gb && !gs) return false;
        if (tf.tr_cnt >= 5 && s.min_b1 > 0 && r1 < tf.atr * s.min_b1) return false;
        if (tf.tr_cnt >= 5 && s.max_b1 > 0 && r1 > tf.atr * s.max_b1) return false;
        if (s.clv > 0) {
            double cl = gb ? (tf.b[1].c - tf.b[1].l) : (tf.b[1].h - tf.b[1].c);
            if (cl * 100.0 < r1 * s.clv - 1e-9) return false;
        }
        if (hr >= s.lhr && s.lbp > 0 && tf.has_ema && std::abs(tf.b[1].c - tf.ema) * 10000.0 > bid * s.lbp) return false;
        if (s.md_atr > 0 && tf.has_ema && tf.tr_cnt >= 5 && std::abs(tf.b[1].c - tf.ema) > tf.atr * s.md_atr) return false;
        if (s.ema_n > 0 && tf.has_ema) {
            if (gb && !(tf.b[1].c > tf.ema)) gb = false;
            if (gs && !(tf.b[1].c < tf.ema)) gs = false;
        }
        if (!gb && !gs) return false;

        dir = gb ? 1 : -1; src = src_id;
        op_px = gb ? ask : bid;
        sl_px = s.sl > 0 ? (gb ? bid - s.sl : ask + s.sl) : 0.0;
        double etp = (s.atr_tp > 0 && tf.tr_cnt >= 5) ? std::llround(tf.atr * s.atr_tp) : 0.0;
        tp_px = etp > 0 ? (gb ? op_px + etp : op_px - etp) : 0.0;
        open = true; tr++; src_cnt[src_id]++;
        return true;
    }
    void step(uint32_t ts, double bid, double ask) {
        bool nb_h1 = h1.tick(ts, bid, s.ema_n);
        if (s.en_m30) m30.tick(ts, bid, s.ema_n);
        if (s.en_h2) h2.tick(ts, bid, s.ema_n);
        int hr = (int)((ts / 3600u) % 24u);
        int dow = (int)(((ts / 86400u) + 4u) % 7u);

        if (open) {
            if (tp_px != 0.0 && ((dir == 1 && bid >= tp_px) || (dir == -1 && ask <= tp_px))) { close0(dir == 1 ? bid : ask, false); goto eq; }
            if (sl_px != 0.0 && ((dir == 1 && bid <= sl_px) || (dir == -1 && ask >= sl_px))) { close0(dir == 1 ? bid : ask, dir == 1 ? (sl_px < op_px) : (sl_px > op_px)); goto eq; }
            {
                double prof = (dir == 1) ? (bid - op_px) : (op_px - ask);
                if (nb_h1 && s.bflip > 0 && prof < 0.0) {
                    double body1 = h1.b[1].c - h1.b[1].o;
                    if ((dir == 1 && body1 <= -s.bflip) || (dir == -1 && body1 >= s.bflip)) { close0(dir == 1 ? bid : ask, true); goto eq; }
                }
                if (dir == 1) {
                    double tgt = sl_px;
                    if (s.be_tr > 0 && prof >= s.be_tr) { double x = op_px + s.be_lk; if (tgt == 0.0 || x > tgt) tgt = x; }
                    if (s.tr1_s > 0 && prof >= s.tr1_s) {
                        double td = (s.tr3_s > 0 && prof >= s.tr3_s) ? s.tr3_d : ((s.tr2_s > 0 && prof >= s.tr2_s) ? s.tr2_d : s.tr1_d);
                        double x = bid - td;
                        if (s.mfe_keep > 0) { double mk = op_px + std::llround(prof * (s.mfe_keep / 100.0)); if (mk > x) x = mk; }
                        if (x < bid && (tgt == 0.0 || x >= tgt + 1.0)) tgt = x;
                    }
                    if (tgt > sl_px && tgt < bid) sl_px = tgt;
                } else {
                    double tgt = sl_px;
                    if (s.be_tr > 0 && prof >= s.be_tr) { double x = op_px - s.be_lk; if (tgt == 0.0 || x < tgt) tgt = x; }
                    if (s.tr1_s > 0 && prof >= s.tr1_s) {
                        double td = (s.tr3_s > 0 && prof >= s.tr3_s) ? s.tr3_d : ((s.tr2_s > 0 && prof >= s.tr2_s) ? s.tr2_d : s.tr1_d);
                        double x = ask + td;
                        if (s.mfe_keep > 0) { double mk = op_px - std::llround(prof * (s.mfe_keep / 100.0)); if (mk < x) x = mk; }
                        if (x > ask && (tgt == 0.0 || x <= tgt - 1.0)) tgt = x;
                    }
                    if ((sl_px == 0.0 || tgt < sl_px) && tgt > ask) sl_px = tgt;
                }
            }
        } else {
            bool ok = try_open(h1, s.pat_mask, s.en_eng, s.en_pin, s.ts_hr, s.te_hr, s.ot, ts, hr, dow, bid, ask, 0);
            if (!ok && s.en_m30) ok = try_open(m30, (1<<2), 0, 0, s.m30_ts, s.te_hr, 1650, ts, hr, dow, bid, ask, 1);
            if (!ok && s.en_h2) ok = try_open(h2, (1<<0), 0, 0, s.h2_ts, 24, 6600, ts, hr, dow, bid, ask, 2);
        }
    eq:
        if (!open) return;
        double eq = bal + opnl(bid, ask);
        if (eq > peak) peak = eq; if (peak - eq > mdd) mdd = peak - eq;
        if (eq > m_peak) m_peak = eq; if (m_peak - eq > m_dd) m_dd = m_peak - eq;
    }
    void beg(double b0, double a0) { double eq = bal + opnl(b0, a0); m_start = m_peak = eq; m_dd = 0.0; }
    void end(int mi, double b0, double a0) {
        double eq = bal + opnl(b0, a0);
        m_pnl[mi] = eq - m_start; m_dd_a[mi] = m_dd;
        m_erf[mi] = m_pnl[mi] / std::max(m_dd_a[mi], 1.0);
    }
};

int main() {
    const int P001 = (1<<1);
    const int P016 = (1<<1)|(1<<0)|(1<<6); // 67 (0b01000011)
    std::vector<Spec> specs = {
        {990001, "v5.0 Peak med-50 (M30+H2+H1)",  "IS_Lime_v5_PeakMed50_990001.set",  P016, 0, 0, 50, 1, 13, 1, 2, 11, 21, 200, 380, 3300, 50, 2500, 0.48, 89, 78, 150, 40, 197, 40, 300, 25, 80, 29, 0.45, 2.45, 25, 3.20, 18, 80, 21, 20, 1200, 0.07},
        {990002, "v5.0 Balanced MTF (23/24)",    "IS_Lime_v5_Balanced_990002.set",   P016, 0, 0, 50, 1, 12, 1, 0, 11, 21, 200, 900, 3300, 50, 2500, 0.48, 98, 88, 155, 74, 197, 40, 300, 25,  0, 29, 0.45, 2.45, 25, 3.20, 18, 80, 21, 24, 1200, 0.07},
        {990003, "v5.0 MaxProfit 24/24 (EP)",    "IS_Lime_v5_MaxProfit24_990003.set",P016, 1, 1, 50, 1, 13, 1, 2, 11, 22, 200, 380, 3300, 50, 2500, 0.48, 95, 85, 155, 74, 197, 40, 300, 25, 80, 29, 0.45, 2.45, 25, 3.20, 18, 80, 21, 20, 1200, 0.07},
        {990004, "v5.0 MaxProfit Full 24/24",    "IS_Lime_v5_MaxFull24_990004.set",  P016, 1, 1, 50, 1, 12, 1, 0, 11, 22, 200, 900, 3300, 50, 2500, 0.48, 98, 88, 155, 74, 197, 40, 300, 25,  0, 29, 0.45, 2.45, 25, 3.20, 18, 80, 21, 24, 1200, 0.07},
        {990005, "v5.0 Pure-H1 24/24 (EP)",      "IS_Lime_v5_PureH1_24_990005.set",  P016, 1, 1, 50, 0, 12, 0, 0, 11, 22, 200, 900, 3300, 50, 2500, 0.48, 89, 50, 155, 74, 197, 40, 300, 25,  0, 29, 0.45, 2.45, 25, 3.20, 19,100, 21, 24, 1200, 0.07},
        {990006, "v5.0 Zero-SL UltraClean",      "IS_Lime_v5_ZeroSL_990006.set",     P001, 0, 0, 50, 0, 12, 0, 0, 12, 21, 200, 900, 3300, 50, 2500, 0.48, 89, 50, 155, 74, 197, 40, 300, 25, 80, 29, 0.45, 2.45, 25, 3.20, 19,100, 21, 24,    0, 0.07},
        {880004, "v4.0 Legacy Baseline",         "IS_Lime_v4_Balanced_880004.set",   P001, 0, 0, 50, 0, 12, 0, 0, 12, 21, 200, 900, 3300, 50, 2500, 0.48, 89, 50, 155, 74, 197, 40, 300, 25,  0, 29, 0.45, 2.45, 25, 3.20, 19,100, 21, 24,    0, 0.07},
    };
    std::vector<RefEng> eng;
    eng.reserve(specs.size());
    for (auto& s : specs) { RefEng r; r.s = s; eng.push_back(r); }

    std::vector<Tick> buf(1 << 17);
    double lb = 0.0, la = 0.0;
    for (int mi = 0; mi < 24; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTHS[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb"); bool st = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f); if (!n) break;
            if (!st) { for (auto& e : eng) e.beg((double)buf[0].bid, (double)buf[0].ask); st = true; }
            #pragma omp parallel for schedule(static)
            for (size_t i = 0; i < eng.size(); i++) {
                for (size_t k = 0; k < n; k++) eng[i].step(buf[k].ts, (double)buf[k].bid, (double)buf[k].ask);
            }
            lb = (double)buf[n-1].bid; la = (double)buf[n-1].ask;
        }
        fclose(f);
        for (auto& e : eng) e.end(mi, lb, la);
    }

    std::printf("EXACT IEEE-754 DOUBLE REFERENCE CHECK (186,441,182 real ticks, $7/lot RT):\n");
    std::printf("%-7s %-28s %2s %4s %2s %7s %6s %7s %7s %7s %7s %6s %7s %7s %6s\n",
                "ID","Name","WM","Trd","SL","Net$","DD$","med5","med12","med15","med24","min","Net25","Net26","PF");
    FILE* jf = fopen("/tmp/opt/v5_verified.json", "w");
    std::fprintf(jf, "[\n");
    for (size_t idx = 0; idx < eng.size(); idx++) {
        auto& e = eng[idx];
        int wm = 0; double n25 = 0.0, n26 = 0.0;
        for (int i = 0; i < 24; i++) { if (e.m_pnl[i] > 0.0) wm++; if (i < 12) n25 += e.m_pnl[i]; else n26 += e.m_pnl[i]; }
        auto v = e.m_erf; std::sort(v.begin(), v.end());
        double net = e.bal + e.opnl(lb, la) - 10000.0;
        double dd = e.mdd;
        double pf = e.gl > 0.0 ? e.gp / e.gl : 999.0;
        double med5 = v[2], med12 = 0.5*(v[5]+v[6]), med15 = v[7], med24 = 0.5*(v[11]+v[12]), mn = v[0];
        std::printf("%-7d %-28s %2d %4d %2d %7.2f %6.2f %7.4f %7.4f %7.4f %7.4f %6.4f %7.2f %7.2f %6.2f\n",
                    e.s.id, e.s.name, wm, e.tr, e.sl_h, net, dd, med5, med12, med15, med24, mn, n25, n26, pf);
        std::fprintf(jf, "  {\"id\":%d,\"name\":\"%s\",\"file\":\"%s\",\"wm\":%d,\"tr\":%d,\"wins\":%d,\"sl\":%d,\"net\":%.4f,\"dd\":%.4f,\"totErf\":%.4f,\"med5\":%.4f,\"med12\":%.4f,\"med15\":%.4f,\"med24\":%.4f,\"min\":%.4f,\"net25\":%.4f,\"net26\":%.4f,\"pf\":%.4f,\"h1\":%d,\"m30\":%d,\"h2\":%d,\"months\":[",
                     e.s.id, e.s.name, e.s.file, wm, e.tr, e.wins, e.sl_h, net, dd, net/std::max(dd,1.0), med5, med12, med15, med24, mn, n25, n26, pf, e.src_cnt[0], e.src_cnt[1], e.src_cnt[2]);
        for (int i = 0; i < 24; i++) {
            std::fprintf(jf, "{\"m\":\"%s\",\"pnl\":%.2f,\"dd\":%.2f,\"erf\":%.4f}%s", MONTHS[i], e.m_pnl[i], e.m_dd_a[i], e.m_erf[i], i==23?"":",");
        }
        std::fprintf(jf, "]}%s\n", idx + 1 == eng.size() ? "" : ",");
    }
    std::fprintf(jf, "]\n");
    fclose(jf);
    return 0;
}
