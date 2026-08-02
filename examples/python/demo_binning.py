"""Small end-to-end demonstration of the general Python API."""

import numpy as np
import varsculpt

rng = np.random.default_rng(123)
x = rng.normal(size=1_000)
y = (x + rng.normal(scale=0.7, size=x.size) > 0).astype(np.int32)

for method in ("mdlp", "equal_width", "quantile"):
    params = {"minobs": 20} if method == "mdlp" else {"n_bins": 5}
    result = varsculpt.binning(x, y, method=method, params=params)
    print(f"\n{method}: {result.splits}")
    print(result.summary())

mdlp_result = varsculpt.binning(x, y, method="mdlp", params={"minobs": 20})
print("Native MDLP preparation metadata:", mdlp_result.metadata)
# Advanced access is preserved; raw preparation and boundaries stay in one
# native call unless sorted=True is requested explicitly.
print(varsculpt.compute_boundaries(x[:20], y[:20]).head())
new_values = np.array([-1.0, 0.0, 1.0, np.nan])
print("Codes:", mdlp_result.transform(new_values))
print("Membership:\n", mdlp_result.transform(new_values, output="membership"))

comparison = varsculpt.compare_distributions(x[:500], x[500:], params={"n_bins": 5})
print("PSI:", comparison.psi, "KS:", comparison.ks)

# Robust equal-width limits reproduce the historical IQR treatment. Any
# fitted discretization, including MDLP, can be reused through its splits.
robust = varsculpt.compare_distributions(
    x[:500], x[500:], method="equal_width",
    params={"n_bins": 7, "range": "iqr", "k": 1.5},
)
mdlp_comparison = varsculpt.compare_distributions(
    x[:500], x[500:], splits=mdlp_result.splits
)
print("Robust PSI:", robust.psi, "MDLP-bin PSI:", mdlp_comparison.psi)

lorenz = varsculpt.lorenz_curve(x, y)
print("AUC:", lorenz.auc, "Gini:", lorenz.gini)

# A continuous target is summarized natively with means and quartiles.
continuous = varsculpt.binning(x, 3.0 * x + rng.normal(size=x.size), "quantile",
                            {"n_bins": 5, "representative": "mean"})
print(continuous.summary())

category_values = ["medium", "low", "medium", "high", None]
category_target = [1, 0, 1, 0, 1]
categories = varsculpt.categorical_summary(category_values, category_target)
print(categories)
print(varsculpt.order_levels(category_values, category_target))
