# Compare complete R mdlp_full() calls using the shared C++ preparation and
# the retained R radix preparation. This is intentionally separate from
# benchmark_preprocess_r_vs_cpp.R: here preparation, MDLP and summary are timed.
#
# Run after installing varsculpt:
#   Rscript benchmarks/r/mdlp_full_radix_vs_cpp.R
# Optional environment variables:
#   VARSCULPT_MDLP_BENCH_SIZES=100,1000,10000,100000,1000000
#   VARSCULPT_MDLP_BENCH_REPEATS=5
#   VARSCULPT_MDLP_BENCH_LARGE_REPEATS=3
#   VARSCULPT_MDLP_BENCH_VERIFY_MAX=1000000
#   VARSCULPT_MDLP_BENCH_TARGET_ROWS=100000
#   VARSCULPT_MDLP_BENCH_MAX_BATCH=1000
#   VARSCULPT_MDLP_BENCH_TARGETS=binary,continuous
#   VARSCULPT_MDLP_BENCH_ENGINES=radix,cpp
#   VARSCULPT_MDLP_BENCH_WARMUP=1
#   VARSCULPT_MDLP_BENCH_MISSING_STEP=0
#   VARSCULPT_MDLP_BENCH_OUTPUT_DIR=benchmark-results

suppressPackageStartupMessages(library(varsculpt))

read_integer <- function(name, default) {
  value <- suppressWarnings(as.integer(Sys.getenv(name, unset = default)))
  if (is.na(value) || value < 0L) stop(name, " debe ser un entero no negativo")
  value
}

parse_values <- function(name, default, allowed = NULL) {
  values <- trimws(strsplit(Sys.getenv(name, unset = default), ",", fixed = TRUE)[[1]])
  if (!length(values) || any(!nzchar(values))) stop(name, " no puede estar vacío")
  if (!is.null(allowed) && any(!values %in% allowed)) {
    stop(name, " contiene valores no reconocidos")
  }
  values
}

sizes <- sort(unique(as.integer(parse_values(
  "VARSCULPT_MDLP_BENCH_SIZES", "10000,100000,1000000,10000000,50000000"
))))
if (anyNA(sizes) || any(sizes <= 0L)) stop("Los tamaños deben ser positivos")
targets <- parse_values(
  "VARSCULPT_MDLP_BENCH_TARGETS", "binary,continuous", c("binary", "continuous")
)
engines <- parse_values(
  "VARSCULPT_MDLP_BENCH_ENGINES", "radix,cpp", c("radix", "cpp")
)
repeats <- read_integer("VARSCULPT_MDLP_BENCH_REPEATS", 5L)
large_repeats <- read_integer("VARSCULPT_MDLP_BENCH_LARGE_REPEATS", 3L)
verify_max <- read_integer("VARSCULPT_MDLP_BENCH_VERIFY_MAX", 1000000L)
target_rows <- read_integer("VARSCULPT_MDLP_BENCH_TARGET_ROWS", 100000L)
max_batch <- read_integer("VARSCULPT_MDLP_BENCH_MAX_BATCH", 1000L)
missing_step <- read_integer("VARSCULPT_MDLP_BENCH_MISSING_STEP", 0L)
warmup <- read_integer("VARSCULPT_MDLP_BENCH_WARMUP", 1L)
if (repeats < 1L || large_repeats < 1L || target_rows < 1L ||
    max_batch < 1L || !warmup %in% c(0L, 1L)) {
  stop("Repeticiones positivas y VARSCULPT_MDLP_BENCH_WARMUP igual a 0 o 1")
}

output_dir <- Sys.getenv("VARSCULPT_MDLP_BENCH_OUTPUT_DIR", unset = "benchmark-results")
dir.create(output_dir, recursive = TRUE, showWarnings = FALSE)
csv_path <- file.path(output_dir, "mdlp_full_preprocess_engines.csv")
md_path <- file.path(output_dir, "mdlp_full_preprocess_engines.md")

# A logistic slope of 0.65 gives a useful but deliberately moderate binary
# relationship (typically cor(x, y) around 0.30). The continuous target has
# similar signal strength before MDLP binarizes it at its median.
make_data <- function(n, target_type) {
  set.seed(104729L + n + if (target_type == "continuous") 1L else 0L)
  x <- stats::rnorm(n)
  if (target_type == "binary") {
    y <- stats::rbinom(n, 1L, stats::plogis(0.65 * x))
  } else {
    y <- 0.45 * x + stats::rnorm(n)
  }
  if (missing_step > 0L) {
    x[seq.int(missing_step, n, by = missing_step)] <- NA_real_
  }
  list(x = x, y = y)
}

