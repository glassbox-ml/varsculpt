#!/usr/bin/env bash
set -euo pipefail

# 1. Paths básicos
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PKG_SRC="$REPO_ROOT/r-package"
TMP_DIR="$REPO_ROOT/_cran_staging"
DIST_DIR="$REPO_ROOT/dist"

# Crear carpeta dist si no existe
mkdir -p "$DIST_DIR"

# Limpiar staging temporal
rm -rf "$TMP_DIR"
mkdir -p "$TMP_DIR"

echo "== Copiando paquete R al staging =="
cp -r "$PKG_SRC" "$TMP_DIR/varsculpt"

# Ship the canonical Apache 2.0 terms and attribution with the R package.
mkdir -p "$TMP_DIR/varsculpt/inst"
cp "$REPO_ROOT/LICENSE" "$TMP_DIR/varsculpt/inst/LICENSE"
cp "$REPO_ROOT/NOTICE" "$TMP_DIR/varsculpt/inst/NOTICE"

# 2. Copiar el core dentro del src del paquete
echo "== Copiando core C++ dentro del paquete staging =="
mkdir -p "$TMP_DIR/varsculpt/src/src"
mkdir -p "$TMP_DIR/varsculpt/src/include"

cp -r "$REPO_ROOT/src/"*     "$TMP_DIR/varsculpt/src/src/"
cp -r "$REPO_ROOT/include/"* "$TMP_DIR/varsculpt/src/include/"

# Never ship compiler artefacts left by an in-repository R build.
find "$TMP_DIR/varsculpt/src/src" -type f \( -name '*.o' -o -name '*.so' \) -delete

# 3. Ajustar PKGROOT en Makevars
MAKEVARS="$TMP_DIR/varsculpt/src/Makevars"
sed -i 's|^PKGROOT *=.*|PKGROOT = .|' "$MAKEVARS"

echo "== PKGROOT actualizado a '.' en Makevars =="

# 4. Regenerar Rd con roxygen2 si está disponible
#    Esto permite usar el mismo script localmente para actualizar docs,
#    pero evita que falle en CI cuando roxygen2 no está instalado.
echo "== Regenerando documentación con roxygen2 =="
if Rscript -e 'options(repos = c(CRAN = "https://cloud.r-project.org")); if (!requireNamespace("roxygen2", quietly = TRUE)) quit(status = 1)' >/dev/null 2>&1; then
  Rscript -e "roxygen2::roxygenise('$TMP_DIR/varsculpt')"
else
  echo "== roxygen2 no disponible: omitiendo regeneración de Rd/NAMESPACE =="
fi

# roxygen2 may compile the staged package while loading it; clean those objects
# again immediately before R CMD build.
find "$TMP_DIR/varsculpt/src/src" -type f \( -name '*.o' -o -name '*.so' \) -delete

# 5. Construir tar.gz
echo "== Construyendo tar.gz =="
cd "$TMP_DIR/varsculpt"
R CMD build .

# Encontrar tar.gz creado
TAR_FILE=$(ls -1 "$TMP_DIR/varsculpt"/varsculpt_*.tar.gz | head -n1)

echo "== Moviendo tar.gz a dist/ =="
find "$DIST_DIR" -maxdepth 1 -type f -name 'varsculpt_*.tar.gz' -delete
mv "$TAR_FILE" "$DIST_DIR/"

# 6. Limpieza del staging
rm -rf "$TMP_DIR"

echo
echo "✔ Tar.gz creado:"
ls -1 "$DIST_DIR"/varsculpt_*.tar.gz
echo
echo "✔ Carpeta temporal eliminada"
echo "== FIN =="
