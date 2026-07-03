#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <limits>

class ArbitrageEngine {
public:
    static constexpr int MAX_CURRENCIES = 150;
    static constexpr int MAX_EDGES = 1500;
    static constexpr double INF = std::numeric_limits<double>::infinity();

    struct ArbitrageCycle {
        std::vector<std::string> path;
        double log_sum;
        double profit_multiplier;
    };

    ArbitrageEngine();

    // Updates or inserts an exchange rate (e.g. from "USD" to "EUR" with rate 0.92)
    void update_rate(const std::string& from, const std::string& to, double rate);

    // Runs negative cycle detection (Bellman-Ford) from a given source currency.
    // If source is empty, it uses a virtual source connecting to all active nodes.
    bool detect_arbitrage(const std::string& source_currency, ArbitrageCycle& out_cycle);

    // Returns the ID of a currency, registering it if it's new
    int get_or_register_currency(const std::string& name);

    // Translates currency ID back to string
    std::string get_currency_name(int id) const;

    int get_active_currencies_count() const { return m_currency_count; }
    int get_active_edges_count() const { return m_edge_count; }

private:
    // Core Bellman-Ford implementation working on raw arrays (hot path - zero allocation)
    bool run_bellman_ford(int source_id, int& cycle_start_node);

    int m_currency_count;
    std::unordered_map<std::string, int> m_currency_to_id;
    std::string m_id_to_currency[MAX_CURRENCIES];

    // Adjacency matrix for lookup
    double m_matrix[MAX_CURRENCIES][MAX_CURRENCIES];
    // Edge index in the flat array for fast weight updates
    int m_matrix_edge_index[MAX_CURRENCIES][MAX_CURRENCIES];

    // Flat array of active edges for fast sequential scan in Bellman-Ford
    struct FlatEdge {
        int u;
        int v;
        double weight; // negative log of exchange rate
    };
    FlatEdge m_edges[MAX_EDGES];
    int m_edge_count;

    // Preallocated arrays for Bellman-Ford to avoid runtime heap allocation
    double m_dist[MAX_CURRENCIES + 1]; // +1 for the virtual source node
    int m_pred[MAX_CURRENCIES + 1];
};
