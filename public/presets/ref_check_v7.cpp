#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#pragma pack(push, 1)
struct Tick { uint32_t ts; int32_t bid; int32_t ask; };
#pragma pack(pop)

static const char* MONTHS[24] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct RefCfg {
    int id;
    int sl, atp, op, ot, fri, mon, ms, mb1a, min_b1a, clv, mdista, lhr, lmdbps;
    int be_tr, be_lk, tr1_s, tr1_d, tr2_s, tr2_d, tr3_s, tr3_d, smooth_tr, mfe_keep;
    double comm;
};

static double nd2(double x) { return std::round(x * 100.0) / 100.0; }

struct RefPos {
    int dir;
    double open_px;
    double sl_px;
    double tp_px;
};

struct RefEngine {
    RefCfg cfg;
    double pt = 0.01;
    double mop = 900.0;
    int ema_p = 29, min_delay = 50, ts_hr = 12, te_hr = 21, tr_st = 1;

    double balance = 10000.0, peak_eq = 10000.0, max_dd = 0.0;
    double m_start = 10000.0, m_peak = 10000.0, m_dd = 0.0;
    double gp = 0.0, gl = 0.0;
    int trades = 0, baskets = 0, wins = 0, sl_hits = 0;
    double basket_pnl = 0.0;
    std::vector<RefPos> pos;
    std::array<double, 24> m_erf{};
    std::array<double, 24> m_pnl{};

    struct DBar { double o=0,h=0,l=0,c=0; bool v=false; };
    DBar b[4]{};
    uint32_t cur_bs = 0, next_bs = 0, done_bs = UINT32_MAX;
    bool has_ema = false;
    double ema_val = 0.0, alpha = 0.0;
    double tr_ring[14]{};
    double tr_sum = 0.0, atr14 = 0.0;
    int tr_cnt = 0, tr_idx = 0;

    void init(RefCfg c) {
        cfg = c;
        alpha = 2.0 / (ema_p + 1.0);
    }

    double open_pnl(double bid, double ask) const {
        double s = 0.0;
        for (const auto& p : pos) {
            double px = (p.dir == 1) ? bid : ask;
            s += (p.dir == 1 ? (px - p.open_px) : (p.open_px - px)) - cfg.comm;
        }
        return s;
    }

    void close_at(size_t idx, double px, bool is_sl) {
        const auto& p = pos[idx];
        double pnl = (p.dir == 1 ? (px - p.open_px) : (p.open_px - px)) - cfg.comm;
        balance += pnl;
        basket_pnl += pnl;
        if (pnl >= 0) gp += pnl; else gl += -pnl;
        done_bs = cur_bs;
        if (is_sl) sl_hits++;
        pos.erase(pos.begin() + idx);
        if (pos.empty()) {
            baskets++;
            if (basket_pnl >= 0) wins++;
            basket_pnl = 0.0;
        }
    }

    int calc_trail_dist(int prof_pts) const {
        if (cfg.smooth_tr == 0) {
            if (cfg.tr3_s > 0 && prof_pts >= cfg.tr3_s) return cfg.tr3_d;
            if (cfg.tr2_s > 0 && prof_pts >= cfg.tr2_s) return cfg.tr2_d;
            return cfg.tr1_d;
        }
        if (cfg.tr3_s > 0 && prof_pts >= cfg.tr3_s) return cfg.tr3_d;
        if (cfg.tr2_s > 0 && prof_pts >= cfg.tr2_s) {
            if (cfg.tr3_s > cfg.tr2_s) {
                double t = (double)(prof_pts - cfg.tr2_s) / (double)(cfg.tr3_s - cfg.tr2_s);
                return (int)std::llround(cfg.tr2_d + t * (cfg.tr3_d - cfg.tr2_d));
            }
            return cfg.tr2_d;
        }
        if (cfg.tr2_s > cfg.tr1_s) {
            double t = (double)(prof_pts - cfg.tr1_s) / (double)(cfg.tr2_s - cfg.tr1_s);
            return (int)std::llround(cfg.tr1_d + t * (cfg.tr2_d - cfg.tr1_d));
        }
        return cfg.tr1_d;
    }

