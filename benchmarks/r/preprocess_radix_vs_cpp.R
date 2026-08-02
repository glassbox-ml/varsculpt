# Compare the current R radix preprocessing with the shared C++ alternative.
#
# Run after installing varsculpt:
#   Rscript benchmarks/r/preprocess_radix_vs_cpp.R
# Optional environment variables:
#   VARSCULPT_BENCH_SIZES=10,1000,1000000
#   VARSCULPT_BENCH_REPEATS=7
#   VARSCULPT_BENCH_MISSING_STEP=100
#   VARSCULPT_BENCH_LARGE_REPEATS=3
#   VARSCULPT_BENCH_VERIFY_MAX=1000000
#   VARSCULPT_BENCH_TARGETS=binary,continuous
#   VARSCULPT_BENCH_ENGINES=radix,cpp
#   VARSCULPT_BENCH_WARMUP=1
#   VARSCULPT_BENCH_CSV=/path/to/results.csv

suppressPackageStartupMessages(library(varsculpt))

read_integer <- function(name, default) {
  value <- Sys.getenv(name, unset = as.character(default))
  parsed <- suppressWarnings(as.integer(value))
  if (is.na(parsed) || parsed < 0L) stop(name, " debe ser un entero no negativo")
  parsed
}

size_text <- Sys.getenv(
  "VARSCULPT_BENCH_SIZES", unset = "10,100,1000,10000,100000,1000000"
)
sizes <- sort(unique(as.integer(strsplit(size_text, ",", fixed = TRUE)[[1]])))
if (!length(sizes) || anyNA(sizes) || any(sizes <= 0L))
  stop("VARSCULPT_BENCH_SIZES contiene tamaños no válidos")
targets <- strsplit(
  Sys.getenv("VARSCULPT_BENCH_TARGETS", unset = "binary,continuous"), ",", fixed = TRUE
)[[1]]
if (!length(targets) || any(!targets %in% c("binary", "continuous")))
  stop("VARSCULPT_BENCH_TARGETS debe contener binary y/o continuous")
engines <- strsplit(
  Sys.getenv("VARSCULPT_BENCH_ENGINES", unset = "radix,cpp"), ",", fixed = TRUE
)[[1]]
if (!length(engines) || any(!engines %in% c("radix", "cpp")))
  stop("VARSCULPT_BENCH_ENGINES debe contener radix y/o cpp")
repeats <- read_integer("VARSCULPT_BENCH_REPEATS", 5L)
large_repeats <- read_integer("VARSCULPT_BENCH_LARGE_REPEATS", 3L)
verify_max <- read_integer("VARSCULPT_BENCH_VERIFY_MAX", 1000000L)
target_rows <- read_integer("VARSCULPT_BENCH_TARGET_ROWS", 100000L)
max_batch <- read_integer("VARSCULPT_BENCH_MAX_BATCH", 1000L)
missing_step <- read_integer("VARSCULPT_BENCH_MISSING_STEP", 0L)
warmup <- read_integer("VARSCULPT_BENCH_WARMUP", 1L)
csv_path <- Sys.getenv("VARSCULPT_BENCH_CSV", unset = "")
if (!warmup %in% c(0L, 1L)) stop("VARSCULPT_BENCH_WARMUP debe ser 0 o 1")
if (repeats < 1L || large_repeats < 1L || target_rows < 1L || max_batch < 1L)
  stop("repeticiones y tamaños de lote deben ser positivos")

measure <- function(fun, x, y, batch, sample_count) {
  samples <- numeric(sample_count)
  for (sample_index in seq_len(sample_count)) {
    gc(FALSE)
    started <- proc.time()[["elapsed"]]
    for (iteration in seq_len(batch)) {
      result <- fun(x, y)
      rm(result)
    }
    samples[[sample_index]] <- (proc.time()[["elapsed"]] - started) / batch
  }
  median(samples)
}

make_data <- function(n, target_type) {
  index <- as.numeric(seq_len(n))
  x <- sin(index * 0.013) + cos(index * 0.0017) + (index %% 97) / 97
  y <- if (target_type == "binary") {
    as.integer(x + 0.35 * sin(index * 0.071) > 0)
  } else {
    2.5 * x + sin(index * 0.037)
  }
  rm(index)
  if (missing_step > 0L)
    x[seq.int(missing_step, length(x), by = missing_step)] <- NA_real_
  list(x = x, y = y)
}

cat("Benchmark de preparación: R radix frente a C++ compartido\n")
cat("Generación y comprobación de igualdad fuera del cronómetro\n")
cat(if (warmup == 1L) "Calentamiento fuera del cronómetro\n" else
    "Calentamiento desactivado\n")
if (missing_step > 0L) cat("Un NA en x cada", missing_step, "observaciones\n")
cat("\n| target | n | R radix ms | C++ ms | C++ / R | calls/sample |\n")
cat("|:-------|--:|-----------:|-------:|--------:|-------------:|\n")

for (n in sizes) {
  for (target_type in targets) {
    data <- make_data(n, target_type)
    x <- data$x
    y <- data$y
    rm(data)
    if (n <= verify_max) {
      radix <- preprocess_data(x, y)
      cpp <- preprocess_data_cpp(x, y)
      stopifnot(identical(radix$x, cpp$x), identical(radix$y, cpp$y))
      rm(radix, cpp)
    }
    batch <- max(1L, min(max_batch, target_rows %/% n))
    sample_count <- if (n > verify_max) large_repeats else repeats
    radix_seconds <- NA_real_
    cpp_seconds <- NA_real_
    if ("radix" %in% engines) {
      if (warmup == 1L) invisible(preprocess_data(x, y))
      radix_seconds <- measure(preprocess_data, x, y, batch, sample_count)
      gc(FALSE)
    }
    if ("cpp" %in% engines) {
      if (warmup == 1L) invisible(preprocess_data_cpp(x, y))
      cpp_seconds <- measure(preprocess_data_cpp, x, y, batch, sample_count)
      gc(FALSE)
    }
    ratio <- if (is.finite(radix_seconds) && radix_seconds > 0 &&
                 is.finite(cpp_seconds)) cpp_seconds / radix_seconds else NA_real_
    cat(sprintf(
      "| %s | %s | %.6f | %.6f | %.3f | %d |\n",
      target_type, format(n, big.mark = ",", scientific = FALSE),
      radix_seconds * 1000, cpp_seconds * 1000, ratio, batch
    ))
    if (nzchar(csv_path)) {
      append_result <- file.exists(csv_path)
      row <- data.frame(
        target = target_type,
        n = n,
        radix_seconds = radix_seconds,
        cpp_seconds = cpp_seconds,
        cpp_over_radix = ratio,
        calls_per_sample = batch,
        repetitions = sample_count,
        warmup = warmup,
        missing_step = missing_step
      )
      write.table(
        row, file = csv_path, sep = ",", row.names = FALSE,
        col.names = !append_result, append = append_result,
        quote = FALSE
      )
    }
    rm(x, y)
    gc(FALSE)
  }
}
