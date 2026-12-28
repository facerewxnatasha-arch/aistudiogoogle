#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Tick { uint32_t ts; int32_t bid; int32_t ask; };
struct Bar { int32_t o, h, l, c; bool v; };

static const char* MONTHS[24] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct Cfg {
    char name[36];
    uint16_t sig;
    int en_m30, en_h2;
    int ts_hr, te_hr, m30_ts, h2_ts;
    int op, mop, ot, delay;
    int sl, atp_x100;
    int be_tr, be_lk, tr1_s, tr1_d, tr2_s, tr2_d, tr3_s, tr3_d;
    int mfe_keep;
    int ema_n, min_b1, max_b1, clv;
    int md_atr, lhr, lbp, fri_hr, max_sp, pin_pct, bflip;
    int comm_c, slip_pts;
};

struct TFState {
    Bar b[4]{};
    uint32_t next_bs=0, cur_bs=0, done_bs=UINT32_MAX;
    bool has_ema=false; double ema=0;
    double tr_r[14]{}, tr_s=0, atr=0; int tr_c=0, tr_i=0;
    inline bool update(int tf_sec, uint32_t ts, int32_t bid, double a1) {
        bool nb = false;
        if (__builtin_expect(ts >= next_bs, 0)) {
            uint32_t bs = (ts / (uint32_t)tf_sec) * (uint32_t)tf_sec;
            if (b[0].v && bs != cur_bs) {
                nb = true;
                ema = has_ema ? (a1 * b[0].c + (1 - a1) * ema) : b[0].c; has_ema = true;
                if (b[1].v) {
                    double t = std::max({(double)(b[0].h - b[0].l), std::abs((double)(b[0].h - b[1].c)), std::abs((double)(b[0].l - b[1].c))});
                    if (tr_c < 14) { tr_r[tr_c++] = t; tr_s += t; atr = tr_s / tr_c; }
                    else { tr_s -= tr_r[tr_i]; tr_r[tr_i] = t; tr_s += t; tr_i = (tr_i + 1) % 14; atr = tr_s / 14.0; }
                }
                b[3]=b[2]; b[2]=b[1]; b[1]=b[0];
            }
            cur_bs = bs; next_bs = bs + (uint32_t)tf_sec;
            b[0] = {bid,bid,bid,bid,true};
        } else {
            if (bid > b[0].h) b[0].h = bid;
            if (bid < b[0].l) b[0].l = bid;
            b[0].c = bid;
        }
        return nb;
    }
};

struct Eng {
    Cfg c;
    TFState h1, m30, h2;
    uint32_t h_end=0; int cur_hr=0, cur_dow=0;
    double a1=0;
    bool open=false; int p_dir=0, p_src=0; int32_t p_op=0, p_sl=0, p_tp=0;
    int64_t bal=1000000, peak=1000000, mdd=0, gp=0, gl=0;
    int64_t m_start=1000000, m_peak=1000000, m_dd=0;
    int tr=0, wins=0, sl_h=0;
    std::array<double,24> m_pnl{}, m_mdd{}, m_erf{};

