test_that("evaluate_segment returns a valid split for known boundaries", {
  x <- c(1, 1, 2, 2, 3, 3, 4, 4)
  y <- c(0L, 0L, 0L, 1L, 1L, 1L, 1L, 1L)
  boundaries <- compute_boundaries(x, y, sorted = TRUE)
  B <- list(
    pto_corte = boundaries$pto_corte,
    c0 = boundaries$c0,
    c1 = boundaries$c1
  )

  params <- list(
    minobs = 0L,
    monotonicity = 0L,
    mono_dir = 0L,
    alpha_pos = 1,
    beta_struct = 1
  )

  result <- evaluate_segment(
    B = B,
    L = 0L,
    R = length(B$pto_corte) - 1L,
    params = params
  )

  expect_true(is.logical(result$found) || is.numeric(result$found))
  expect_true(is.finite(result$gain))
  expect_true(is.finite(result$cost))
  expect_gte(result$gain, 0)
  expect_gte(result$cost, 0)
  if (isTRUE(result$found)) {
    expect_true(result$pto %in% B$pto_corte)
    expect_gt(result$gain, result$cost)
  }
})
