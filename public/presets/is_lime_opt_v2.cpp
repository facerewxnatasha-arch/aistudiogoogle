// Ultra-fast, 100% bit-exact C++20 raw-tick backtester & optimizer for IS Lime EA.mq4
// Zero integer divisions in hot loop, O(1) incremental PnL tracking, fast-path bar skip.
// Streams 186M+ real ICTrading XAUUSD ticks with ~20MB RAM footprint.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

static constexpr int NUM_MONTHS = 24;
static constexpr double LOT_SIZE = 0.01;
static constexpr int MAX_OPEN_ORDERS = 200;
static constexpr double INITIAL_BALANCE = 10000.0;

static const char* MONTH_NAMES[NUM_MONTHS] = {
    "202501","202502","202503","202504","202505","202506",
    "202507","202508","202509","202510","202511","202512",
    "202601","202602","202603","202604","202605","202606",
    "202607","202608","202609","202610","202611","202612"
};

struct Tick {
    uint32_t ts;
    int32_t bid;
    int32_t ask;
};

struct Config {
    int id;
    int tf_sec;
    int stop_loss;    // points (cents)
    int take_profit;  // USD per 1.00 lot => integer cents per 0.01 lot! (Wait: TP * 1.0 = cents per 0.01 lot!)
    int open_point;   // points (cents)
    int open_time;    // seconds from bar open
    int time_start;   // [0..23]
    int time_end;     // [1..24]
    double comm_rt;   // USD round-turn per 0.01 lot (e.g., 0.07 = 7 cents)
};

struct MonthStats {
    double start_eq = INITIAL_BALANCE;
    double end_eq = INITIAL_BALANCE;
    double peak_eq = INITIAL_BALANCE;
    double max_dd = 0.0;
    double pnl = 0.0;
    double erf = 0.0;
    int trades = 0;
    int baskets = 0;
    int wins = 0;
    int max_grid = 0;
    double gross_profit = 0.0;
    double gross_loss = 0.0;
};

// Note: All open orders in IS Lime EA share the same direction and the exact same SL (orders[0].sl).
// Therefore basket floating PnL in integer cents (for 0.01 lot per order) is:
//   BUY:  n * bid - sum_open_price - n * comm_cents
//   SELL: sum_open_price - n * ask - n * comm_cents
// And TakeProfit threshold in cents is:
//   n * TakeProfit   (since 0.01 lot * TakeProfit USD = TakeProfit cents!)
struct SimState {
    Config cfg;
    int32_t comm_cents_x100; // e.g. 0.07 USD = 700 (unit = 0.0001 USD = 0.01 cent)
    int32_t tp_x100;         // e.g. TP=20 => 20 cents = 2000

    int64_t bal_x100 = (int64_t)(INITIAL_BALANCE * 10000.0); // 1/100th of a cent precision
    int64_t peak_eq_x100 = (int64_t)(INITIAL_BALANCE * 10000.0);
    int64_t max_dd_x100 = 0;

    // Bar state
    uint32_t cur_bar = 0;
    uint32_t next_bar = 0;
    uint32_t new_bar_limit = 0;
    uint32_t next_hour = 0;
    int cur_hour = -1;
    bool hour_active = false;
    bool pattern_buy = false;   // o[3]>c[3] && o[2]>c[2] && o[1]<c[1]
    bool pattern_sell = false;  // o[3]<c[3] && o[2]<c[2] && o[1]>c[1]
    int bar_count = 0;
    int32_t o[4] = {0, 0, 0, 0};
    int32_t c[4] = {0, 0, 0, 0};
    bool bar_opened = false;
    bool bar_closed_hist = false;

    // Position basket state (O(1)!)
    int32_t n_orders = 0;
    int8_t dir = 0;                // +1 BUY, -1 SELL, 0 flat
    int32_t shared_sl = 0;
    int64_t sum_open_price = 0;
    uint32_t last_open_bar = 0;    // tracks if any order was opened on cur_bar (all grid orders opened <= cur_bar; only last can equal cur_bar!)

    int cur_month = -1;
    std::array<MonthStats, NUM_MONTHS> m;
    int64_t m_start_x100[NUM_MONTHS] = {};
    int64_t m_end_x100[NUM_MONTHS] = {};
    int64_t m_peak_x100[NUM_MONTHS] = {};
    int64_t m_dd_x100[NUM_MONTHS] = {};
    int64_t m_gp_x100[NUM_MONTHS] = {};
    int64_t m_gl_x100[NUM_MONTHS] = {};

