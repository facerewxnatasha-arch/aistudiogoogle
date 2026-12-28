// Fast, strictly causal, single-threaded C++20 backtester for IS Lime EA v2.1
// Exact integer-cent arithmetic on real ICTrading XAUUSD ticks.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <ctime>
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
    int stop_loss = 6000;
    int take_profit = 250;
    int open_point = 200;
    int open_time = 3600;
    int time_start = 12;
    int time_end = 20;
    int max_orders = 1;
    int max_spread = 60;
    int be_trigger = 70;
    int be_lock = 15;
    int trail_start = 120;
    int trail_dist = 70;
    int trail_step = 10;
    int trend_ema = 30;
    int cooldown_sec = 0;
    int max_hold_sec = 0;
    int max_b1_body = 0;
    int max_b1_range = 0;
    int min_b1_body = 0;
    int ema_slope = 0;
    int min_delay_sec = 0;
    int max_open_pt = 0;
    int close_on_opp = 0; // 0=off, 1=close on bar1 crossing EMA against trade, 2=close on 2-bar opp pattern
    int pattern_mode = 0; // 0=classic 4-bar(b3,b2 vs b1,b0), 1=3-bar(b2 vs b1,b0), 2=2-bar pullback(b1 vs b0)
    int entry_dip = 0; // optional causal pullback points after signal armed on current bar
    int comm_cents = 7;
};

struct Pos {
    int dir;
    int32_t open;
    int32_t sl;
    uint32_t open_ts;
    uint32_t open_bar;
};

struct MonthStat {
    double pnl = 0, max_dd = 0, erf = 0, gp = 0, gl = 0, end_eq = 10000;
    int trades = 0, baskets = 0, wins = 0, max_grid = 0;
};

struct DailyPt { uint32_t t; double eq; double dd; };

struct Summary {
    Config cfg;
    int win_all = 0, win_full = 0, win_25 = 0, win_26 = 0;
    double net = 0, net_25 = 0, net_26 = 0, max_dd = 0, total_erf = 0;
    double min_erf = 0, med5_erf = 0, med12_erf = 0, med15_erf = 0, med24_erf = 0, avg_erf = 0;
    double pf = 0, wr = 0;
    int trades = 0, baskets = 0, sl_hits = 0, max_grid = 0;
    std::array<MonthStat, NUM_MONTHS> months{};
    std::vector<DailyPt> daily;
};

static inline std::string tf_name(int s) {
    if (s == 60) return "M1";
    if (s == 300) return "M5";
    if (s == 900) return "M15";
    if (s == 1800) return "M30";
    if (s == 3600) return "H1";
    if (s == 14400) return "H4";
    if (s == 86400) return "D1";
    return std::to_string(s);
}

struct State {
    Config cfg;
    Bar b[4];
    bool has_ema = false;
    double ema = 0.0, prev_ema = 0.0, ema_alpha = 0.0;
    std::vector<Pos> pos;
    int64_t balance_c = 1000000, peak_eq_c = 1000000, max_dd_c = 0;
    int64_t open_sum_px = 0;
    int basket_dir = 0;
    int64_t basket_realized_c = 0, gp_c = 0, gl_c = 0;
    int trades = 0, baskets = 0, win_baskets = 0, sl_hits = 0, max_grid = 0;
    uint32_t last_close_ts = 0, bar_done_ts = UINT32_MAX;
    bool rec_daily = false;
    uint32_t cur_day = UINT32_MAX;
    int64_t day_eq_c = 1000000, day_dd_c = 0;
    std::vector<DailyPt> daily;
    int64_t m_start_eq_c = 1000000, m_peak_eq_c = 1000000, m_max_dd_c = 0;
    int64_t m_gp_c = 0, m_gl_c = 0;
    int m_trades = 0, m_baskets = 0, m_wins = 0, m_max_grid = 0;
    std::array<MonthStat, NUM_MONTHS> months{};

    uint32_t cur_bar_start = UINT32_MAX, next_bar_start = 0;
    uint32_t entry_start_ts = 0, entry_deadline = 0;
    int armed_dir = 0; int32_t armed_lim = 0;
    int cur_hour = 0;
    bool hour_in_sess = false;
    uint32_t hour_end_ts = 0;
    bool has_be_or_tr = false;

