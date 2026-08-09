# Degenerate learned splits

## Objective

Verify that constant and highly repeated numeric inputs no longer retain
degenerate learned cuts, while formally valid custom cuts remain unchanged.

## Minimal reproducible example and data

```python
import numpy as np
import varsculpt

x = np.ones(20)
result = varsculpt.binning(x, method="quantile", params={"n_bins": 5})

assert result.splits.size == 0
assert result.summary()["count"].tolist() == [20]
assert result.summary()["percentage"].sum() == 1.0
assert result.transform(x).tolist() == [0] * 20
```

The repeated-value regression uses
`np.array([1, 1, 1, 2, 2, 2], dtype=float)` with 2, 3, 5 and 10 requested
bins. Empty and all-missing arrays are also checked to preserve their existing
error policy safely.

## Previous and new behavior

Previously, the constant example learned `[1.0]`, producing an empty second
regular bin. It now learns no cuts, produces one regular bin with count 20 and
percentage 1, and transforms every finite observation to code 0.

Repeated quantiles are now deduplicated as they are generated. A cut equal to
the finite minimum is retained when larger values exist because intervals are
right-closed; a cut equal to the maximum remains excluded. Valid custom cuts,
including cuts outside the observed range and cuts that create empty training
bins, are preserved exactly.

## Result and interpretation

The result matches the documented `(left, right]` convention: a constant has
one interval `(-Inf, Inf]`. Missing values remain in their dedicated row and
receive transform code `-1`.

The implementation reuses the already sorted finite values. It performs no
second observation assignment and no additional sort. Candidate filtering is
linear in the requested number of cuts. The separate microbenchmark is:

```bash
python benchmarks/python/degenerate_binning_splits.py
```

It contains no timing threshold; its purpose is to report local cost while
checking finite, strictly increasing output.

## Limitations

Timing values depend on the machine and current load. Empty and entirely
missing inputs retain the established error (`x` has no finite values) rather
than introducing a new fitted-result policy. The correction does not perform a
general removal of every sample-empty interval for arbitrary discrete inputs;
that would require the extra observation/bin pass explicitly excluded from
this task.