    void step(uint32_t ts, int32_t ib, int32_t ia) {
        double bid = ib / 100.0, ask = ia / 100.0;
        if (ts >= next_bs) {
            uint32_t bs = (ts / 3600u) * 3600u;
            if (b[0].v && bs != cur_bs) {
                ema_val = has_ema ? (alpha * b[0].c + (1.0 - alpha) * ema_val) : b[0].c;
                has_ema = true;
                if (b[1].v) {
                    double tr = std::max({b[0].h - b[0].l,
                                          std::abs(b[0].h - b[1].c),
                                          std::abs(b[0].l - b[1].c)});
                    if (tr_cnt < 14) { tr_ring[tr_cnt++] = tr; tr_sum += tr; atr14 = tr_sum / tr_cnt; }
                    else { tr_sum -= tr_ring[tr_idx]; tr_ring[tr_idx] = tr; tr_sum += tr; tr_idx = (tr_idx + 1) % 14; atr14 = tr_sum / 14.0; }
                }
                b[3] = b[2]; b[2] = b[1]; b[1] = b[0];
            }
            cur_bs = bs; next_bs = bs + 3600u;
            b[0] = {bid, bid, bid, bid, true};
        } else {
            if (bid > b[0].h) b[0].h = bid;
            if (bid < b[0].l) b[0].l = bid;
            b[0].c = bid;
        }

        if (!pos.empty()) {
            for (size_t i = pos.size(); i-- > 0;) {
                auto& p = pos[i];
                if (p.tp_px > 0.0) {
                    if (p.dir == 1 && bid >= p.tp_px - 1e-9) { close_at(i, bid, false); continue; }
                    if (p.dir == -1 && ask <= p.tp_px + 1e-9) { close_at(i, ask, false); continue; }
                }
                if (p.sl_px > 0.0) {
                    if (p.dir == 1 && bid <= p.sl_px + 1e-9) { close_at(i, bid, p.sl_px < p.open_px - 1e-9); continue; }
                    if (p.dir == -1 && ask >= p.sl_px - 1e-9) { close_at(i, ask, p.sl_px > p.open_px + 1e-9); continue; }
                }
            }
            for (auto& p : pos) {
                int prof_pts = (int)std::llround(((p.dir == 1) ? (bid - p.open_px) : (p.open_px - ask)) / pt);
                if (p.dir == 1) {
                    double target = p.sl_px;
                    if (cfg.be_tr > 0 && prof_pts >= cfg.be_tr) {
                        double s = nd2(p.open_px + cfg.be_lk * pt);
                        if (target == 0.0 || s > target + 0.001) target = s;
                    }
                    if (cfg.tr1_s > 0 && prof_pts >= cfg.tr1_s) {
                        int td = calc_trail_dist(prof_pts);
                        double s = nd2(bid - td * pt);
                        if (cfg.mfe_keep > 0) {
                            int kpts = (prof_pts * cfg.mfe_keep) / 100;
                            double ks = nd2(p.open_px + kpts * pt);
                            if (ks > s + 0.001) s = ks;
                        }
                        if (s < bid - 1e-9 && (target == 0.0 || s >= target + tr_st * pt - 0.001)) target = s;
                    }
                    if (target > p.sl_px + 0.001 && target < bid - 1e-9) p.sl_px = target;
                } else {
                    double target = p.sl_px;
                    if (cfg.be_tr > 0 && prof_pts >= cfg.be_tr) {
                        double s = nd2(p.open_px - cfg.be_lk * pt);
                        if (target == 0.0 || s < target - 0.001) target = s;
                    }
                    if (cfg.tr1_s > 0 && prof_pts >= cfg.tr1_s) {
                        int td = calc_trail_dist(prof_pts);
                        double s = nd2(ask + td * pt);
                        if (cfg.mfe_keep > 0) {
                            int kpts = (prof_pts * cfg.mfe_keep) / 100;
                            double ks = nd2(p.open_px - kpts * pt);
                            if (ks < s - 0.001) s = ks;
                        }
                        if (s > ask + 1e-9 && (target == 0.0 || s <= target - tr_st * pt + 0.001)) target = s;
                    }
                    if ((p.sl_px == 0.0 || target < p.sl_px - 0.001) && target > ask + 1e-9) p.sl_px = target;
                }
            }
        } else {
            int hr = (int)((ts / 3600u) % 24u);
            int dow = (int)(((ts / 86400u) + 4u) % 7u);
            int el = (int)(ts - cur_bs);
            if (hr >= ts_hr && hr < te_hr && !(dow == 5 && hr >= cfg.fri) &&
                !(cfg.mon > 0 && dow == 1 && hr < cfg.mon) &&
                el >= min_delay && el <= cfg.ot && done_bs != cur_bs && b[3].v &&
                (ask - bid) <= cfg.ms * pt + 1e-6) {
                double cb = b[0].c - b[0].o, cs = b[0].o - b[0].c;
                bool gb = (b[3].o > b[3].c + 1e-9 && b[2].o > b[2].c + 1e-9 && b[1].o < b[1].c - 1e-9 &&
                           cb >= cfg.op * pt - 1e-6 && cb <= mop * pt + 1e-6);
                bool gs = (b[3].o < b[3].c - 1e-9 && b[2].o < b[2].c - 1e-9 && b[1].o > b[1].c + 1e-9 &&
                           cs >= cfg.op * pt - 1e-6 && cs <= mop * pt + 1e-6);
                if (gb || gs) {
                    bool ok = true;
                    if (cfg.min_b1a > 0 && tr_cnt >= 5 &&
                        (b[1].h - b[1].l) < atr14 * (cfg.min_b1a / 100.0) - 1e-9) ok = false;
                    if (ok && cfg.mb1a > 0 && tr_cnt >= 5 &&
                        (b[1].h - b[1].l) > atr14 * (cfg.mb1a / 100.0) + 1e-9) ok = false;
                    if (ok && cfg.clv > 0) {
                        double r1 = std::max(pt, b[1].h - b[1].l);
                        double clv = gb ? (b[1].c - b[1].l) : (b[1].h - b[1].c);
                        if (clv * 100.0 < r1 * cfg.clv - 1e-9) ok = false;
                    }
                    if (ok && hr >= cfg.lhr && cfg.lmdbps > 0 && has_ema &&
                        std::abs(b[1].c - ema_val) * 10000.0 > bid * cfg.lmdbps) ok = false;
                    if (ok && cfg.mdista > 0 && has_ema && tr_cnt >= 5 &&
                        std::abs(b[1].c - ema_val) > atr14 * (cfg.mdista / 100.0) + 1e-9) ok = false;
                    if (ok && has_ema) {
                        if (gb && !(b[1].c > ema_val)) gb = false;
                        if (gs && !(b[1].c < ema_val)) gs = false;
                    }
                    if (ok && (gb || gs)) {
                        int d = gb ? 1 : -1;
                        double op_px = gb ? ask : bid;
                        double sl_p = gb ? nd2(bid - cfg.sl * pt) : nd2(ask + cfg.sl * pt);
                        int eff_tp = 0;
                        if (cfg.atp > 0 && tr_cnt >= 5) {
                            eff_tp = (int)std::llround((atr14 / pt) * (cfg.atp / 100.0));
                        }
                        double tp_p = (eff_tp > 0) ? (gb ? nd2(op_px + eff_tp * pt) : nd2(op_px - eff_tp * pt)) : 0.0;
                        pos.push_back({d, op_px, sl_p, tp_p});
                        trades++;
                    }
                }
            }
        }

        if (pos.empty()) return;
        double eq = balance + open_pnl(bid, ask);
        if (eq > peak_eq) peak_eq = eq;
        if (peak_eq - eq > max_dd) max_dd = peak_eq - eq;
        if (eq > m_peak) m_peak = eq;
        if (m_peak - eq > m_dd) m_dd = m_peak - eq;
    }