    void init(const Config& c, bool rd) {
        cfg = c;
        rec_daily = rd;
        if (c.trend_ema > 0) ema_alpha = 2.0 / (c.trend_ema + 1.0);
        has_be_or_tr = (c.be_trigger > 0 || c.trail_start > 0);
        pos.reserve(std::max(4, c.max_orders));
    }

    inline int64_t open_pnl_c(int32_t bid, int32_t ask) const {
        int n = (int)pos.size();
        if (n == 0) return 0;
        if (basket_dir == 1) return (int64_t)n * (bid - cfg.comm_cents) - open_sum_px;
        return open_sum_px - (int64_t)n * (ask + cfg.comm_cents);
    }

    inline void add_pos(int dir, int32_t open_px, int32_t sl, uint32_t ts) {
        pos.push_back({dir, open_px, sl, ts, cur_bar_start});
        open_sum_px += open_px;
        basket_dir = dir;
        trades++; m_trades++;
        int sz = (int)pos.size();
        if (sz > max_grid) max_grid = sz;
        if (sz > m_max_grid) m_max_grid = sz;
        if (sz >= cfg.max_orders) bar_done_ts = cur_bar_start;
    }

    inline void close_pos(size_t idx, int32_t exit_px, uint32_t ts, bool is_sl) {
        const Pos& o = pos[idx];
        int64_t pnl = (o.dir == 1 ? (int64_t)(exit_px - o.open) : (int64_t)(o.open - exit_px)) - cfg.comm_cents;
        open_sum_px -= o.open;
        balance_c += pnl;
        basket_realized_c += pnl;
        if (pnl >= 0) { gp_c += pnl; m_gp_c += pnl; }
        else { gl_c += -pnl; m_gl_c += -pnl; }
        last_close_ts = ts;
        bar_done_ts = cur_bar_start;
        if (is_sl) sl_hits++;
        pos.erase(pos.begin() + idx);
        if (pos.empty()) {
            baskets++; m_baskets++;
            if (basket_realized_c >= 0) { win_baskets++; m_wins++; }
            basket_realized_c = 0;
            basket_dir = 0;
            open_sum_px = 0;
        }
    }

    inline void close_all(int32_t bid, int32_t ask, uint32_t ts, bool count_sl = false) {
        while (!pos.empty()) {
            int32_t px = (pos.back().dir == 1) ? bid : ask;
            close_pos(pos.size() - 1, px, ts, count_sl);
        }
    }

