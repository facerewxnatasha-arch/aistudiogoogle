#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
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
    int tp, op, ot, ema, mb1b, fri, tr2s, tr2d;
};

static double nd2(double x) { return std::round(x * 100.0) / 100.0; }

struct RefPos {
    int dir;
    double open_px;
    double sl_px;
};

struct RefEngine {
    RefCfg cfg;
    double pt = 0.01;
    double sl_pts = 4000, mop = 900, be_tr = 89, be_lk = 50, tr_s = 141, tr_d = 74, tr_st = 1;
    double comm = 0.07;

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

    void init(RefCfg c) {
        cfg = c;
        alpha = 2.0 / (c.ema + 1.0);
    }

    double open_pnl(double bid, double ask) const {
        double s = 0.0;
        for (const auto& p : pos) {
            double px = (p.dir == 1) ? bid : ask;
            s += (p.dir == 1 ? (px - p.open_px) : (p.open_px - px)) - comm;
        }
        return s;
    }

    void close_at(size_t idx, double px, bool is_sl) {
        const auto& p = pos[idx];
        double pnl = (p.dir == 1 ? (px - p.open_px) : (p.open_px - px)) - comm;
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

    void step(uint32_t ts, int32_t ib, int32_t ia) {
        double bid = ib / 100.0, ask = ia / 100.0;
        if (ts >= next_bs) {
            uint32_t bs = (ts / 3600u) * 3600u;
            if (b[0].v && bs != cur_bs) {
                ema_val = has_ema ? (alpha * b[0].c + (1.0 - alpha) * ema_val) : b[0].c;
                has_ema = true;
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
                if (p.sl_px > 0.0) {
                    if (p.dir == 1 && bid <= p.sl_px + 1e-9) { close_at(i, bid, p.sl_px < p.open_px - 1e-9); continue; }
                    if (p.dir == -1 && ask >= p.sl_px - 1e-9) { close_at(i, ask, p.sl_px > p.open_px + 1e-9); continue; }
                }
            }
            for (auto& p : pos) {
                if (p.dir == 1) {
                    double prof = (bid - p.open_px) / pt;
                    if (prof >= be_tr - 1e-6) {
                        double s = nd2(p.open_px + be_lk * pt);
                        if (p.sl_px == 0.0 || s > p.sl_px + 0.001) p.sl_px = s;
                    }
                    if (prof >= cfg.tr2s - 1e-6) {
                        double s = nd2(bid - cfg.tr2d * pt);
                        if (p.sl_px == 0.0 || s >= p.sl_px + tr_st * pt - 0.001) p.sl_px = s;
                    } else if (prof >= tr_s - 1e-6) {
                        double s = nd2(bid - tr_d * pt);
                        if (p.sl_px == 0.0 || s >= p.sl_px + tr_st * pt - 0.001) p.sl_px = s;
                    }
                } else {
                    double prof = (p.open_px - ask) / pt;
                    if (prof >= be_tr - 1e-6) {
                        double s = nd2(p.open_px - be_lk * pt);
                        if (p.sl_px == 0.0 || s < p.sl_px - 0.001) p.sl_px = s;
                    }
                    if (prof >= cfg.tr2s - 1e-6) {
                        double s = nd2(ask + cfg.tr2d * pt);
                        if (p.sl_px == 0.0 || s <= p.sl_px - tr_st * pt + 0.001) p.sl_px = s;
                    } else if (prof >= tr_s - 1e-6) {
                        double s = nd2(ask + tr_d * pt);
                        if (p.sl_px == 0.0 || s <= p.sl_px - tr_st * pt + 0.001) p.sl_px = s;
                    }
                }
            }
            if (cfg.tp > 0 && !pos.empty()) {
                double fl = open_pnl(bid, ask);
                if (fl >= (cfg.tp * 0.01) * (double)pos.size() - 1e-9) {
                    while (!pos.empty()) close_at(pos.size() - 1, pos.back().dir == 1 ? bid : ask, false);
                }
            }
        } else {
            int hr = (int)((ts / 3600u) % 24u);
            int dow = (int)(((ts / 86400u) + 4u) % 7u);
            int el = (int)(ts - cur_bs);
            if (hr >= 12 && hr < 20 && !(dow == 5 && hr >= cfg.fri) &&
                el >= 50 && el <= cfg.ot && done_bs != cur_bs && b[3].v && (ask - bid) <= 0.50 + 1e-6) {
                if (cfg.mb1b == 0 || std::abs(b[1].c - b[1].o) <= cfg.mb1b * pt + 1e-6) {
                    double cb = b[0].c - b[0].o, cs = b[0].o - b[0].c;
                    bool gb = (b[3].o > b[3].c + 1e-9 && b[2].o > b[2].c + 1e-9 && b[1].o < b[1].c - 1e-9 &&
                               cb >= cfg.op * pt - 1e-6 && cb <= mop * pt + 1e-6 && (!has_ema || b[1].c > ema_val));
                    bool gs = (b[3].o < b[3].c - 1e-9 && b[2].o < b[2].c - 1e-9 && b[1].o > b[1].c + 1e-9 &&
                               cs >= cfg.op * pt - 1e-6 && cs <= mop * pt + 1e-6 && (!has_ema || b[1].c < ema_val));
                    if (gb || gs) {
                        int d = gb ? 1 : -1;
                        double op_px = gb ? ask : bid;
                        double sl_p = gb ? nd2(bid - sl_pts * pt) : nd2(ask + sl_pts * pt);
                        pos.push_back({d, op_px, sl_p});
                        trades++;
                        done_bs = cur_bs;
                    }
                }
            }
        }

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
        {550004,   0, 200, 2400, 29,    0, 20, 197, 40},
        {540002,   0, 200, 2400, 29,    0, 19, 197, 41},
        {550097,   0, 200, 3000, 29,    0, 20, 197, 41},
        {550125, 500, 200, 3600, 30, 1585, 20, 185, 40},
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