    void begin_m(double b, double a) {
        double eq = balance + open_pnl(b, a);
        m_start = m_peak = eq; m_dd = 0.0;
    }
    void end_m(int mi, double b, double a) {
        double eq = balance + open_pnl(b, a);
        double pnl = eq - m_start;
        m_pnl[mi] = pnl;
        m_erf[mi] = pnl / std::max(m_dd, 1.0);
    }
};

int main() {
    std::vector<RefCfg> cfgs = {
        {800001,   2500,  0, 200, 2400, 20,  0, 24, 245,  0,  0, 320, 19, 100, 89, 50, 141, 74, 197, 40,   0,  0, 0,  0, 0.07},
        {880001,   2500, 48, 200, 3300, 21, 13, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 66, 197, 40, 300, 25, 1, 67, 0.07},
        {880003,   2500, 48, 200, 3300, 21,  0, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 74, 197, 40, 280, 25, 0,  0, 0.07},
        {880004,   2500, 48, 200, 3300, 21,  0, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 74, 197, 40, 300, 25, 0,  0, 0.07},
        {88000400, 2500, 48, 200, 3300, 21,  0, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 74, 197, 40, 300, 25, 0,  0, 0.00},
        {88000410, 2500, 48, 200, 3300, 21,  0, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 74, 197, 40, 300, 25, 0,  0, 0.10},
        {880005,   2500, 50, 200, 3300, 21,  0, 24, 245, 45, 25, 320, 19, 100, 89, 50, 155, 74, 197, 40, 300, 25, 0,  0, 0.07},
        {880006,   2500, 48, 200, 3300, 20,  0, 24, 245,  0,  0, 320, 19, 100, 89, 50, 155, 74, 197, 40, 280, 25, 1, 65, 0.07},
        {880008,   2500, 48, 200, 2400, 21,  0, 24, 245, 45,  0, 320, 19, 100, 89, 50, 165, 74, 197, 35,   0,  0, 0,  0, 0.07},
    };
    std::vector<RefEngine> eng(cfgs.size());
    for (size_t i = 0; i < cfgs.size(); i++) eng[i].init(cfgs[i]);

    std::vector<Tick> buf(1 << 17);
    int32_t lb = 0, la = 0;
    for (int mi = 0; mi < 24; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTHS[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb");
        bool started = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f);
            if (!n) break;
            if (!started) { for (auto& e : eng) e.begin_m(buf[0].bid / 100.0, buf[0].ask / 100.0); started = true; }
            #pragma omp parallel for schedule(static)
            for (size_t i = 0; i < eng.size(); i++) {
                for (size_t k = 0; k < n; k++) eng[i].step(buf[k].ts, buf[k].bid, buf[k].ask);
            }
            lb = buf[n - 1].bid; la = buf[n - 1].ask;
        }
        fclose(f);
        for (auto& e : eng) e.end_m(mi, lb / 100.0, la / 100.0);
    }

    std::printf("id,win_mo,net,max_dd,med5,med12,med15,med24,min_erf,pf,baskets,sl\n");
    for (const auto& e : eng) {
        double eq = e.balance + e.open_pnl(lb / 100.0, la / 100.0);
        int wm = 0; for (double p : e.m_pnl) if (p > 0) wm++;
        auto erfs = e.m_erf;
        std::sort(erfs.begin(), erfs.end());
        double med5 = erfs[2], med12 = 0.5 * (erfs[5] + erfs[6]), med15 = erfs[7], med24 = 0.5 * (erfs[11] + erfs[12]);
        double pf = e.gl > 0 ? e.gp / e.gl : 999.0;
        std::printf("%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d\n",
            e.cfg.id, wm, eq - 10000.0, e.max_dd, med5, med12, med15, med24, erfs[0], pf, e.baskets, e.sl_hits);
    }
    return 0;
}
