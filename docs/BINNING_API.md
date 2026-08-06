# Binning API

`varsculpt` exposes the same numerical implementations to Python and R. Cut
generation, bin assignment, binary and continuous-target summaries, fuzzy
memberships, PSI/KS and Lorenz metrics run in C++; wrappers only validate
arguments and build tables or plots.

## Result objects and interactive help

`binning()` and Python `mdlp_full()` return a fitted result rather than a bare
table. The result keeps only compact cuts, strategy, summary and metadata; it
does not retain the original samples.

| Operation | Python | R |
|---|---|---|
| Per-bin table | `result.summary()` | `summary(result)` |
| Standard diagnostic | `result.plot()` | `plot(result)` |
| Apply to new values | `result.transform(values, output=...)` | `transform(result, values, output=...)` |
| Fuzzy membership | `result.membership(values)` | `membership(result, values)` |
| All fitted components | `result.full()` | `full(result)` |
| Accepted MDLP gains | `result.gain()` | `gain_summary(result)` |

Distribution comparison and Lorenz functions likewise return objects with
`summary()`/`plot()` methods in Python and `summary()`/`plot()` S3 methods in R.
Use `help(varsculpt.binning)`, `help(varsculpt.BinningResult.transform)` or
`help(varsculpt.compare_distributions)` in Python. In R use `?binning`,
`?transform.varsculpt_binning`, `?compare_distributions` and
`methods(class = "varsculpt_binning")`.

## Methods

- `mdlp`: supervised MDLP. The validated MDLP implementation is reused without
  changes to its default behavior. `y` is required. Set
  `params["force_first_split"]=True` in Python or
  `params$force_first_split=TRUE` in R to retain the valid root candidate as
  the only cut when none passes the MDLP stopping criterion. The option does
  not override `minobs` or monotonicity and is recorded in result metadata.
- `equal_width`: equal-width bins. `params["range"]`/`params$range` selects
  `full` (finite minimum/maximum), `quantile` (configurable limits, P5/P95 by
  default), or `iqr` (`Q1 - k*IQR`, `Q3 + k*IQR`; `k=1.5` by default). Values
  outside the central range remain in the two infinite shoulder bins.
- `quantile`: equal-frequency cut candidates using R type-7/NumPy linear
  interpolation, implemented once in C++.
- `custom`: user-provided cuts.

`n_bins` always means the requested number of final regular intervals. Repeated
cuts are removed, so constant or highly discrete variables can produce fewer.
Intervals follow `(left, right]`; regular codes start at `0`, and missing values
receive `-1`.

## Missing values

Missing `x` values do not participate in learning cuts, but they are retained
as a dedicated `Missing` bin in summaries and plots by default. Use
`summary(include_missing=False)` / `plot(include_missing=False)` in Python or
`summary(result, include_missing=FALSE)` / `plot(result,
include_missing=FALSE)` in R to hide that row only for presentation.

Membership matrices include a final missing-value column by default. In R it
is explicitly named `Missing`. Aggregated target transformations use the
target statistic learned for the missing bin when it exists; `missing_value`
can override it. Representative transformations keep missing observations as
`NA`/`NaN` unless an explicit `missing_value` is supplied.

Binary summaries expose `event_rate` as the single class-1 rate column; the
historical duplicate alias `p1` is not included. Plots show this rate as a
percentage on the secondary axis and annotate the value of every bin.

## Python

```python
result = varsculpt.binning(x, y, method="mdlp", params={"minobs": 10})
result.splits
result.strategy
result.summary()
result.metadata  # n_input, n_used and missing/non-finite counts for MDLP
result.transform(new_x)
result.transform(new_x, output="membership")
result.transform(new_x, output="event_rate", missing_value=0.0)
result.plot()
result.full()
```

For continuous targets, summaries add the target mean, quartiles and median.
The representative value used by fuzzy transformation is configurable with
`params={"representative": "median"}` (the default) or `"mean"`.

Plotting methods import Matplotlib only when called. Matplotlib is therefore an
optional visualization dependency rather than a mandatory runtime dependency.

