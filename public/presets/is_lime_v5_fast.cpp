// Fast, strictly causal, OpenMP C++20 backtester for IS Lime EA v5 research
// Exact integer-cent arithmetic on real ICTrading XAUUSD ticks.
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

struct Tick { uint32_t ts; int32_t bid; int32_t ask; };
struct Bar {
    uint32_t start = 0;
    int32_t o = 0, h = 0, l = 0, c = 0;
    bool valid = false;
};

static constexpr int NUM_MONTHS = 24;
static const char* MONTH_NAMES[NUM_MONTHS] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct Config {
    int id = 0;
    int tf_sec = 3600;
    int stop_loss = 4000;
    int take_profit = 0;
    int open_point = 200;
    int open_time = 3600;
    int time_start = 12;
    int time_end = 20;
    int max_orders = 1;
    int max_spread = 50;
    int be_trigger = 89;
    int be_lock = 50;
    int be2_trigger = 0;      // 2nd stage BE trigger
    int be2_lock = 0;         // 2nd stage BE profit lock
    int trail_start = 141;
    int trail_dist = 74;
    int trail_step = 1;
    int tr2_start = 0;        // tight trail tier trigger
    int tr2_dist = 0;         // tight trail distance
    int trend_ema = 30;
    int h4_ema = 0;           // higher-TF 4H EMA filter (0 = off)
    int min_delay_sec = 50;
    int max_b1_body = 0;
    int max_open_pt = 900;
    int max_b1_bps = 0;       // max |b1.c - b1.o| in bps of Bid (0 = off)
    int max_dist_bps = 0;     // max |b1.c - ema| in bps of Bid (0 = off)
    int max_b1_atr_x100 = 0;  // max b1 range in ATR14*x/100
    int max_dist_atr_x100 = 0;// max |b1.c - ema| in ATR14*x/100
    int rec_mae_pts = 0;      // if drawdown >= rec_mae_pts, lock/exit at rec_lock_pts
    int rec_lock_pts = 0;
    int fri_cutoff_hr = 19;
    int max_hold_sec = 0;
    int comm_cents = 7;
};

struct Pos {
    int dir = 0;
    int32_t open = 0;
    int32_t sl = 0;
    int32_t min_fav = 0;
    uint32_t open_ts = 0;
};

struct MonthStat {
    double pnl = 0, max_dd = 0, erf = 0, gp = 0, gl = 0, end_eq = 10000.0;
    int trades = 0, baskets = 0, wins = 0, max_grid = 0;
};

struct Summary {
    Config cfg;
    int win_all = 0, win_full = 0, win_25 = 0, win_26 = 0;
    double net = 0, net_25 = 0, net_26 = 0, max_dd = 0, total_erf = 0;
    double min_erf = 0, med5_erf = 0, med12_erf = 0, med15_erf = 0, med24_erf = 0, avg_erf = 0;
    double pf = 0, wr = 0;
    int trades = 0, baskets = 0, sl_hits = 0, max_grid = 0;
    std::array<MonthStat, NUM_MONTHS> months{};
    struct DailyPt { uint32_t t; double eq; double dd; };
    std::vector<DailyPt> daily;
};

struct State {
    Config cfg;
    int64_t balance_c = 1000000;
    int64_t peak_eq_c = 1000000, max_dd_c = 0;
    int64_t m_start_eq_c = 1000000, m_peak_eq_c = 1000000, m_max_dd_c = 0;
    int64_t gp_c = 0, gl_c = 0, m_gp_c = 0, m_gl_c = 0;
    int trades = 0, baskets = 0, win_baskets = 0, sl_hits = 0, max_grid = 0;
    int m_trades = 0, m_baskets = 0, m_wins = 0, m_max_grid = 0;
    std::vector<Pos> pos;
    int64_t basket_realized_c = 0;

    uint32_t cur_bar_start = 0, next_bar_start = 0;
    uint32_t entry_start_ts = 0, entry_deadline = 0, bar_done_ts = UINT32_MAX;
    Bar b[4]{};

    // H4 bar tracking for h4_ema
    uint32_t h4_cur = 0, h4_next = 0;
    Bar h4_b0{};
    double h4_ema_val = 0.0, h4_alpha = 0.0;
    bool has_h4_ema = false;

