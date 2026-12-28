#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#pragma pack(push, 1)
struct Tick { uint32_t ts; int32_t bid; int32_t ask; };
#pragma pack(pop)

static const int NUM_MONTHS = 24;
static const char* MONTH_NAMES[NUM_MONTHS] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct Config {
    int id = 0;
    int tf_sec = 3600;
    int stop_loss = 2500;
    int atr_sl_x100 = 0;
    int take_profit = 0;
    int tp_pts = 0;
    int atr_tp_x100 = 0;      // take profit = atr14 * atr_tp_x100 / 100
    int open_point = 200;
    int max_open_pt = 900;
    int op_bps = 0;
    int open_time = 2400;
    int min_delay_sec = 50;
    int time_start = 12;
    int time_end = 21;
    int fri_cutoff_hr = 20;
    int mon_start_hr = 0;     // if >0, skip Monday when hr < mon_start_hr
    int max_spread = 24;
    int trend_ema = 29;
    int slow_ema = 0;         // if >0, require fast ema > slow ema for buy (or < for sell)
    int ema_slope = 0;
    int h4_ema = 0;
    int max_b0_eff_pct = 0;   // if >0, require body*100 >= range*max_b0_eff_pct
    int max_b0_rng_atr = 0;   // if >0, skip if (b0.h-b0.l) > atr14 * val / 100
    int min_b1_body = 0;
    int min_b1_atr_x100 = 0;  // skip if (b1.h-b1.l) < atr14 * val / 100
    int max_b1_atr_x100 = 245;
    int max_b2_atr_x100 = 0;  // skip if (b2.h-b2.l) > atr14 * val / 100
    int b1_clv_min = 0;       // skip if bar[1] close location < pct (0..100)
    int max_dist_atr_x100 = 320;
    int late_hr = 19;
    int late_mdbps = 100;
    int min_atr_pts = 0;      // min closed-bar atr14 in points
    int max_atr_pts = 0;      // max closed-bar atr14 in points
    int be1_tr = 89, be1_lk = 50;
    int atr_be_x100 = 0;      // if >0, eff_be1_tr = max(be1_tr, llround(atr14 * val / 100))
    int stale_sec = 0;        // after stale_sec in trade, drop BE trigger to stale_be_tr/lk
    int stale_be_tr = 0, stale_be_lk = 0;
    int tr1_s = 141, tr1_d = 74, tr_st = 1;
    int tr2_s = 197, tr2_d = 40;
    int tr3_s = 0, tr3_d = 0;
    int atr_tr2d_x100 = 0;    // if >0, eff_tr2_d = max(tr2_d, llround(atr14 * val / 100))
    int smooth_tr = 0;
    int mfe_keep = 0;
    int max_orders = 1, grid_step = 1000;
    int comm_cents = 7;
    int mfe_keep_s = 0;
    int atr_op_x100 = 0;
    int late_bar_op = 0;
    int be2_tr = 0, be2_lk = 0;
};

struct Bar { uint32_t bs = 0; int32_t o = 0, h = 0, l = 0, c = 0; bool valid = false; };
struct Pos { int dir = 0; int32_t open = 0, sl = 0, tp = 0; uint32_t open_ts = 0; };
struct MonthStat {
    double pnl = 0, max_dd = 0, erf = 0, gp = 0, gl = 0, end_eq = 10000.0;
    int trades = 0, baskets = 0, wins = 0, max_grid = 0;
};
struct Summary {
    Config cfg;
    int win_all = 0, win_full = 0;
    double net = 0, max_dd = 0, total_erf = 0;
    double min_erf = 0, med5_erf = 0, med12_erf = 0, med15_erf = 0, med24_erf = 0, avg_erf = 0;
    double pf = 0, wr = 0;
    int trades = 0, baskets = 0, sl_hits = 0, max_grid = 0;
    std::array<MonthStat, NUM_MONTHS> months{};
    struct DailyPt { uint32_t t; double eq; double dd; };
    std::vector<DailyPt> daily;
};

struct State {
    Config cfg;
    int64_t balance_c = 1000000, peak_eq_c = 1000000, max_dd_c = 0;
    int64_t m_start_eq_c = 1000000, m_peak_eq_c = 1000000, m_max_dd_c = 0;
    int64_t gp_c = 0, gl_c = 0, m_gp_c = 0, m_gl_c = 0;
    int trades = 0, baskets = 0, win_baskets = 0, sl_hits = 0, max_grid = 0;
    int m_trades = 0, m_baskets = 0, m_wins = 0, m_max_grid = 0;
    std::vector<Pos> pos;
    int64_t basket_realized_c = 0;

    uint32_t cur_bar_start = 0, next_bar_start = 0, entry_start_ts = 0, entry_deadline = 0, bar_done_ts = UINT32_MAX;
    Bar b[4]{};

