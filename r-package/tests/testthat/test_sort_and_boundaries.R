test_that("compute_boundaries devuelve al menos primera y ultima fila", {
  b <- compute_boundaries(c(5, 1, 3, 2, 4, 6), c(1, 0, 0, 0, 1, 1))
  expect_s3_class(b, "data.frame")
  expect_true(nrow(b) >= 2)
  # primer y ultimo corte
  expect_equal(b$pto_corte[1], 1)
  expect_equal(b$pto_corte[nrow(b)], 6)
})

test_that("compute_boundaries matches a known cumulative-count example", {
  res <- compute_boundaries(
    c(5, 1, 3, 2, 4, 6),
    c(1L, 0L, 0L, 0L, 1L, 1L),
    sorted = FALSE
  )

  expect_equal(res$pto_corte, c(1, 3.5, 6), tolerance = 1e-12)
  expect_equal(res$c0, c(0, 3, 3))
  expect_equal(res$c1, c(0, 0, 3))
})
