#!/usr/bin/env python3
"""Generate mod_stats.csv from the Figure 6 RTT histogram files.

Usage: python3 mod_stats.py
Requires only Python 3 (standard library).
"""

import csv
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
BIN_WIDTH_MS = 0.01

EXPERIMENTS = [
    (18, "No jamming", 1000,
     "f_5890_b_10_r_18_tx_17_max_smp_rtt_fifo_pi-po-ath_p_99_s_232_i_1000_nostress.dat"),
    (36, "No jamming", 1000,
     "f_5890_b_10_r_36_tx_17_max_smp_rtt_fifo_pi-po-ath_p_99_s_232_i_1000_nostress.dat"),
    (24, "SDR jamming", 10000,
     "f_5890_b_10_r_24_tx_17_max_smp_rtt_fifo_pi-po-ath_p_99_s_232_i_10000_gr_tx_jam.dat"),
]


def read_histogram(filename):
    counts = {}
    with (HERE / filename).open(encoding="utf-8") as file:
        for line in file:
            if line.strip():
                index, count = map(int, line.split())
                counts[index] = count
    if set(counts) != set(range(1000)) or any(c < 0 for c in counts.values()):
        raise ValueError(f"Invalid RTT histogram: {filename}")
    return counts


def rank_value(counts, rank):
    cumulative = 0
    for bin_index in sorted(counts):
        cumulative += counts[bin_index]
        if cumulative >= rank:
            return bin_index * BIN_WIDTH_MS
    raise ValueError("Rank is greater than the sample count")


def summarize(bitrate, interference, iterations, filename):
    counts = read_histogram(filename)
    n = sum(counts.values())
    if n == 0 or n > iterations:
        raise ValueError(f"Invalid observation count for {filename}: {n}")

    median = (rank_value(counts, (n + 1) // 2)
              if n % 2 else
              (rank_value(counts, n // 2) + rank_value(counts, n // 2 + 1)) / 2)
    p99 = rank_value(counts, math.ceil(0.99 * n))
    largest_bin = max(i for i, c in counts.items() if c > 0) * BIN_WIDTH_MS
    mean = sum(i * BIN_WIDTH_MS * c for i, c in counts.items()) / n
    sigma = math.sqrt(sum(c * (i * BIN_WIDTH_MS - mean) ** 2
                          for i, c in counts.items()) / n)

    return {
        "Bitrate (Mb/s)": bitrate,
        "Interference": interference,
        "Packet size (bytes)": 232,
        "Iterations": iterations,
        "Recorded RTTs": n,
        "Unaccounted observations": iterations - n,
        "Median RTT (ms)": f"{median:.2f}",
        "P99 RTT (ms)": f"{p99:.2f}",
        "Largest recorded RTT bin (ms)": f"{largest_bin:.2f}",
        "RTT sigma (ms)": f"{sigma:.3f}",
    }


def main():
    rows = [summarize(*case) for case in EXPERIMENTS]
    destination = HERE / "mod_stats.csv"
    with destination.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    print(f"Generated {destination.name}")


if __name__ == "__main__":
    main()