    uint32_t h4_cur = 0, h4_next = 0;
    Bar h4_b0{}, h4_b1{};
    double h4_ema_val = 0.0, h4_alpha = 0.0;
    bool has_h4_ema = false;

    uint32_t hour_end_ts = 0;
    int cur_hour = 0, cur_dow = 0;
    bool hour_in_sess = false;

    bool has_ema = false, has_prev_ema = false, has_slow_ema = false;
    double ema = 0.0, prev_ema = 0.0, ema_alpha = 0.0;
    double slow_ema_val = 0.0, slow_alpha = 0.0;

    bool need_atr = false;
    double tr_ring[14]{}, tr_sum = 0.0, atr14 = 0.0;
    int tr_cnt = 0, tr_idx = 0;

    bool rec_daily = false;
    uint32_t cur_day = UINT32_MAX;
    int64_t day_eq_c = 1000000, day_dd_c = 0;
    std::vector<Summary::DailyPt> daily;
    std::array<MonthStat, NUM_MONTHS> months{};

    void init(const Config& c, bool record_daily) {
        cfg = c; rec_daily = record_daily;
        if (c.trend_ema > 0) ema_alpha = 2.0 / (c.trend_ema + 1.0);
        if (c.slow_ema > 0) slow_alpha = 2.0 / (c.slow_ema + 1.0);
        if (c.h4_ema > 0) h4_alpha = 2.0 / (c.h4_ema + 1.0);
        need_atr = (c.atr_sl_x100 > 0 || c.min_b1_atr_x100 > 0 || c.max_b1_atr_x100 > 0 ||
                    c.max_b2_atr_x100 > 0 || c.max_dist_atr_x100 > 0 || c.max_b0_rng_atr > 0 ||
                    c.min_atr_pts > 0 || c.max_atr_pts > 0 || c.atr_tp_x100 > 0 ||
                    c.atr_be_x100 > 0 || c.atr_tr2d_x100 > 0 || c.atr_op_x100 > 0);
        pos.reserve(4);
    }

    inline int64_t open_pnl_c(int32_t bid, int32_t ask) const {
        int64_t s = 0;
        for (const auto& o : pos) {
            int32_t px = (o.dir == 1) ? bid : ask;
            s += (o.dir == 1 ? (int64_t)(px - o.open) : (int64_t)(o.open - px)) - cfg.comm_cents;
        }
        return s;
    }

    inline void close_pos(size_t idx, int32_t exit_px, bool is_sl) {
        const Pos& o = pos[idx];
        int64_t pnl = (o.dir == 1 ? (int64_t)(exit_px - o.open) : (int64_t)(o.open - exit_px)) - cfg.comm_cents;
        balance_c += pnl; basket_realized_c += pnl;
        if (pnl >= 0) { gp_c += pnl; m_gp_c += pnl; } else { gl_c += -pnl; m_gl_c += -pnl; }
        bar_done_ts = cur_bar_start;
        if (is_sl) sl_hits++;
        pos.erase(pos.begin() + idx);
        if (pos.empty()) {
            baskets++; m_baskets++;
            if (basket_realized_c >= 0) { win_baskets++; m_wins++; }
            basket_realized_c = 0;
        }
    }

    inline int32_t calc_trail_dist(int32_t prof, int32_t eff_tr2_d) const {
        if (cfg.smooth_tr == 0) {
            if (cfg.tr3_s > 0 && prof >= cfg.tr3_s) return cfg.tr3_d;
            if (cfg.tr2_s > 0 && prof >= cfg.tr2_s) return eff_tr2_d;
            return cfg.tr1_d;
        }
        if (cfg.tr3_s > 0 && prof >= cfg.tr3_s) return cfg.tr3_d;
        if (cfg.tr2_s > 0 && prof >= cfg.tr2_s) {
            if (cfg.tr3_s > cfg.tr2_s) {
                double t = (double)(prof - cfg.tr2_s) / (double)(cfg.tr3_s - cfg.tr2_s);
                return (int32_t)std::llround(eff_tr2_d + t * (cfg.tr3_d - eff_tr2_d));
            }
            return eff_tr2_d;
        }
        if (cfg.tr2_s > cfg.tr1_s) {
            double t = (double)(prof - cfg.tr1_s) / (double)(cfg.tr2_s - cfg.tr1_s);
            return (int32_t)std::llround(cfg.tr1_d + t * (eff_tr2_d - cfg.tr1_d));
        }
        return cfg.tr1_d;
    }

