#' Evaluar el mejor punto de corte en un segmento
#'
#' Evalúa el mejor split entre los índices \code{L} y \code{R} usando el núcleo C++.
#' Recibe una lista \code{B} con la información devuelta por \code{compute_boundaries()}
#' y un conjunto de parámetros que controlan el algoritmo MDLP con restricciones
#' opcionales de monotonía.
#'
#' @param B Lista con tres vectores numéricos: \code{pto_corte}, \code{c0}, \code{c1}.
#'   Todos deben tener la misma longitud. Se asume que proceden directamente de
#'   \code{compute_boundaries()}.
#'
#' @param L Índice izquierdo del segmento (0-based).
#'
#' @param R Índice derecho del segmento (0-based).
#'
#' @param params Lista opcional con los parámetros del algoritmo. Se pueden
#'   informar solo algunos; los no indicados toman valores por defecto:
#'   \describe{
#'     \item{\code{minobs}}{Entero. Mínimo de observaciones en cada lado (defecto: 10).}
#'     \item{\code{monotonicity}}{Cadena en \{"None","Local","Global","LocalAndGlobal"\}
#'       o entero 0..3 (defecto: "None").}
#'     \item{\code{mono_dir}}{Dirección: -1 decreciente, 0 sin restricción, +1 creciente
#'       (defecto: 0).}
#'     \item{\code{alpha_pos}}{Peso del coste posicional (defecto: 1).}
#'     \item{\code{beta_struct}}{Peso del coste estructural MDLP (defecto: 1).}
#'   }
#'
#' @return Lista con:
#'   \describe{
#'     \item{\code{found}}{TRUE si la ganancia supera el coste MDLP.}
#'     \item{\code{pto}}{Punto de corte seleccionado.}
#'     \item{\code{gain}}{Ganancia del split.}
#'     \item{\code{cost_pos}}{Coste posicional.}
#'     \item{\code{cost_struct}}{Coste estructural MDLP.}
#'     \item{\code{cost}}{Coste total.}
#'     \item{\code{idx}}{Índice (0-based) del boundary elegido.}
#'   }
#'
#' @examples
#' boundaries <- compute_boundaries(
#'   c(0, 1, 2, 3), c(0L, 0L, 1L, 1L)
#' )
#' evaluate_segment(boundaries, 0L, nrow(boundaries) - 1L,
#'                  params = list(minobs = 1L))
#'
#' @export
evaluate_segment <- function(B, L, R, params = list())
{
    if (!is.list(B))
        stop("B debe ser una lista con pto_corte, c0 y c1")

    if (!"pto_corte" %in% names(B) ||
        !"c0" %in% names(B) ||
        !"c1" %in% names(B))
    {
        stop("B debe contener pto_corte, c0 y c1")
    }

    if (!is.numeric(B$pto_corte) || !is.numeric(B$c0) || !is.numeric(B$c1))
        stop("pto_corte, c0 y c1 deben ser numericos")

    if (!(length(B$pto_corte) == length(B$c0) && length(B$c0) == length(B$c1)))
        stop("pto_corte, c0 y c1 deben tener la misma longitud")

    if (!is.numeric(L) || length(L) != 1)
        stop("L debe ser un escalar numerico")

    if (!is.numeric(R) || length(R) != 1)
        stop("R debe ser un escalar numerico")

    if (missing(params) || is.null(params))
        params <- list()
    if (!is.list(params))
        stop("params debe ser una lista (puede ser vacia)")

    defaults <- list(
        minobs = 10L,
        monotonicity = "None",
        mono_dir = 0L,
        alpha_pos = 1,
        beta_struct = 1
    )
    params <- modifyList(defaults, params, keep.null = TRUE)

    minobs <- as.integer(params$minobs)
    if (length(minobs) != 1 || is.na(minobs))
        stop("minobs debe ser un entero de longitud 1")

    mono_dir <- as.integer(params$mono_dir)
    if (length(mono_dir) != 1 || is.na(mono_dir) || !(mono_dir %in% c(-1L, 0L, 1L)))
        stop("mono_dir debe ser -1, 0 o 1")

    # Monotonicidad: acepta cadena o entero 0..3
    mono_val <- params$monotonicity
    mono_map <- c("NONE" = 0L, "LOCAL" = 1L, "GLOBAL" = 2L, "LOCALANDGLOBAL" = 3L)
    if (is.character(mono_val)) {
        key <- toupper(as.character(mono_val[1]))
        if (!key %in% names(mono_map))
            stop('monotonicity debe ser uno de: "None", "Local", "Global", "LocalAndGlobal" o 0..3')
        monotonicity <- mono_map[[key]]
    } else {
        monotonicity <- as.integer(mono_val[1])
        if (is.na(monotonicity) || !(monotonicity %in% 0:3))
            stop('monotonicity debe ser uno de: "None", "Local", "Global", "LocalAndGlobal" o 0..3')
    }

    alpha_pos <- as.numeric(params$alpha_pos)[1]
    beta_struct <- as.numeric(params$beta_struct)[1]
    if (is.na(alpha_pos) || is.na(beta_struct))
        stop("alpha_pos y beta_struct deben ser numericos")

    params_c <- list(
        minobs,
        monotonicity,
        mono_dir,
        alpha_pos,
        beta_struct
    )

    res <- .Call(
        "varsculpt_evaluate_segment",
        B[c("pto_corte", "c0", "c1")],
        as.integer(L),
        as.integer(R),
        params_c,
        PACKAGE = "varsculpt"
    )
    names(res) <- c(
        "found",
        "pto",
        "gain",
        "cost_pos",
        "cost_struct",
        "cost",
        "idx"
    )
    return(res)
}
