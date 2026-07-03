#include "ArbitrageEngine.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <iomanip>
#include <numeric>
#include <algorithm>
#include <map>

#ifdef _WIN32
#include <windows.h>
#endif

// ────────────────────────────────────────────────────────────────
// CSV helpers
// ────────────────────────────────────────────────────────────────
std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> result;
    std::string cell;
    bool in_quotes = false;
    for (char c : line) {
        if (c == '"')         { in_quotes = !in_quotes; }
        else if (c == ',' && !in_quotes) { result.push_back(cell); cell.clear(); }
        else                  { cell.push_back(c); }
    }
    result.push_back(cell);
    return result;
}

// ────────────────────────────────────────────────────────────────
// Row: one tick from the dataset
// ────────────────────────────────────────────────────────────────
struct Tick {
    std::string timestamp;
    std::string from_curr;
    std::string to_curr;
    double      open_price;
};

// ────────────────────────────────────────────────────────────────
// Transaction cost: typical FX ECN round-trip spread (~0.03%)
// A cycle must clear this hurdle to count as real arbitrage.
// ────────────────────────────────────────────────────────────────
static constexpr double TRANSACTION_COST_PER_HOP = 0.0003; // 3 basis points

int main() {
#ifdef _WIN32
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
#endif

    std::string csv_path = "filtered_data_set.csv";
    std::ifstream file(csv_path);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open " << csv_path << ". Ensure the file is in the working directory.\n";
        return 1;
    }

    std::cout << "Starting Forex Arbitrage Simulation (snapshot-batched)...\n";
    std::cout << "Loading dataset: " << csv_path << "\n";
    std::cout << "Transaction cost per hop: " << TRANSACTION_COST_PER_HOP * 100.0 << "%\n\n";

    // ── Parse all ticks ──────────────────────────────────────────
    std::string line;
    std::getline(file, line); // skip header

    // Group ticks by timestamp so we apply all rates for the same
    // market snapshot atomically before running detection.
    std::map<std::string, std::vector<Tick>> snapshots;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        auto row = split_csv_line(line);
        if (row.size() < 4) continue;

        std::string ticker    = row[1];
        std::string timestamp = row[2];
        std::string open_str  = row[3];

        if (ticker.size() < 8 || ticker.substr(0, 2) != "C:") continue;

        std::string from_curr = ticker.substr(2, 3);
        std::string to_curr   = ticker.substr(5, 3);

        double open_price = 0.0;
        try { open_price = std::stod(open_str); } catch (...) { continue; }
        if (open_price <= 0.0) continue;

        snapshots[timestamp].push_back({timestamp, from_curr, to_curr, open_price});
    }
    file.close();

    std::cout << "Loaded " << snapshots.size() << " unique timestamp snapshots.\n\n";

    // ── Result logging ───────────────────────────────────────────
    std::ofstream outfile("arbitrage_results_cpp.csv");
    outfile << "timestamp,cycle,hop_count,profit_pct,net_profit_pct_after_cost,latency_ns\n";

    ArbitrageEngine engine;
    std::vector<long long> latencies;
    latencies.reserve(snapshots.size());

    int snapshot_count    = 0;
    int opportunity_count = 0;
    double max_net_profit = 0.0;
    std::string max_profit_cycle;

    auto sim_start = std::chrono::high_resolution_clock::now();

    // ── Process each snapshot atomically ─────────────────────────
    for (auto& kv : snapshots) {
        const std::string& timestamp = kv.first;
        std::vector<Tick>& ticks     = kv.second;
        ++snapshot_count;

        // 1. Apply ALL rate updates for this timestamp (+ implied reverse edges)
        for (auto& tick : ticks) {
            // Direct rate: A→B
            engine.update_rate(tick.from_curr, tick.to_curr, tick.open_price);
            // Implied reverse: B→A = 1 / rate
            // Real FX desks would use the actual bid/ask for the reverse,
            // but absent that data we use 1/open as the best approximation.
            engine.update_rate(tick.to_curr, tick.from_curr, 1.0 / tick.open_price);
        }

        // 2. Run detection ONCE per snapshot (hot path)
#ifdef _WIN32
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
#else
        auto t0 = std::chrono::high_resolution_clock::now();
#endif

        ArbitrageEngine::ArbitrageCycle cycle;
        bool found = engine.detect_arbitrage("", cycle);

#ifdef _WIN32
        QueryPerformanceCounter(&t1);
        long long duration_ns = (long long)((t1.QuadPart - t0.QuadPart) * 1000000000.0 / freq.QuadPart);
#else
        auto t1 = std::chrono::high_resolution_clock::now();
        long long duration_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
#endif
        latencies.push_back(duration_ns);

        if (found) {
            // Compute gross profit
            double gross_profit_pct = (cycle.profit_multiplier - 1.0) * 100.0;

            // Apply realistic transaction cost (n hops => n * spread)
            int hops = (int)cycle.path.size() - 1;
            double total_cost_pct = hops * TRANSACTION_COST_PER_HOP * 100.0;
            double net_profit_pct = gross_profit_pct - total_cost_pct;

            // Only count if profitable AFTER costs
            if (net_profit_pct > 0.0) {
                ++opportunity_count;

                std::string cycle_str;
                for (size_t i = 0; i < cycle.path.size(); ++i) {
                    cycle_str += cycle.path[i];
                    if (i < cycle.path.size() - 1) cycle_str += " -> ";
                }

                outfile << timestamp << ","
                        << "\"" << cycle_str << "\","
                        << hops << ","
                        << std::fixed << std::setprecision(4) << gross_profit_pct << ","
                        << std::fixed << std::setprecision(4) << net_profit_pct   << ","
                        << duration_ns << "\n";

                if (net_profit_pct > max_net_profit) {
                    max_net_profit  = net_profit_pct;
                    max_profit_cycle = cycle_str;
                }

                if (opportunity_count % 10 == 1) {
                    std::cout << "[Snap " << snapshot_count << "] Arbitrage! "
                              << cycle_str
                              << " | Gross: " << std::fixed << std::setprecision(4) << gross_profit_pct << "%"
                              << " | Net (after cost): " << net_profit_pct << "%"
                              << " | Latency: " << duration_ns << " ns\n";
                }
            }
        }
    }

    outfile.close();

    // ── Final statistics ─────────────────────────────────────────
    auto sim_end     = std::chrono::high_resolution_clock::now();
    auto sim_ms      = std::chrono::duration_cast<std::chrono::milliseconds>(sim_end - sim_start).count();

    double sum = std::accumulate(latencies.begin(), latencies.end(), 0.0);
    double avg = latencies.empty() ? 0 : sum / latencies.size();

    std::sort(latencies.begin(), latencies.end());
    auto pct = [&](double p) -> long long {
        if (latencies.empty()) return 0;
        return latencies[(size_t)(latencies.size() * p)];
    };

    std::cout << "\n================ SIMULATION SUMMARY ================\n";
    std::cout << "Unique Snapshots Processed:  " << snapshot_count     << "\n";
    std::cout << "Arbitrage Events (net +ve):  " << opportunity_count  << "\n";
    std::cout << "Best Net Profit:             " << std::fixed << std::setprecision(4) << max_net_profit  << "% (" << max_profit_cycle << ")\n";
    std::cout << "Total Simulation Time:       " << sim_ms              << " ms\n";
    std::cout << "\n-------- DETECTION LATENCY PER SNAPSHOT (ns) -------\n";
    std::cout << "Average:                     " << std::fixed << std::setprecision(0) << avg       << " ns\n";
    std::cout << "Median  (p50):               " << pct(0.50)  << " ns\n";
    std::cout << "p90:                         " << pct(0.90)  << " ns\n";
    std::cout << "p99:                         " << pct(0.99)  << " ns\n";
    std::cout << "Active Currencies:           " << engine.get_active_currencies_count() << "\n";
    std::cout << "Active Exchange Edges:       " << engine.get_active_edges_count()      << "\n";
    std::cout << "====================================================\n";

    return 0;
}
