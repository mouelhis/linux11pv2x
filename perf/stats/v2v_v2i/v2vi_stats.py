#!/usr/bin/env python3
"""Generate v2vi_stats.csv using the original Figure 8 RTT histogram files.

Run: python3 v2vi_stats.py
Requires only Python 3 standard library.
"""

import csv
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
BIN_WIDTH_MS = 0.01

EXPERIMENTS = [
    ("V2V (left)", 232, 36000, 50,
     "smp_rtt_fifo_pi-po_p_99_ath_p_50_s_232_i_36000_nostress.dat"),
    ("V2I (right)", 342, 30000, 90,
     "smp_rtt_fifo_pi-po_p_99_ath_p_90_s_342_i_30000_nostress.dat"),
]


def read_histogram(filename):
    counts = {}
    with (HERE / filename).open(encoding="utf-8") as stream:
        for line in stream:
            if line.strip():
                index, count = map(int, line.split())
                if index in counts or count < 0:
                    raise ValueError(f"Invalid bin in {filename}: {index}")
                counts[index] = count
    if set(counts) != set(range(1000)):
        raise ValueError(f"Expected 1,000 RTT bins in {filename}")
    return counts


def ranked_rtt(counts, rank):
    total = 0
    for index in sorted(counts):
        total += counts[index]
        if total >= rank:
            return index * BIN_WIDTH_MS
    raise ValueError("Rank exceeds number of recorded RTTs")


def summarize(scenario, packet_size, iterations, irq_priority_label, filename):
    counts = read_histogram(filename)
    n = sum(counts.values())
    if not 0 < n <= iterations:
        raise ValueError(f"Invalid sample count for {filename}: {n}")

    median = (ranked_rtt(counts, (n + 1) // 2)
              if n % 2 else
              (ranked_rtt(counts, n // 2) + ranked_rtt(counts, n // 2 + 1)) / 2)
    p99 = ranked_rtt(counts, math.ceil(0.99 * n))
    max_bin = max(i for i, count in counts.items() if count) * BIN_WIDTH_MS
    mean = sum(i * BIN_WIDTH_MS * count for i, count in counts.items()) / n
    sigma = math.sqrt(sum(count * (i * BIN_WIDTH_MS - mean) ** 2
                          for i, count in counts.items()) / n)
    return {
        "Scenario": scenario,
        "Packet size (bytes)": packet_size,
        "IRQ priority label in filename": irq_priority_label,
        "Iterations": iterations,
        "Recorded RTTs": n,
        "Unaccounted observations": iterations - n,
        "Median RTT (ms)": f"{median:.2f}",
        "P99 RTT (ms)": f"{p99:.2f}",
        "Largest recorded RTT bin (ms)": f"{max_bin:.2f}",
        "RTT sigma (ms)": f"{sigma:.3f}",
    }


def main():
    rows = [summarize(*case) for case in EXPERIMENTS]
    filename = HERE / "v2vi_stats.csv"
    with filename.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f"Generated {filename.name}")


if __name__ == "__main__":
    main()
