"""Benchmark native equal-width/full cut generation without summaries."""

import argparse
import statistics
import time

import numpy as np

from varsculpt._varsculpt import binning_splits


def generate(values, n_bins):
    return binning_splits(
        values, "equal_width", n_bins, "full", 0.05, 0.95, 1.5, []
    )


def median_seconds(values, n_bins, repeats):
    generate(values, n_bins)
    samples = []
    for _ in range(repeats):
        started = time.perf_counter()
        splits = generate(values, n_bins)
        samples.append(time.perf_counter() - started)
    assert len(splits) == n_bins - 1
    return statistics.median(samples)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--sizes", nargs="+", type=int,
        default=[10_000, 100_000, 1_000_000, 3_000_000],
    )
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--n-bins", type=int, default=20)
    args = parser.parse_args()

    rng = np.random.default_rng(20260809)
    print("size,order,median_seconds")
    for size in args.sizes:
        random = rng.standard_normal(size)
        ordered = np.sort(random)
        inputs = {
            "random": random,
            "ordered": ordered,
            "reversed": ordered[::-1].copy(),
        }
        for label, values in inputs.items():
            seconds = median_seconds(values, args.n_bins, args.repeats)
            print(f"{size},{label},{seconds:.9f}")


if __name__ == "__main__":
    main()
