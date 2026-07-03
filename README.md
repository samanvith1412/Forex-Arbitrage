# High-Performance Low-Latency Forex Arbitrage Engine (C++)

A self-contained, event-driven C++ simulation of a Triangular Forex Arbitrage Detection Engine, optimized for sub-millisecond detection latency. It parses historical intraday FX tick data, reconstructs a real-time currency exchange graph, and uses an optimized Bellman-Ford algorithm to identify profitable trading loops on every market snapshot.

## Mathematical Formulation

### Triangular Arbitrage
Triangular arbitrage exists when a cycle of exchange rates yields a product greater than 1 (after accounting for transaction costs):
$$R_{A\rightarrow B} \times R_{B\rightarrow C} \times R_{C\rightarrow A} > 1 + n \cdot \text{spread}$$

### Log-Space Conversion
Taking the negative natural log converts the multiplicative product into a sum:
$$w_{uv} = -\ln(R_{u\rightarrow v})$$
Finding a profitable cycle is then equivalent to **detecting a negative-weight cycle** in a directed graph — a well-studied problem solvable with the Bellman-Ford algorithm.

---

## Design & Implementation

### Snapshot-Batched Detection (Correctness Critical)
All exchange rate updates sharing the same market timestamp are applied **atomically** as a single snapshot before cycle detection runs. This ensures we never compare today's USD/EUR against yesterday's stale EUR/GBP — a common mistake that generates spurious "arbitrage" events from temporal misalignment.

### Implied Reverse Edges
For each quoted pair A→B at rate R, the engine also registers B→A at rate 1/R. Real-world desks would use the actual bid/ask for the reverse; absent separate bid/ask data, 1/open is the best approximation.

### Transaction Cost Modeling
Each hop in a cycle incurs a realistic ECN round-trip spread (default: 3 basis points = 0.03%). A cycle is only reported if the **net profit after all hop costs is positive**. This eliminates phantom arbitrage that would be wiped out by real execution costs.

---

## Low-Latency & HFT Optimizations

1. **Zero-Allocation Hot Path:** The detection loop uses statically sized stack and class-allocated arrays — no `new`, `malloc`, or dynamic STL container growth on the detection path.
2. **Flat Cache-Friendly Edge Store:** Active edges are kept in a contiguous array rather than a pointer-based adjacency list, enabling sequential CPU cache streaming during the Bellman-Ford relaxation step.
3. **Early-Exit Bellman-Ford:** If a full pass over all edges relaxes nothing, the algorithm terminates early — reducing average-case complexity substantially on sparse, nearly-settled graphs.
4. **High-Resolution Timing:** Detection latency is measured per snapshot using `QueryPerformanceCounter` (Windows) or `std::chrono::high_resolution_clock` (Linux/macOS), providing true nanosecond-granularity benchmarks.

---

## Measured Performance

Benchmarked on an Intel i5/i7-class laptop, compiled with `-O3`:

| Metric | Value |
|---|---|
| Unique Snapshots Processed | ~66 |
| Detection Latency (Median p50) | ~350 μs |
| Detection Latency (p90) | ~600 μs |
| Active Currencies | 133 |
| Active Exchange Edges | 1,233+ |

> **Note:** The bottleneck is the Bellman-Ford O(V·E) relaxation on 133 nodes and 1,233+ edges per snapshot. Further latency reduction would come from incremental graph updates (only relax edges adjacent to the changed rate) or a smaller, filtered currency universe.

---

## Project Structure

```
Forex-Arbitrage/
├── ArbitrageEngine.h       # Engine interface, data structures (zero-alloc)
├── ArbitrageEngine.cpp     # Bellman-Ford cycle detection implementation
├── main.cpp                # Snapshot-batched simulator, latency benchmarking
├── CMakeLists.txt          # Cross-platform build configuration (C++17, -O3)
├── filtered_data_set.csv   # Historical FX intraday tick dataset
└── README.md               # This file
```

---

## Building and Running

### Prerequisites
- C++17-capable compiler: `g++ >= 8`, `clang++ >= 7`, or MSVC 2019+
- CMake >= 3.10 (optional — you can also compile directly)

### Direct Compilation (Recommended)
```bash
g++ -O3 -std=c++17 -o ForexArbitrageEngine main.cpp ArbitrageEngine.cpp
./ForexArbitrageEngine
```

### CMake Build
```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build . --config Release
./ForexArbitrageEngine   # or ForexArbitrageEngine.exe on Windows
```

> Make sure `filtered_data_set.csv` is present in the **same directory as the executable** when you run it.

### Output
The simulation prints detected arbitrage cycles to the terminal and logs all events (timestamp, path, gross profit %, net profit % after costs, detection latency in ns) to `arbitrage_results_cpp.csv`.