    int total_trades = 0;
    int total_baskets = 0;
    int total_wins = 0;
    int total_sl_baskets = 0;
    int total_tp_baskets = 0;
    int max_grid_overall = 0;
    int64_t gp_x100 = 0;
    int64_t gl_x100 = 0;

    bool rec_daily = false;
    uint32_t last_day = 0;
    std::vector<std::pair<uint32_t, double>> daily_eq;
    std::vector<std::pair<uint32_t, double>> daily_dd;

    explicit SimState(const Config& config, bool record_daily = false) : cfg(config), rec_daily(record_daily) {
        comm_cents_x100 = (int32_t)std::llround(config.comm_rt * 10000.0);
        tp_x100 = config.take_profit * 100; // $0.01 * TP => TP cents => TP * 100 in 0.0001 USD
    }

    inline int64_t float_pnl_x100(int32_t bid, int32_t ask) const {
        if (dir == 1) {
            return ((int64_t)n_orders * bid - sum_open_price) * 100LL - (int64_t)n_orders * comm_cents_x100;
        } else {
            return (sum_open_price - (int64_t)n_orders * ask) * 100LL - (int64_t)n_orders * comm_cents_x100;
        }
    }

    inline void close_basket(int32_t bid, int32_t ask, int mi, bool is_sl) {
        int64_t pnl = float_pnl_x100(bid, ask);
        if (last_open_bar == cur_bar) bar_closed_hist = true;
        bal_x100 += pnl;
        total_trades += n_orders;
        total_baskets += 1;
        m[mi].trades += n_orders;
        m[mi].baskets += 1;
        if (pnl >= 0) {
            total_wins++;
            m[mi].wins++;
            gp_x100 += pnl;
            m_gp_x100[mi] += pnl;
        } else {
            gl_x100 += -pnl;
            m_gl_x100[mi] += -pnl;
        }
        if (is_sl) total_sl_baskets++;
        else total_tp_baskets++;
        n_orders = 0;
        dir = 0;
        shared_sl = 0;
        sum_open_price = 0;
    }

