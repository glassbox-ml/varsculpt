# Native MDLP pipeline

## Objective

Raw R and NumPy buffers are consumed through const views. Preparation creates
the single filtered/sorted ownership required by MDLP, then the unchanged
`SortedView` algorithm runs over those local vectors. Only final strategy,
summary and metadata cross back to the language.

```text
R / NumPy buffer
      │ const view
      ▼
preprocess_data() ── counts Missing during its existing scan
      │ local sorted x: double, y: int32
      ▼ SortedView (no copy)
mdlp_full() unchanged
      │
      ▼
native regular summary + Missing row
      │ compact result only
      ▼
R / Python result object
```

The advanced `sorted=TRUE` path remains public and calls the original
`SortedView` functions directly. Explicit `preprocess_data()` followed by
`compute_boundaries(..., sorted=TRUE)` is therefore still supported, although
the high-level raw path avoids materializing prepared vectors in the language.

## Missing semantics

- finite `x`, finite `y`: used by supervised MDLP;
- missing `x`, finite `y`: excluded from cuts and accumulated in the Missing
  summary row;
- finite `x`, missing `y`: excluded from supervised fitting and target summary;
- both missing: recorded in metadata, without target statistics;
- other non-finite values (`+Inf`, `-Inf`): excluded and recorded separately.

For an already binary target, Missing `c0`/`c1` are constant-size counters.
For a continuous target, only target values belonging to missing `x` rows are
held temporarily until the MDLP threshold is known. No vector of row indices
or second full-size copy is introduced.

## Compatibility

The following low-level algorithm files are intentionally unchanged:

- `src/mdlp.cpp`
- `src/mdlp_full.cpp`
- `src/compute_boundaries.cpp`
- `src/compute_splits.cpp`
- `src/evaluate_segment.cpp`
- `src/make_segment.cpp`

Public `binning()`, `mdlp()`, `mdlp_full()`, `preprocess_data()` and
`compute_boundaries()` remain available in both languages. The historical R
radix path remains selectable for comparison.

Continuous-target binning summaries still make a native pass over the original
target after MDLP: their means and quartiles cannot be reconstructed from the
binarized target. Binary MDLP uses the internal summary directly.

## Validation controls

- C++ compares the high-level result with explicit preparation plus the
  unchanged low-level algorithm, field by field.
- R and Python compare raw and explicitly prepared `mdlp()` and boundaries
  exactly, including tied values.
- Missing truth-table tests cover individual and all-missing input.
- `tools/build_and_test_all.sh` runs the maintained C++, Python, R and
  cross-language regression suites from isolated installations.

## Measured regression check

On 2026-08-01, with a moderately correlated binary target:

| n | former two-call path | native path | native / former |
|--:|---------------------:|------------:|----------------:|
| 100,000 | 39.0 ms | 26.0 ms | 0.667 |
| 1,000,000 | 186.0 ms | 148.0 ms | 0.796 |
| 10,000,000 | 2,443.5 ms | 1,781.0 ms | 0.729 |

At 10 million rows, separate `/usr/bin/time -v` runs measured peak resident
memory of 799,844 KiB for the former materialized workflow and 757,028 KiB for
the native workflow, a reduction of approximately 42 MiB (5.4%). Data
generation is common to both measurements.
