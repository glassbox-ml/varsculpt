# Equal-width full-range fast path

## Objective

Avoid sorting observations when learning equal-width cuts over the full finite
range, while preserving the existing cuts and `(left, right]` convention.

## Reproducible example and data

The benchmark uses NumPy `float64` samples from
`default_rng(20260809).standard_normal()`. Input generation and ordering occur
outside the measured region. Each result is the median of five warmed-up calls
to the native cut generator with 20 requested bins:

```bash
python benchmarks/python/equal_width_full_splits.py \
  --sizes 10000 100000 1000000 3000000 --repeats 5 --n-bins 20
```

It does not build a summary or transform observations.

## Previous behavior

`equal_width_splits()` unconditionally copied all finite observations and
sorted them before selecting the range strategy. The full-range strategy then
used only the first and last sorted values. Its cost was O(n log n) time and
O(n) auxiliary memory.

## New behavior

The full-range strategy is selected before sorted preparation. It finds the
finite minimum and maximum in one scan, using constant auxiliary memory, then
reuses the unchanged cut-generation loop. IQR and quantile ranges retain their
existing sorted preparation.

## Results

Times are seconds on the same local machine and process environment.

| Rows | Order | Before | After | Speedup |
|---:|---|---:|---:|---:|
| 10,000 | random | 0.000376 | 0.000023 | 16.6× |
| 10,000 | ordered | 0.000048 | 0.000023 | 2.1× |
| 10,000 | reversed | 0.000039 | 0.000023 | 1.7× |
| 100,000 | random | 0.004901 | 0.000218 | 22.5× |
| 100,000 | ordered | 0.000546 | 0.000222 | 2.5× |
| 100,000 | reversed | 0.000446 | 0.000217 | 2.1× |
| 1,000,000 | random | 0.057475 | 0.002175 | 26.4× |
| 1,000,000 | ordered | 0.006366 | 0.002200 | 2.9× |
| 1,000,000 | reversed | 0.005196 | 0.002180 | 2.4× |
| 3,000,000 | random | 0.185063 | 0.006524 | 28.4× |
| 3,000,000 | ordered | 0.022269 | 0.006566 | 3.4× |
| 3,000,000 | reversed | 0.017284 | 0.006595 | 2.6× |

At three million rows, optimized times vary by less than 1.1% across input
orders. The random-input improvement is approximately 28×.

## Expected and obtained result

Random, ordered and reversed forms produce identical cuts. Constant inputs
produce no cuts. Missing and infinite values remain excluded from range
learning. Repeated extrema and scikit-learn's
`KBinsDiscretizer(strategy="uniform", subsample=None)` produce equivalent
boundaries in the regression tests.

## Interpretation

The measured order dependence and input-sized allocation disappear because
the full-range path no longer reaches the sorting helper. Runtime now scales
linearly with the number of observations.

## Limitations

Absolute timings depend on CPU and system load. The benchmark intentionally
measures only native cut generation and does not represent end-to-end binning
with summaries or transformations.