    uint32_t hour_end_ts = 0;
    int cur_hour = 0, cur_dow = 0;
    bool hour_in_sess = false;

    bool has_ema = false;
    double ema = 0.0, ema_alpha = 0.0;

    bool need_atr = false;
    double tr_ring[14]{}, tr_sum = 0.0, atr14 = 0.0;
    int tr_cnt = 0, tr_idx = 0;

    bool rec_daily = false;
    uint32_t cur_day = UINT32_MAX;
    int64_t day_eq_c = 1000000, day_dd_c = 0;
    std::vector<Summary::DailyPt> daily;
    std::array<MonthStat, NUM_MONTHS> months{};

    void init(const Config& c, bool record_daily) {
        cfg = c;
        rec_daily = record_daily;
        if (c.trend_ema > 0) ema_alpha = 2.0 / (c.trend_ema + 1.0);
        if (c.h4_ema > 0) h4_alpha = 2.0 / (c.h4_ema + 1.0);
        need_atr = (c.max_b1_atr_x100 > 0 || c.max_dist_atr_x100 > 0);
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

    inline void close_pos(size_t idx, int32_t exit_px, uint32_t ts, bool is_sl) {
        const Pos& o = pos[idx];
        int64_t pnl = (o.dir == 1 ? (int64_t)(exit_px - o.open) : (int64_t)(o.open - exit_px)) - cfg.comm_cents;
        balance_c += pnl;
        basket_realized_c += pnl;
        if (pnl >= 0) { gp_c += pnl; m_gp_c += pnl; }
        else { gl_c += -pnl; m_gl_c += -pnl; }
        bar_done_ts = cur_bar_start;
        if (is_sl) sl_hits++;
        pos.erase(pos.begin() + idx);
        if (pos.empty()) {
            baskets++; m_baskets++;
            if (basket_realized_c >= 0) { win_baskets++; m_wins++; }
            basket_realized_c = 0;
        }
    }

    inline void on_tick(uint32_t ts, int32_t bid, int32_t ask) {
        if (cfg.h4_ema > 0 && ts >= h4_next) {
            uint32_t hbs = (ts / 14400u) * 14400u;
            if (h4_b0.valid && hbs != h4_cur) {
                double cl = (double)h4_b0.c;
                h4_ema_val = has_h4_ema ? (h4_alpha * cl + (1.0 - h4_alpha) * h4_ema_val) : cl;
                has_h4_ema = true;
            }
            h4_cur = hbs; h4_next = hbs + 14400u;
            h4_b0 = {hbs, bid, bid, bid, bid, true};
        } else if (cfg.h4_ema > 0) {
            h4_b0.c = bid;
        }

        if (__builtin_expect(ts >= next_bar_start, 0)) {
            uint32_t bs = (ts / (uint32_t)cfg.tf_sec) * (uint32_t)cfg.tf_sec;
            if (b[0].valid && bs != cur_bar_start) {
                double cl = (double)b[0].c;
                if (cfg.trend_ema > 0) {
                    ema = has_ema ? (ema_alpha * cl + (1.0 - ema_alpha) * ema) : cl;
                    has_ema = true;
                }
                if (need_atr && b[1].valid) {
                    double tr = std::max({(double)(b[0].h - b[0].l),
                                          std::abs((double)(b[0].h - b[1].c)),
                                          std::abs((double)(b[0].l - b[1].c))});
                    if (tr_cnt < 14) {
                        tr_ring[tr_cnt++] = tr; tr_sum += tr; atr14 = tr_sum / tr_cnt;
                    } else {
                        tr_sum -= tr_ring[tr_idx]; tr_ring[tr_idx] = tr; tr_sum += tr;
                        tr_idx = (tr_idx + 1) % 14; atr14 = tr_sum / 14.0;
                    }
                }
                b[3] = b[2]; b[2] = b[1]; b[1] = b[0];
            }
            cur_bar_start = bs;
            next_bar_start = bs + (uint32_t)cfg.tf_sec;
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

        if (pos.empty()) {
            if (rec_daily) {
                uint32_t day = ts / 86400u;
                if (cur_day == UINT32_MAX) { cur_day = day; day_eq_c = balance_c; day_dd_c = 0; }
                else if (day != cur_day) {
                    daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
                    cur_day = day; day_eq_c = balance_c; day_dd_c = peak_eq_c - balance_c;
                } else { day_eq_c = balance_c; }
            }
            if (__builtin_expect(!hour_in_sess || ts < entry_start_ts || ts > entry_deadline || bar_done_ts == cur_bar_start, 1)) return;
            if (cur_dow == 5 && cur_hour >= cfg.fri_cutoff_hr) return;
            if (!b[3].valid) return;
            if (cfg.max_spread > 0 && (ask - bid) > cfg.max_spread) return;

            int32_t b1_body = std::abs(b[1].c - b[1].o);
            if (cfg.max_b1_body > 0 && b1_body > cfg.max_b1_body) return;
            if (cfg.max_b1_bps > 0 && (int64_t)b1_body * 10000LL > (int64_t)bid * cfg.max_b1_bps) return;
            if (cfg.max_dist_bps > 0 && has_ema && std::abs((double)b[1].c - ema) * 10000.0 > (double)bid * cfg.max_dist_bps) return;
            if (cfg.max_b1_atr_x100 > 0 && tr_cnt >= 5 && (double)(b[1].h - b[1].l) > atr14 * (cfg.max_b1_atr_x100 / 100.0)) return;
            if (cfg.max_dist_atr_x100 > 0 && has_ema && tr_cnt >= 5 && std::abs((double)b[1].c - ema) > atr14 * (cfg.max_dist_atr_x100 / 100.0)) return;

            int32_t cb = b[0].c - b[0].o, cs = b[0].o - b[0].c;
            bool go_buy  = (b[3].o > b[3].c && b[2].o > b[2].c && b[1].o < b[1].c && cb >= cfg.open_point && (cfg.max_open_pt == 0 || cb <= cfg.max_open_pt));
            bool go_sell = (b[3].o < b[3].c && b[2].o < b[2].c && b[1].o > b[1].c && cs >= cfg.open_point && (cfg.max_open_pt == 0 || cs <= cfg.max_open_pt));
            if (!go_buy && !go_sell) return;

            if (cfg.trend_ema > 0 && has_ema) {
                if (go_buy  && !(b[1].c > ema)) go_buy = false;
                if (go_sell && !(b[1].c < ema)) go_sell = false;
            }
            if (cfg.h4_ema > 0 && has_h4_ema) {
                if (go_buy  && !(h4_b0.c > h4_ema_val)) go_buy = false; // note: causal previous closed H4 bar or use h4 closed
                if (go_sell && !(h4_b0.c < h4_ema_val)) go_sell = false;
            }
            if (!go_buy && !go_sell) return;

            int d = go_buy ? 1 : -1;
            int32_t op = go_buy ? ask : bid;
            int32_t sl = cfg.stop_loss > 0 ? (go_buy ? bid - cfg.stop_loss : ask + cfg.stop_loss) : 0;
            pos.push_back({d, op, sl, 0, ts});
            trades++; m_trades++;
            if (max_grid < 1) max_grid = 1;
            if (m_max_grid < 1) m_max_grid = 1;
            bar_done_ts = cur_bar_start;
            goto update_eq;
        }

        for (size_t i = pos.size(); i-- > 0;) {
            Pos& o = pos[i];
            if (o.sl != 0) {
                if (o.dir == 1 && bid <= o.sl) { close_pos(i, bid, ts, o.sl < o.open); continue; }
                else if (o.dir == -1 && ask >= o.sl) { close_pos(i, ask, ts, o.sl > o.open); continue; }
            }
            if (cfg.max_hold_sec > 0 && ts >= o.open_ts + (uint32_t)cfg.max_hold_sec) {
                close_pos(i, o.dir == 1 ? bid : ask, ts, false); continue;
            }
            int32_t fav = (o.dir == 1) ? (bid - o.open) : (o.open - ask);
            if (fav < o.min_fav) o.min_fav = fav;
            if (cfg.rec_mae_pts > 0 && o.min_fav <= -cfg.rec_mae_pts && fav >= cfg.rec_lock_pts) {
                close_pos(i, o.dir == 1 ? bid : ask, ts, false); continue;
            }
        }

        if (!pos.empty()) {
            for (auto& o : pos) {
                if (o.dir == 1) {
                    int32_t prof = bid - o.open;
                    if (cfg.be_trigger > 0 && prof >= cfg.be_trigger) {
                        int32_t s = o.open + cfg.be_lock; if (o.sl == 0 || s > o.sl) o.sl = s;
                    }
                    if (cfg.be2_trigger > 0 && prof >= cfg.be2_trigger) {
                        int32_t s = o.open + cfg.be2_lock; if (o.sl == 0 || s > o.sl) o.sl = s;
                    }
                    if (cfg.tr2_start > 0 && prof >= cfg.tr2_start) {
                        int32_t s = bid - cfg.tr2_dist;
                        if (o.sl == 0 || s >= o.sl + cfg.trail_step) o.sl = s;
                    } else if (cfg.trail_start > 0 && prof >= cfg.trail_start) {
                        int32_t s = bid - cfg.trail_dist;
                        if (o.sl == 0 || s >= o.sl + cfg.trail_step) o.sl = s;
                    }
                } else {
                    int32_t prof = o.open - ask;
                    if (cfg.be_trigger > 0 && prof >= cfg.be_trigger) {
                        int32_t s = o.open - cfg.be_lock; if (o.sl == 0 || s < o.sl) o.sl = s;
                    }
                    if (cfg.be2_trigger > 0 && prof >= cfg.be2_trigger) {
                        int32_t s = o.open - cfg.be2_lock; if (o.sl == 0 || s < o.sl) o.sl = s;
                    }
                    if (cfg.tr2_start > 0 && prof >= cfg.tr2_start) {
                        int32_t s = ask + cfg.tr2_dist;
                        if (o.sl == 0 || s <= o.sl - cfg.trail_step) o.sl = s;
                    } else if (cfg.trail_start > 0 && prof >= cfg.trail_start) {
                        int32_t s = ask + cfg.trail_dist;
                        if (o.sl == 0 || s <= o.sl - cfg.trail_step) o.sl = s;
                    }
                }
            }
            if (cfg.take_profit > 0) {
                int64_t fl = open_pnl_c(bid, ask);
                if (fl >= (int64_t)cfg.take_profit * (int64_t)pos.size()) {
                    while (!pos.empty()) close_pos(pos.size() - 1, pos.back().dir == 1 ? bid : ask, ts, false);
                }
            }
        }

    update_eq:
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        if (eq_c > peak_eq_c) peak_eq_c = eq_c;
        int64_t dd_c = peak_eq_c - eq_c;
        if (dd_c > max_dd_c) max_dd_c = dd_c;
        if (eq_c > m_peak_eq_c) m_peak_eq_c = eq_c;
        int64_t mdd = m_peak_eq_c - eq_c;
        if (mdd > m_max_dd_c) m_max_dd_c = mdd;
        if (rec_daily) {
            uint32_t day = ts / 86400u;
            if (cur_day == UINT32_MAX) { cur_day = day; day_eq_c = eq_c; day_dd_c = dd_c; }
            else if (day != cur_day) {
                daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
                cur_day = day; day_eq_c = eq_c; day_dd_c = dd_c;
            } else { day_eq_c = eq_c; if (dd_c > day_dd_c) day_dd_c = dd_c; }
        }
    }

    void begin_month(int32_t bid, int32_t ask) {
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        m_start_eq_c = m_peak_eq_c = eq_c; m_max_dd_c = 0;
        m_gp_c = m_gl_c = 0; m_trades = m_baskets = m_wins = m_max_grid = 0;
    }
    void end_month(int mi, int32_t bid, int32_t ask) {
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        double pnl = (eq_c - m_start_eq_c) / 100.0;
        double dd = m_max_dd_c / 100.0;
        months[mi] = {pnl, dd, pnl / std::max(dd, 1.0), m_gp_c / 100.0, m_gl_c / 100.0, eq_c / 100.0, m_trades, m_baskets, m_wins, m_max_grid};
    }
    Summary finalize(int32_t lb, int32_t la) {
        if (rec_daily && cur_day != UINT32_MAX) daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
        Summary s; s.cfg = cfg; s.months = months;
        int64_t end_eq_c = balance_c + open_pnl_c(lb, la);
        s.net = (end_eq_c - 1000000) / 100.0;
        s.max_dd = max_dd_c / 100.0;
        s.total_erf = s.net / std::max(s.max_dd, 1.0);
        s.pf = (gl_c > 0) ? ((double)gp_c / (double)gl_c) : (gp_c > 0 ? 999.0 : 0.0);
        s.wr = (baskets > 0) ? (100.0 * win_baskets / baskets) : 0.0;
        s.trades = trades; s.baskets = baskets; s.sl_hits = sl_hits; s.max_grid = max_grid;
        std::vector<double> erfs; erfs.reserve(NUM_MONTHS);
        double sum_erf = 0;
        for (int i = 0; i < NUM_MONTHS; i++) {
            double e = months[i].erf; erfs.push_back(e); sum_erf += e;
            if (months[i].pnl > 0) { s.win_all++; if (i < 23) s.win_full++; if (i < 12) s.win_25++; else s.win_26++; }
            if (i < 12) s.net_25 += months[i].pnl; else s.net_26 += months[i].pnl;
        }
        std::sort(erfs.begin(), erfs.end());
        s.min_erf = erfs[0]; s.med5_erf = erfs[2];
        s.med12_erf = 0.5 * (erfs[5] + erfs[6]);
        s.med15_erf = erfs[7];
        s.med24_erf = 0.5 * (erfs[11] + erfs[12]);
        s.avg_erf = sum_erf / NUM_MONTHS;
        if (rec_daily) s.daily = std::move(daily);
        return s;
    }
};

static std::vector<Config> load_configs(const std::string& path) {
    std::vector<Config> out;
    std::ifstream in(path); std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line); Config c;
        if (ss >> c.id >> c.tf_sec >> c.stop_loss >> c.take_profit >> c.open_point >> c.open_time
               >> c.time_start >> c.time_end >> c.max_orders >> c.max_spread
               >> c.be_trigger >> c.be_lock >> c.be2_trigger >> c.be2_lock
               >> c.trail_start >> c.trail_dist >> c.trail_step >> c.tr2_start >> c.tr2_dist
               >> c.trend_ema >> c.h4_ema >> c.min_delay_sec >> c.max_b1_body >> c.max_open_pt
               >> c.max_b1_bps >> c.max_dist_bps >> c.max_b1_atr_x100 >> c.max_dist_atr_x100
               >> c.rec_mae_pts >> c.rec_lock_pts >> c.fri_cutoff_hr >> c.max_hold_sec >> c.comm_cents) {
            out.push_back(c);
        }
    }
    return out;
}

