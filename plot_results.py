import os
import pandas as pd
import matplotlib.pyplot as plt

def generate_analysis():
    csv_file = "arbitrage_results_cpp.csv"
    if not os.path.exists(csv_file):
        print(f"Error: {csv_file} not found. Run ForexArbitrageEngine.exe first to generate it.")
        return

    # Read the C++ simulation output
    df = pd.read_csv(csv_file)
    if df.empty:
        print("Error: The results file is empty. No arbitrage events found to plot.")
        return

    # Create plots directory
    os.makedirs("plots", exist_ok=True)

    # Clean column names (strip whitespace if any)
    df.columns = df.columns.str.strip()

    # Convert latency from nanoseconds to microseconds
    df["latency_us"] = df["latency_ns"] / 1000.0

    print("Generating simulation statistics & visualizations...")

    # --- Plot 1: Latency Distribution ---
    plt.figure(figsize=(10, 6))
    p50 = df["latency_us"].median()
    p90 = df["latency_us"].quantile(0.90)
    p99 = df["latency_us"].quantile(0.99)

    plt.hist(df["latency_us"], bins=15, color="#2b5c8f", edgecolor="black", alpha=0.85)
    plt.axvline(p50, color="orange", linestyle="dashed", linewidth=1.5, label=f"Median (p50): {p50:.1f} \u03bcs")
    plt.axvline(p90, color="red", linestyle="dashed", linewidth=1.5, label=f"90th Percentile (p90): {p90:.1f} \u03bcs")
    plt.axvline(p99, color="purple", linestyle="dashed", linewidth=1.5, label=f"99th Percentile (p99): {p99:.1f} \u03bcs")

    plt.title("Forex Arbitrage Engine: Detection Latency Distribution", fontsize=14, fontweight="bold", pad=15)
    plt.xlabel("Latency (\u03bcs)", fontsize=12)
    plt.ylabel("Frequency (Arbitrage Events)", fontsize=12)
    plt.grid(True, linestyle="--", alpha=0.5)
    plt.legend(loc="upper right")
    plt.tight_layout()
    plt.savefig("plots/latency_distribution.png", dpi=150)
    plt.close()

    # --- Plot 2: Net Profit Trend over Time ---
    plt.figure(figsize=(12, 6))
    # Parse timestamp as datetime if possible (or keep as categorical order)
    df["parsed_time"] = pd.to_datetime(df["timestamp"], errors="coerce")
    if not df["parsed_time"].isnull().all():
        df = df.sort_values("parsed_time")
        plt.plot(df["parsed_time"], df["net_profit_pct_after_cost"], marker="o", color="#d9534f", linewidth=1.5, markersize=5)
        plt.xlabel("Timeline (Snapshot Timestamp)", fontsize=12)
    else:
        plt.plot(df.index, df["net_profit_pct_after_cost"], marker="o", color="#d9534f", linewidth=1.5, markersize=5)
        plt.xlabel("Arbitrage Opportunity index", fontsize=12)

    plt.title("Net Profit Margins After Transaction Costs (3 bps/hop)", fontsize=14, fontweight="bold", pad=15)
    plt.ylabel("Net Profit (%)", fontsize=12)
    plt.grid(True, linestyle="--", alpha=0.5)
    plt.tight_layout()
    plt.savefig("plots/net_profit_trend.png", dpi=150)
    plt.close()

    # --- Plot 3: Hop Count Distribution ---
    plt.figure(figsize=(8, 5))
    hop_counts = df["hop_count"].value_counts().sort_index()
    hop_counts.plot(kind="bar", color="#5cb85c", edgecolor="black", alpha=0.85)
    plt.title("Arbitrage Cycle Lengths (Hops)", fontsize=14, fontweight="bold", pad=15)
    plt.xlabel("Number of Hops in Loop", fontsize=12)
    plt.ylabel("Opportunity Count", fontsize=12)
    plt.xticks(rotation=0)
    plt.grid(axis="y", linestyle="--", alpha=0.5)
    plt.tight_layout()
    plt.savefig("plots/hop_count_distribution.png", dpi=150)
    plt.close()

    # --- Generate Text Summary ---
    with open("plots/analysis_summary.txt", "w", encoding="utf-8") as f:
        f.write("================ FOREX ARBITRAGE SIMULATION STATISTICS ================\n")
        f.write(f"Total Profitable Opportunities:  {len(df)}\n")
        f.write(f"Max Net Profit Margin:          {df['net_profit_pct_after_cost'].max():.4f}%\n")
        f.write(f"Average Net Profit Margin:      {df['net_profit_pct_after_cost'].mean():.4f}%\n")
        f.write(f"Average Cycle Length (Hops):    {df['hop_count'].mean():.1f} hops\n")
        f.write("\n---------------- LATENCY STATISTICS (Microseconds) ----------------\n")
        f.write(f"Average Latency:                 {df['latency_us'].mean():.2f} \u03bcs\n")
        f.write(f"Median Latency (p50):            {p50:.2f} \u03bcs\n")
        f.write(f"90th Percentile (p90):           {p90:.2f} \u03bcs\n")
        f.write(f"99th Percentile (p99):           {p99:.2f} \u03bcs\n")
        f.write("=======================================================================\n")

    print("Success! Generated the following files in the 'plots/' directory:")
    print("  - plots/latency_distribution.png")
    print("  - plots/net_profit_trend.png")
    print("  - plots/hop_count_distribution.png")
    print("  - plots/analysis_summary.txt")

if __name__ == "__main__":
    generate_analysis()