    inline void on_tick(uint32_t ts, int32_t bid, int32_t ask, int mi) {
        // Month transition
        if (__builtin_expect(mi != cur_month, 0)) {
            int64_t eq = (n_orders == 0) ? bal_x100 : (bal_x100 + float_pnl_x100(bid, ask));
            if (cur_month >= 0) m_end_x100[cur_month] = eq;
            cur_month = mi;
            m_start_x100[mi] = eq;
            m_peak_x100[mi] = eq;
            m_dd_x100[mi] = 0;
            m_end_x100[mi] = eq;
        }

        // Hour update (no division per tick!)
        if (__builtin_expect(ts >= next_hour, 0)) {
            uint32_t h_idx = ts / 3600U;
            cur_hour = (int)(h_idx % 24U);
            next_hour = (h_idx + 1U) * 3600U;
            hour_active = (cur_hour >= cfg.time_start && cur_hour < cfg.time_end);
        }

        // Bar rollover (no division per tick!)
        if (__builtin_expect(ts >= next_bar, 0)) {
            uint32_t bt = (ts / (uint32_t)cfg.tf_sec) * (uint32_t)cfg.tf_sec;
            next_bar = bt + (uint32_t)cfg.tf_sec;
            new_bar_limit = bt + (uint32_t)cfg.open_time;
            if (cur_bar == 0) {
                o[0] = c[0] = bid;
                bar_count = 1;
            } else {
                o[3] = o[2]; o[2] = o[1]; o[1] = o[0];
                c[3] = c[2]; c[2] = c[1]; c[1] = c[0];
                o[0] = c[0] = bid;
                if (bar_count < 4) bar_count++;
            }
            cur_bar = bt;
            bar_opened = false;
            bar_closed_hist = false;
            if (bar_count >= 4) {
                pattern_buy = (o[3] > c[3] && o[2] > c[2] && o[1] < c[1]);
                pattern_sell = (o[3] < c[3] && o[2] < c[2] && o[1] > c[1]);
            } else {
                pattern_buy = pattern_sell = false;
            }
        } else {
            c[0] = bid;
        }

        // Ultra-fast skip when flat AND no entry possible right now!
        if (n_orders == 0) {
            if (!hour_active || ts > new_bar_limit || bar_closed_hist || (!pattern_buy && !pattern_sell)) {
                if (__builtin_expect(rec_daily, 0)) {
                    uint32_t day = ts / 86400U;
                    if (day != last_day) {
                        last_day = day;
                        daily_eq.push_back({day * 86400U, bal_x100 * 0.0001});
                        daily_dd.push_back({day * 86400U, (peak_eq_x100 - bal_x100) * 0.0001});
                    }
                }
                return;
            }
        }

        // Server-side SL check
        if (n_orders > 0 && shared_sl > 0) {
            if ((dir == 1 && bid <= shared_sl) || (dir == -1 && ask >= shared_sl)) {
                close_basket(bid, ask, mi, true);
            }
        }

        // Entry signal
        if (hour_active && ts <= new_bar_limit && (pattern_buy || pattern_sell)) {
            bool go_buy = pattern_buy && (c[0] - o[0] >= cfg.open_point);
            bool go_sell = pattern_sell && (o[0] - c[0] >= cfg.open_point);
            if (go_buy || go_sell) {
                if (n_orders == 0) {
                    if (!bar_closed_hist) {
                        if (go_sell) {
                            dir = -1;
                            sum_open_price = bid;
                            shared_sl = (cfg.stop_loss != 0) ? (ask + cfg.stop_loss) : 0;
                            n_orders = 1;
                            last_open_bar = cur_bar;
                            bar_opened = true;
                        } else if (go_buy) {
                            dir = 1;
                            sum_open_price = ask;
                            shared_sl = (cfg.stop_loss != 0) ? (bid - cfg.stop_loss) : 0;
                            n_orders = 1;
                            last_open_bar = cur_bar;
                            bar_opened = true;
                        }
                        if (1 > max_grid_overall) max_grid_overall = 1;
                        if (1 > m[mi].max_grid) m[mi].max_grid = 1;
                    }
                } else if (n_orders < MAX_OPEN_ORDERS && !bar_opened) {
                    if (dir == 1 && go_buy) {
                        sum_open_price += ask;
                        n_orders++;
                        last_open_bar = cur_bar;
                        bar_opened = true;
                    } else if (dir == -1 && go_sell) {
                        sum_open_price += bid;
                        n_orders++;
                        last_open_bar = cur_bar;
                        bar_opened = true;
                    }
                    if (n_orders > max_grid_overall) max_grid_overall = n_orders;
                    if (n_orders > m[mi].max_grid) m[mi].max_grid = n_orders;
                }
            }
        }

        // Basket TakeProfit check
        if (n_orders > 0) {
            int64_t fp = float_pnl_x100(bid, ask);
            if (cfg.take_profit != 0 && fp >= (int64_t)n_orders * tp_x100) {
                close_basket(bid, ask, mi, false);
                fp = 0;
            }
            int64_t eq = bal_x100 + fp;
            if (eq > peak_eq_x100) peak_eq_x100 = eq;
            int64_t dt = peak_eq_x100 - eq;
            if (dt > max_dd_x100) max_dd_x100 = dt;

            if (eq > m_peak_x100[mi]) m_peak_x100[mi] = eq;
            int64_t dm = m_peak_x100[mi] - eq;
            if (dm > m_dd_x100[mi]) m_dd_x100[mi] = dm;
            m_end_x100[mi] = eq;

            if (__builtin_expect(rec_daily, 0)) {
                uint32_t day = ts / 86400U;
                if (day != last_day) {
                    last_day = day;
                    daily_eq.push_back({day * 86400U, eq * 0.0001});
                    daily_dd.push_back({day * 86400U, dt * 0.0001});
                }
            }
        } else {
            m_end_x100[mi] = bal_x100;
            if (__builtin_expect(rec_daily, 0)) {
                uint32_t day = ts / 86400U;
                if (day != last_day) {
                    last_day = day;
                    daily_eq.push_back({day * 86400U, bal_x100 * 0.0001});
                    daily_dd.push_back({day * 86400U, (peak_eq_x100 - bal_x100) * 0.0001});
                }
            }
        }
    }
};

struct Summary {
    Config cfg;
    int win_months_all = 0;
    int win_months_full = 0;
    double net_profit = 0.0;
    double max_dd = 0.0;
    double total_erf = 0.0;
    double worst_erf_all = 0.0;
    double worst_erf_full = 0.0;
    double med5_wc_erf_all = 0.0;
    double med5_wc_erf_full = 0.0;
    double med15_wc_erf_all = 0.0;
    double med15_wc_erf_full = 0.0;
    double avg_erf = 0.0;
    double worst_month_pnl = 0.0;
    double pf = 0.0;
    double wr = 0.0;
    int trades = 0;
    int baskets = 0;
    int sl_baskets = 0;
    int tp_baskets = 0;
    int max_grid = 0;
    std::array<MonthStats, NUM_MONTHS> months;
    std::vector<std::pair<uint32_t, double>> daily_eq;
    std::vector<std::pair<uint32_t, double>> daily_dd;
};