static std::string day_to_iso(uint32_t ts) {
    time_t t = (time_t)ts; struct tm g; gmtime_r(&t, &g);
    char b[16]; std::snprintf(b, sizeof(b), "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
    return b;
}

int main(int argc, char** argv) {
    if (argc < 4) return 1;
    auto cfgs = load_configs(argv[2]);
    std::string dp = (argc >= 5) ? argv[4] : "";
    bool rec_daily = !dp.empty();
    int ncfg = (int)cfgs.size();
    std::vector<State> st(ncfg);
    for (int i = 0; i < ncfg; i++) st[i].init(cfgs[i], rec_daily);
    int32_t lb = 0, la = 0;
    std::vector<Tick> buf(1 << 17);
    auto t0 = std::chrono::steady_clock::now();
    for (int mi = 0; mi < NUM_MONTHS; mi++) {
        std::string path = std::string(argv[1]) + "/" + MONTH_NAMES[mi] + ".bin";
        FILE* f = fopen(path.c_str(), "rb"); if (!f) return 2;
        bool started = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f);
            if (!n) break;
            if (!started) { for (int i = 0; i < ncfg; i++) st[i].begin_month(buf[0].bid, buf[0].ask); started = true; }
            #pragma omp parallel for schedule(dynamic, 4) if(ncfg >= 4)
            for (int i = 0; i < ncfg; i++) {
                for (size_t k = 0; k < n; k++) st[i].on_tick(buf[k].ts, buf[k].bid, buf[k].ask);
            }
            lb = buf[n - 1].bid; la = buf[n - 1].ask;
        }
        fclose(f);
        for (int i = 0; i < ncfg; i++) st[i].end_month(mi, lb, la);
    }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::vector<Summary> res; res.reserve(ncfg);
    for (int i = 0; i < ncfg; i++) res.push_back(st[i].finalize(lb, la));

    std::ofstream out(argv[3]);
    out << "id,tp,ot,ema,be_t,be_l,be2_t,be2_l,tr_s,tr_d,tr_st,tr2_s,tr2_d,mb1b,mb1bps,mdbps,mb1a,mdista,rcm,rcl,fri,win_all,win_full,net,dd,tot_erf,min_erf,med5,med12,med15,med24,avg_erf,pf,wr,trades,sl_hits\n";
    out << std::fixed << std::setprecision(4);
    for (const auto& s : res) {
        const auto& c = s.cfg;
        out << c.id << "," << c.take_profit << "," << c.open_time << "," << c.trend_ema << ","
            << c.be_trigger << "," << c.be_lock << "," << c.be2_trigger << "," << c.be2_lock << ","
            << c.trail_start << "," << c.trail_dist << "," << c.trail_step << "," << c.tr2_start << "," << c.tr2_dist << ","
            << c.max_b1_body << "," << c.max_b1_bps << "," << c.max_dist_bps << "," << c.max_b1_atr_x100 << "," << c.max_dist_atr_x100 << ","
            << c.rec_mae_pts << "," << c.rec_lock_pts << "," << c.fri_cutoff_hr << ","
            << s.win_all << "," << s.win_full << "," << s.net << "," << s.max_dd << "," << s.total_erf << ","
            << s.min_erf << "," << s.med5_erf << "," << s.med12_erf << "," << s.med15_erf << "," << s.med24_erf << "," << s.avg_erf << ","
            << s.pf << "," << s.wr << "," << s.trades << "," << s.sl_hits << "\n";
        if (rec_daily) {
            std::ofstream jf(dp + "_" + std::to_string(c.id) + ".json");
            jf << std::fixed << std::setprecision(4);
            jf << "{\"config\":{\"id\":" << c.id << ",\"tf\":\"H1\",\"tf_sec\":3600,\"StopLoss\":" << c.stop_loss
               << ",\"TakeProfit\":" << c.take_profit << ",\"OpenPoint\":" << c.open_point << ",\"OpenTime\":" << c.open_time
               << ",\"TimeStart\":" << c.time_start << ",\"TimeEnd\":" << c.time_end << ",\"MaxOrders\":" << c.max_orders
               << ",\"MaxSpread\":" << c.max_spread << ",\"BETrigger\":" << c.be_trigger << ",\"BELock\":" << c.be_lock
               << ",\"BE2Trigger\":" << c.be2_trigger << ",\"BE2Lock\":" << c.be2_lock
               << ",\"TrailStart\":" << c.trail_start << ",\"TrailDist\":" << c.trail_dist << ",\"TrailStep\":" << c.trail_step
               << ",\"Trail2Start\":" << c.tr2_start << ",\"Trail2Dist\":" << c.tr2_dist
               << ",\"TrendEMA\":" << c.trend_ema << ",\"MinBarDelaySec\":" << c.min_delay_sec
               << ",\"MaxPrevBarBody\":" << c.max_b1_body << ",\"MaxOpenPoint\":" << c.max_open_pt
               << ",\"MaxPrevBarBps\":" << c.max_b1_bps << ",\"MaxDistBps\":" << c.max_dist_bps
               << ",\"MaxB1ATRx100\":" << c.max_b1_atr_x100 << ",\"MaxDistATRx100\":" << c.max_dist_atr_x100
               << ",\"RecMAEPts\":" << c.rec_mae_pts << ",\"RecClosePts\":" << c.rec_lock_pts
               << ",\"FriCutoffHr\":" << c.fri_cutoff_hr << ",\"Lots\":0.01,\"comm_rt\":" << (c.comm_cents/100.0) << "},";
            jf << "\"summary\":{\"win_months_all\":" << s.win_all << ",\"win_months_full\":" << s.win_full
               << ",\"win_2025\":" << s.win_25 << ",\"win_2026\":" << s.win_26
               << ",\"net_profit\":" << s.net << ",\"net_2025\":" << s.net_25 << ",\"net_2026\":" << s.net_26
               << ",\"max_dd\":" << s.max_dd << ",\"total_erf\":" << s.total_erf
               << ",\"worst_erf_all\":" << s.min_erf << ",\"worst_erf_full\":" << s.min_erf
               << ",\"median5_wc_erf_all\":" << s.med5_erf << ",\"median5_wc_erf_full\":" << s.med5_erf
               << ",\"median12_wc_erf_all\":" << s.med12_erf << ",\"median15_wc_erf_all\":" << s.med15_erf
               << ",\"median15_wc_erf_full\":" << s.med15_erf << ",\"median24_wc_erf_all\":" << s.med24_erf
               << ",\"avg_monthly_erf\":" << s.avg_erf << ",\"worst_month_pnl\":0,\"profit_factor\":" << s.pf
               << ",\"win_rate\":" << s.wr << ",\"total_trades\":" << s.trades << ",\"total_baskets\":" << s.baskets
               << ",\"sl_baskets\":" << s.sl_hits << ",\"tp_baskets\":" << (s.baskets - s.sl_hits) << ",\"max_grid\":" << s.max_grid << "},\"months\":[";
            for (int i = 0; i < NUM_MONTHS; i++) {
                const auto& m = s.months[i]; if (i) jf << ",";
                jf << "{\"ym\":\"" << MONTH_NAMES[i] << "\",\"pnl\":" << m.pnl << ",\"max_dd\":" << m.max_dd << ",\"erf\":" << m.erf
                   << ",\"trades\":" << m.trades << ",\"baskets\":" << m.baskets << ",\"wins\":" << m.wins << ",\"max_grid\":" << m.max_grid
                   << ",\"gp\":" << m.gp << ",\"gl\":" << m.gl << ",\"end_eq\":" << m.end_eq << "}";
            }
            jf << "],\"daily\":[";
            for (size_t i = 0; i < s.daily.size(); i++) {
                if (i) jf << ",";
                jf << "{\"date\":\"" << day_to_iso(s.daily[i].t) << "\",\"eq\":" << s.daily[i].eq << ",\"dd\":" << s.daily[i].dd << "}";
            }
            jf << "]}";
        }
    }

    std::sort(res.begin(), res.end(), [](const Summary& a, const Summary& b) {
        if (a.win_all != b.win_all) return a.win_all > b.win_all;
        if (std::abs(a.med24_erf - b.med24_erf) > 1e-6) return a.med24_erf > b.med24_erf;
        if (std::abs(a.med15_erf - b.med15_erf) > 1e-6) return a.med15_erf > b.med15_erf;
        return a.min_erf > b.min_erf;
    });
    std::printf("DONE %zu configs in %.2fs\n", cfgs.size(), sec);
    std::cout << "id     tp  ot   ema be2    tr2     mb1bps mdbps mb1a mda rec     W24 minERF med5   med12  med15  med24   Net$    DD$   TotERF  PF    Tr SL#\n";
    for (int i = 0; i < std::min(30, (int)res.size()); i++) {
        const auto& r = res[i]; const auto& c = r.cfg;
        std::printf("%-6d %3d %4d %2d  %3d/%-2d %3d/%-2d  %4d   %4d  %4d %3d %4d/%-2d %2d %6.3f %6.3f %6.3f %6.3f %6.3f %7.2f %6.2f %6.2f %5.2f %3d %2d\n",
            c.id, c.take_profit, c.open_time, c.trend_ema, c.be2_trigger, c.be2_lock, c.tr2_start, c.tr2_dist,
            c.max_b1_bps, c.max_dist_bps, c.max_b1_atr_x100, c.max_dist_atr_x100, c.rec_mae_pts, c.rec_lock_pts,
            r.win_all, r.min_erf, r.med5_erf, r.med12_erf, r.med15_erf, r.med24_erf, r.net, r.max_dd, r.total_erf, r.pf, r.trades, r.sl_hits);
    }
    return 0;
}