    inline void on_tick(uint32_t ts, int32_t bid, int32_t ask) {
        if (cfg.h4_ema > 0) {
            if (ts >= h4_next) {
                uint32_t hbs = (ts / 14400u) * 14400u;
                if (h4_b0.valid && hbs != h4_cur) {
                    h4_ema_val = has_h4_ema ? (h4_alpha * (double)h4_b0.c + (1.0 - h4_alpha) * h4_ema_val) : (double)h4_b0.c;
                    has_h4_ema = true;
                    h4_b1 = h4_b0;
                }
                h4_cur = hbs; h4_next = hbs + 14400u;
                h4_b0 = {hbs, bid, bid, bid, bid, true};
            } else {
                h4_b0.c = bid;
            }
        }

        if (__builtin_expect(ts >= next_bar_start, 0)) {
            uint32_t bs = (ts / (uint32_t)cfg.tf_sec) * (uint32_t)cfg.tf_sec;
            if (b[0].valid && bs != cur_bar_start) {
                double cl = (double)b[0].c;
                if (cfg.trend_ema > 0) {
                    if (has_ema) { prev_ema = ema; has_prev_ema = true; }
                    ema = has_ema ? (ema_alpha * cl + (1.0 - ema_alpha) * ema) : cl;
                    has_ema = true;
                }
                if (cfg.slow_ema > 0) {
                    slow_ema_val = has_slow_ema ? (slow_alpha * cl + (1.0 - slow_alpha) * slow_ema_val) : cl;
                    has_slow_ema = true;
                }
                if (need_atr && b[1].valid) {
                    double tr = std::max({(double)(b[0].h - b[0].l),
                                          std::abs((double)(b[0].h - b[1].c)),
                                          std::abs((double)(b[0].l - b[1].c))});
                    if (tr_cnt < 14) { tr_ring[tr_cnt++] = tr; tr_sum += tr; atr14 = tr_sum / tr_cnt; }
                    else { tr_sum -= tr_ring[tr_idx]; tr_ring[tr_idx] = tr; tr_sum += tr; tr_idx = (tr_idx + 1) % 14; atr14 = tr_sum / 14.0; }
                }
                b[3] = b[2]; b[2] = b[1]; b[1] = b[0];
            }
            cur_bar_start = bs; next_bar_start = bs + (uint32_t)cfg.tf_sec;
            entry_start_ts = bs + (uint32_t)cfg.min_delay_sec;
            entry_deadline = bs + (uint32_t)cfg.open_time;
            b[0] = {bs, bid, bid, bid, bid, true};
        } else {
            if (bid > b[0].h) b[0].h = bid;
            if (bid < b[0].l) b[0].l = bid;
            b[0].c = bid;
        }

        if (__builtin_expect(ts >= hour_end_ts, 0)) {
            uint32_t h_idx = ts / 3600u;
            cur_hour = (int)(h_idx % 24u);
            cur_dow = (int)(((ts / 86400u) + 4u) % 7u);
            hour_in_sess = (cur_hour >= cfg.time_start && cur_hour < cfg.time_end);
            hour_end_ts = (h_idx + 1u) * 3600u;
        }

        if (!pos.empty()) {
            for (size_t i = pos.size(); i-- > 0;) {
                Pos& o = pos[i];
                if (o.tp != 0) {
                    if (o.dir == 1 && bid >= o.tp) { close_pos(i, bid, false); continue; }
                    if (o.dir == -1 && ask <= o.tp) { close_pos(i, ask, false); continue; }
                }
                if (o.sl != 0) {
                    if (o.dir == 1 && bid <= o.sl) { close_pos(i, bid, o.sl < o.open); continue; }
                    if (o.dir == -1 && ask >= o.sl) { close_pos(i, ask, o.sl > o.open); continue; }
                }
            }

            int32_t eff_be1_tr = cfg.be1_tr;
            if (cfg.atr_be_x100 > 0 && tr_cnt >= 5) {
                int32_t abe = (int32_t)std::llround(atr14 * (cfg.atr_be_x100 / 100.0));
                if (abe > eff_be1_tr) eff_be1_tr = abe;
            }
            int32_t eff_tr2_d = cfg.tr2_d;
            if (cfg.atr_tr2d_x100 > 0 && tr_cnt >= 5) {
                int32_t atd = (int32_t)std::llround(atr14 * (cfg.atr_tr2d_x100 / 100.0));
                if (atd > eff_tr2_d) eff_tr2_d = atd;
            }

            for (Pos& o : pos) {
                int32_t prof = (o.dir == 1) ? (bid - o.open) : (o.open - ask);
                if (o.dir == 1) {
                    int32_t target = o.sl;
                    if (eff_be1_tr > 0 && prof >= eff_be1_tr) {
                        int32_t s = o.open + cfg.be1_lk;
                        if (target == 0 || s > target) target = s;
                    }
                    if (cfg.be2_tr > 0 && prof >= cfg.be2_tr) {
                        int32_t s = o.open + cfg.be2_lk;
                        if (target == 0 || s > target) target = s;
                    }
                    if (cfg.stale_sec > 0 && (ts - o.open_ts) >= (uint32_t)cfg.stale_sec && prof >= cfg.stale_be_tr) {
                        int32_t s = o.open + cfg.stale_be_lk;
                        if (target == 0 || s > target) target = s;
                    }
                    int32_t ks_buy = 0;
                    bool has_ks_buy = false;
                    int32_t mks = (cfg.mfe_keep_s > 0) ? cfg.mfe_keep_s : cfg.tr1_s;
                    if (cfg.mfe_keep > 0 && mks > 0 && prof >= mks) {
                        ks_buy = o.open + (prof * cfg.mfe_keep) / 100;
                        has_ks_buy = true;
                    }
                    if (cfg.tr1_s > 0 && prof >= cfg.tr1_s) {
                        int32_t td = calc_trail_dist(prof, eff_tr2_d);
                        int32_t s = bid - td;
                        if (has_ks_buy && ks_buy > s) s = ks_buy;
                        if (s < bid && (target == 0 || s >= target + cfg.tr_st)) target = s;
                    } else if (has_ks_buy) {
                        if (ks_buy < bid && (target == 0 || ks_buy >= target + cfg.tr_st)) target = ks_buy;
                    }
                    if (target > o.sl && target < bid) o.sl = target;
                } else {
                    int32_t target = o.sl;
                    if (eff_be1_tr > 0 && prof >= eff_be1_tr) {
                        int32_t s = o.open - cfg.be1_lk;
                        if (target == 0 || s < target) target = s;
                    }
                    if (cfg.be2_tr > 0 && prof >= cfg.be2_tr) {
                        int32_t s = o.open - cfg.be2_lk;
                        if (target == 0 || s < target) target = s;
                    }
                    if (cfg.stale_sec > 0 && (ts - o.open_ts) >= (uint32_t)cfg.stale_sec && prof >= cfg.stale_be_tr) {
                        int32_t s = o.open - cfg.stale_be_lk;
                        if (target == 0 || s < target) target = s;
                    }
                    int32_t ks_sell = 0;
                    bool has_ks_sell = false;
                    int32_t mks = (cfg.mfe_keep_s > 0) ? cfg.mfe_keep_s : cfg.tr1_s;
                    if (cfg.mfe_keep > 0 && mks > 0 && prof >= mks) {
                        ks_sell = o.open - (prof * cfg.mfe_keep) / 100;
                        has_ks_sell = true;
                    }
                    if (cfg.tr1_s > 0 && prof >= cfg.tr1_s) {
                        int32_t td = calc_trail_dist(prof, eff_tr2_d);
                        int32_t s = ask + td;
                        if (has_ks_sell && ks_sell < s) s = ks_sell;
                        if (s > ask && (target == 0 || s <= target - cfg.tr_st)) target = s;
                    } else if (has_ks_sell) {
                        if (ks_sell > ask && (target == 0 || ks_sell <= target - cfg.tr_st)) target = ks_sell;
                    }
                    if ((o.sl == 0 || target < o.sl) && target > ask) o.sl = target;
                }
            }
            if (cfg.take_profit > 0 && !pos.empty()) {
                int64_t fl = open_pnl_c(bid, ask);
                if (fl >= (int64_t)cfg.take_profit * (int64_t)pos.size()) {
                    while (!pos.empty()) close_pos(pos.size() - 1, pos.back().dir == 1 ? bid : ask, false);
                }
            }
        }

        if (pos.empty() || (int)pos.size() < cfg.max_orders) {
            if (rec_daily && pos.empty()) {
                uint32_t day = ts / 86400u;
                if (cur_day == UINT32_MAX) { cur_day = day; day_eq_c = balance_c; day_dd_c = 0; }
                else if (day != cur_day) {
                    daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
                    cur_day = day; day_eq_c = balance_c; day_dd_c = peak_eq_c - balance_c;
                } else { day_eq_c = balance_c; }
            }
            if (__builtin_expect(!hour_in_sess || ts < entry_start_ts || ts > entry_deadline || bar_done_ts == cur_bar_start, 1)) goto update_eq;
            if (cur_dow == 5 && cur_hour >= cfg.fri_cutoff_hr) goto update_eq;
            if (cfg.mon_start_hr > 0 && cur_dow == 1 && cur_hour < cfg.mon_start_hr) goto update_eq;
            if (!b[3].valid) goto update_eq;
            if (cfg.max_spread > 0 && (ask - bid) > cfg.max_spread) goto update_eq;

            int32_t eff_op = cfg.open_point;
            if (cfg.op_bps > 0) {
                int32_t bop = (int32_t)(((int64_t)bid * cfg.op_bps) / 10000LL);
                if (bop > eff_op) eff_op = bop;
            }
            if (cfg.atr_op_x100 > 0 && tr_cnt >= 5) {
                int32_t aop = (int32_t)std::llround(atr14 * (cfg.atr_op_x100 / 100.0));
                if (aop > eff_op) eff_op = aop;
            }
            if (cfg.late_bar_op > 0 && (ts - cur_bar_start) > 2400u) {
                if (cfg.late_bar_op > eff_op) eff_op = cfg.late_bar_op;
            }
            int32_t cb = b[0].c - b[0].o, cs = b[0].o - b[0].c;
            bool gb = (b[3].o > b[3].c && b[2].o > b[2].c && b[1].o < b[1].c && cb >= eff_op && (cfg.max_open_pt == 0 || cb <= cfg.max_open_pt));
            bool gs = (b[3].o < b[3].c && b[2].o < b[2].c && b[1].o > b[1].c && cs >= eff_op && (cfg.max_open_pt == 0 || cs <= cfg.max_open_pt));
            if (!gb && !gs) goto update_eq;

            if (cfg.max_b0_eff_pct > 0) {
                int32_t b0r = std::max(1, b[0].h - b[0].l);
                int32_t body = gb ? cb : cs;
                if ((int64_t)body * 100LL < (int64_t)b0r * cfg.max_b0_eff_pct) goto update_eq;
            }
            if (cfg.max_b0_rng_atr > 0 && tr_cnt >= 5 && (double)(b[0].h - b[0].l) > atr14 * (cfg.max_b0_rng_atr / 100.0)) goto update_eq;

            if (cfg.min_atr_pts > 0 && tr_cnt >= 5 && atr14 < (double)cfg.min_atr_pts) goto update_eq;
            if (cfg.max_atr_pts > 0 && tr_cnt >= 5 && atr14 > (double)cfg.max_atr_pts) goto update_eq;

            int32_t b1_body = std::abs(b[1].c - b[1].o);
            if (cfg.min_b1_body > 0 && b1_body < cfg.min_b1_body) goto update_eq;
            if (cfg.min_b1_atr_x100 > 0 && tr_cnt >= 5 && (double)(b[1].h - b[1].l) < atr14 * (cfg.min_b1_atr_x100 / 100.0)) goto update_eq;
            if (cfg.max_b1_atr_x100 > 0 && tr_cnt >= 5 && (double)(b[1].h - b[1].l) > atr14 * (cfg.max_b1_atr_x100 / 100.0)) goto update_eq;
            if (cfg.max_b2_atr_x100 > 0 && tr_cnt >= 5 && (double)(b[2].h - b[2].l) > atr14 * (cfg.max_b2_atr_x100 / 100.0)) goto update_eq;

            if (cfg.b1_clv_min > 0) {
                int32_t r1 = std::max(1, b[1].h - b[1].l);
                int32_t clv = gb ? (b[1].c - b[1].l) : (b[1].h - b[1].c);
                if ((int64_t)clv * 100LL < (int64_t)r1 * cfg.b1_clv_min) goto update_eq;
            }

            if (cur_hour >= cfg.late_hr && cfg.late_mdbps > 0 && has_ema && std::abs((double)b[1].c - ema) * 10000.0 > (double)bid * cfg.late_mdbps) goto update_eq;
            if (cfg.max_dist_atr_x100 > 0 && has_ema && tr_cnt >= 5 && std::abs((double)b[1].c - ema) > atr14 * (cfg.max_dist_atr_x100 / 100.0)) goto update_eq;

            if (cfg.trend_ema > 0 && has_ema) {
                if (gb && !(b[1].c > ema)) gb = false;
                if (gs && !(b[1].c < ema)) gs = false;
            }
            if (cfg.slow_ema > 0 && has_ema && has_slow_ema) {
                if (gb && !(ema > slow_ema_val)) gb = false;
                if (gs && !(ema < slow_ema_val)) gs = false;
            }
            if (cfg.ema_slope > 0 && has_prev_ema) {
                if (gb && !(ema > prev_ema)) gb = false;
                if (gs && !(ema < prev_ema)) gs = false;
            }
            if (cfg.h4_ema > 0 && has_h4_ema && h4_b1.valid) {
                if (gb && !(h4_b1.c > h4_ema_val)) gb = false;
                if (gs && !(h4_b1.c < h4_ema_val)) gs = false;
            }
            if (!gb && !gs) goto update_eq;

            int d = gb ? 1 : -1;
            int32_t op = gb ? ask : bid;
            int32_t sl_pts = cfg.stop_loss;
            if (cfg.atr_sl_x100 > 0 && tr_cnt >= 5) {
                int32_t asl = (int32_t)std::llround(atr14 * (cfg.atr_sl_x100 / 100.0));
                if (asl < 150) asl = 150;
                sl_pts = (sl_pts > 0) ? std::min(sl_pts, asl) : asl;
            }
            int32_t sl = sl_pts > 0 ? (gb ? bid - sl_pts : ask + sl_pts) : 0;
            int32_t eff_tp = cfg.tp_pts;
            if (cfg.atr_tp_x100 > 0 && tr_cnt >= 5) {
                int32_t atp = (int32_t)std::llround(atr14 * (cfg.atr_tp_x100 / 100.0));
                if (atp > eff_tp) eff_tp = atp;
            }
            int32_t tp = eff_tp > 0 ? (gb ? op + eff_tp : op - eff_tp) : 0;
            pos.push_back({d, op, sl, tp, ts});
            trades++; m_trades++;
            if ((int)pos.size() > max_grid) max_grid = (int)pos.size();
            if ((int)pos.size() > m_max_grid) m_max_grid = (int)pos.size();
            bar_done_ts = cur_bar_start;
        }

    update_eq:
        if (pos.empty()) return;
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        if (eq_c > peak_eq_c) peak_eq_c = eq_c;
        int64_t dd_c = peak_eq_c - eq_c;
        if (dd_c > max_dd_c) max_dd_c = dd_c;
        if (eq_c > m_peak_eq_c) m_peak_eq_c = eq_c;
        int64_t mdd_c = m_peak_eq_c - eq_c;
        if (mdd_c > m_max_dd_c) m_max_dd_c = mdd_c;
        if (rec_daily) {
            uint32_t day = ts / 86400u;
            if (cur_day == UINT32_MAX) { cur_day = day; day_eq_c = eq_c; day_dd_c = dd_c; }
            else if (day != cur_day) {
                daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
                cur_day = day; day_eq_c = eq_c; day_dd_c = dd_c;
            } else {
                day_eq_c = eq_c;
                if (dd_c > day_dd_c) day_dd_c = dd_c;
            }
        }
    }