    inline void on_tick(uint32_t ts, int32_t bid, int32_t ask) {
        bool new_bar = false;
        if (__builtin_expect(ts >= next_bar_start, 0)) {
            uint32_t bs = (ts / (uint32_t)cfg.tf_sec) * (uint32_t)cfg.tf_sec;
            if (b[0].valid && bs != cur_bar_start) {
                if (cfg.trend_ema > 0) {
                    double cl = (double)b[0].c;
                    if (!has_ema) { ema = cl; prev_ema = cl; has_ema = true; }
                    else { prev_ema = ema; ema = ema_alpha * cl + (1.0 - ema_alpha) * ema; }
                }
                b[3] = b[2]; b[2] = b[1]; b[1] = b[0];
                new_bar = true;
            }
            cur_bar_start = bs;
            next_bar_start = bs + (uint32_t)cfg.tf_sec;
            entry_start_ts = bs + (uint32_t)cfg.min_delay_sec;
            entry_deadline = bs + (uint32_t)cfg.open_time;
            b[0] = {bs, bid, bid, bid, bid, true};
            armed_dir = 0; armed_lim = 0;

            // Causal bar-close exit check if enabled
            if (new_bar && !pos.empty() && cfg.close_on_opp > 0 && has_ema) {
                if (cfg.close_on_opp == 1) {
                    if ((basket_dir == 1 && b[1].c < ema) || (basket_dir == -1 && b[1].c > ema)) {
                        close_all(bid, ask, ts, false);
                    }
                } else if (cfg.close_on_opp == 2 && b[2].valid) {
                    if ((basket_dir == 1 && b[2].o > b[2].c && b[1].o > b[1].c) ||
                        (basket_dir == -1 && b[2].o < b[2].c && b[1].o < b[1].c)) {
                        close_all(bid, ask, ts, false);
                    }
                }
            }
        } else {
            if (bid > b[0].h) b[0].h = bid;
            if (bid < b[0].l) b[0].l = bid;
            b[0].c = bid;
        }

        if (__builtin_expect(ts >= hour_end_ts, 0)) {
            cur_hour = (int)((ts / 3600u) % 24u);
            hour_in_sess = (cur_hour >= cfg.time_start && cur_hour < cfg.time_end);
            hour_end_ts = ((ts / 3600u) + 1u) * 3600u;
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
            if (!b[3].valid) return;
            if (cfg.cooldown_sec > 0 && last_close_ts > 0 && ts < last_close_ts + (uint32_t)cfg.cooldown_sec) return;
            if (cfg.max_spread > 0 && (ask - bid) > cfg.max_spread) return;

            int32_t b1_body = std::abs(b[1].c - b[1].o);
            if (cfg.max_b1_body > 0 && b1_body > cfg.max_b1_body) return;
            if (cfg.min_b1_body > 0 && b1_body < cfg.min_b1_body) return;
            if (cfg.max_b1_range > 0 && (b[1].h - b[1].l) > cfg.max_b1_range) return;

            if (cfg.entry_dip > 0 && armed_dir != 0) {
                if (armed_dir == 1 && bid <= armed_lim) {
                    add_pos(+1, ask, cfg.stop_loss > 0 ? bid - cfg.stop_loss : 0, ts);
                    armed_dir = 0;
                    goto update_eq;
                } else if (armed_dir == -1 && ask >= armed_lim) {
                    add_pos(-1, bid, cfg.stop_loss > 0 ? ask + cfg.stop_loss : 0, ts);
                    armed_dir = 0;
                    goto update_eq;
                }
                return;
            }
            int32_t cur_body_buy = b[0].c - b[0].o;
            int32_t cur_body_sell = b[0].o - b[0].c;
            bool pat_buy = false, pat_sell = false;
            if (cfg.pattern_mode == 0) {
                pat_buy  = (b[3].o > b[3].c && b[2].o > b[2].c && b[1].o < b[1].c);
                pat_sell = (b[3].o < b[3].c && b[2].o < b[2].c && b[1].o > b[1].c);
            } else if (cfg.pattern_mode == 1) {
                pat_buy  = (b[2].o > b[2].c && b[1].o < b[1].c);
                pat_sell = (b[2].o < b[2].c && b[1].o > b[1].c);
            } else if (cfg.pattern_mode == 2) {
                pat_buy  = (b[1].o > b[1].c);
                pat_sell = (b[1].o < b[1].c);
            }
            bool go_buy  = (pat_buy  && cur_body_buy  >= cfg.open_point && (cfg.max_open_pt == 0 || cur_body_buy  <= cfg.max_open_pt));
            bool go_sell = (pat_sell && cur_body_sell >= cfg.open_point && (cfg.max_open_pt == 0 || cur_body_sell <= cfg.max_open_pt));
            if (!go_buy && !go_sell) return;

            if (cfg.trend_ema > 0 && has_ema) {
                if (go_buy && !(b[1].c > ema && (!cfg.ema_slope || ema > prev_ema))) go_buy = false;
                if (go_sell && !(b[1].c < ema && (!cfg.ema_slope || ema < prev_ema))) go_sell = false;
            }
            if (cfg.entry_dip > 0) {
                if (armed_dir == 0) {
                    if (go_buy) { armed_dir = 1; armed_lim = bid - cfg.entry_dip; }
                    else if (go_sell) { armed_dir = -1; armed_lim = ask + cfg.entry_dip; }
                }
                if (armed_dir == 1 && bid <= armed_lim) {
                    add_pos(+1, ask, cfg.stop_loss > 0 ? bid - cfg.stop_loss : 0, ts);
                    armed_dir = 0;
                } else if (armed_dir == -1 && ask >= armed_lim) {
                    add_pos(-1, bid, cfg.stop_loss > 0 ? ask + cfg.stop_loss : 0, ts);
                    armed_dir = 0;
                }
            } else {
                if (go_buy) add_pos(+1, ask, cfg.stop_loss > 0 ? bid - cfg.stop_loss : 0, ts);
                else if (go_sell) add_pos(-1, bid, cfg.stop_loss > 0 ? ask + cfg.stop_loss : 0, ts);
            }
            goto update_eq;
        }

        for (size_t i = pos.size(); i-- > 0;) {
            Pos& o = pos[i];
            if (o.sl != 0) {
                if (o.dir == 1 && bid <= o.sl) { close_pos(i, bid, ts, o.sl < o.open); continue; }
                else if (o.dir == -1 && ask >= o.sl) { close_pos(i, ask, ts, o.sl > o.open); continue; }
            }
            if (cfg.max_hold_sec > 0 && ts >= o.open_ts + (uint32_t)cfg.max_hold_sec) {
                close_pos(i, o.dir == 1 ? bid : ask, ts, false);
            }
        }

        if (!pos.empty() && has_be_or_tr) {
            for (auto& o : pos) {
                if (o.dir == 1) {
                    int32_t prof = bid - o.open;
                    if (cfg.be_trigger > 0 && prof >= cfg.be_trigger) {
                        int32_t be_sl = o.open + cfg.be_lock;
                        if (o.sl == 0 || be_sl > o.sl) o.sl = be_sl;
                    }
                    if (cfg.trail_start > 0 && prof >= cfg.trail_start) {
                        int32_t new_sl = bid - cfg.trail_dist;
                        if (o.sl == 0 || new_sl >= o.sl + cfg.trail_step) o.sl = new_sl;
                    }
                } else {
                    int32_t prof = o.open - ask;
                    if (cfg.be_trigger > 0 && prof >= cfg.be_trigger) {
                        int32_t be_sl = o.open - cfg.be_lock;
                        if (o.sl == 0 || be_sl < o.sl) o.sl = be_sl;
                    }
                    if (cfg.trail_start > 0 && prof >= cfg.trail_start) {
                        int32_t new_sl = ask + cfg.trail_dist;
                        if (o.sl == 0 || new_sl <= o.sl - cfg.trail_step) o.sl = new_sl;
                    }
                }
            }
        }

        if (!pos.empty() && cfg.take_profit > 0) {
            int64_t fl = open_pnl_c(bid, ask);
            if (fl >= (int64_t)cfg.take_profit * (int64_t)pos.size()) close_all(bid, ask, ts);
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
        m_start_eq_c = eq_c; m_peak_eq_c = eq_c; m_max_dd_c = 0;
        m_gp_c = m_gl_c = 0; m_trades = m_baskets = m_wins = m_max_grid = 0;
    }

    void end_month(int mi, int32_t bid, int32_t ask) {
        int64_t eq_c = balance_c + open_pnl_c(bid, ask);
        double pnl = (eq_c - m_start_eq_c) / 100.0;
        double dd = m_max_dd_c / 100.0;
        months[mi] = {pnl, dd, pnl / std::max(dd, 1.0), m_gp_c / 100.0, m_gl_c / 100.0, eq_c / 100.0, m_trades, m_baskets, m_wins, m_max_grid};
    }

    Summary finalize(int32_t last_bid, int32_t last_ask) {
        if (rec_daily && cur_day != UINT32_MAX) daily.push_back({cur_day * 86400u, day_eq_c / 100.0, day_dd_c / 100.0});
        Summary s; s.cfg = cfg; s.months = months;
        int64_t end_eq_c = balance_c + open_pnl_c(last_bid, last_ask);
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
               >> c.be_trigger >> c.be_lock >> c.trail_start >> c.trail_dist >> c.trail_step
               >> c.trend_ema >> c.cooldown_sec >> c.max_hold_sec
               >> c.max_b1_body >> c.max_b1_range >> c.min_b1_body >> c.ema_slope
               >> c.min_delay_sec >> c.max_open_pt >> c.close_on_opp >> c.pattern_mode >> c.entry_dip >> c.comm_cents) {
            out.push_back(c);
        }
    }
    return out;
}

