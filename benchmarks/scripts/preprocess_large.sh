#!/usr/bin/env bash
set -euo pipefail

# Extreme preprocessing benchmark. Each engine/target/size runs in a fresh R
# process so all memory is returned to the OS before the next measurement.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
RSCRIPT_BIN="${RSCRIPT:-Rscript}"
IFS=',' read -r -a SIZES <<< \
    "${VARSCULPT_BENCH_LARGE_SIZES:-2000000,5000000,10000000,100000000}"
TARGETS=(binary continuous)
ENGINES=(radix cpp)
OUTPUT_DIR="${VARSCULPT_BENCH_OUTPUT_DIR:-$ROOT/benchmark-results}"
CSV_FILE="$OUTPUT_DIR/preprocess_large.csv"
MD_FILE="$OUTPUT_DIR/preprocess_large.md"

mkdir -p "$OUTPUT_DIR"
rm -f "$CSV_FILE" "$MD_FILE"

echo "Benchmark extremo; puede requerir más de 10 GiB de RAM en 100 millones."
echo "Cada bloque imprime una única columna de motor; compara las filas del mismo tamaño/target."

for size in "${SIZES[@]}"; do
    if [[ "$size" -ge 100000000 ]]; then
        repeats=1
        warmup=0
    else
        repeats=3
        warmup=1
    fi
    for target in "${TARGETS[@]}"; do
        for engine in "${ENGINES[@]}"; do
            echo
            echo "== n=$size target=$target engine=$engine =="
            VARSCULPT_BENCH_SIZES="$size" \
            VARSCULPT_BENCH_TARGETS="$target" \
            VARSCULPT_BENCH_ENGINES="$engine" \
            VARSCULPT_BENCH_LARGE_REPEATS="$repeats" \
            VARSCULPT_BENCH_WARMUP="$warmup" \
            VARSCULPT_BENCH_CSV="$CSV_FILE" \
                "$RSCRIPT_BIN" "$ROOT/benchmarks/r/preprocess_radix_vs_cpp.R"
        done
    done
done

VARSCULPT_RESULT_CSV="$CSV_FILE" VARSCULPT_RESULT_MD="$MD_FILE" \
    "$RSCRIPT_BIN" -e '
csv_path <- Sys.getenv("VARSCULPT_RESULT_CSV")
md_path <- Sys.getenv("VARSCULPT_RESULT_MD")
results <- read.csv(csv_path, stringsAsFactors=FALSE)
key <- paste(results$target, results$n)
targets <- unique(results[c("target", "n")])
lines <- c(
  "# Benchmark de preparación: R radix frente a C++",
  "",
  paste("Fecha:", format(Sys.time(), "%Y-%m-%d %H:%M:%S %Z")),
  paste("R:", R.version.string),
  paste("Plataforma:", R.version$platform),
  "",
  "Cada motor se ejecutó en un proceso independiente. En 100 millones se",
  "desactivó el calentamiento y se realizó una medición para limitar memoria.",
  "",
  "| target | n | R radix ms | C++ ms | C++ / R | repeticiones | warmup |",
  "|:-------|--:|-----------:|-------:|--------:|-------------:|-------:|"
)
for (i in seq_len(nrow(targets))) {
  target <- targets$target[[i]]
  n <- targets$n[[i]]
  selected <- results[key == paste(target, n), , drop=FALSE]
  radix <- selected$radix_seconds[is.finite(selected$radix_seconds)]
  cpp <- selected$cpp_seconds[is.finite(selected$cpp_seconds)]
  radix <- if (length(radix)) radix[[1]] else NA_real_
  cpp <- if (length(cpp)) cpp[[1]] else NA_real_
  ratio <- if (is.finite(radix) && radix > 0 && is.finite(cpp)) cpp / radix else NA_real_
  repetitions <- max(selected$repetitions)
  warmup <- max(selected$warmup)
  lines <- c(lines, sprintf(
    "| %s | %s | %.3f | %.3f | %.3f | %d | %d |",
    target, format(n, big.mark=",", scientific=FALSE),
    radix * 1000, cpp * 1000, ratio, repetitions, warmup
  ))
}
writeLines(lines, md_path)
'

echo
echo "✔ Resultados guardados:"
echo "  CSV: $CSV_FILE"
echo "  Markdown: $MD_FILE"
