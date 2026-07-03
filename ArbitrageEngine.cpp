#include "ArbitrageEngine.h"
#include <iostream>
#include <algorithm>
#include <vector>

ArbitrageEngine::ArbitrageEngine() 
    : m_currency_count(0), m_edge_count(0) {
    
    for (int i = 0; i < MAX_CURRENCIES; ++i) {
        m_id_to_currency[i] = "";
        for (int j = 0; j < MAX_CURRENCIES; ++j) {
            m_matrix[i][j] = INF;
            m_matrix_edge_index[i][j] = -1;
        }
    }
}

int ArbitrageEngine::get_or_register_currency(const std::string& name) {
    auto it = m_currency_to_id.find(name);
    if (it != m_currency_to_id.end()) {
        return it->second;
    }
    
    if (m_currency_count >= MAX_CURRENCIES) {
        return -1; // Out of space
    }
    
    int id = m_currency_count;
    m_currency_to_id[name] = id;
    m_id_to_currency[id] = name;
    m_currency_count++;
    return id;
}

std::string ArbitrageEngine::get_currency_name(int id) const {
    if (id >= 0 && id < m_currency_count) {
        return m_id_to_currency[id];
    }
    return "";
}

void ArbitrageEngine::update_rate(const std::string& from, const std::string& to, double rate) {
    if (rate <= 0.0) return;

    int u = get_or_register_currency(from);
    int v = get_or_register_currency(to);
    
    if (u == -1 || v == -1) return;

    double weight = -std::log(rate);
    m_matrix[u][v] = weight;

    int edge_idx = m_matrix_edge_index[u][v];
    if (edge_idx != -1) {
        m_edges[edge_idx].weight = weight;
    } else {
        if (m_edge_count < MAX_EDGES) {
            m_edges[m_edge_count] = {u, v, weight};
            m_matrix_edge_index[u][v] = m_edge_count;
            m_edge_count++;
        }
    }
}

bool ArbitrageEngine::run_bellman_ford(int source_id, int& cycle_start_node) {
    // Total nodes in graph: m_currency_count + 1 (the virtual source)
    int V = m_currency_count + 1;
    int virtual_source = m_currency_count;

    // 1. Initialize distance and predecessor arrays
    for (int i = 0; i < V; ++i) {
        m_dist[i] = INF;
        m_pred[i] = -1;
    }
    m_dist[source_id] = 0.0;

    // 2. Relax all edges V-1 times
    // For general graph, we loop V-1 times.
    // The edges list consists of m_edges plus m_currency_count virtual edges.
    for (int iter = 0; iter < V - 1; ++iter) {
        bool relaxed_any = false;
        
        // Relax virtual source edges (virtual_source -> all active nodes with weight 0)
        // Only relevant if source_id is the virtual source
        if (source_id == virtual_source) {
            for (int i = 0; i < m_currency_count; ++i) {
                if (m_dist[virtual_source] + 0.0 < m_dist[i]) {
                    m_dist[i] = m_dist[virtual_source] + 0.0;
                    m_pred[i] = virtual_source;
                    relaxed_any = true;
                }
            }
        }

        // Relax real edges
        for (int i = 0; i < m_edge_count; ++i) {
            int u = m_edges[i].u;
            int v = m_edges[i].v;
            double w = m_edges[i].weight;
            
            if (m_dist[u] != INF && m_dist[u] + w < m_dist[v]) {
                m_dist[v] = m_dist[u] + w;
                m_pred[v] = u;
                relaxed_any = true;
            }
        }

        // Optimization: If no edges were relaxed, we can stop early (no negative cycles reachable)
        if (!relaxed_any) {
            return false;
        }
    }

    // 3. Relax one more time to check for negative cycles
    // Check virtual source edges
    if (source_id == virtual_source) {
        for (int i = 0; i < m_currency_count; ++i) {
            if (m_dist[virtual_source] + 0.0 < m_dist[i]) {
                cycle_start_node = i;
                return true;
            }
        }
    }

    // Check real edges
    for (int i = 0; i < m_edge_count; ++i) {
        int u = m_edges[i].u;
        int v = m_edges[i].v;
        double w = m_edges[i].weight;
        
        if (m_dist[u] != INF && m_dist[u] + w < m_dist[v]) {
            cycle_start_node = v;
            return true;
        }
    }

    return false;
}

bool ArbitrageEngine::detect_arbitrage(const std::string& source_currency, ArbitrageCycle& out_cycle) {
    if (m_currency_count < 3) return false; // Arbitrage requires at least a 3-node loop

    int source_id = m_currency_count; // Default to virtual source
    if (!source_currency.empty()) {
        auto it = m_currency_to_id.find(source_currency);
        if (it != m_currency_to_id.end()) {
            source_id = it->second;
        }
    }

    int cycle_start = -1;
    if (!run_bellman_ford(source_id, cycle_start)) {
        return false;
    }

    // Trace negative cycle starting from cycle_start node
    // Trace back V times to ensure we are inside the negative loop
    int V = m_currency_count + 1;
    int curr = cycle_start;
    for (int i = 0; i < V; ++i) {
        if (curr != -1 && curr < V) {
            curr = m_pred[curr];
        }
    }

    if (curr == -1 || curr == m_currency_count) {
        return false; // Invalid node or reached the virtual source
    }

    // Record the cycle nodes
    std::vector<int> cycle_ids;
    std::vector<bool> visited(V, false);
    int start_node = curr;
    
    while (true) {
        if (curr == -1 || curr == m_currency_count || visited[curr]) {
            break;
        }
        visited[curr] = true;
        cycle_ids.push_back(curr);
        curr = m_pred[curr];
        if (curr == start_node) {
            cycle_ids.push_back(start_node);
            break;
        }
    }

    // Validate cycle
    if (cycle_ids.size() < 4 || cycle_ids.front() != cycle_ids.back()) {
        return false;
    }

    // The predecessor traceback gives the path in reverse order: v_n -> v_{n-1} -> ... -> v_0
    // Reverse it to get the forward path: v_0 -> v_1 -> ... -> v_n
    std::reverse(cycle_ids.begin(), cycle_ids.end());

    // Populate output cycle
    out_cycle.path.clear();
    out_cycle.log_sum = 0.0;
    
    for (size_t i = 0; i < cycle_ids.size(); ++i) {
        out_cycle.path.push_back(m_id_to_currency[cycle_ids[i]]);
        if (i > 0) {
            int u = cycle_ids[i-1];
            int v = cycle_ids[i];
            out_cycle.log_sum += m_matrix[u][v];
        }
    }

    out_cycle.profit_multiplier = std::exp(-out_cycle.log_sum);
    
    // Ignore cycles that are not profitable (due to transaction cost thresholds)
    // We only trigger if profit is > 1.0001 (0.01% risk-free profit margin)
    if (out_cycle.profit_multiplier <= 1.0001) {
        return false;
    }

    return true;
}
