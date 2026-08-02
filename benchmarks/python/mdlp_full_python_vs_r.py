#!/usr/bin/env python3
"""Compare installed Python and R ``mdlp_full`` implementations.

The benchmark generates the same deterministic data independently in both
languages, outside the timed region.  Each timing includes the public wrapper,
preprocessing, sorting, native MDLP and final summary.  Run it after installing
the packages produced by ``tools/build_and_test_all.sh``.

Examples
--------
python benchmarks/python/mdlp_full_python_vs_r.py
python benchmarks/python/mdlp_full_python_vs_r.py --sizes 10 1000 100000 --repeats 7
python benchmarks/python/mdlp_full_python_vs_r.py --missing-step 100 --csv timings.csv
"""

from __future__ import annotations

import argparse
import csv
import os
import statistics
import subprocess
import sys
import time

import numpy as np
import varsculpt


DEFAULT_SIZES = (10, 100, 1_000, 10_000, 100_000, 1_000_000)


def deterministic_data(n: int, missing_step: int) -> tuple[np.ndarray, np.ndarray]:
    """Return data reproducible from the equivalent vectorized R expression."""
    index = np.arange(1, n + 1, dtype=np.float64)
    x = np.sin(index * 0.013) + np.cos(index * 0.0017) + np.mod(index, 97) / 97.0
    y = (x + 0.35 * np.sin(index * 0.071) > 0.0).astype(np.int32)
    if missing_step:
        x[missing_step - 1 :: missing_step] = np.nan
    return x, y


