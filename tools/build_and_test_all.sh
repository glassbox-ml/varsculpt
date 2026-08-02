#!/usr/bin/env bash
set -euo pipefail

# Build and validate every distributable from a clean, isolated installation.
# Run from any directory; PYTHON, R and build-tool binaries can be overridden.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PYTHON_BIN="${PYTHON:-python}"
R_BIN="${R:-R}"
RSCRIPT_BIN="${RSCRIPT:-Rscript}"

resolve_tool() {
    local name="$1"
    local beside_python
    if command -v "$name" >/dev/null 2>&1; then
        command -v "$name"
        return
    fi
    beside_python="$(dirname "$(command -v "$PYTHON_BIN")")/$name"
    if [[ -x "$beside_python" ]]; then
        printf '%s\n' "$beside_python"
        return
    fi
    echo "ERROR: no se encuentra '$name'." >&2
    return 1
}

CMAKE_BIN="${CMAKE:-$(resolve_tool cmake)}"
CTEST_BIN="${CTEST:-$(resolve_tool ctest)}"

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/varsculpt-build-all-XXXXXX")"
CPP_BUILD="$WORK_DIR/cpp-build"
WHEEL_DIR="$WORK_DIR/wheel"
PYTHON_INSTALL="$WORK_DIR/python-install"
R_LIBRARY="$WORK_DIR/r-library"
R_CHECK="$WORK_DIR/r-check"
PYTHON_DIST="$ROOT/python-package/dist"

cleanup() {
    rm -rf "$WORK_DIR"
}
trap cleanup EXIT

mkdir -p "$WHEEL_DIR" "$PYTHON_INSTALL" "$R_LIBRARY" "$R_CHECK" \
    "$PYTHON_DIST"

echo "== Paso 1/6: comprobar herramientas y dependencias =="
"$PYTHON_BIN" -c 'import build, numpy, pandas, pybind11, pytest'
"$R_BIN" --version | head -n 1
"$RSCRIPT_BIN" -e 'stopifnot(requireNamespace("testthat", quietly = TRUE))'

echo "== Paso 2/6: compilar y probar el núcleo C++ =="
"$CMAKE_BIN" -S "$ROOT" -B "$CPP_BUILD" \
    -DBUILD_PYTHON=OFF \
    -DBUILD_TESTING=ON \
    -DCMAKE_BUILD_TYPE=Release
"$CMAKE_BIN" --build "$CPP_BUILD" --parallel
"$CTEST_BIN" --test-dir "$CPP_BUILD" --output-on-failure

echo "== Paso 3/6: construir, instalar y probar el wheel Python =="
# Makefiles avoids requiring Ninja solely because of a backend default.
CMAKE_GENERATOR="${CMAKE_GENERATOR:-Unix Makefiles}" \
    "$PYTHON_BIN" -m build --sdist --wheel --no-isolation \
    --outdir "$WHEEL_DIR" "$ROOT"
WHEEL_FILE="$(find "$WHEEL_DIR" -maxdepth 1 -type f -name 'varsculpt-*.whl' -print -quit)"
SDIST_FILE="$(find "$WHEEL_DIR" -maxdepth 1 -type f -name 'varsculpt-*.tar.gz' -print -quit)"
if [[ -z "$WHEEL_FILE" ]]; then
    echo "ERROR: no se ha generado el wheel de varsculpt." >&2
    exit 1
fi
if [[ -z "$SDIST_FILE" ]]; then
    echo "ERROR: no se ha generado el sdist de varsculpt." >&2
    exit 1
fi
"$PYTHON_BIN" "$ROOT/tools/validate_python_dist.py" \
    --sdist "$SDIST_FILE" --wheel "$WHEEL_FILE"
"$PYTHON_BIN" -m pip install --quiet --no-deps \
    --target "$PYTHON_INSTALL" "$WHEEL_FILE"
(
    cd "$WORK_DIR"
    PYTHONPATH="$PYTHON_INSTALL" "$PYTHON_BIN" -m pytest -q \
        "$ROOT/python-package/tests"
    PYTHONPATH="$PYTHON_INSTALL" "$PYTHON_BIN" \
        "$ROOT/examples/python/demo_binning.py" >/dev/null
)

echo "== Paso 4/6: construir el paquete fuente de R =="
bash "$ROOT/tools/make_cran_tar_v3.sh"
R_TARBALL="$(find "$ROOT/dist" -maxdepth 1 -type f -name 'varsculpt_*.tar.gz' \
    -printf '%T@ %p\n' | sort -nr | head -n 1 | cut -d' ' -f2-)"
if [[ -z "$R_TARBALL" ]]; then
    echo "ERROR: no se ha generado el paquete fuente de R." >&2
    exit 1
fi

echo "== Paso 5/6: instalar, probar y comprobar el paquete R =="
"$R_BIN" CMD INSTALL --install-tests -l "$R_LIBRARY" "$R_TARBALL"
R_LIBS="$R_LIBRARY" "$RSCRIPT_BIN" -e 'testthat::test_package("varsculpt")'
(
    cd "$WORK_DIR"
    R_LIBS="$R_LIBRARY" "$RSCRIPT_BIN" \
        "$ROOT/examples/r/demo_binning.R" >/dev/null
)
(
    cd "$R_CHECK"
    R_LIBS="$R_LIBRARY" "$R_BIN" CMD check --no-manual "$R_TARBALL"
)

echo "== Paso 6/6: validar igualdad numérica entre Python y R =="
PYTHONPATH="$PYTHON_INSTALL" R_LIBS="$R_LIBRARY" RSCRIPT="$RSCRIPT_BIN" \
    "$PYTHON_BIN" "$ROOT/tools/validate_binning_cross_language.py"

# Conservar los distribuibles; las instalaciones y checks se borran al salir.
cp "$WHEEL_FILE" "$PYTHON_DIST/"
cp "$SDIST_FILE" "$PYTHON_DIST/"
SAVED_WHEEL="$PYTHON_DIST/$(basename "$WHEEL_FILE")"
SAVED_SDIST="$PYTHON_DIST/$(basename "$SDIST_FILE")"

echo
echo "✔ Construcción y validación completas"
echo "  Wheel conservado: $SAVED_WHEEL"
echo "  Sdist conservado: $SAVED_SDIST"
echo "  Paquete R conservado: $R_TARBALL"
