#' Fit a discretization method
#'
#' Generic entry point for MDLP and unsupervised binning methods. Numerical
#' work is performed by the shared C++ core used by the Python package.
#'
#' @param x Numeric vector to discretize.
#' @param y Optional binary target. Required for `method = "mdlp"`.
#' @param method One of `"mdlp"`, `"equal_width"`, `"quantile"`, or
#'   `"custom"`.
#' @param params Named list of method parameters. `mdlp` accepts `minobs`,
#'   `monotonicity`, `mono_dir`, `alpha_pos`, `beta_struct`,
#'   `force_first_split` and
#'   `representative` (`"median"` or `"mean"`). `quantile` accepts `n_bins`.
#'   If enabled, `force_first_split` retains the valid root candidate as the
#'   only cut when none passes the MDLP stopping criterion.
#'   `custom` requires `splits`. `equal_width` accepts `n_bins` and `range`
#'   (`"full"`, `"quantile"` or `"iqr"`); quantile range accepts
#'   `lower_quantile`/`upper_quantile`, and IQR range accepts `k`.
#' @param value Optional threshold used to binarize a non-binary target.
#' @param percentile Target percentile used when `value` is not supplied.
#' @param preprocess_engine Preparation engine for MDLP: `"cpp"` (default,
#'   shared with Python) or `"radix"` (R implementation). Ignored by other
#'   methods.
#' @return An object of class `varsculpt_binning`. It contains `method`, sorted
#'   `splits`, method-specific `strategy`, the per-bin `summary`, and compact
#'   `metadata`; it does not retain the original observations. The object has
#'   methods [summary.varsculpt_binning()], [plot.varsculpt_binning()],
#'   [transform.varsculpt_binning()], [membership()], [full()] and
#'   [gain_summary()]. Intervals follow `(left, right]` and missing values use a
#'   dedicated bin.
#' @examples
#' set.seed(123)
#' x <- rnorm(1000)
#' y <- as.integer(x + rnorm(length(x), sd = 0.7) > 0)
#' x[seq(1, length(x), by = 200)] <- NA_real_
#' result <- binning(x, y, method = "mdlp", params = list(minobs = 20L))
#' summary(result)
#' plot(result)
#' new_values <- c(-1, 0, 1, NA)
#' transform(result, new_values, output = "indices")
#' membership(result, new_values)
#' names(full(result))
#' @export
binning <- function(x, y = NULL, method = "mdlp", params = list(),
                    value = NULL, percentile = 50,
                    preprocess_engine = c("cpp", "radix")) {
    preprocess_engine <- match.arg(preprocess_engine)
    methods <- c("mdlp", "equal_width", "quantile", "custom")
    method <- tolower(method)
    if (!method %in% methods) stop("method no reconocido")
    if (is.null(params)) params <- list()
    if (!is.list(params)) stop("params debe ser una lista")
    representative <- tolower(if (is.null(params$representative)) "median" else params$representative)
    if (!representative %in% c("mean", "median")) {
        stop("representative debe ser 'mean' o 'median'")
    }

    if (method == "mdlp") {
        if (is.null(y)) stop("y es obligatorio cuando method='mdlp'")
        result <- mdlp_full(
            x, y, sorted = FALSE, params = params,
            value = value, percentile = percentile,
            preprocess_engine = preprocess_engine,
            representative = representative
        )
        # Keep exploration order in strategy, but expose interval cuts sorted.
        splits <- sort(result$mdlp$pto[result$mdlp$found])
        native_metadata <- attr(result, "metadata")
        binary_target <- is.null(native_metadata) ||
            isTRUE(native_metadata$target_was_binary)
        if (binary_target) {
            table <- result$summary
            target_type <- "binary"
        } else {
            original_x <- as.numeric(x)
            original_target <- .mdlp_native_target(y)
            table <- as.data.frame(.Call(
                "varsculpt_binning_summary_continuous", original_x, original_target,
                as.numeric(splits), representative, PACKAGE = "varsculpt"
            ))
            target_type <- "continuous"
        }
        output <- list(
            method = method, splits = as.numeric(splits),
            strategy = result$mdlp, summary = table,
            metadata = c(
                list(n_bins = nrow(table), has_target = TRUE,
                     target_type = target_type),
                if (is.null(native_metadata)) list() else native_metadata
            )
        )
        class(output) <- "varsculpt_binning"
        return(output)
    }

    x <- as.numeric(x)
    n_bins <- as.integer(if (is.null(params$n_bins)) 5L else params$n_bins)
    width_range <- tolower(if (is.null(params$range)) "full" else params$range)
    lower <- as.numeric(if (is.null(params$lower_quantile)) 0.05 else params$lower_quantile)
    upper <- as.numeric(if (is.null(params$upper_quantile)) 0.95 else params$upper_quantile)
    k <- as.numeric(if (is.null(params$k)) 1.5 else params$k)
    custom <- as.numeric(if (is.null(params$splits)) numeric() else params$splits)
    if (length(n_bins) != 1L || is.na(n_bins) || n_bins < 1L)
        stop("n_bins debe ser al menos 1")
    if (identical(method, "equal_width")) {
        if (length(width_range) != 1L ||
            !width_range %in% c("full", "quantile", "iqr"))
            stop("range debe ser 'full', 'quantile' o 'iqr'")
        if (identical(width_range, "quantile") &&
            (length(lower) != 1L || length(upper) != 1L ||
             !is.finite(lower) || !is.finite(upper) || lower < 0 ||
             upper > 1 || lower >= upper))
            stop("lower_quantile debe ser menor que upper_quantile y ambos deben estar entre 0 y 1")
        if (identical(width_range, "iqr") &&
            (length(k) != 1L || !is.finite(k) || k < 0))
            stop("k debe ser finito y no negativo")
    }
    if (identical(method, "custom") &&
        (any(!is.finite(custom)) || any(diff(custom) <= 0)))
        stop("los puntos de corte deben ser finitos, crecientes y unicos")
    splits <- .Call(
        "varsculpt_binning_splits", x, method, n_bins, width_range, lower, upper,
        k, custom,
        PACKAGE = "varsculpt"
    )
    has_target <- !is.null(y)
    target_type <- NULL
    if (has_target) {
        if (length(x) != length(y)) stop("x e y deben tener la misma longitud")
        if (is.factor(y)) {
            if (nlevels(y) != 2L) stop("y categorico debe tener dos niveles")
            y <- as.integer(y) - 1L
        }
        y_numeric <- as.numeric(y)
        target_type <- if (all(y_numeric[!is.na(y_numeric)] %in% c(0, 1))) "binary" else "continuous"
    } else {
        y_numeric <- integer(length(x))
    }
    if (identical(target_type, "continuous")) {
        table <- as.data.frame(.Call(
            "varsculpt_binning_summary_continuous", x, y_numeric, splits,
            representative, PACKAGE = "varsculpt"
        ))
    } else {
        valid <- !is.na(y_numeric)
        table <- as.data.frame(.Call(
            "varsculpt_binning_summary_binary", x[valid], as.integer(y_numeric[valid]),
            splits, representative, PACKAGE = "varsculpt"
        ))
    }
    if (!has_target) table[c("c0", "c1", "event_rate")] <- NULL
    output <- list(
        method = method, splits = splits,
        strategy = data.frame(split = splits), summary = table,
        metadata = list(n_bins = length(splits) + 1L, has_target = has_target,
                        target_type = target_type)
    )
    if (identical(method, "equal_width")) output$metadata$range <- width_range
    class(output) <- "varsculpt_binning"
    output
}