fit <- function(x, y, engine, params) {
  mdlp_full(
    x, y, sorted = FALSE, params = params, preprocess_engine = engine
  )
}

measure <- function(x, y, engine, params, sample_count, batch) {
  samples <- numeric(sample_count)
  for (i in seq_len(sample_count)) {
    gc(FALSE)
    started <- proc.time()[["elapsed"]]
    for (iteration in seq_len(batch)) {
      result <- fit(x, y, engine, params)
      rm(result)
    }
    samples[[i]] <- (proc.time()[["elapsed"]] - started) / batch
  }
  median(samples)
}

params <- list(minobs = 20L)
rows <- list()
cat("Benchmark completo de mdlp_full(): preparación + MDLP + resumen\n")
cat("Relación moderada; generación, validación y warmup fuera del cronómetro\n\n")
cat("| target | n | cor(x,y) | R radix ms | C++ ms | C++ / R | calls/sample | reps |\n")
cat("|:-------|--:|---------:|-----------:|-------:|--------:|-------------:|-----:|\n")

for (n in sizes) {
  for (target_type in targets) {
    data <- make_data(n, target_type)
    x <- data$x
    y <- data$y
    rm(data)
    correlation <- suppressWarnings(stats::cor(x, y, use = "complete.obs"))

    if (n <= verify_max) {
      radix_result <- fit(x, y, "radix", params)
      cpp_result <- fit(x, y, "cpp", params)
      stopifnot(
        isTRUE(all.equal(radix_result$mdlp, cpp_result$mdlp,
                         tolerance = 0, check.attributes = TRUE)),
        isTRUE(all.equal(radix_result$summary, cpp_result$summary,
                         tolerance = 0, check.attributes = TRUE))
      )
      rm(radix_result, cpp_result)
    }

    sample_count <- if (n > verify_max) large_repeats else repeats
    batch <- max(1L, min(max_batch, target_rows %/% n))
    timings <- c(radix = NA_real_, cpp = NA_real_)
    for (engine in engines) {
      if (warmup == 1L) invisible(fit(x, y, engine, params))
      timings[[engine]] <- measure(x, y, engine, params, sample_count, batch)
    }
    ratio <- if (is.finite(timings[["radix"]]) && timings[["radix"]] > 0 &&
                 is.finite(timings[["cpp"]])) {
      timings[["cpp"]] / timings[["radix"]]
    } else NA_real_
    cat(sprintf(
      "| %s | %s | %.3f | %.3f | %.3f | %.3f | %d | %d |\n",
      target_type, format(n, big.mark = ",", scientific = FALSE), correlation,
      timings[["radix"]] * 1000, timings[["cpp"]] * 1000, ratio, batch,
      sample_count
    ))
    rows[[length(rows) + 1L]] <- data.frame(
      target = target_type, n = n, correlation = correlation,
      radix_seconds = timings[["radix"]], cpp_seconds = timings[["cpp"]],
      cpp_over_radix = ratio, repetitions = sample_count, warmup = warmup,
      calls_per_sample = batch, missing_step = missing_step
    )
    rm(x, y)
    gc(FALSE)
  }
}

results <- do.call(rbind, rows)
utils::write.csv(results, csv_path, row.names = FALSE, quote = FALSE)
lines <- c(
  "# Benchmark de `mdlp_full()`: preparación radix frente a C++",
  "",
  paste("Fecha:", format(Sys.time(), "%Y-%m-%d %H:%M:%S %Z")),
  paste("R:", R.version.string),
  "",
  "Se mide la llamada completa: preparación, algoritmo MDLP y resumen.",
  "Los datos tienen una relación moderada; generación, validación y",
  "calentamiento quedan fuera del cronómetro.",
  "",
  "| target | n | cor(x,y) | R radix ms | C++ ms | C++ / R | calls/sample | reps |",
  "|:-------|--:|---------:|-----------:|-------:|--------:|-------------:|-----:|"
)
for (i in seq_len(nrow(results))) {
  row <- results[i, ]
  lines <- c(lines, sprintf(
    "| %s | %s | %.3f | %.3f | %.3f | %.3f | %d | %d |",
    row$target, format(row$n, big.mark = ",", scientific = FALSE),
    row$correlation, row$radix_seconds * 1000, row$cpp_seconds * 1000,
    row$cpp_over_radix, row$calls_per_sample, row$repetitions
  ))
}
writeLines(lines, md_path)
cat("\nResultados guardados en:\n", csv_path, "\n", md_path, "\n", sep = "")
