test_that("generic binning methods share expected semantics", {
  x <- c(0, 1, 2, 3)
  y <- c(0L, 0L, 1L, 1L)
  for (method in c("equal_width", "quantile")) {
    result <- binning(x, y, method, list(n_bins = 2L))
    expect_s3_class(result, "varsculpt_binning")
    expect_equal(result$splits, 1.5)
    expect_equal(transform(result, c(0, 1.5, 3)), c(0, 0, 1))
    expect_equal(summary(result)$count, c(2, 2))
    expect_equal(summary(result)$event_rate, c(0, 1))
  }
})

test_that("equal width supports full, quantile and IQR ranges", {
  robust <- binning(c(0, 1, 2, 3, 100, NA), method = "equal_width",
                    params = list(n_bins = 3L, range = "iqr", k = 1.5))
  expect_equal(robust$splits, c(2, 4))
  expect_equal(robust$metadata$range, "iqr")

  quantile_range <- binning(
    c(0, 1, 2, 3), method = "equal_width",
    params = list(n_bins = 2L, range = "quantile",
                  lower_quantile = 0.25, upper_quantile = 0.75)
  )
  expect_equal(quantile_range$splits, 1.5)
})

test_that("equal width full is independent of order and non-finite values", {
  set.seed(20260809)
  x <- rnorm(1000)
  expected <- binning(x, method = "equal_width",
                      params = list(n_bins = 7L, range = "full"))$splits
  expect_equal(binning(sort(x), method = "equal_width",
                       params = list(n_bins = 7L, range = "full"))$splits,
               expected)
  expect_equal(binning(sort(x, decreasing = TRUE), method = "equal_width",
                       params = list(n_bins = 7L, range = "full"))$splits,
               expected)
  expect_equal(binning(c(NA, -Inf, x, Inf), method = "equal_width",
                       params = list(n_bins = 7L, range = "full"))$splits,
               expected)
  expect_equal(binning(c(1, 1, 1, 4, 4, 4), method = "equal_width",
                       params = list(n_bins = 3L, range = "full"))$splits,
               c(2, 3))
})

test_that("equal width validates range options and custom cuts", {
  expect_error(binning(0:2, method = "equal_width",
                       params = list(range = "unknown")), "range")
  expect_error(binning(0:2, method = "equal_width",
                       params = list(range = "iqr", k = -1)), "k")
  expect_error(binning(0:2, method = "equal_width",
                       params = list(range = "quantile",
                                     lower_quantile = 0.8,
                                     upper_quantile = 0.2)), "lower_quantile")
  expect_error(binning(0:2, method = "custom",
                       params = list(splits = c(2, 1))), "crecientes")
})

test_that("constant and repeated values avoid degenerate learned cuts", {
  for (method in c("quantile", "equal_width")) {
    ranges <- if (method == "equal_width") c("full", "iqr", "quantile") else "full"
    for (range in ranges) {
      result <- binning(rep(1, 20), method = method,
                        params = list(n_bins = 5L, range = range))
      expect_length(result$splits, 0L)
      expect_equal(nrow(summary(result)), 1L)
      expect_equal(summary(result)$count, 20)
      expect_equal(sum(summary(result)$percentage), 1)
      expect_equal(transform(result, rep(1, 20)), rep(0, 20))
    }
  }

  x <- c(1, 1, 1, 2, 2, 2)
  for (n_bins in c(3L, 5L)) {
    result <- binning(x, method = "quantile", params = list(n_bins = n_bins))
    expect_equal(result$splits, 1)
    expect_equal(summary(result)$count, c(3, 3))
  }

  skewed <- binning(c(rep(0, 90), rep(1, 10)), method = "quantile",
                    params = list(n_bins = 5L))
  expect_equal(skewed$splits, 0)
  expect_equal(summary(skewed)$count, c(90, 10))

  three_values <- binning(c(1, 1, 2, 2, 3, 3), method = "quantile",
                          params = list(n_bins = 5L))
  expect_equal(three_values$splits, c(1, 2))
  expect_equal(summary(three_values)$count, c(2, 2, 2))
})

test_that("minimal degenerate inputs keep safe existing semantics", {
  constant_missing <- binning(c(1, 1, 1, NA), method = "quantile",
                              params = list(n_bins = 5L))
  expect_length(constant_missing$splits, 0L)
  expect_equal(summary(constant_missing)$count, c(3, 1))

  single_missing <- binning(c(1, NA), method = "quantile",
                            params = list(n_bins = 5L))
  expect_length(single_missing$splits, 0L)
  expect_equal(summary(single_missing)$count, c(1, 1))

  expect_error(binning(numeric(), method = "quantile"), "no contiene valores finitos")
  expect_error(binning(c(NA_real_, NA_real_), method = "quantile"),
               "no contiene valores finitos")
})

