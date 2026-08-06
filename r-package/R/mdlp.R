#' Ejecutar el algoritmo MDLP completo
#'
#' Prepara los datos y calcula todos los splits dentro de una única llamada al
#' núcleo C++. Con `sorted=FALSE` y `preprocess_engine="cpp"`, los datos
#' preparados permanecen en C++ y no se copian de vuelta a R antes de MDLP.
#'
#' @param x Vector numérico.
#' @param y Vector 0/1, factor binario o numérico (se binariza si es necesario).
#' @param sorted Si `TRUE`, asume que `x`/`y` ya vienen limpios, binarizados y ordenados.
#' @param params Lista opcional con parámetros del algoritmo. Puede contener
#'   cualquier subconjunto de: `minobs` (defecto 10), `monotonicity`
#'   ("None","Local","Global","LocalAndGlobal" o 0..3), `mono_dir` (-1,0,1),
#'   `alpha_pos` (defecto 1), `beta_struct` (defecto 1) y
#'   `force_first_split` (defecto `FALSE`).
#' @param value Umbral opcional para binarizar `y` si no es 0/1 (solo si `sorted=FALSE`).
#' @param percentile Percentil para el umbral si `value` es `NULL` (solo si `sorted=FALSE`).
#' @param preprocess_engine Motor de preparación cuando `sorted=FALSE`:
#'   `"cpp"` (defecto, ruta nativa única compartida con Python) o `"radix"`
#'   (ruta histórica R conservada para comparación).
#'
#' @return data.frame con columnas `found`, `pto`, `gain`, `cost_pos`,
#'   `cost_struct`, `cost`, `idx` en el orden de evaluación.
#' @examples
#' strategy <- mdlp(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
#'                  params = list(minobs = 1L))
#' strategy
#' subset(strategy, found)
#' @export
mdlp <- function(x, y, sorted = FALSE, params = list(), value = NULL,
                 percentile = 50, preprocess_engine = c("cpp", "radix"))
{
    preprocess_engine <- match.arg(preprocess_engine)
    use_raw_native <- !sorted && preprocess_engine == "cpp"
    if (use_raw_native) {
        x <- as.numeric(x)
        y <- .mdlp_native_target(y)
        if (length(x) != length(y)) stop("x e y deben tener la misma longitud")
    } else if (!sorted) {
        xy <- .preprocess_mdlp_data(
            x, y, value, percentile, preprocess_engine
        )
        x <- xy$x
        y <- xy$y
    } else {
        x <- as.numeric(x)
        y <- as.integer(y)
    }

    if (missing(params) || is.null(params))
        params <- list()

    defaults <- list(
        minobs = 10L,
        monotonicity = "None",
        mono_dir = 0L,
        alpha_pos = 1,
        beta_struct = 1,
        force_first_split = FALSE
    )
    params <- modifyList(defaults, params, keep.null = TRUE)

    minobs <- as.integer(params$minobs)
    if (length(minobs) != 1 || is.na(minobs))
        stop("minobs debe ser un entero de longitud 1")

    mono_dir <- as.integer(params$mono_dir)
    if (length(mono_dir) != 1 || is.na(mono_dir) || !(mono_dir %in% c(-1L, 0L, 1L)))
        stop("mono_dir debe ser -1, 0 o 1")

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
    force_first_split <- params$force_first_split
    if (!is.logical(force_first_split) || length(force_first_split) != 1L ||
        is.na(force_first_split))
        stop("force_first_split debe ser un booleano")

    params_c <- list(
        minobs,
        monotonicity,
        mono_dir,
        alpha_pos,
        beta_struct,
        force_first_split
    )

    res <- if (use_raw_native) {
        .Call(
            "varsculpt_mdlp_raw", x, y, params_c,
            if (is.null(value)) NULL else as.numeric(value)[1],
            as.numeric(percentile)[1], PACKAGE = "varsculpt"
        )
    } else {
        .Call(
            "varsculpt_mdlp", as.double(x), as.integer(y), params_c,
            PACKAGE = "varsculpt"
        )
    }

    data.frame(
        found = res$found,
        pto = res$pto,
        gain = res$gain,
        cost_pos = res$cost_pos,
        cost_struct = res$cost_struct,
        cost = res$cost,
        idx = res$idx,
        stringsAsFactors = FALSE
    )
}
