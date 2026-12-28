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
    return math.inf  # unaccounted observation: lost or received after 10 ms


def percent_within(counts, limit_ms):
    """Percentage of all iterations with a recorded RTT below limit_ms."""
    limit_bin = round(limit_ms / BIN_WIDTH_MS)
    within = sum(count for index, count in counts.items() if index < limit_bin)
    return 100 * within / ITERATIONS


def format_rtt(value):
    return ">10" if math.isinf(value) else f"{value:.2f}"


def summarize(case):
    panel, kernel, stress, policy, filename = case
    counts = read_histogram(filename)
    n = sum(counts.values())
    if not 0 < n <= ITERATIONS:
        raise ValueError(f"Unexpected count in {filename}: {n}")

    # Median and P99 cover all iterations; unaccounted ones count as >10 ms.
    median = (rank_value(counts, (ITERATIONS + 1) // 2) if ITERATIONS % 2 else
              (rank_value(counts, ITERATIONS // 2)
               + rank_value(counts, ITERATIONS // 2 + 1)) / 2)
    p99 = rank_value(counts, math.ceil(0.99 * ITERATIONS))
    # Largest bin and sigma cover recorded RTTs only.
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
        "Median RTT (ms)": format_rtt(median),
        "P99 RTT (ms)": format_rtt(p99),
        "Largest recorded RTT bin (ms)": f"{largest_bin:.2f}",
        "RTT sigma (ms)": f"{sigma:.3f}",
        "Within 2 ms (%)": f"{percent_within(counts, 2):.1f}",
        "Within 5 ms (%)": f"{percent_within(counts, 5):.1f}",
        "Within 10 ms (%)": f"{percent_within(counts, 10):.1f}",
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