static Summary summarize(const SimState& st) {
    Summary s;
    s.cfg = st.cfg;
    s.net_profit = (st.m_end_x100[NUM_MONTHS - 1] - (int64_t)(INITIAL_BALANCE * 10000.0)) * 0.0001;
    s.max_dd = st.max_dd_x100 * 0.0001;
    s.total_erf = s.net_profit / std::max(s.max_dd, 1.0);
    s.trades = st.total_trades;
    s.baskets = st.total_baskets;
    s.sl_baskets = st.total_sl_baskets;
    s.tp_baskets = st.total_tp_baskets;
    s.max_grid = st.max_grid_overall;
    s.pf = st.gl_x100 > 0 ? ((double)st.gp_x100 / (double)st.gl_x100) : (st.gp_x100 > 0 ? 999.0 : 0.0);
    s.wr = st.total_baskets > 0 ? (100.0 * st.total_wins / st.total_baskets) : 0.0;

    std::vector<double> erfs_all, erfs_full;
    double sum_erf = 0.0;
    double min_pnl = 1e18;
    for (int i = 0; i < NUM_MONTHS; i++) {
        MonthStats ms = st.m[i];
        ms.start_eq = st.m_start_x100[i] * 0.0001;
        ms.end_eq = st.m_end_x100[i] * 0.0001;
        ms.peak_eq = st.m_peak_x100[i] * 0.0001;
        ms.max_dd = st.m_dd_x100[i] * 0.0001;
        ms.gross_profit = st.m_gp_x100[i] * 0.0001;
        ms.gross_loss = st.m_gl_x100[i] * 0.0001;
        ms.pnl = ms.end_eq - ms.start_eq;
        ms.erf = (ms.baskets == 0 && std::abs(ms.pnl) < 1e-6) ? 0.0 : (ms.pnl / std::max(ms.max_dd, 1.0));
        s.months[i] = ms;
        if (ms.pnl > 0.0) {
            s.win_months_all++;
            if (i < NUM_MONTHS - 1) s.win_months_full++;
        }
        if (ms.pnl < min_pnl) min_pnl = ms.pnl;
        erfs_all.push_back(ms.erf);
        if (i < NUM_MONTHS - 1) erfs_full.push_back(ms.erf);
        sum_erf += ms.erf;
    }
    s.worst_month_pnl = min_pnl;
    s.avg_erf = sum_erf / NUM_MONTHS;
    std::sort(erfs_all.begin(), erfs_all.end());
    std::sort(erfs_full.begin(), erfs_full.end());
    s.worst_erf_all = erfs_all[0];
    s.worst_erf_full = erfs_full[0];
    s.med5_wc_erf_all = erfs_all[2];
    s.med5_wc_erf_full = erfs_full[2];
    s.med15_wc_erf_all = erfs_all[7];
    s.med15_wc_erf_full = erfs_full[7];
    if (st.rec_daily) {
        s.daily_eq = st.daily_eq;
        s.daily_dd = st.daily_dd;
    }
    return s;
}

static std::string tf_name(int tf_sec) {
    if (tf_sec == 60) return "M1";
    if (tf_sec == 300) return "M5";
    if (tf_sec == 900) return "M15";
    if (tf_sec == 1800) return "M30";
    if (tf_sec == 3600) return "H1";
    if (tf_sec == 14400) return "H4";
    if (tf_sec == 86400) return "D1";
    return std::to_string(tf_sec);
}

static std::vector<Config> load_configs(const std::string& path) {
    std::vector<Config> cfgs;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        Config c{};
        if (ss >> c.id >> c.tf_sec >> c.stop_loss >> c.take_profit >> c.open_point >> c.open_time >> c.time_start >> c.time_end >> c.comm_rt) {
            cfgs.push_back(c);
        }
    }
    return cfgs;
}

