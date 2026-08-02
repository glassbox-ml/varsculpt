"""Validate that installed Python and R packages return identical core results.

Run after installing both packages. The script uses no optional R dependency.
"""

import os
import subprocess

import numpy as np
import varsculpt


X = np.array([0.0, 1.0, 2.0, 3.0, 4.0, 8.0])
Y = np.array([0, 0, 0, 1, 1, 1], dtype=np.int32)
METHODS = ("equal_width_full", "equal_width_quantile", "equal_width_iqr",
           "quantile", "custom")


def method_options(name):
    if name == "custom":
        return "custom", {"splits": [1.5, 3.5]}
    if name.startswith("equal_width_"):
        return "equal_width", {"n_bins": 3, "range": name.removeprefix("equal_width_")}
    return name, {"n_bins": 3}


def python_results():
    output = {}
    for name in METHODS:
        method, params = method_options(name)
        result = varsculpt.binning(X, Y, method=method, params=params)
        output[name] = (result.splits, result.summary()["count"].to_numpy())
    return output


def python_continuous_summary():
    result = varsculpt.binning(X, X * 10.0 + 1.0, "quantile", {"n_bins": 3})
    return result.summary()[["target_mean", "target_p25", "target_median", "target_p75"]].to_numpy()


def python_analytics():
    categorical = varsculpt.categorical_summary(
        ["b", "a", "b", "c", None], [1, 0, 1, 0, 1]
    )
    fitted = varsculpt.binning(X, Y, "quantile", {"n_bins": 3})
    membership = fitted.transform([0.5, 2.5, np.nan], output="membership")
    comparison = varsculpt.compare_distributions(X[:4], X[2:], params={"n_bins": 2})
    lorenz = varsculpt.lorenz_curve(X, Y)
    return {
        "category_count": categorical["count"].to_numpy(),
        "category_rate": categorical["event_rate"].to_numpy(),
        "membership": membership.ravel(),
        "comparison": np.array([comparison.psi, comparison.ks]),
        "lorenz": np.array([lorenz.auc, lorenz.gini]),
    }


def r_results():
    code = r'''
library(varsculpt)
options(digits=17)
x <- c(0, 1, 2, 3, 4, 8)
y <- c(0L, 0L, 0L, 1L, 1L, 1L)
for (name in c("equal_width_full", "equal_width_quantile", "equal_width_iqr", "quantile", "custom")) {
  method <- if (startsWith(name, "equal_width_")) "equal_width" else name
  params <- if (name == "custom") list(splits=c(1.5, 3.5)) else if (method == "equal_width")
    list(n_bins=3L, range=sub("equal_width_", "", name)) else list(n_bins=3L)
  result <- binning(x, y, method=method, params=params)
  cat(name, ":", paste(result$splits, collapse=","), ":",
      paste(summary(result)$count, collapse=","), "\n", sep="")
}
continuous <- binning(x, x * 10 + 1, method="quantile", params=list(n_bins=3L))
for (name in c("target_mean", "target_p25", "target_median", "target_p75"))
  cat("continuous_", name, ":", paste(summary(continuous)[[name]], collapse=","), "\n", sep="")
categorical <- categorical_summary(c("b", "a", "b", "c", NA), c(1L, 0L, 1L, 0L, 1L))
cat("category_count:", paste(categorical$count, collapse=","), "\n", sep="")
cat("category_rate:", paste(categorical$event_rate, collapse=","), "\n", sep="")
fitted <- binning(x, y, "quantile", list(n_bins=3L))
cat("membership:", paste(as.vector(t(transform(fitted, c(0.5, 2.5, NA), output="membership"))), collapse=","), "\n", sep="")
comparison <- compare_distributions(x[1:4], x[3:6], params=list(n_bins=2L))
cat("comparison:", comparison$psi, ",", comparison$ks, "\n", sep="")
lorenz <- lorenz_curve(x, y)
cat("lorenz:", lorenz$auc, ",", lorenz$gini, "\n", sep="")
'''
    completed = subprocess.run(
        [os.environ.get("RSCRIPT", "Rscript"), "-e", code],
        check=True,
        text=True,
        capture_output=True,
    )
    output = {}
    for line in completed.stdout.splitlines():
        parts = line.split(":")
        if parts[0].startswith("continuous_") or parts[0] in {
            "category_count", "category_rate", "membership", "comparison", "lorenz"
        }:
            output[parts[0]] = np.fromstring(parts[1], sep=",")
        else:
            method, splits, counts = parts
            output[method] = (
                np.fromstring(splits, sep=","), np.fromstring(counts, sep=","),
            )
    return output


def main():
    python = python_results()
    r = r_results()
    for method in METHODS:
        np.testing.assert_allclose(python[method][0], r[method][0], rtol=0, atol=1e-14)
        np.testing.assert_array_equal(python[method][1], r[method][1])
    python_continuous = python_continuous_summary()
    for column, name in enumerate(
        ("target_mean", "target_p25", "target_median", "target_p75")
    ):
        np.testing.assert_allclose(
            python_continuous[:, column], r[f"continuous_{name}"], rtol=0, atol=1e-14
        )
    python_metrics = python_analytics()
    for name, values in python_metrics.items():
        np.testing.assert_allclose(values, r[name], rtol=1e-12, atol=1e-14)
    print("Cross-language validation passed for:", ", ".join(METHODS))


if __name__ == "__main__":
    main()