#' Summarize fitted bins
#'
#' @param object An `varsculpt_binning` object.
#' @param include_missing Include the dedicated missing-value bin. Defaults to
#'   `TRUE`.
#' @param ... Unused.
#' @return A data frame with one row per bin. It always identifies interval
#'   bounds, counts, percentages and representatives; binary targets add `c0`,
#'   `c1` and `event_rate`, while continuous targets add mean and quartiles.
#' @examples
#' fit <- binning(c(0, 1, 2, NA), method = "equal_width",
#'                params = list(n_bins = 2L))
#' summary(fit)
#' summary(fit, include_missing = FALSE)
#' @export
summary.varsculpt_binning <- function(object, include_missing = TRUE, ...) {
    if (include_missing) return(object$summary)
    missing <- is.na(object$summary$left) & is.na(object$summary$right)
    object$summary[!missing, , drop = FALSE]
}

#' Apply fitted bins
#'
#' @param _data An `varsculpt_binning` object.
#' @param x Numeric values to transform.
#' @param output Output representation: `indices`, `membership`,
#'   `representative`, `event_rate`, or `standardized`.
#' @param include_missing Include the dedicated missing column in membership
#'   output. Defaults to `TRUE`.
#' @param missing_value Optional replacement for missing observations in
#'   aggregated outputs. Learned missing-bin target statistics are used when
#'   available; representative output remains `NA` unless this is supplied.
#' @param ... Unused.
#' @return For `indices`, a zero-based integer vector where missing is `-1`.
#'   `membership` returns a numeric matrix. All remaining outputs return a
#'   numeric vector.
#' @examples
#' fit <- binning(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
#'                method = "equal_width", params = list(n_bins = 2L))
#' transform(fit, c(0.5, 2.5, NA), output = "indices")
#' transform(fit, c(0.5, 2.5, NA), output = "membership")
#' transform(fit, c(0.5, 2.5, NA), output = "event_rate")
#' @export
transform.varsculpt_binning <- function(`_data`, x, output = "indices",
                                   include_missing = TRUE,
                                   missing_value = NULL, ...) {
    codes <- .Call(
        "varsculpt_binning_transform", as.numeric(x), as.numeric(`_data`$splits),
        PACKAGE = "varsculpt"
    )
    if (output == "indices") {
        return(codes)
    }
    matrix <- membership(`_data`, x, include_missing = TRUE)
    if (output == "membership") {
        if (include_missing) return(matrix)
        return(matrix[, -ncol(matrix), drop = FALSE])
    }
    table <- `_data`$summary
    missing <- is.na(table$left) & is.na(table$right)
    regular <- !missing
    if (output == "representative") {
        result <- rep(NA_real_, length(codes))
        valid <- codes >= 0L
        result[valid] <- table$representative[regular][codes[valid] + 1L]
        if (!is.null(missing_value)) result[!valid] <- as.numeric(missing_value)
        return(result)
    }
    if (!output %in% c("event_rate", "standardized")) {
        stop("output no reconocido")
    }
    if (output == "standardized") {
        candidates <- c("event_rate", "target_mean", "representative")
        column <- candidates[candidates %in% names(table)][1]
    } else column <- "event_rate"
    if (!column %in% names(table)) stop(paste(column, "no disponible"))
    membership_rows <- regular & !is.na(table$representative)
    values <- table[[column]][membership_rows]
    values[is.na(values)] <- 0
    missing_result <- table[[column]][missing]
    missing_result <- missing_result[!is.na(missing_result)]
    missing_result <- if (length(missing_result)) missing_result[[1]] else 0
    if (!is.null(missing_value)) missing_result <- as.numeric(missing_value)
    values <- c(values, missing_result)
    .Call(
        "varsculpt_aggregate_membership", matrix, as.numeric(values),
        output == "standardized", PACKAGE = "varsculpt"
    )
}

