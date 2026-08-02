# Compare the former two-call C++ workflow with the unified native MDLP route.
# Both paths use the same preprocessing and unchanged MDLP algorithm; the
# benchmark isolates language-boundary/materialization overhead.
#
# Run after installing varsculpt:
#   Rscript benchmarks/r/mdlp_native_pipeline.R
# Environment:
#   VARSCULPT_NATIVE_BENCH_SIZES=100000,1000000,10000000
#   VARSCULPT_NATIVE_BENCH_REPEATS=5
#   VARSCULPT_NATIVE_BENCH_OUTPUT_DIR=benchmark-results

suppressPackageStartupMessages(library(varsculpt))

sizes <- as.integer(strsplit(Sys.getenv(
  "VARSCULPT_NATIVE_BENCH_SIZES", unset = "100000,1000000,10000000"
), ",", fixed = TRUE)[[1]])
if (!length(sizes) || anyNA(sizes) || any(sizes <= 0L)) {
  stop("VARSCULPT_NATIVE_BENCH_SIZES contiene tamaños no válidos")
}
repeats <- as.integer(Sys.getenv("VARSCULPT_NATIVE_BENCH_REPEATS", unset = "5"))
if (is.na(repeats) || repeats < 1L) stop("Las repeticiones deben ser positivas")
output_dir <- Sys.getenv("VARSCULPT_NATIVE_BENCH_OUTPUT_DIR", unset = "benchmark-results")
dir.create(output_dir, recursive = TRUE, showWarnings = FALSE)
csv_path <- file.path(output_dir, "mdlp_native_pipeline.csv")
md_path <- file.path(output_dir, "mdlp_native_pipeline.md")
params <- list(minobs = 20L)

legacy_fit <- function(x, y) {
  prepared <- preprocess_data_cpp(x, y)
  mdlp_full(prepared$x, prepared$y, sorted = TRUE, params = params)
}

native_fit <- function(x, y) {
  mdlp_full(x, y, sorted = FALSE, params = params, preprocess_engine = "cpp")
}

measure <- function(fun, x, y, sample_count) {
  samples <- numeric(sample_count)
  invisible(fun(x, y))
  for (i in seq_len(sample_count)) {
    gc(FALSE)
    started <- proc.time()[["elapsed"]]
    result <- fun(x, y)
    samples[[i]] <- proc.time()[["elapsed"]] - started
    rm(result)
  }
  stats::median(samples)
}

rows <- list()
cat("Ruta MDLP antigua de dos llamadas frente a pipeline nativo único\n")
cat("| n | cor(x,y) | dos llamadas ms | nativa ms | nativa / anterior | cortes |\n")
cat("|--:|---------:|-----------------:|----------:|------------------:|-------:|\n")
for (n in sizes) {
  set.seed(49979687L + n)
  x <- stats::rnorm(n)
  y <- stats::rbinom(n, 1L, stats::plogis(0.65 * x))
  old_result <- legacy_fit(x, y)
  new_result <- native_fit(x, y)
  stopifnot(
    isTRUE(all.equal(old_result$mdlp, new_result$mdlp,
                     tolerance = 0, check.attributes = TRUE)),
    isTRUE(all.equal(old_result$summary, new_result$summary,
                     tolerance = 0, check.attributes = TRUE))
  )
  sample_count <- if (n >= 10000000L) min(repeats, 2L) else repeats
  old_seconds <- measure(legacy_fit, x, y, sample_count)
  new_seconds <- measure(native_fit, x, y, sample_count)
  ratio <- new_seconds / old_seconds
  cuts <- sum(new_result$mdlp$found)
  correlation <- stats::cor(x, y)
  cat(sprintf("| %s | %.3f | %.3f | %.3f | %.3f | %d |\n",
              format(n, big.mark = ",", scientific = FALSE), correlation,
              old_seconds * 1000, new_seconds * 1000, ratio, cuts))
  rows[[length(rows) + 1L]] <- data.frame(
    n = n, correlation = correlation, legacy_seconds = old_seconds,
    native_seconds = new_seconds, native_over_legacy = ratio,
    repetitions = sample_count, cuts = cuts
  )
  rm(x, y, old_result, new_result)
  gc(FALSE)
}

results <- do.call(rbind, rows)
utils::write.csv(results, csv_path, row.names = FALSE, quote = FALSE)
lines <- c(
  "# Pipeline MDLP nativo único",
  "",
  paste("Fecha:", format(Sys.time(), "%Y-%m-%d %H:%M:%S %Z")),
  paste("R:", R.version.string),
  "",
  "La ruta anterior materializa los datos preparados en R y vuelve a entrar",
  "en C++. La ruta nueva mantiene esos vectores dentro del core. Antes de",
  "medir se exige igualdad exacta de estrategia y resumen.",
  "",
  "| n | cor(x,y) | dos llamadas ms | nativa ms | nativa / anterior | cortes |",
  "|--:|---------:|-----------------:|----------:|------------------:|-------:|"
)
for (i in seq_len(nrow(results))) {
  row <- results[i, ]
  lines <- c(lines, sprintf(
    "| %s | %.3f | %.3f | %.3f | %.3f | %d |",
    format(row$n, big.mark = ",", scientific = FALSE), row$correlation,
    row$legacy_seconds * 1000, row$native_seconds * 1000,
    row$native_over_legacy, row$cuts
  ))
}
writeLines(lines, md_path)
cat("\nResultados guardados en:\n", csv_path, "\n", md_path, "\n", sep = "")