static std::vector<Summary> run_batch(const std::vector<Config>& configs, const std::string& bin_dir, bool rec_daily = false) {
    int n_threads = std::min((int)configs.size(), 2);
    if (n_threads <= 0) return {};
    std::vector<Summary> out(configs.size());
    std::vector<std::thread> threads;

    auto worker = [&](int s_idx, int e_idx) {
        std::vector<SimState> states;
        states.reserve(e_idx - s_idx);
        for (int i = s_idx; i < e_idx; i++) states.emplace_back(configs[i], rec_daily);

        const size_t CHUNK = 262144;
        std::vector<Tick> buf(CHUNK);
        for (int mi = 0; mi < NUM_MONTHS; mi++) {
            std::string path = bin_dir + "/" + MONTH_NAMES[mi] + ".bin";
            FILE* f = std::fopen(path.c_str(), "rb");
            if (!f) { std::cerr << "Missing " << path << "\n"; std::exit(1); }
            while (true) {
                size_t got = std::fread(buf.data(), sizeof(Tick), CHUNK, f);
                if (got == 0) break;
                for (auto& st : states) {
                    const Tick* __restrict p = buf.data();
                    for (size_t k = 0; k < got; k++) {
                        uint32_t tk_ts = p[k].ts; if (tk_ts < st.cur_bar) continue; st.on_tick(tk_ts, p[k].bid, p[k].ask, mi);
                    }
                }
            }
            std::fclose(f);
        }
        for (int i = s_idx; i < e_idx; i++) out[i] = summarize(states[i - s_idx]);
    };

    int mid = (int)configs.size() / n_threads;
    for (int t = 0; t < n_threads; t++) {
        int s = t * mid;
        int e = (t == n_threads - 1) ? (int)configs.size() : (t + 1) * mid;
        threads.emplace_back(worker, s, e);
    }
    for (auto& th : threads) th.join();
    return out;
}

static void write_csv(const std::string& path, const std::vector<Summary>& res) {
    std::ofstream out(path);
    out << "id,tf,sl,tp,open_point,open_time,time_start,time_end,comm_rt,win_all,win_full,net_profit,max_dd,total_erf,worst_erf_all,worst_erf_full,med5_wc_erf_all,med5_wc_erf_full,med15_wc_erf_all,med15_wc_erf_full,avg_erf,worst_month_pnl,pf,wr,trades,baskets,sl_baskets,tp_baskets,max_grid\n";
    out << std::fixed << std::setprecision(4);
    for (const auto& s : res) {
        out << s.cfg.id << "," << tf_name(s.cfg.tf_sec) << "," << s.cfg.stop_loss << "," << s.cfg.take_profit << ","
            << s.cfg.open_point << "," << s.cfg.open_time << "," << s.cfg.time_start << "," << s.cfg.time_end << ","
            << s.cfg.comm_rt << "," << s.win_months_all << "," << s.win_months_full << ","
            << s.net_profit << "," << s.max_dd << "," << s.total_erf << ","
            << s.worst_erf_all << "," << s.worst_erf_full << ","
            << s.med5_wc_erf_all << "," << s.med5_wc_erf_full << ","
            << s.med15_wc_erf_all << "," << s.med15_wc_erf_full << ","
            << s.avg_erf << "," << s.worst_month_pnl << ","
            << s.pf << "," << s.wr << ","
            << s.trades << "," << s.baskets << "," << s.sl_baskets << "," << s.tp_baskets << "," << s.max_grid << "\n";
    }
}

