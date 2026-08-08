"""Microbenchmark for learned split generation on repeated values.

This benchmark is intentionally separate from the unit suite and has no timing
thresholds.  It measures only native split generation, not summaries or bin
assignment.
"""

import argparse
import statistics
import time

import numpy as np

from varsculpt._varsculpt import binning_splits


def fit_splits(x, n_bins):
    return binning_splits(x, "quantile", n_bins, "full", 0.05, 0.95, 1.5, [])


def median_seconds(x, n_bins, repeats):
    fit_splits(x, n_bins)
    samples = []
    for _ in range(repeats):
        started = time.perf_counter()
        splits = fit_splits(x, n_bins)
        samples.append(time.perf_counter() - started)
    assert np.isfinite(splits).all()
    assert np.all(np.diff(splits) > 0)
    return statistics.median(samples), len(splits)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--size", type=int, default=1_000_000)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--n-bins", type=int, default=20)
    args = parser.parse_args()

    constant = np.ones(args.size, dtype=np.float64)
    repeated = np.resize(np.arange(2, dtype=np.float64), args.size)
    for label, values in (("constant", constant), ("2 unique", repeated)):
        seconds, n_splits = median_seconds(values, args.n_bins, args.repeats)
        print(f"{label:>10}: {seconds:.6f} s, {n_splits} splits")


if __name__ == "__main__":
    main()
