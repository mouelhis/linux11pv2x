#!/usr/bin/env python3
"""Generate extreme_stats.csv from the original Figure 4 RTT histogram .dat files.

Run: python3 extreme_stats.py
Requires only Python 3 standard library.
"""
import csv
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
BIN_WIDTH_MS = 0.01
ITERATIONS = 1000

# The voluntary-kernel stressed trace is reused in the middle/right panels.
CASES = [
    ("Left", "Voluntary (hard IRQ)", "None",
     "smp_rtt_fifo_pi-po_p_99_ath_int_s_342_i_1000_nostress.dat"),
    ("Left", "PREEMPT_RT (IRQ 50)", "None",
     "smp_rtt_fifo_pi-po_p_99_ath_p_50_s_342_i_1000_nostress.dat"),
    ("Middle", "Voluntary (hard IRQ)", "hackbench FIFO 50",
     "smp_rtt_fifo_pi-po_p_99_ath_int_s_342_i_1000_stress_fifo_p_50_pi-po.dat"),
    ("Middle", "PREEMPT_RT (IRQ 50)", "hackbench FIFO 50",
     "smp_rtt_fifo_pi-po_p_99_ath_p_50_s_342_i_1000_stress_fifo_p_50_pi-po.dat"),
    ("Right", "Voluntary (hard IRQ)", "hackbench FIFO 50",
     "smp_rtt_fifo_pi-po_p_99_ath_int_s_342_i_1000_stress_fifo_p_50_pi-po.dat"),
    ("Right", "PREEMPT_RT (IRQ 99)", "hackbench FIFO 50",
     "smp_rtt_fifo_pi-po-ath_p_99_s_342_i_1000_stress_fifo_p_50_pi-po.dat"),
]


def read_histogram(filename):
    counts = {}
    with (HERE / filename).open(encoding="utf-8") as stream:
        for line in stream:
            if line.strip():
                index, count = map(int, line.split())
                if index in counts or count < 0:
                    raise ValueError(f"Invalid histogram bin in {filename}: {index}")
                counts[index] = count
    if set(counts) != set(range(1000)):
        raise ValueError(f"Expected 1000 histogram bins: {filename}")
    return counts


def rank_value(counts, rank):
    accumulated = 0
    for index in sorted(counts):
        accumulated += counts[index]
        if accumulated >= rank:
            return index * BIN_WIDTH_MS
    return math.inf  # unaccounted observation: lost or received after 10 ms


def percent_within(counts, limit_ms):
    """Percentage of all iterations with a recorded RTT below limit_ms."""
    limit_bin = round(limit_ms / BIN_WIDTH_MS)
    within = sum(count for index, count in counts.items() if index < limit_bin)
    return 100 * within / ITERATIONS


def format_rtt(value):
    return ">10" if math.isinf(value) else f"{value:.2f}"


def summarize(panel, kernel, stress, filename):
    counts = read_histogram(filename)
    n = sum(counts.values())
    if not 0 < n <= ITERATIONS:
        raise ValueError(f"Unexpected observation count in {filename}: {n}")

    # Median and P99 cover all iterations; unaccounted ones count as >10 ms.
    median = (rank_value(counts, (ITERATIONS + 1) // 2) if ITERATIONS % 2
              else (rank_value(counts, ITERATIONS // 2)
                    + rank_value(counts, ITERATIONS // 2 + 1)) / 2)
    p99 = rank_value(counts, math.ceil(0.99 * ITERATIONS))
    # Largest bin and sigma cover recorded RTTs only.
    largest_bin = max(index for index, count in counts.items() if count) * BIN_WIDTH_MS
    mean = sum(index * BIN_WIDTH_MS * count for index, count in counts.items()) / n
    sigma = math.sqrt(sum(count * (index * BIN_WIDTH_MS - mean) ** 2
                          for index, count in counts.items()) / n)

    return {
        "Panel": panel,
        "Kernel": kernel,
        "CPU stress": stress,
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
    rows = [summarize(*case) for case in CASES]
    destination = HERE / "extreme_stats.csv"
    with destination.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print(f"Generated {destination.name}")


if __name__ == "__main__":
    main()