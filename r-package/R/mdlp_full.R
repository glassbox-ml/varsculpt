#' Ejecutar MDLP y devolver resumen de segmentos finales
#'
#' Calcula preparación, splits y resumen en una única llamada nativa. Los
#' missing de \code{x} se agregan durante la preparación y se incorporan al
#' resumen sin volver a recorrer los datos originales.
#'
#' @param x Vector numérico.
#' @param y Vector 0/1, factor binario o numérico (se binariza si es necesario).
#' @param sorted Si \code{TRUE}, asume que \code{x}/\code{y} ya vienen limpios,
#'   binarizados y ordenados.
#' @param params Lista opcional con parámetros del algoritmo. Puede contener
#'   cualquier subconjunto de: \code{minobs} (defecto 10), \code{monotonicity}
#'   ("None","Local","Global","LocalAndGlobal" o 0..3), \code{mono_dir} (-1,0,1),
#'   \code{alpha_pos} (defecto 1), \code{beta_struct} (defecto 1) y
#'   \code{force_first_split} (defecto \code{FALSE}).
#' @param value Umbral opcional para binarizar \code{y} si no es 0/1 (solo si \code{sorted=FALSE}).
#' @param percentile Percentil para el umbral si \code{value} es \code{NULL} (solo si \code{sorted=FALSE}).
#' @param preprocess_engine Motor de preparación cuando \code{sorted=FALSE}:
#'   \code{"cpp"} (defecto, compartido con Python) o \code{"radix"}
#'   (implementación R).
#' @param representative Estadístico representativo de cada intervalo:
#'   \code{"median"} (defecto) o \code{"mean"}. Se calcula directamente sobre
#'   los datos ordenados que permanecen en C++.
#'
#' @return Un objeto de clase \code{mdlp_full} con componentes \code{mdlp}
#'   (estrategia evaluada), \code{summary} (una fila por intervalo) y
#'   \code{metadata} (tamaños y conteos de missing/no finitos). Dispone de
#'   métodos \code{summary()} y \code{plot()}. Para la interfaz reutilizable
#'   con \code{transform()}, \code{membership()} y \code{full()}, use
#'   \code{binning(..., method = "mdlp")}.
#' @examples
#' set.seed(123)
#' x <- rnorm(1000)
#' y <- as.integer(x + rnorm(length(x), sd = 0.7) > 0)
#' x[seq(1, length(x), by = 200)] <- NA_real_
#' result <- mdlp_full(x, y, params = list(minobs = 20L))
#' summary(result)
#' plot(result)
#' result$metadata
#' @export
mdlp_full <- function(x, y, sorted = FALSE, params = list(), value = NULL,
                      percentile = 50,
                      preprocess_engine = c("cpp", "radix"),
                      representative = c("median", "mean"))
{
    preprocess_engine <- match.arg(preprocess_engine)
    representative <- match.arg(representative)
    use_raw_native <- !sorted && preprocess_engine == "cpp"
    target_was_binary <- TRUE
    if (!use_raw_native) {
        original_x <- as.numeric(x)
        original_y <- .mdlp_native_target(y)
        finite_y <- original_y[!is.na(original_y)]
        target_was_binary <- !length(finite_y) || all(finite_y %in% c(0, 1))
        if (!target_was_binary) {
            threshold <- if (is.null(value))
                stats::quantile(finite_y, percentile / 100, na.rm = TRUE) else value
            original_y <- ifelse(is.na(original_y), NA_real_,
                                 as.numeric(original_y > threshold))
        }
    }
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
            "varsculpt_mdlp_full_raw", x, y, params_c,
            if (is.null(value)) NULL else as.numeric(value)[1],
            as.numeric(percentile)[1], representative, PACKAGE = "varsculpt"
        )
    } else {
        .Call(
            "varsculpt_mdlp_full", as.double(x), as.integer(y), params_c,
            PACKAGE = "varsculpt"
        )
    }

    md <- res[[1]]

    md_df <- data.frame(
        found = md[[1]],
        pto = md[[2]],
        gain = md[[3]],
        cost_pos = md[[4]],
        cost_struct = md[[5]],
        cost = md[[6]],
        idx = md[[7]],
        stringsAsFactors = FALSE
    )

    if (use_raw_native) {
        common <- as.data.frame(res[[2]])
    } else {
        accepted <- md_df$pto[md_df$found]
        valid_target <- !is.na(original_y)
        common <- as.data.frame(.Call(
            "varsculpt_binning_summary_binary", original_x[valid_target],
            as.integer(original_y[valid_target]), as.numeric(accepted), "median",
            PACKAGE = "varsculpt"
        ))
    }
    summary_df <- common
    summary_df$total <- summary_df$count

    out <- list(mdlp = md_df, summary = summary_df)
    metadata <- if (use_raw_native) res[[3]] else
        list(target_was_binary = target_was_binary)
    metadata$force_first_split <- force_first_split
    attr(out, "metadata") <- metadata
    class(out) <- "mdlp_full"
    out
}