static std::vector<Summary> run_batch(const std::vector<Config>& cfgs, const std::string& bin_dir, bool rec_daily) {
    std::vector<State> st(cfgs.size());
    for (size_t i = 0; i < cfgs.size(); i++) st[i].init(cfgs[i], rec_daily);
    int32_t last_bid = 0, last_ask = 0;
    std::vector<Tick> buf(1 << 17);
    for (int mi = 0; mi < NUM_MONTHS; mi++) {
        std::string path = bin_dir + "/" + MONTH_NAMES[mi] + ".bin";
        FILE* f = fopen(path.c_str(), "rb"); if (!f) exit(1);
        bool started = false;
        while (true) {
            size_t n = fread(buf.data(), sizeof(Tick), buf.size(), f);
            if (!n) break;
            if (!started) { for (auto& s : st) s.begin_month(buf[0].bid, buf[0].ask); started = true; }
            for (auto& s : st) for (size_t k = 0; k < n; k++) s.on_tick(buf[k].ts, buf[k].bid, buf[k].ask);
            last_bid = buf[n - 1].bid; last_ask = buf[n - 1].ask;
        }
        fclose(f);
        for (auto& s : st) s.end_month(mi, last_bid, last_ask);
    }
    std::vector<Summary> res; res.reserve(cfgs.size());
    for (auto& s : st) res.push_back(s.finalize(last_bid, last_ask));
    return res;
}