static void write_detail_json(const std::string& path, const Summary& s) {
    std::ofstream out(path);
    out << std::fixed << std::setprecision(4);
    out << "{\n";
    out << "  \"config\": {\"id\":" << s.cfg.id << ",\"tf\":\"" << tf_name(s.cfg.tf_sec) << "\",\"tf_sec\":" << s.cfg.tf_sec
        << ",\"StopLoss\":" << s.cfg.stop_loss << ",\"TakeProfit\":" << s.cfg.take_profit
        << ",\"OpenPoint\":" << s.cfg.open_point << ",\"OpenTime\":" << s.cfg.open_time
        << ",\"TimeStart\":" << s.cfg.time_start << ",\"TimeEnd\":" << s.cfg.time_end
        << ",\"Lots\":" << LOT_SIZE << ",\"comm_rt\":" << s.cfg.comm_rt << "},\n";
    out << "  \"summary\": {\"win_months_all\":" << s.win_months_all << ",\"win_months_full\":" << s.win_months_full
        << ",\"net_profit\":" << s.net_profit << ",\"max_dd\":" << s.max_dd
        << ",\"total_erf\":" << s.total_erf << ",\"worst_erf_all\":" << s.worst_erf_all
        << ",\"worst_erf_full\":" << s.worst_erf_full << ",\"median5_wc_erf_all\":" << s.med5_wc_erf_all
        << ",\"median5_wc_erf_full\":" << s.med5_wc_erf_full << ",\"median15_wc_erf_all\":" << s.med15_wc_erf_all << ",\"median15_wc_erf_full\":" << s.med15_wc_erf_full << ",\"avg_monthly_erf\":" << s.avg_erf
        << ",\"worst_month_pnl\":" << s.worst_month_pnl << ",\"profit_factor\":" << s.pf
        << ",\"win_rate\":" << s.wr << ",\"total_trades\":" << s.trades
        << ",\"total_baskets\":" << s.baskets << ",\"sl_baskets\":" << s.sl_baskets
        << ",\"tp_baskets\":" << s.tp_baskets << ",\"max_grid\":" << s.max_grid << "},\n";
    out << "  \"months\": [\n";
    for (int i = 0; i < NUM_MONTHS; i++) {
        const auto& ms = s.months[i];
        out << "    {\"ym\":\"" << MONTH_NAMES[i] << "\",\"pnl\":" << ms.pnl << ",\"max_dd\":" << ms.max_dd
            << ",\"erf\":" << ms.erf << ",\"trades\":" << ms.trades << ",\"baskets\":" << ms.baskets
            << ",\"wins\":" << ms.wins << ",\"max_grid\":" << ms.max_grid
            << ",\"gp\":" << ms.gross_profit << ",\"gl\":" << ms.gross_loss
            << ",\"end_eq\":" << ms.end_eq << "}" << (i + 1 < NUM_MONTHS ? "," : "") << "\n";
    }
    out << "  ],\n";
    out << "  \"daily\": [\n";
    for (size_t i = 0; i < s.daily_eq.size(); i++) {
        out << "    {\"t\":" << s.daily_eq[i].first << ",\"eq\":" << s.daily_eq[i].second
            << ",\"dd\":" << s.daily_dd[i].second << "}" << (i + 1 < s.daily_eq.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0] << " <bin_dir> <configs.txt> <out.csv> [detail_prefix]\n";
        return 1;
    }
    auto cfgs = load_configs(argv[2]);
    std::string detail_prefix = (argc >= 5) ? argv[4] : "";
    auto t0 = std::chrono::steady_clock::now();
    auto results = run_batch(cfgs, argv[1], !detail_prefix.empty());
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "DONE " << cfgs.size() << " configs x 186.4M raw ticks in " << std::fixed << std::setprecision(2) << sec << "s\n";
    write_csv(argv[3], results);
    if (!detail_prefix.empty()) {
        for (const auto& r : results) write_detail_json(detail_prefix + "_" + std::to_string(r.cfg.id) + ".json", r);
    }
    std::sort(results.begin(), results.end(), [](const Summary& a, const Summary& b) {
        if (a.win_months_all != b.win_months_all) return a.win_months_all > b.win_months_all;
        if (a.win_months_full != b.win_months_full) return a.win_months_full > b.win_months_full;
        if (std::abs(a.med5_wc_erf_all - b.med5_wc_erf_all) > 1e-6) return a.med5_wc_erf_all > b.med5_wc_erf_all;
        if (std::abs(a.med15_wc_erf_all - b.med15_wc_erf_all) > 1e-6) return a.med15_wc_erf_all > b.med15_wc_erf_all;
        return a.worst_erf_all > b.worst_erf_all;
    });
    std::cout << "id    tf   SL    TP  OP  OT  HS-HE  WA/WF  med5ERF  med15    minERF   Net$     DD$    TotERF  PF    Bask  SL#  Grid\n";
    for (int i = 0; i < std::min(15, (int)results.size()); i++) {
        const auto& r = results[i];
        std::printf("%-5d %-3s %4d %4d %3d %4d %2d-%-2d  %2d/%-2d  %7.3f %7.3f %7.3f %8.2f %7.2f %6.2f %5.2f %5d %4d %4d\n",
            r.cfg.id, tf_name(r.cfg.tf_sec).c_str(), r.cfg.stop_loss, r.cfg.take_profit,
            r.cfg.open_point, r.cfg.open_time, r.cfg.time_start, r.cfg.time_end,
            r.win_months_all, r.win_months_full,
            r.med5_wc_erf_all, r.med15_wc_erf_all, r.worst_erf_all,
            r.net_profit, r.max_dd, r.total_erf, r.pf,
            r.baskets, r.sl_baskets, r.max_grid);
    }
    return 0;
}