test_that("custom cuts are strict but independent of observed bins", {
  for (splits in list(c(1, 1), c(2, 1), NaN, Inf, -Inf)) {
    expect_error(binning(c(0, 1), method = "custom",
                         params = list(splits = splits)),
                 "finitos|crecientes")
  }
  for (splits in list(c(-10, 10), c(-1, 0.5, 2))) {
    result <- binning(c(0, 1), method = "custom", params = list(splits = splits))
    expect_equal(result$splits, splits)
  }
})

test_that("custom and MDLP dispatch return the general class", {
  custom <- binning(c(0, 1, 2), method = "custom", params = list(splits = 1.5))
  expect_equal(custom$splits, 1.5)
  mdlp_result <- binning(
    c(1, 1, 2, 3), c(0L, 0L, 1L, 1L), "mdlp", list(minobs = 1L)
  )
  expect_s3_class(mdlp_result, "varsculpt_binning")
  expect_false("p1" %in% names(summary(mdlp_result)))
})

test_that("force_first_split accepts only a valid rejected root candidate", {
  x <- as.numeric(1:20)
  y <- rep(c(0L, 1L), 10)
  normal <- binning(x, y, "mdlp", list(minobs = 0L))
  forced <- binning(
    x, y, "mdlp", list(minobs = 0L, force_first_split = TRUE)
  )

  expect_length(normal$splits, 0L)
  expect_false(normal$metadata$force_first_split)
  expect_equal(forced$splits, 1.5)
  expect_identical(forced$strategy$found, TRUE)
  expect_true(forced$metadata$force_first_split)
  expect_equal(nrow(summary(forced)), 2L)

  forced_radix <- binning(
    x, y, "mdlp", list(minobs = 0L, force_first_split = TRUE),
    preprocess_engine = "radix"
  )
  expect_equal(forced_radix$splits, forced$splits)
  expect_equal(forced_radix$metadata$target_type, "binary")
  expect_true(forced_radix$metadata$force_first_split)

  no_candidate <- binning(
    as.numeric(1:4), c(0L, 1L, 0L, 1L), "mdlp",
    list(minobs = 10L, force_first_split = TRUE)
  )
  expect_length(no_candidate$splits, 0L)
  expect_error(
    mdlp(x, y, params = list(force_first_split = 1)),
    "force_first_split"
  )
})

test_that("continuous targets receive native descriptive statistics", {
  x <- c(0, 1, 2, 3)
  y <- c(10, 20, 30, 40)
  for (method in c("equal_width", "mdlp")) {
    params <- if (method == "mdlp") list(minobs = 1L) else list(n_bins = 2L)
    result <- binning(x, y, method, params)
    expect_equal(result$metadata$target_type, "continuous")
    expect_true(all(c("target_mean", "target_p25", "target_median", "target_p75") %in%
                    names(summary(result))))
    expect_equal(sum(summary(result)$count), 4)
  }
})

test_that("representative statistic supports median and mean", {
  x <- c(0, 1, 10)
  y <- c(0L, 0L, 1L)
  median_result <- binning(x, y, "custom", list(representative = "median"))
  mean_result <- binning(x, y, "custom", list(representative = "mean"))
  expect_equal(summary(median_result)$representative, 1)
  expect_equal(summary(mean_result)$representative, 11 / 3)
})

test_that("missing bin is visible and transformed", {
  result <- binning(c(0, 1, NA, 3), c(0L, 0L, 1L, 1L),
                    "custom", list(splits = 1.5))
  expect_equal(nrow(summary(result)), 3)
  expect_equal(nrow(summary(result, include_missing = FALSE)), 2)
  missing <- tail(summary(result), 1)
  expect_true(is.na(missing$left) && is.na(missing$right))
  expect_equal(missing$count, 1)
  expect_equal(missing$event_rate, 1)

  matrix <- transform(result, NA_real_, output = "membership")
  expect_equal(colnames(matrix), c("Bin 0", "Bin 1", "Missing"))
  expect_equal(as.numeric(matrix), c(0, 0, 1))
  expect_equal(ncol(transform(result, NA_real_, output = "membership",
                              include_missing = FALSE)), 2)
  expect_equal(transform(result, NA_real_, output = "event_rate"), 1)
  expect_true(is.na(transform(result, NA_real_, output = "representative")))
  expect_equal(transform(result, NA_real_, output = "representative",
                         missing_value = -99), -99)
})

test_that("representative is hard lookup and standardized uses event rate", {
  result <- binning(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
                    "custom", list(splits = 1.5))
  values <- c(0.25, 2.75)
  expect_equal(transform(result, values, output = "representative"), c(0.5, 2.5))
  rates <- transform(result, values, output = "event_rate")
  expect_equal(transform(result, values, output = "standardized"),
               as.numeric(scale(rates)))
})

test_that("MDLP summary retains missing x", {
  result <- binning(c(0, 1, 2, NA), c(0L, 0L, 1L, 1L),
                    "mdlp", list(minobs = 1L))
  missing <- tail(summary(result), 1)
  expect_true(is.na(missing$left))
  expect_equal(missing$count, 1)
  expect_equal(missing$event_rate, 1)
})