    void begin_month(int32_t bid, int32_t ask) {
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        m_start_eq_c = eq_c; m_peak_eq_c = eq_c; m_max_dd_c = 0;
        m_gp_c = 0; m_gl_c = 0; m_trades = 0; m_baskets = 0; m_wins = 0; m_max_grid = (int)pos.size();
    }

    void end_month(int mi, int32_t bid, int32_t ask) {
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        double pnl = (eq_c - m_start_eq_c) / 100.0;
        double dd = m_max_dd_c / 100.0;
        months[mi] = {pnl, dd, pnl / std::max(dd, 1.0), m_gp_c / 100.0, m_gl_c / 100.0, eq_c / 100.0, m_trades, m_baskets, m_wins, m_max_grid};
    }

    Summary finalize(int32_t last_bid, int32_t last_ask) {
        if (rec_daily && cur_day != UINT32_MAX) {
            daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
        }
        Summary s; s.cfg = cfg;
        int64_t eq_c = balance_c + open_pnl_c(last_bid, last_ask);
        s.net = (eq_c - 1000000) / 100.0;
        s.max_dd = max_dd_c / 100.0;
        s.total_erf = s.net / std::max(s.max_dd, 1.0);
        std::array<double, NUM_MONTHS> e_all{};
        double sum_e = 0.0;
        for (int i = 0; i < NUM_MONTHS; i++) {
            e_all[i] = months[i].erf; sum_e += months[i].erf;
            if (months[i].pnl > 0.0) { s.win_all++; if (i < 23) s.win_full++; }
        }
        std::sort(e_all.begin(), e_all.end());
        s.min_erf = e_all[0];
        s.med5_erf = e_all[2];
        s.med12_erf = 0.5 * (e_all[5] + e_all[6]);
        s.med15_erf = e_all[7];
        s.med24_erf = 0.5 * (e_all[11] + e_all[12]);
        s.avg_erf = sum_e / NUM_MONTHS;
        s.pf = (gl_c > 0) ? ((double)gp_c / (double)gl_c) : 999.0;
        s.wr = (baskets > 0) ? (100.0 * win_baskets / (double)baskets) : 0.0;
        s.trades = trades; s.baskets = baskets; s.sl_hits = sl_hits; s.max_grid = max_grid;
        s.months = months;
        if (rec_daily) s.daily = std::move(daily);
        return s;
    }
};

