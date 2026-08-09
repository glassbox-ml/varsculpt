test_that("distribution comparison is zero for identical samples", {
  sample <- as.numeric(0:9)
  result <- compare_distributions(sample, sample, params = list(n_bins = 2L))
  expect_equal(result$psi, 0)
  expect_equal(result$ks, 0)
})

test_that("quantile comparison keeps a useful minimum cut", {
  reference <- c(rep(0, 90), rep(1, 10))
  current <- c(rep(0, 50), rep(1, 50))
  result <- compare_distributions(reference, current, method = "quantile",
                                  params = list(n_bins = 5L))

  expect_equal(result$splits, 0)
  expect_equal(result$ks, 0.4)
  expect_gt(result$psi, 0)
})

test_that("distribution comparison finds complete separation", {
  result <- compare_distributions(c(0, 1, 2), c(10, 11, 12),
                                  method = "custom", params = list(splits = 5))
  expect_equal(result$ks, 1)
})

test_that("cumulative distribution comparison plot accepts missing values", {
  result <- compare_distributions(
    c(0, 1, 2, NA), c(1, 2, 3, NA), splits = c(1, 2)
  )
  grDevices::pdf(tempfile(fileext = ".pdf"))
  on.exit(grDevices::dev.off(), add = TRUE)

  expect_invisible(plot(result, kind = "cumulative"))
})

test_that("numeric comparison identifies intervals and missing values", {
  result <- compare_distributions(c(0, 1, NA), c(1, 2, NA), splits = 1)
  table <- summary(result)

  expect_equal(table$bin, c("(-Inf, 1]", "(1, Inf]", "Missing"))
  expect_equal(table$left, c(-Inf, 1, NA))
  expect_equal(table$right, c(1, Inf, NA))
})

test_that("distribution comparison accepts prior cuts", {
  fitted <- binning(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
                    "mdlp", list(minobs = 1L))
  result <- compare_distributions(c(0, 1, 2, 3), c(1, 2, 3, 4),
                                  splits = fitted$splits)
  expect_equal(result$splits, fitted$splits)
  expect_error(compare_distributions(c(0, 1), c(1, 2), method = "quantile",
                                     splits = 0.5), "no puede combinarse")
  expect_error(compare_distributions(c(0, 1), c(1, 2), splits = c(2, 1)),
               "crecientes")
})

test_that("Lorenz metrics identify perfect separation", {
  result <- lorenz_curve(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L))
  expect_equal(result$auc, 1)
  expect_equal(result$gini, 1)
})

test_that("memberships sum to one", {
  result <- binning(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
                    "equal_width", list(n_bins = 2L))
  matrix <- transform(result, c(0.5, 1.5, NA), output = "membership")
  expect_equal(rowSums(matrix), c(1, 1, 1))
  expect_equal(unname(matrix[3, ncol(matrix)]), 1)
})

test_that("categorical distribution comparisons share their levels", {
  result <- compare_distributions(c("a", "b", "a"), c("b", "c", "c"))
  expect_equal(result$summary$level, c("a", "b", "c"))
  expect_equal(result$summary$count_reference, c(2, 1, 0))
  expect_equal(result$summary$count_current, c(0, 1, 2))
})
