#' Prepara datos (filtra NA y valida clases)
#'
#' Elimina observaciones con NA en `x` o `y`, fuerza la clase a 0/1
#' (acepta factor binario), ordena por `x` (desempate por `y`) y devuelve
#' los vectores listos para usar.
#'
#' @param x Vector numérico.
#' @param y Vector 0/1, factor binario o numérico continuo.
#' @param value Umbral opcional para binarizar `y` si no es 0/1.
#' @param percentile Percentil de `y` usado como umbral si `value` es `NULL`.
#' 
#' @return list con componentes `x` y `y`, filtrados y validados.
#' @examples
#' preprocess_data(c(3, NA, 1, 2), c(1, 0, 0, 1))
#' @importFrom stats complete.cases
#' @export
preprocess_data <- function(x, y, value = NULL, percentile = 50) {
  x <- as.numeric(x)
  ok <- complete.cases(x, y)
  x <- x[ok]
  y <- y[ok]

  if (is.factor(y)) {
    if (nlevels(y) != 2) stop("la clase factor debe tener 2 niveles")
    y <- as.integer(y) - 1L
  } else {
    y_num <- as.numeric(y)
    if (!all(y_num %in% c(0, 1))) {
      if (is.null(value)) {
        value <- stats::quantile(y_num, percentile / 100, na.rm = TRUE)
      }
      y_num <- ifelse(y_num <= value, 0L, 1L)
    }
    y <- as.integer(y_num)
  }

  if (!all(y %in% c(0L, 1L))) {
    stop("`y` debe quedar en 0/1 tras el preprocesado")
  }

  ord <- order(x, y, method = "radix")
  list(x = x[ord], y = y[ord])
}

#' Prepare data using the shared C++ implementation
#'
#' Alternative to [preprocess_data()] backed by the implementation shared with
#' Python. It filters non-finite
#' pairs, binarizes the target when needed, and stably sorts by `x` and `y`.
#' This is the default preparation engine used by the R MDLP wrappers.
#'
#' @inheritParams preprocess_data
#' @return A list with numeric `x` and integer `y`, filtered, binarized and
#'   ordered.
#' @examples
#' preprocess_data_cpp(c(3, NA, 1, 2), c(1, 0, 0, 1))
#' @export
preprocess_data_cpp <- function(x, y, value = NULL, percentile = 50) {
  x <- as.numeric(x)
  if (is.factor(y)) {
    if (nlevels(y) != 2L) stop("la clase factor debe tener 2 niveles")
    y <- as.numeric(as.integer(y) - 1L)
  } else {
    y <- as.numeric(y)
  }
  if (length(x) != length(y)) stop("x e y deben tener la misma longitud")
  if (!is.null(value)) value <- as.numeric(value)[1]
  .Call(
    "varsculpt_preprocess_data_cpp", x, y, value, as.numeric(percentile)[1],
    PACKAGE = "varsculpt"
  )
}

# Internal dispatcher kept in R so selecting the preparation implementation
# never changes the validated MDLP C++ algorithm.
.preprocess_mdlp_data <- function(x, y, value, percentile,
                                  preprocess_engine) {
  preprocess_engine <- match.arg(preprocess_engine, c("cpp", "radix"))
  if (preprocess_engine == "cpp") {
    preprocess_data_cpp(x, y, value = value, percentile = percentile)
  } else {
    preprocess_data(x, y, value = value, percentile = percentile)
  }
}

# Convert language-specific target containers without performing any numerical
# preparation; filtering, binarization and ordering remain in the C++ core.
.mdlp_native_target <- function(y) {
  if (is.factor(y)) {
    if (nlevels(y) != 2L) stop("la clase factor debe tener 2 niveles")
    return(as.numeric(as.integer(y) - 1L))
  }
  as.numeric(y)
}