    void init(const Cfg& cfg) { c = cfg; a1 = 2.0 / (c.ema_n + 1.0); }
    inline int64_t opnl(int32_t bid, int32_t ask) const {
        if (!open) return 0;
        int32_t px = (p_dir == 1) ? bid : ask;
        return (p_dir == 1 ? (int64_t)(px - p_op) : (int64_t)(p_op - px)) - c.comm_c;
    }
    inline void close0(int32_t px, bool is_sl) {
        px = (p_dir == 1) ? (px - c.slip_pts) : (px + c.slip_pts);
        int64_t pnl = (p_dir == 1 ? (int64_t)(px - p_op) : (int64_t)(p_op - px)) - c.comm_c;
        bal += pnl;
        if (pnl >= 0) { gp += pnl; wins++; } else gl += -pnl;
        if (is_sl) sl_h++;
        if (p_src == 0) h1.done_bs = h1.cur_bs;
        else if (p_src == 1) m30.done_bs = m30.cur_bs;
        else h2.done_bs = h2.cur_bs;
        open = false;
    }
    inline bool check_entry(TFState& s, uint16_t sig, int ts_hr, int te_hr, int ot_sec,
                            uint32_t ts, int32_t bid, int32_t ask, int src) {
        if (!(cur_hr >= ts_hr && cur_hr < te_hr) || !s.b[3].v || s.done_bs == s.cur_bs) return false;
        int32_t el = (int32_t)(ts - s.cur_bs);
        if (el < c.delay || el > ot_sec || (cur_dow == 5 && cur_hr >= c.fri_hr) || (ask - bid) > c.max_sp) return false;
        int32_t cb = s.b[0].c - s.b[0].o, cs = s.b[0].o - s.b[0].c;
        bool b_ok = (cb >= c.op && (c.mop == 0 || cb <= c.mop));
        bool s_ok = (cs >= c.op && (c.mop == 0 || cs <= c.mop));
        if (!b_ok && !s_ok) return false;
        bool gb = false, gs = false;
        int32_t r1 = std::max(1, s.b[1].h - s.b[1].l);
        if ((sig & 0xFF) && s.b[3].o != s.b[3].c && s.b[2].o != s.b[2].c && s.b[1].o != s.b[1].c) {
            int bp = ((s.b[3].c > s.b[3].o) << 2) | ((s.b[2].c > s.b[2].o) << 1) | (s.b[1].c > s.b[1].o);
            if (b_ok && ((sig >> bp) & 1)) gb = true;
            if (s_ok && ((sig >> (7 ^ bp)) & 1)) gs = true;
        }
        if ((sig & (1<<8)) && s.b[1].h > s.b[2].h && s.b[1].l < s.b[2].l) {
            if (b_ok && s.b[1].c > s.b[1].o) gb = true;
            if (s_ok && s.b[1].c < s.b[1].o) gs = true;
        }
        if (sig & (1<<9)) {
            int32_t lw = std::min(s.b[1].o, s.b[1].c) - s.b[1].l;
            int32_t uw = s.b[1].h - std::max(s.b[1].o, s.b[1].c);
            if (b_ok && lw * 100 >= r1 * c.pin_pct && s.b[1].c > s.b[1].o) gb = true;
            if (s_ok && uw * 100 >= r1 * c.pin_pct && s.b[1].c < s.b[1].o) gs = true;
        }
        if (!gb && !gs) return false;
        if (s.tr_c >= 5 && (r1 < s.atr * (c.min_b1 / 100.0) || r1 > s.atr * (c.max_b1 / 100.0))) return false;
        int32_t cl = gb ? (s.b[1].c - s.b[1].l) : (s.b[1].h - s.b[1].c);
        if ((int64_t)cl * 100 < (int64_t)r1 * c.clv) return false;
        if (cur_hr >= c.lhr && c.lbp > 0 && s.has_ema && std::abs((double)s.b[1].c - s.ema) * 10000.0 > (double)bid * c.lbp) return false;
        if (c.md_atr > 0 && s.has_ema && s.tr_c >= 5 && std::abs(s.b[1].c - s.ema) > s.atr * (c.md_atr / 100.0)) return false;
        if (s.has_ema) { if (gb && !(s.b[1].c > s.ema)) gb = false; if (gs && !(s.b[1].c < s.ema)) gs = false; }
        if (!gb && !gs) return false;
        p_dir = gb ? 1 : -1; p_src = src;
        p_op = gb ? (ask + c.slip_pts) : (bid - c.slip_pts);
        p_sl = c.sl > 0 ? (gb ? bid - c.sl : ask + c.sl) : 0;
        int32_t etp = (c.atp_x100 > 0 && s.tr_c >= 5) ? (int32_t)std::llround(s.atr * (c.atp_x100 / 100.0)) : 0;
        p_tp = etp > 0 ? (gb ? p_op + etp : p_op - etp) : 0;
        open = true; tr++;
        return true;
    }
    inline void step(uint32_t ts, int32_t bid, int32_t ask) {
        bool nb_h1 = h1.update(3600, ts, bid, a1);
        if (c.en_m30) m30.update(1800, ts, bid, a1);
        if (c.en_h2) h2.update(7200, ts, bid, a1);
        if (__builtin_expect(ts >= h_end, 0)) {
            uint32_t hi = ts / 3600u; cur_hr = (int)(hi % 24u); cur_dow = (int)(((ts / 86400u) + 4u) % 7u);
            h_end = (hi + 1u) * 3600u;
        }
        if (open) {
            if (p_tp != 0 && ((p_dir == 1 && bid >= p_tp) || (p_dir == -1 && ask <= p_tp))) { close0(p_dir==1?bid:ask, false); goto eq; }
            if (p_sl != 0 && ((p_dir == 1 && bid <= p_sl) || (p_dir == -1 && ask >= p_sl))) { close0(p_dir==1?bid:ask, p_dir==1?(p_sl<p_op):(p_sl>p_op)); goto eq; }
            {
                int32_t prof = (p_dir == 1) ? (bid - p_op) : (p_op - ask);
                if (nb_h1 && c.bflip > 0 && prof < 0) {
                    int32_t body1 = h1.b[1].c - h1.b[1].o;
                    if ((p_dir == 1 && body1 <= -c.bflip) || (p_dir == -1 && body1 >= c.bflip)) { close0(p_dir==1?bid:ask, true); goto eq; }
                }
                if (p_dir == 1) {
                    int32_t tgt = p_sl;
                    if (c.be_tr > 0 && prof >= c.be_tr) { int32_t s = p_op + c.be_lk; if (tgt == 0 || s > tgt) tgt = s; }
                    if (c.tr1_s > 0 && prof >= c.tr1_s) {
                        int32_t td = (c.tr3_s > 0 && prof >= c.tr3_s) ? c.tr3_d : ((c.tr2_s > 0 && prof >= c.tr2_s) ? c.tr2_d : c.tr1_d);
                        int32_t s = bid - td;
                        if (c.mfe_keep > 0) { int32_t mk = p_op + (int32_t)std::llround(prof * (c.mfe_keep / 100.0)); if (mk > s) s = mk; }
                        if (s < bid && (tgt == 0 || s >= tgt + 1)) tgt = s;
                    }
                    if (tgt > p_sl && tgt < bid) p_sl = tgt;
                } else {
                    int32_t tgt = p_sl;
                    if (c.be_tr > 0 && prof >= c.be_tr) { int32_t s = p_op - c.be_lk; if (tgt == 0 || s < tgt) tgt = s; }
                    if (c.tr1_s > 0 && prof >= c.tr1_s) {
                        int32_t td = (c.tr3_s > 0 && prof >= c.tr3_s) ? c.tr3_d : ((c.tr2_s > 0 && prof >= c.tr2_s) ? c.tr2_d : c.tr1_d);
                        int32_t s = ask + td;
                        if (c.mfe_keep > 0) { int32_t mk = p_op - (int32_t)std::llround(prof * (c.mfe_keep / 100.0)); if (mk < s) s = mk; }
                        if (s > ask && (tgt == 0 || s <= tgt - 1)) tgt = s;
                    }
                    if ((p_sl == 0 || tgt < p_sl) && tgt > ask) p_sl = tgt;
                }
            }
        } else {
            bool ok = check_entry(h1, c.sig, c.ts_hr, c.te_hr, c.ot, ts, bid, ask, 0);
            if (!ok && c.en_m30) ok = check_entry(m30, (1<<2), c.m30_ts, c.te_hr, 1650, ts, bid, ask, 1);
            if (!ok && c.en_h2) ok = check_entry(h2, (1<<0), c.h2_ts, 24, 6600, ts, bid, ask, 2);
        }
    eq:
        if (!open) return;
        int64_t eq = bal + opnl(bid, ask);
        if (eq > peak) peak = eq; if (peak - eq > mdd) mdd = peak - eq;
        if (eq > m_peak) m_peak = eq; if (m_peak - eq > m_dd) m_dd = m_peak - eq;
    }
    void beg(int32_t b0, int32_t a0) { int64_t eq = bal + opnl(b0, a0); m_start = m_peak = eq; m_dd = 0; }
    void end(int mi, int32_t b0, int32_t a0) {
        int64_t eq = bal + opnl(b0, a0);
        m_pnl[mi] = (eq - m_start) / 100.0; m_mdd[mi] = m_dd / 100.0;
        m_erf[mi] = m_pnl[mi] / std::max(m_mdd[mi], 1.0);
    }
};

