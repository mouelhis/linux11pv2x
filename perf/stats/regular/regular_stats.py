#!/usr/bin/env python3
"""Recreate regular_stats.csv from the archived Figure 5 RTT histograms.

Run: python3 regular_stats.py
Uses only the Python standard library.
"""
import csv
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
BIN_WIDTH_MS = 0.01
ITERATIONS = 1000

# Panel, kernel, CPU stress, request-response policy, histogram file.
CASES = [
    ("Left", "Voluntary (hard IRQ)", "None", "SCHED_OTHER",
     "smp_rtt_oth_pi-po_ath_int_s_342_i_1000_nostress.dat"),
    ("Left", "PREEMPT_RT (IRQ 50)", "None", "SCHED_OTHER",
     "smp_rtt_oth_pi-po_fifo_ath_p_50_s_342_i_1000_nostress.dat"),
    ("Middle", "Voluntary (hard IRQ)", "hackbench SCHED_OTHER", "SCHED_OTHER",
     "smp_rtt_oth_pi-po_ath_int_s_342_i_1000_stress_oth_pi-po.dat"),
    ("Middle", "PREEMPT_RT (IRQ 50)", "hackbench SCHED_OTHER", "SCHED_OTHER",
     "smp_rtt_oth_pi-po_fifo_ath_p_50_s_342_i_1000_stress_oth_pi-po.dat"),
    ("Right", "Voluntary (hard IRQ)", "hackbench SCHED_OTHER", "SCHED_FIFO 99",
     "smp_rtt_fifo_pi-po_p_99_ath_int_s_342_i_1000_stress_oth_pi-po.dat"),
    ("Right", "PREEMPT_RT (IRQ 99)", "hackbench SCHED_OTHER", "SCHED_FIFO 99",
     "smp_rtt_fifo_pi-po-ath_p_99_s_342_i_1000_stress_oth_pi-po.dat"),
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
        raise ValueError(f"Expected 1000 histogram bins in {filename}")
    return counts


def rank_value(counts, rank):
    total = 0
    for index in sorted(counts):
        total += counts[index]
        if total >= rank:
            return index * BIN_WIDTH_MS
    raise ValueError("Rank exceeds recorded observations")


def summarize(case):
    panel, kernel, stress, policy, filename = case
    counts = read_histogram(filename)
    n = sum(counts.values())
    if not 0 < n <= ITERATIONS:
        raise ValueError(f"Unexpected count in {filename}: {n}")

    median = (rank_value(counts, (n + 1) // 2) if n % 2 else
              (rank_value(counts, n // 2) + rank_value(counts, n // 2 + 1)) / 2)
    p99 = rank_value(counts, math.ceil(0.99 * n))
    largest_bin = max(index for index, value in counts.items() if value) * BIN_WIDTH_MS
    mean = sum(index * BIN_WIDTH_MS * value for index, value in counts.items()) / n
    sigma = math.sqrt(sum(value * (index * BIN_WIDTH_MS - mean)**2
                          for index, value in counts.items()) / n)

    return {
        "Panel": panel,
        "Kernel": kernel,
        "CPU stress": stress,
        "Request-response policy": policy,
        "Iterations": ITERATIONS,
        "Recorded RTTs": n,
        "Unaccounted observations": ITERATIONS - n,
        "Median RTT (ms)": f"{median:.2f}",
        "P99 RTT (ms)": f"{p99:.2f}",
        "Largest recorded RTT bin (ms)": f"{largest_bin:.2f}",
        "RTT sigma (ms)": f"{sigma:.3f}",
    }


def main():
    rows = [summarize(case) for case in CASES]
    destination = HERE / "regular_stats.csv"
    with destination.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f"Generated {destination.name}")

if __name__ == "__main__":
    main()