#' Fuzzy membership to fitted bins
#' @param object An `varsculpt_binning` object.
#' @param x Numeric values.
#' @param include_missing Include the final missing-value column. Defaults to
#'   `TRUE`.
#' @param ... Arguments passed to the S3 method.
#' @return A numeric matrix whose rows sum to one. Columns represent regular
#'   bins plus, by default, a final missing-value column.
#' @examples
#' fit <- binning(c(0, 1, 2, 3), method = "quantile",
#'                params = list(n_bins = 2L))
#' membership(fit, c(0.5, 2.5, NA))
#' @export
membership <- function(object, x, include_missing = TRUE, ...) UseMethod("membership")

#' @export
membership.varsculpt_binning <- function(object, x, include_missing = TRUE, ...) {
    table <- object$summary
    missing <- is.na(table$left) & is.na(table$right)
    regular <- !missing & !is.na(table$representative)
    representatives <- table$representative[regular]
    matrix <- .Call(
        "varsculpt_membership", as.numeric(x), as.numeric(representatives),
        PACKAGE = "varsculpt"
    )
    labels <- paste0("Bin ", seq_along(representatives) - 1L)
    colnames(matrix) <- c(labels, "Missing")
    if (include_missing) matrix else matrix[, -ncol(matrix), drop = FALSE]
}