def batch_size(n: int, target_rows: int, maximum: int) -> int:
    """Repeat small samples enough to reduce timer-resolution noise."""
    return max(1, min(maximum, target_rows // n))


def python_benchmarks(args: argparse.Namespace) -> dict[int, tuple[float, int]]:
    x_all, y_all = deterministic_data(max(args.sizes), args.missing_step)
    results: dict[int, tuple[float, int]] = {}
    params = {"minobs": args.minobs}
    for n in args.sizes:
        x = x_all[:n]
        y = y_all[:n]
        varsculpt.mdlp_full(x, y, params=params)  # warm-up
        batch = batch_size(n, args.target_rows, args.max_batch)
        samples = []
        for _ in range(args.repeats):
            start = time.perf_counter()
            for _ in range(batch):
                varsculpt.mdlp_full(x, y, params=params)
            samples.append((time.perf_counter() - start) / batch)
        results[n] = (statistics.median(samples), batch)
    return results


def r_benchmarks(args: argparse.Namespace) -> dict[int, tuple[float, int]]:
    sizes = ",".join(str(size) for size in args.sizes)
    r_code = r'''
suppressPackageStartupMessages(library(varsculpt))

sizes <- as.integer(strsplit(Sys.getenv("VARSCULPT_BENCH_SIZES"), ",", fixed=TRUE)[[1]])
repeats <- as.integer(Sys.getenv("VARSCULPT_BENCH_REPEATS"))
target_rows <- as.integer(Sys.getenv("VARSCULPT_BENCH_TARGET_ROWS"))
max_batch <- as.integer(Sys.getenv("VARSCULPT_BENCH_MAX_BATCH"))
minobs <- as.integer(Sys.getenv("VARSCULPT_BENCH_MINOBS"))
missing_step <- as.integer(Sys.getenv("VARSCULPT_BENCH_MISSING_STEP"))

index <- as.numeric(seq_len(max(sizes)))
x_all <- sin(index * 0.013) + cos(index * 0.0017) + (index %% 97) / 97
y_all <- as.integer(x_all + 0.35 * sin(index * 0.071) > 0)
if (missing_step > 0L)
    x_all[seq.int(missing_step, length(x_all), by=missing_step)] <- NA_real_

for (n in sizes) {
    x <- x_all[seq_len(n)]
    y <- y_all[seq_len(n)]
    params <- list(minobs=minobs)
    invisible(mdlp_full(x, y, params=params))
    batch <- max(1L, min(max_batch, target_rows %/% n))
    samples <- numeric(repeats)
    for (sample_index in seq_len(repeats)) {
        started <- proc.time()[["elapsed"]]
        for (iteration in seq_len(batch))
            invisible(mdlp_full(x, y, params=params))
        samples[[sample_index]] <- (proc.time()[["elapsed"]] - started) / batch
    }
    cat("VARSCULPT_RESULT,", n, ",", batch, ",",
        format(median(samples), digits=17, scientific=TRUE), "\n", sep="")
}
'''
    environment = os.environ.copy()
    environment.update(
        VARSCULPT_BENCH_SIZES=sizes,
        VARSCULPT_BENCH_REPEATS=str(args.repeats),
        VARSCULPT_BENCH_TARGET_ROWS=str(args.target_rows),
        VARSCULPT_BENCH_MAX_BATCH=str(args.max_batch),
        VARSCULPT_BENCH_MINOBS=str(args.minobs),
        VARSCULPT_BENCH_MISSING_STEP=str(args.missing_step),
    )
    completed = subprocess.run(
        [args.rscript, "-e", r_code],
        check=True,
        capture_output=True,
        text=True,
        env=environment,
    )
    results: dict[int, tuple[float, int]] = {}
    for line in completed.stdout.splitlines():
        if not line.startswith("VARSCULPT_RESULT,"):
            continue
        _, n, batch, elapsed = line.split(",")
        results[int(n)] = (float(elapsed), int(batch))
    if set(results) != set(args.sizes):
        raise RuntimeError(
            "R no devolvió todos los resultados. Salida:\n" + completed.stdout
        )
    return results


def print_results(
    sizes: list[int],
    python: dict[int, tuple[float, int]],
    r: dict[int, tuple[float, int]],
) -> list[dict[str, int | float]]:
    rows = []
    print("\n| n | Python ms | R ms | R / Python | calls/sample |")
    print("|---:|----------:|-----:|-----------:|-------------:|")
    for n in sizes:
        python_seconds, batch = python[n]
        r_seconds, r_batch = r[n]
        if batch != r_batch:
            raise RuntimeError("Python y R usaron distintos tamaños de lote")
        ratio = r_seconds / python_seconds if python_seconds else float("inf")
        print(
            f"| {n:,} | {python_seconds * 1e3:.6f} | {r_seconds * 1e3:.6f} "
            f"| {ratio:.3f} | {batch} |"
        )
        rows.append(
            {
                "n": n,
                "python_seconds": python_seconds,
                "r_seconds": r_seconds,
                "r_over_python": ratio,
                "calls_per_sample": batch,
            }
        )
    return rows


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sizes", nargs="+", type=int, default=list(DEFAULT_SIZES))
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--target-rows", type=int, default=100_000)
    parser.add_argument("--max-batch", type=int, default=1_000)
    parser.add_argument("--minobs", type=int, default=10)
    parser.add_argument(
        "--missing-step", type=int, default=0,
        help="Set every Nth x to missing; zero disables missing values.",
    )
    parser.add_argument("--rscript", default=os.environ.get("RSCRIPT", "Rscript"))
    parser.add_argument("--csv", help="Optional output CSV path.")
    args = parser.parse_args()
    if any(size <= 0 for size in args.sizes):
        parser.error("todos los tamaños deben ser positivos")
    if args.repeats < 1 or args.target_rows < 1 or args.max_batch < 1:
        parser.error("repeats, target-rows y max-batch deben ser positivos")
    if args.missing_step < 0:
        parser.error("missing-step no puede ser negativo")
    args.sizes = sorted(set(args.sizes))
    return args


def main() -> int:
    args = parse_args()
    print("Benchmark mdlp_full: generación y calentamiento fuera del cronómetro")
    print(f"Tamaños: {args.sizes}; repeticiones: {args.repeats}; minobs: {args.minobs}")
    if args.missing_step:
        print(f"Ausentes: una observación de cada {args.missing_step}")
    python = python_benchmarks(args)
    r = r_benchmarks(args)
    rows = print_results(args.sizes, python, r)
    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
            writer.writeheader()
            writer.writerows(rows)
        print(f"\nCSV guardado en: {args.csv}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
