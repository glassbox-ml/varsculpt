test_that("categorical summaries and ordinal encodings are target-driven", {
  values <- c("b", "a", "b", "c", NA)
  y <- c(1L, 0L, 1L, 0L, 1L)
  table <- categorical_summary(values, y)
  expect_equal(table$level, c("a", "b", "c", "Missing"))
  expect_equal(table$count, c(1, 2, 1, 1))
  expect_equal(order_levels(values, y), c("a", "c", "b"))
  expect_equal(as_ordinal(values, y), c(2L, 0L, 2L, 1L, -1L))
})

test_that("categorical summaries accept continuous targets", {
  table <- categorical_summary(c("a", "a", "b"), c(10, 20, 30))
  expect_equal(table$target_mean, c(15, 30))
})