static std::string ts_to_date(uint32_t t) {
    time_t tt = (time_t)t;
    struct tm tm_buf{};
    gmtime_r(&tt, &tm_buf);
    char b[16];
    std::snprintf(b, sizeof(b), "%04d-%02d-%02d", tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday);
    return std::string(b);
}

static void write_detail_json(const std::string& path, const Summary& s) {
    std::ofstream o(path);
    o << std::fixed << std::setprecision(4);
    const auto& c = s.cfg;
    o << "{\"config\":{"
      << "\"id\":" << c.id
      << ",\"tf\":\"" << (c.tf_sec==3600?"H1":c.tf_sec==14400?"H4":c.tf_sec==1800?"M30":c.tf_sec==900?"M15":"M5") << "\""
      << ",\"tf_sec\":" << c.tf_sec
      << ",\"StopLoss\":" << c.stop_loss
      << ",\"TakeProfit\":" << c.take_profit
      << ",\"TPPts\":" << c.tp_pts
      << ",\"AtrTPx100\":" << c.atr_tp_x100
      << ",\"OpenPoint\":" << c.open_point
      << ",\"MaxOpenPoint\":" << c.max_open_pt
      << ",\"OpBps\":" << c.op_bps
      << ",\"OpenTime\":" << c.open_time
      << ",\"MinBarDelaySec\":" << c.min_delay_sec
      << ",\"TimeStart\":" << c.time_start
      << ",\"TimeEnd\":" << c.time_end
      << ",\"FriCutoffHr\":" << c.fri_cutoff_hr
      << ",\"MonStartHr\":" << c.mon_start_hr
      << ",\"MaxOrders\":" << c.max_orders
      << ",\"MaxSpread\":" << c.max_spread
      << ",\"TrendEMA\":" << c.trend_ema
      << ",\"SlowEMA\":" << c.slow_ema
      << ",\"EMASlope\":" << c.ema_slope
      << ",\"H4EMA\":" << c.h4_ema
      << ",\"MaxPrevBarATR\":" << std::setprecision(2) << (c.max_b1_atr_x100 / 100.0)
      << ",\"MinPrevBarATR\":" << (c.min_b1_atr_x100 / 100.0)
      << ",\"MaxBar2ATR\":" << (c.max_b2_atr_x100 / 100.0)
      << ",\"MaxDistATR\":" << (c.max_dist_atr_x100 / 100.0)
      << ",\"LateHour\":" << c.late_hr
      << ",\"LateMaxDistBps\":" << c.late_mdbps
      << ",\"BETrigger\":" << c.be1_tr
      << ",\"BELock\":" << c.be1_lk << ",\"BE2Trigger\":" << c.be2_tr << ",\"BE2Lock\":" << c.be2_lk
      << ",\"AtrBEx100\":" << c.atr_be_x100
      << ",\"StaleSec\":" << c.stale_sec
      << ",\"StaleBETrigger\":" << c.stale_be_tr
      << ",\"StaleBELock\":" << c.stale_be_lk
      << ",\"TrailStart\":" << c.tr1_s
      << ",\"TrailDist\":" << c.tr1_d
      << ",\"TrailStep\":" << c.tr_st
      << ",\"Trail2Start\":" << c.tr2_s
      << ",\"Trail2Dist\":" << c.tr2_d
      << ",\"Trail3Start\":" << c.tr3_s
      << ",\"Trail3Dist\":" << c.tr3_d
      << ",\"AtrTrail2x100\":" << c.atr_tr2d_x100
      << ",\"SmoothTrail\":" << c.smooth_tr
      << ",\"MfeKeepPct\":" << c.mfe_keep << ",\"MfeKeepStart\":" << c.mfe_keep_s << ",\"AtrOpenPct\":" << c.atr_op_x100 << ",\"LateBarOP\":" << c.late_bar_op
      << ",\"Lots\":0.01"
      << ",\"comm_rt\":" << std::setprecision(2) << (c.comm_cents / 100.0) << "},";
    double wm_pnl = s.months[0].pnl;
    for (int i = 1; i < NUM_MONTHS; i++) if (s.months[i].pnl < wm_pnl) wm_pnl = s.months[i].pnl;
    o << "\"summary\":{"
      << "\"win_months_all\":" << s.win_all
      << ",\"win_months_full\":" << s.win_full
      << ",\"net_profit\":" << std::setprecision(2) << s.net
      << ",\"max_dd\":" << s.max_dd
      << ",\"total_erf\":" << std::setprecision(4) << s.total_erf
      << ",\"worst_erf_all\":" << s.min_erf
      << ",\"worst_erf_full\":" << s.min_erf
      << ",\"median5_wc_erf_all\":" << s.med5_erf
      << ",\"median5_wc_erf_full\":" << s.med5_erf
      << ",\"median12_wc_erf_all\":" << s.med12_erf
      << ",\"median15_wc_erf_all\":" << s.med15_erf
      << ",\"median15_wc_erf_full\":" << s.med15_erf
      << ",\"median24_wc_erf_all\":" << s.med24_erf
      << ",\"avg_monthly_erf\":" << s.avg_erf
      << ",\"worst_month_pnl\":" << std::setprecision(2) << wm_pnl
      << ",\"profit_factor\":" << std::setprecision(4) << s.pf
      << ",\"win_rate\":" << s.wr
      << ",\"total_trades\":" << s.trades
      << ",\"total_baskets\":" << s.baskets
      << ",\"sl_baskets\":" << s.sl_hits
      << ",\"tp_baskets\":" << (s.baskets - s.sl_hits)
      << ",\"max_grid\":" << s.max_grid << "},\"months\":[";
    for (int i = 0; i < NUM_MONTHS; i++) {
        if (i) o << ',';
        const auto& m = s.months[i];
        o << "{\"ym\":\"" << MONTH_NAMES[i] << "\",\"pnl\":" << std::setprecision(2) << m.pnl
          << ",\"max_dd\":" << m.max_dd << ",\"erf\":" << std::setprecision(4) << m.erf
          << ",\"trades\":" << m.trades << ",\"baskets\":" << m.baskets << ",\"wins\":" << m.wins
          << ",\"max_grid\":" << m.max_grid << ",\"gp\":" << std::setprecision(2) << m.gp
          << ",\"gl\":" << m.gl << ",\"end_eq\":" << m.end_eq << "}";
    }
    o << "],\"daily\":[";
    for (size_t i = 0; i < s.daily.size(); i++) {
        if (i) o << ',';
        o << "{\"date\":\"" << ts_to_date(s.daily[i].t) << "\",\"eq\":" << std::setprecision(2) << s.daily[i].eq
          << ",\"dd\":" << s.daily[i].dd << "}";
    }
    o << "]}\n";
}