static void write_csv(const std::string& path, const std::vector<Summary>& res) {
    std::ofstream out(path);
    out << "id,pat,tf,sl,tp,op,ot,hs,he,max_b1b,max_b1r,min_b1b,slope,delay,max_op,coo,be_t,be_l,tr_s,tr_d,ema,mh,win_all,win_full,win_25,win_26,net,net_25,net_26,dd,tot_erf,min_erf,med5,med12,med15,med24,avg_erf,pf,wr,trades,sl_hits\n";
    out << std::fixed << std::setprecision(4);
    for (const auto& s : res) {
        const auto& c = s.cfg;
        out << c.id << "," << c.pattern_mode << "," << tf_name(c.tf_sec) << "," << c.stop_loss << "," << c.take_profit << ","
            << c.open_point << "," << c.open_time << "," << c.time_start << "," << c.time_end << ","
            << c.max_b1_body << "," << c.max_b1_range << "," << c.min_b1_body << "," << c.ema_slope << ","
            << c.min_delay_sec << "," << c.max_open_pt << "," << c.close_on_opp << ","
            << c.be_trigger << "," << c.be_lock << "," << c.trail_start << "," << c.trail_dist << ","
            << c.trend_ema << "," << c.max_hold_sec << ","
            << s.win_all << "," << s.win_full << "," << s.win_25 << "," << s.win_26 << ","
            << s.net << "," << s.net_25 << "," << s.net_26 << "," << s.max_dd << ","
            << s.total_erf << "," << s.min_erf << "," << s.med5_erf << ","
            << s.med12_erf << "," << s.med15_erf << "," << s.med24_erf << "," << s.avg_erf << ","
            << s.pf << "," << s.wr << "," << s.trades << "," << s.sl_hits << "\n";
    }
}