#' Return every binning component
#' @param object An `varsculpt_binning` object.
#' @return An unclassed list containing `method`, `splits`, `strategy`,
#'   `summary` and `metadata`.
#' @examples
#' fit <- binning(0:3, method = "equal_width", params = list(n_bins = 2L))
#' names(full(fit))
#' @export
full <- function(object) UseMethod("full")

#' @export
full.varsculpt_binning <- function(object) unclass(object)

#' Summarize gains of accepted MDLP cuts
#' @param object An `varsculpt_binning` object.
#' @return A named list with `n`, `total`, `mean`, `min` and `max`. Non-MDLP
#'   fits and fits without accepted cuts return zeros.
#' @export
gain_summary <- function(object) UseMethod("gain_summary")

#' @export
gain_summary.varsculpt_binning <- function(object) {
    if (!"gain" %in% names(object$strategy))
        return(c(n = 0, total = 0, mean = 0, min = 0, max = 0))
    rows <- object$strategy
    if ("found" %in% names(rows)) rows <- rows[rows$found, , drop = FALSE]
    values <- rows$gain[!is.na(rows$gain)]
    if (!length(values)) return(c(n = 0, total = 0, mean = 0, min = 0, max = 0))
    c(n = length(values), total = sum(values), mean = mean(values),
      min = min(values), max = max(values))
}

#' Plot a fitted discretization
#'
#' Draws counts on the primary axis and, for binary targets, event rate as a
#' percentage on the secondary axis.
#' @param x A `varsculpt_binning` object.
#' @param include_missing Include the missing bin; defaults to `TRUE`.
#' @param ... Currently unused graphical arguments.
#' @return `x`, invisibly. The plot is drawn on the active graphics device.
#' @examples
#' fit <- binning(c(0, 1, 2, 3), c(0L, 0L, 1L, 1L),
#'                method = "equal_width", params = list(n_bins = 2L))
#' plot(fit)
#' @export
plot.varsculpt_binning <- function(x, include_missing = TRUE, ...) {
    old_par <- par(no.readonly = TRUE)
    on.exit(par(old_par), add = TRUE)
    par(bg = "white", mar = c(7, 4, 4, 5) + 0.1)
    table <- summary(x, include_missing = include_missing)
    count_name <- if ("count" %in% names(table)) "count" else "total"
    rate_name <- "event_rate"
    labels <- interval_labels(table$left, table$right, digits = 2)
    positions <- barplot(
        table[[count_name]], names.arg = rep("", length(labels)),
        col = "steelblue3", ylab = "Count", main = paste("Binning", x$method)
    )
    text(positions, par("usr")[3], labels = labels, srt = 35,
         adj = 1, xpd = NA, cex = 0.8)
    if (rate_name %in% names(table)) {
        par(new = TRUE)
        plot(positions, table[[rate_name]], type = "b", axes = FALSE,
             xlab = "", ylab = "", col = "firebrick", pch = 19,
             lwd = 2, ylim = c(0, 1.08))
        ticks <- seq(0, 1, by = 0.2)
        axis(4, at = ticks, labels = paste0(round(ticks * 100), "%"))
        mtext("Event rate (%)", side = 4, line = 3)
        text(positions, table[[rate_name]],
             labels = paste0(round(table[[rate_name]] * 100, 1), "%"),
             pos = 3, cex = 0.9, col = "firebrick", font = 2, xpd = NA)
    }
    invisible(x)
}