The general result class is `BinningResult`. `resum_d` remains as a temporary
compatibility alias. `mdlp_full()` also returns `BinningResult`.

## R

```r
result <- binning(x, y, method = "mdlp", params = list(minobs = 10L))
# Optional reference path: preprocess_engine = "radix"
result$splits
result$strategy
summary(result)
result$metadata  # includes the native preparation counters
transform(result, new_x)
transform(result, new_x, output = "membership")
transform(result, new_x, output = "event_rate", missing_value = 0)
plot(result)
full(result)
```

R results use the S3 class `varsculpt_binning`.

## Categorical helpers

`categorical_summary()` returns stable per-level counts, percentages and,
when a binary target is supplied, event counts and rates. `order_levels()`
orders raw category values by event rate (or target mean), while `as_ordinal()`
converts values to integer codes using that learned or an explicit order.
Missing values remain a separate level; they are never silently merged with an
observed category.

`gain()` in Python and `gain_summary()` in R expose the information-gain table
associated with fitted supervised bins.

## Distribution diagnostics

`compare_distributions()` fits common bins on the reference sample and computes
per-bin frequencies, cumulative frequencies, PSI contributions, total PSI and
KS. Every unsupervised method can be fitted in this call. Alternatively,
`splits=result.splits` in Python or `splits=result$splits` in R reuses cuts from
MDLP or any previous discretization. Empty proportions use a configurable
positive `epsilon` only inside the logarithm, keeping the result finite.
Numeric summaries expose each `(left, right]` interval through the columns
`bin`, `left` and `right`; the optional missing row is labelled `Missing`.
Density and cumulative plots use those same labels on their horizontal axis.
The cumulative view is drawn as a step function because its value is constant
inside each bin and changes only at a boundary; the non-numeric `Missing` bin
remains in the summary and density view but is omitted from this curve.

`lorenz_curve()` returns cumulative non-event/event coordinates, AUC and Gini.
Both classes provide `summary()` and `plot()` in Python and R.

## Fuzzy transformation

`membership()` uses triangular linear membership between ordered bin
representatives, shoulder functions for the extreme bins, and a dedicated
missing-value column. `transform(..., output=...)` supports:

- `indices`
- `membership`
- `representative`
- `event_rate`
- `standardized`

Arbitrary Python/R callbacks are deliberately excluded from the native path:
they would make results language-dependent and add repeated crossing overhead.

## Performance contract

Wrappers pass only contiguous `float64`/numeric `x` and `int32`/integer `y`.
Native functions operate on pointers, use 64-bit counters and return compact
vectors. No per-row call crosses the language boundary. Python releases the GIL
for the main bin generation, assignment and summary operations.

Python preprocessing delegates to `varsculpt::preprocess_data()` in the shared C++
core. R uses that same implementation by default in `mdlp()`, `mdlp_full()`
and MDLP through `binning()`. The established R implementation remains
selectable with `preprocess_engine = "radix"` for validation and comparison.
The two paths are
regression-tested on binary, continuous, categorical and missing inputs; the
C++ path deliberately filters all non-finite pairs, matching Python.

For raw MDLP inputs, preparation, stable ordering, boundary construction,
MDLP and the binary summary now execute inside one native call. R/NumPy input
buffers are read through const views; the only full-size owned vectors are the
filtered/sorted vectors already required by MDLP. Missing `x` class counts are
collected during the existing preparation scan and appended to the internal
summary. Prepared vectors therefore no longer travel C++ → R/Python → C++.

The low-level `sorted=True` API remains available for prepared data and calls
the unchanged `SortedView` algorithms directly. `compute_boundaries()` follows
the same rule: raw data use a single native prepare-and-compute call, while
sorted data are consumed through a view.

Continuous-target summaries retain their original target means and quartiles.
That presentation requires a native summary pass over the original continuous
target after MDLP has learned its binary cuts; the common binary use case uses
the internal MDLP summary directly and performs no wrapper-side rescan.