int main(int argc, char** argv) {
    if (argc < 3) return 1;
    std::string cfg_path = argv[1], out_csv = argv[2];
    std::string detail_prefix = (argc >= 4) ? argv[3] : "";
    bool do_daily = !detail_prefix.empty();

    std::ifstream in(cfg_path);
    std::vector<Config> cfgs;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        Config c;
        if (ss >> c.id >> c.tf_sec >> c.stop_loss >> c.atr_sl_x100 >> c.take_profit >> c.tp_pts >> c.atr_tp_x100
               >> c.open_point >> c.max_open_pt >> c.op_bps >> c.open_time >> c.min_delay_sec
               >> c.time_start >> c.time_end >> c.fri_cutoff_hr >> c.mon_start_hr >> c.max_spread
               >> c.trend_ema >> c.slow_ema >> c.ema_slope >> c.h4_ema
               >> c.max_b0_eff_pct >> c.max_b0_rng_atr >> c.min_b1_body >> c.min_b1_atr_x100
               >> c.max_b1_atr_x100 >> c.max_b2_atr_x100 >> c.b1_clv_min >> c.max_dist_atr_x100
               >> c.late_hr >> c.late_mdbps >> c.min_atr_pts >> c.max_atr_pts
               >> c.be1_tr >> c.be1_lk >> c.atr_be_x100 >> c.stale_sec >> c.stale_be_tr >> c.stale_be_lk
               >> c.tr1_s >> c.tr1_d >> c.tr_st >> c.tr2_s >> c.tr2_d >> c.tr3_s >> c.tr3_d >> c.atr_tr2d_x100
               >> c.smooth_tr >> c.mfe_keep >> c.max_orders >> c.grid_step >> c.comm_cents) {
            ss >> c.mfe_keep_s >> c.atr_op_x100 >> c.late_bar_op >> c.be2_tr >> c.be2_lk;
            cfgs.push_back(c);
        }
    }

    auto t0 = std::chrono::steady_clock::now();
    std::vector<State> states(cfgs.size());
    for (size_t i = 0; i < cfgs.size(); i++) states[i].init(cfgs[i], do_daily);

    std::vector<Tick> buf(1 << 17);
    int32_t lb = 0, la = 0;
    for (int mi = 0; mi < NUM_MONTHS; mi++) {
        std::string p = std::string("/tmp/tickdata/bin/") + MONTH_NAMES[mi] + ".bin";
        FILE* f = fopen(p.c_str(), "rb");
        bool started = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f);
            if (!n) break;
            if (!started) {
                for (auto& st : states) st.begin_month(buf[0].bid, buf[0].ask);
                started = true;
            }
            #pragma omp parallel for schedule(static)
            for (size_t i = 0; i < states.size(); i++) {
                for (size_t k = 0; k < n; k++) states[i].on_tick(buf[k].ts, buf[k].bid, buf[k].ask);
            }
            lb = buf[n - 1].bid; la = buf[n - 1].ask;
        }
        fclose(f);
        for (auto& st : states) st.end_month(mi, lb, la);
    }

    std::ofstream out(out_csv);
    out << "id,win_all,win_full,net,dd,tot_erf,min_erf,med5,med12,med15,med24,avg_erf,pf,wr,trades,sl_hits\n";
    out << std::fixed << std::setprecision(4);
    for (size_t i = 0; i < states.size(); i++) {
        Summary s = states[i].finalize(lb, la);
        out << s.cfg.id << "," << s.win_all << "," << s.win_full << "," << s.net << "," << s.max_dd << ","
            << s.total_erf << "," << s.min_erf << "," << s.med5_erf << "," << s.med12_erf << ","
            << s.med15_erf << "," << s.med24_erf << "," << s.avg_erf << "," << s.pf << "," << s.wr << ","
            << s.trades << "," << s.sl_hits << "\n";
        if (do_daily) write_detail_json(detail_prefix + "_" + std::to_string(s.cfg.id) + ".json", s);
    }
    double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("Evaluated %zu configs in %.2fs\n", cfgs.size(), el);
    return 0;
}