int main() {
    auto t0 = std::chrono::steady_clock::now();
    std::vector<Cfg> cfgs;
    auto mk = [&](const char* nm, uint16_t sig, int em30, int eh2, int ts, int te, int m3ts, int h2ts,
                  int mop, int bf, int bt, int bl, int t1s, int t1d, int mkp, int lhr, int lbp, int ms, int comm=7, int slip=0) {
        Cfg c{}; std::snprintf(c.name, sizeof(c.name), "%s", nm);
        c.sig=sig; c.en_m30=em30; c.en_h2=eh2; c.ts_hr=ts; c.te_hr=te; c.m30_ts=m3ts; c.h2_ts=h2ts;
        c.op=200; c.mop=mop; c.ot=3300; c.delay=50; c.sl=2500; c.atp_x100=48;
        c.be_tr=bt; c.be_lk=bl; c.tr1_s=t1s; c.tr1_d=t1d; c.tr2_s=197; c.tr2_d=40; c.tr3_s=300; c.tr3_d=25;
        c.mfe_keep=mkp; c.ema_n=29; c.min_b1=45; c.max_b1=245; c.clv=25;
        c.md_atr=320; c.lhr=lhr; c.lbp=lbp; c.fri_hr=21; c.max_sp=ms; c.pin_pct=50; c.bflip=bf;
        c.comm_c=comm; c.slip_pts=slip;
        return c;
    };

    const uint16_t S001 = 1<<1;
    const uint16_t S016 = (1<<1)|(1<<0)|(1<<6);
    const uint16_t S016EP = S016|(1<<8)|(1<<9);

    // 1. Fine BE grid on M3H2_016_full (trying to keep 23-24/24 AND hit med24 >= 3.0!)
    for (auto [bt, bl] : std::vector<std::pair<int,int>>{
        {90,78},{90,80},{92,78},{92,82},{94,80},{94,84},{96,82},{96,86},{98,84},{98,88},
        {95,82},{95,85},{95,88},{89,76},{89,78}
    }) {
        char nm[36]; std::snprintf(nm, sizeof(nm), "M3H2F_b%d_%d", bt, bl);
        cfgs.push_back(mk(nm, S016, 1, 1, 11, 21, 12, 0, 900, 1200, bt, bl, 155, 74, 0, 18, 80, 24));
    }
    // Same with mfe_keep=80 and tr1=150/40
    for (auto [bt, bl] : std::vector<std::pair<int,int>>{
        {89,78},{92,82},{94,84},{95,85},{96,86},{98,88}
    }) {
        char nm[36]; std::snprintf(nm, sizeof(nm), "M3H2P_b%d_%d", bt, bl);
        cfgs.push_back(mk(nm, S016, 1, 1, 11, 21, 13, 2, 900, 1200, bt, bl, 150, 40, 80, 18, 80, 24));
    }
    // 2. Fine BE grid on M3H2EP (24/24, $935+!)
    for (auto [bt, bl] : std::vector<std::pair<int,int>>{
        {92,82},{94,84},{95,85},{96,86},{98,88},{100,88},{102,90}
    }) {
        char nm[36]; std::snprintf(nm, sizeof(nm), "M3H2EPF_b%d_%d", bt, bl);
        cfgs.push_back(mk(nm, S016EP, 1, 1, 11, 22, 12, 0, 900, 1200, bt, bl, 155, 74, 0, 18, 80, 24));
    }
    // 3. Test 5 Champion Candidates at $0 / $7 / $10 / $14 commission AND +2/+5 pts slip!
    struct Spec { const char* tag; uint16_t sig; int em30, eh2, ts, te, m3ts, h2ts, mop, bf, bt, bl, t1s, t1d, mkp, lhr, lbp, ms; };
    std::vector<Spec> champs = {
        {"C1_M3H2_295",  S016,   1, 1, 11, 21, 13, 2, 380, 1200, 89, 78, 150, 40, 80, 18, 80, 20},
        {"C2_M3H2F_95",  S016,   1, 1, 11, 21, 12, 0, 900, 1200, 95, 85, 155, 74,  0, 18, 80, 24},
        {"C3_M3H2EP_24", S016EP, 1, 1, 11, 22, 13, 2, 380, 1200, 95, 85, 155, 74, 80, 18, 80, 20},
        {"C4_H1EP_24",   S016EP, 0, 0, 11, 22, 12, 0, 900, 1200, 89, 50, 155, 74,  0, 19,100, 24},
        {"C5_H1_001_0SL",S001,   0, 0, 12, 21, 12, 0, 900,    0, 89, 50, 155, 74, 80, 19,100, 24},
    };
    for (auto& s : champs) {
        for (int cm : {0, 7, 10, 14}) {
            char nm[36]; std::snprintf(nm, sizeof(nm), "%s_c%d", s.tag, cm);
            cfgs.push_back(mk(nm, s.sig, s.em30, s.eh2, s.ts, s.te, s.m3ts, s.h2ts, s.mop, s.bf, s.bt, s.bl, s.t1s, s.t1d, s.mkp, s.lhr, s.lbp, s.ms, cm, 0));
        }
        for (int slp : {2, 5}) {
            char nm[36]; std::snprintf(nm, sizeof(nm), "%s_s%d", s.tag, slp);
            cfgs.push_back(mk(nm, s.sig, s.em30, s.eh2, s.ts, s.te, s.m3ts, s.h2ts, s.mop, s.bf, s.bt, s.bl, s.t1s, s.t1d, s.mkp, s.lhr, s.lbp, s.ms, 7, slp));
        }
    }

    std::vector<Eng> eng(cfgs.size());
    for (size_t i = 0; i < cfgs.size(); i++) eng[i].init(cfgs[i]);
    std::vector<Tick> buf(1 << 17); int32_t lb=0, la=0;
    for (int mi = 0; mi < 24; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTHS[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb"); bool st = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f); if (!n) break;
            if (!st) { for (auto& e : eng) e.beg(buf[0].bid, buf[0].ask); st = true; }
            #pragma omp parallel for schedule(static)
            for (size_t i = 0; i < eng.size(); i++) {
                for (size_t k = 0; k < n; k++) eng[i].step(buf[k].ts, buf[k].bid, buf[k].ask);
            }
            lb = buf[n-1].bid; la = buf[n-1].ask;
        }
        fclose(f);
        for (auto& e : eng) e.end(mi, lb, la);
    }

    std::printf("%-20s %3s %5s %4s %7s %6s %7s %7s %7s %6s %7s %7s %6s\n",
                "Name","WM","Trd","SL","Net$","DD$","med24","med15","min","TotERF","Net25","Net26","PF");
    for (auto& e : eng) {
        int wm = 0; double n25 = 0, n26 = 0;
        for (int i = 0; i < 24; i++) { if (e.m_pnl[i] > 0) wm++; if (i < 12) n25 += e.m_pnl[i]; else n26 += e.m_pnl[i]; }
        auto v = e.m_erf; std::sort(v.begin(), v.end());
        double net = (e.bal + e.opnl(lb, la) - 1000000) / 100.0;
        double dd = e.mdd / 100.0;
        double pf = e.gl > 0 ? (double)e.gp / e.gl : 999.0;
        std::printf("%-20s %3d %5d %4d %7.1f %6.1f %7.3f %7.3f %7.3f %6.2f %7.1f %7.1f %6.1f\n",
                    e.c.name, wm, e.tr, e.sl_h, net, dd, 0.5*(v[11]+v[12]), v[7], v[0], net/std::max(dd,1.0), n25, n26, pf);
    }
    std::printf("Done %zu configs in %.1fs\n", cfgs.size(), std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count());
    return 0;
}