static std::string day_to_iso(uint32_t ts) {
    time_t t = (time_t)ts;
    struct tm g;
    gmtime_r(&t, &g);
    char b[16];
    std::snprintf(b, sizeof(b), "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
    return std::string(b);
}

static void write_detail_json(const std::string& path, const Summary& s) {
    const auto& c = s.cfg; std::ofstream out(path); out << std::fixed << std::setprecision(4);
    out << "{\n  \"config\": {\"id\":" << c.id << ",\"tf\":\"" << tf_name(c.tf_sec) << "\",\"tf_sec\":" << c.tf_sec
        << ",\"StopLoss\":" << c.stop_loss << ",\"TakeProfit\":" << c.take_profit
        << ",\"OpenPoint\":" << c.open_point << ",\"OpenTime\":" << c.open_time
        << ",\"TimeStart\":" << c.time_start << ",\"TimeEnd\":" << c.time_end
        << ",\"MaxOrders\":" << c.max_orders << ",\"MaxSpread\":" << c.max_spread
        << ",\"BETrigger\":" << c.be_trigger << ",\"BELock\":" << c.be_lock
        << ",\"TrailStart\":" << c.trail_start << ",\"TrailDist\":" << c.trail_dist << ",\"TrailStep\":" << c.trail_step
        << ",\"TrendEMA\":" << c.trend_ema << ",\"CooldownSec\":" << c.cooldown_sec
        << ",\"MinBarDelaySec\":" << c.min_delay_sec << ",\"MaxPrevBarBody\":" << c.max_b1_body
        << ",\"Lots\":0.01,\"comm_rt\":" << (c.comm_cents / 100.0) << "},\n";
    out << "  \"summary\": {\"win_months_all\":" << s.win_all << ",\"win_months_full\":" << s.win_full
        << ",\"win_2025\":" << s.win_25 << ",\"win_2026\":" << s.win_26
        << ",\"net_profit\":" << s.net << ",\"net_2025\":" << s.net_25 << ",\"net_2026\":" << s.net_26
        << ",\"max_dd\":" << s.max_dd << ",\"total_erf\":" << s.total_erf
        << ",\"worst_erf_all\":" << s.min_erf << ",\"worst_erf_full\":" << s.min_erf
        << ",\"median5_wc_erf_all\":" << s.med5_erf << ",\"median5_wc_erf_full\":" << s.med5_erf
        << ",\"median12_wc_erf_all\":" << s.med12_erf
        << ",\"median15_wc_erf_all\":" << s.med15_erf << ",\"median15_wc_erf_full\":" << s.med15_erf
        << ",\"median24_wc_erf_all\":" << s.med24_erf
        << ",\"avg_monthly_erf\":" << s.avg_erf << ",\"worst_month_pnl\":0"
        << ",\"profit_factor\":" << s.pf << ",\"win_rate\":" << s.wr
        << ",\"total_trades\":" << s.trades << ",\"total_baskets\":" << s.baskets
        << ",\"sl_baskets\":" << s.sl_hits << ",\"tp_baskets\":" << (s.baskets - s.sl_hits)
        << ",\"max_grid\":" << s.max_grid << "},\n";
    out << "  \"months\": [";
    for (int i = 0; i < NUM_MONTHS; i++) {
        const auto& m = s.months[i]; if (i) out << ",";
        out << "{\"ym\":\"" << MONTH_NAMES[i] << "\",\"pnl\":" << m.pnl << ",\"max_dd\":" << m.max_dd
            << ",\"erf\":" << m.erf << ",\"trades\":" << m.trades << ",\"baskets\":" << m.baskets
            << ",\"wins\":" << m.wins << ",\"max_grid\":" << m.max_grid
            << ",\"gp\":" << m.gp << ",\"gl\":" << m.gl << ",\"end_eq\":" << m.end_eq << "}";
    }
    out << "],\n  \"daily\": [";
    for (size_t i = 0; i < s.daily.size(); i++) {
        if (i) out << ",";
        out << "{\"date\":\"" << day_to_iso(s.daily[i].t) << "\",\"eq\":" << s.daily[i].eq << ",\"dd\":" << s.daily[i].dd << "}";
    }
    out << "]}\n";
}

int main(int argc, char** argv) {
    if (argc < 4) return 1;
    auto cfgs = load_configs(argv[2]);
    auto t0 = std::chrono::steady_clock::now();
    std::string dp = (argc >= 5) ? argv[4] : "";
    auto res = run_batch(cfgs, argv[1], !dp.empty());
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    write_csv(argv[3], res);
    if (!dp.empty()) for (const auto& r : res) write_detail_json(dp + "_" + std::to_string(r.cfg.id) + ".json", r);
    std::sort(res.begin(), res.end(), [](const Summary& a, const Summary& b) {
        if (a.win_all != b.win_all) return a.win_all > b.win_all;
        if (std::abs(a.med24_erf - b.med24_erf) > 1e-6) return a.med24_erf > b.med24_erf;
        if (std::abs(a.med12_erf - b.med12_erf) > 1e-6) return a.med12_erf > b.med12_erf;
        return a.min_erf > b.min_erf;
    });
    std::printf("DONE %zu configs in %.2fs\n", cfgs.size(), sec);
    std::cout << "id     P tf   SL   TP  OP  H    mB1B mB1R slp del mOP coo BE/L  TR/D  EMA Dip W24 minERF med5   med12  med15  med24   Net$    DD$   TotERF  PF    Tr SL#\n";
    for (int i = 0; i < std::min(25, (int)res.size()); i++) {
        const auto& r = res[i]; const auto& c = r.cfg;
        std::printf("%-6d %d %-3s %4d %3d %3d %2d-%-2d %4d %4d %2d  %3d %3d %2d %3d/%-2d %3d/%-2d %2d %3d %2d %6.3f %6.3f %6.3f %6.3f %6.3f %7.2f %6.2f %6.2f %5.2f %3d %2d\n",
            c.id, c.pattern_mode, tf_name(c.tf_sec).c_str(), c.stop_loss, c.take_profit, c.open_point, c.time_start, c.time_end,
            c.max_b1_body, c.max_b1_range, c.ema_slope, c.min_delay_sec, c.max_open_pt, c.close_on_opp,
            c.be_trigger, c.be_lock, c.trail_start, c.trail_dist, c.trend_ema, c.entry_dip, r.win_all,
            r.min_erf, r.med5_erf, r.med12_erf, r.med15_erf, r.med24_erf,
            r.net, r.max_dd, r.total_erf, r.pf, r.trades, r.sl_hits);
    }
    return 0;
}
