# Small end-to-end demonstration of the general R API.
library(varsculpt)

set.seed(123)
x <- rnorm(1000)
y <- as.integer(x + rnorm(length(x), sd = 0.7) > 0)

for (method in c("mdlp", "equal_width", "quantile")) {
  params <- if (method == "mdlp") list(minobs = 20L) else list(n_bins = 5L)
  result <- binning(x, y, method = method, params = params)
  cat("\n", method, ": ", result$splits, "\n", sep = "")
  print(summary(result))
  plot(result)
}

result <- binning(x, y, method = "mdlp", params = list(minobs = 20L))
print(result$metadata)
# Advanced access remains public; with sorted=FALSE preparation and boundaries
# execute inside one native call.
print(head(compute_boundaries(x[1:20], y[1:20])))
new_values <- c(-1, 0, 1, NA)
print(transform(result, new_values))
print(transform(result, new_values, output = "membership"))

comparison <- compare_distributions(x[1:500], x[501:1000],
                                    params = list(n_bins = 5L))
cat("PSI:", comparison$psi, "KS:", comparison$ks, "\n")

# Robust equal-width limits reproduce the historical IQR treatment. Any
# fitted discretization, including MDLP, can be reused through its splits.
robust <- compare_distributions(
  x[1:500], x[501:1000], method = "equal_width",
  params = list(n_bins = 7L, range = "iqr", k = 1.5)
)
mdlp_comparison <- compare_distributions(
  x[1:500], x[501:1000], splits = result$splits
)
cat("Robust PSI:", robust$psi, "MDLP-bin PSI:", mdlp_comparison$psi, "\n")

lorenz <- lorenz_curve(x, y)
cat("AUC:", lorenz$auc, "Gini:", lorenz$gini, "\n")

# A continuous target is summarized natively with means and quartiles.
continuous <- binning(x, 3 * x + rnorm(length(x)), "quantile",
                      list(n_bins = 5L, representative = "mean"))
print(summary(continuous))

category_values <- c("medium", "low", "medium", "high", NA)
category_target <- c(1L, 0L, 1L, 0L, 1L)
categories <- categorical_summary(category_values, category_target)
print(categories)
print(order_levels(category_values, category_target))
