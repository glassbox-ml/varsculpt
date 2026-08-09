# Reproducible benchmarks

These benchmarks use synthetic data generated from fixed formulas or seeds.
Input generation, correctness checks and warmup are kept outside measured
regions. Results are written to `benchmark-results/`, which is intentionally
ignored by Git.

## Maintained suites

- `python/equal_width_full_splits.py`: native cut generation for the
  equal-width/full fast path across random, ordered and reversed inputs.
- `python/mdlp_full_python_vs_r.py`: equivalent end-to-end Python and R calls.
- `r/preprocess_radix_vs_cpp.R`: R radix preparation against the C++ engine.
- `r/mdlp_full_radix_vs_cpp.R`: complete preparation, MDLP and summary timing.
- `r/mdlp_native_pipeline.R`: former materialized two-call flow against the
  unified native pipeline; exact strategy and summary equality is required.
- `scripts/preprocess_large.sh`: isolated processes for memory-heavy local
  preparation measurements. Its 100-million-row default is never used by CI.

Install both locally built packages before running a suite:

```bash
bash tools/build_and_test_all.sh
python -m pip install --force-reinstall python-package/dist/varsculpt-*.whl
R CMD INSTALL dist/varsculpt_*.tar.gz
```

Examples:

```bash
python benchmarks/python/equal_width_full_splits.py

python benchmarks/python/mdlp_full_python_vs_r.py \
  --sizes 1000 10000 100000 --repeats 3 \
  --csv benchmark-results/python_vs_r.csv

VARSCULPT_BENCH_SIZES=1000,10000,100000 \
VARSCULPT_BENCH_CSV=benchmark-results/preprocess.csv \
  Rscript benchmarks/r/preprocess_radix_vs_cpp.R

VARSCULPT_MDLP_BENCH_SIZES=1000,10000,100000 \
VARSCULPT_MDLP_BENCH_OUTPUT_DIR=benchmark-results \
  Rscript benchmarks/r/mdlp_full_radix_vs_cpp.R
```

## GitHub execution

The manual `benchmarks.yml` workflow offers `smoke`, `standard` and `large`
profiles. Generated CSV, Markdown and logs are uploaded as workflow artifacts;
they are not committed. GitHub's `large` profile stops at 10 million rows.

Timing comparisons are meaningful only within the same run and runner. Do not
compare small differences between unrelated GitHub executions because runner
hardware and background load can vary.

Historical package tarballs, private datasets and scripts requiring unavailable
third-party data are deliberately excluded from this public benchmark set.
