# Minimal user evidence for the optional first MDLP split.
library(varsculpt)

x <- as.numeric(1:20)
y <- rep(c(0L, 1L), 10)

normal <- binning(x, y, params = list(minobs = 0L))
forced <- binning(
  x, y, params = list(minobs = 0L, force_first_split = TRUE)
)

cat("Default splits:", normal$splits, "\n")
cat("Forced splits:", forced$splits, "\n")
cat("Recorded option:", forced$metadata$force_first_split, "\n")
print(summary(forced))

stopifnot(length(normal$splits) == 0L)
stopifnot(identical(forced$splits, 1.5))
stopifnot(identical(forced$strategy$found, TRUE))
stopifnot(isTRUE(forced$metadata$force_first_split))
