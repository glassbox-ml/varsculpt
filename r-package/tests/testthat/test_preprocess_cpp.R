test_that("C++ preprocessing matches R radix for binary data", {
  x <- c(3, NA, 1, 2, 1)
  y <- c(1L, 0L, 0L, 1L, 1L)
  radix <- preprocess_data(x, y)
  cpp <- preprocess_data_cpp(x, y)
  expect_identical(cpp$x, radix$x)
  expect_identical(cpp$y, radix$y)
})

test_that("C++ preprocessing matches R radix for continuous targets", {
  x <- c(4, 2, NA, 1, 3)
  y <- c(40, 20, 50, 10, 30)
  radix <- preprocess_data(x, y, percentile = 50)
  cpp <- preprocess_data_cpp(x, y, percentile = 50)
  expect_identical(cpp$x, radix$x)
  expect_identical(cpp$y, radix$y)
})

test_that("C++ preprocessing accepts binary factors", {
  x <- c(3, 1, 2, 4)
  y <- factor(c("a", "b", "a", "b"))
  radix <- preprocess_data(x, y)
  cpp <- preprocess_data_cpp(x, y)
  expect_identical(cpp$x, radix$x)
  expect_identical(cpp$y, radix$y)
})

test_that("C++ preprocessing follows Python non-finite filtering", {
  cpp <- preprocess_data_cpp(c(1, Inf, 2), c(0, 1, 1))
  expect_identical(cpp$x, c(1, 2))
  expect_identical(cpp$y, c(0L, 1L))
})

test_that("MDLP wrappers can select equivalent preparation engines", {
  x <- c(3, NA, -1, 0, 2, 1, 4, -2)
  y <- c(1L, 0L, 0L, 0L, 1L, 1L, 1L, 0L)
  params <- list(minobs = 1L)

  cpp <- mdlp_full(x, y, params = params, preprocess_engine = "cpp")
  default <- mdlp_full(x, y, params = params)
  radix <- mdlp_full(x, y, params = params, preprocess_engine = "radix")
  expect_equal(default, cpp)
  expect_equal(attr(cpp, "metadata")$n_input, length(x))
  expect_equal(attr(cpp, "metadata")$n_used, sum(!is.na(x) & !is.na(y)))
  expect_equal(attr(cpp, "metadata")$n_missing_x, 1)
  expect_equal(cpp$mdlp, radix$mdlp)
  expect_equal(cpp$summary, radix$summary)
  expect_equal(
    mdlp(x, y, params = params, preprocess_engine = "cpp"),
    mdlp(x, y, params = params, preprocess_engine = "radix")
  )

  generic <- binning(
    x, y, method = "mdlp", params = params, preprocess_engine = "radix"
  )
  expect_s3_class(generic, "varsculpt_binning")
  expect_error(mdlp(x, y, preprocess_engine = "unknown"),
               "should be one of")
})

test_that("raw native route matches explicit C++ preparation exactly", {
  x <- c(3, NA, -1, 0, 2, 1, 4, -2)
  y <- c(1L, 0L, 0L, 0L, 1L, 1L, 1L, 0L)
  params <- list(minobs = 1L)
  prepared <- preprocess_data_cpp(x, y)

  expect_identical(
    mdlp(x, y, params = params),
    mdlp(prepared$x, prepared$y, sorted = TRUE, params = params)
  )
  expect_identical(
    compute_boundaries(x, y),
    compute_boundaries(prepared$x, prepared$y, sorted = TRUE)
  )
})

test_that("MDLP representative is computed by the native full route", {
  result <- mdlp_full(
    c(0, 1, 10), c(0L, 0L, 1L), params = list(minobs = 10L),
    representative = "mean"
  )
  expect_equal(result$summary$representative[[1]], 11 / 3)
})

test_that("all missing x values are summarized without entering MDLP", {
  result <- mdlp_full(c(NA, NA), c(0L, 1L))
  expect_equal(nrow(result$mdlp), 0)
  expect_equal(nrow(result$summary), 1)
  expect_equal(result$summary$count, 2)
  expect_equal(result$summary$c0, 1)
  expect_equal(result$summary$c1, 1)
  expect_equal(result$summary$event_rate, 0.5)
  expect_equal(attr(result, "metadata")$n_used, 0)
})
