##' Calcula los puntos boundary con conteos acumulados
##'
##' Con `sorted=FALSE`, prepara y calcula los boundaries dentro de una única
##' llamada C++, sin devolver los vectores preparados a R. Con `sorted=TRUE`,
##' utiliza directamente una vista de los vectores suministrados.
##'
##' @param x Vector numérico.
##' @param y Vector 0/1, misma longitud que `x`.
##' @param sorted Si `TRUE`, asume que `x`/`y` ya vienen limpiados, binarizados
##'   y ordenados; en ese caso no se llama a `preprocess_data`.
##' @return data.frame con columnas `pto_corte`, `c0`, `c1`.
##' @examples
##' compute_boundaries(c(5,1,3,2,4,6), c(1,0,0,0,1,1))
compute_boundaries <- function(x, y, sorted = FALSE) {
  if (!sorted) {
    x <- as.numeric(x)
    y <- .mdlp_native_target(y)
    res <- .Call(
      "varsculpt_compute_boundaries_raw", x, y, NULL, 50,
      PACKAGE = "varsculpt"
    )
  } else {
    res <- .Call(
      "varsculpt_compute_boundaries", as.double(x), as.integer(y),
      PACKAGE = "varsculpt"
    )
  }
  # res es una lista de vectores; construimos data.frame en R
  data.frame(
    pto_corte = res[[1]],
    c0 = res[[2]],
    c1 = res[[3]],
    stringsAsFactors = FALSE
  )
}
