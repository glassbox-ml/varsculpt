#' Compare two distributions on common bins
#' @param reference Reference numeric sample.
#' @param current Current numeric sample.
#' @param method Binning method fitted on the reference sample: `"quantile"`
#'   (default), `"equal_width"` or `"custom"`.
#' @param params Named list passed to [binning()], for example
#'   `list(n_bins = 10L)` or equal-width range options.
#' @param splits Optional explicit numeric cuts, for example from a fitted MDLP
#'   result. Cannot be combined with `method` or non-empty `params`.
#' @param epsilon Positive smoothing value used only inside PSI logarithms for
#'   empty bins.
#' @return An object of class `distribution_comparison` with `splits`, total
#'   `psi`, maximum cumulative-distance `ks`, and a bin-level `summary` table.
#'   Numeric bins expose `bin`, `left` and `right`; missing values use a
#'   dedicated row. Use `summary(result)` and `plot(result, kind = "density")`
#'   or `plot(result, kind = "cumulative")`.
#' @examples
#' set.seed(321)
#' reference <- rnorm(1000)
#' current <- rnorm(1000, mean = 0.35, sd = 1.1)
#' reference[seq(1, 1000, by = 250)] <- NA_real_
#' current[seq(1, 1000, by = 200)] <- NA_real_
#' comparison <- compare_distributions(
#'   reference, current, params = list(n_bins = 10L)
#' )
#' summary(comparison)
#' comparison$psi
#' comparison$ks
#' plot(comparison, kind = "density")
#' plot(comparison, kind = "cumulative")
#' @export
compare_distributions <- function(reference, current, method = NULL,
                                  params = list(), splits = NULL,
                                  epsilon = 1e-12) {
    if (!is.null(splits) && (!is.null(method) || length(params)))
        stop("splits no puede combinarse con method o params")
    categorical_labels <- NULL
    if (!is.numeric(reference) || !is.numeric(current)) {
        if (!is.null(splits))
            stop("splits explicitos requieren muestras numericas")
        combined <- factor(c(as.character(reference), as.character(current)))
        categorical_labels <- levels(combined)
        mapping <- stats::setNames(seq_along(categorical_labels) - 1L,
                                   categorical_labels)
        reference <- unname(mapping[as.character(reference)])
        current <- unname(mapping[as.character(current)])
        method <- "custom"
        params <- list(splits = if (length(categorical_labels) > 1L)
            seq(0.5, length(categorical_labels) - 1.5, by = 1) else numeric())
    }
    if (is.null(splits)) {
        if (is.null(method)) method <- "quantile"
        fitted <- binning(reference, method = method, params = params)
        splits <- fitted$splits
    } else {
        splits <- as.numeric(splits)
        if (any(!is.finite(splits)) || any(diff(splits) <= 0))
            stop("splits deben ser finitos, crecientes y unicos")
    }
    native <- .Call(
        "varsculpt_compare_distributions", as.numeric(reference), as.numeric(current),
        splits, as.numeric(epsilon), PACKAGE = "varsculpt"
    )
    result <- list(
        splits = splits, summary = as.data.frame(native$table),
        psi = native$psi, ks = native$ks
    )
    if (!is.null(categorical_labels)) {
        if (nrow(result$summary) > length(categorical_labels))
            categorical_labels <- c(categorical_labels, "Missing")
        result$summary <- cbind(
            level = categorical_labels[seq_len(nrow(result$summary))], result$summary
        )
    } else {
        regular_bins <- length(splits) + 1L
        left <- c(-Inf, splits)
        right <- c(splits, Inf)
        format_boundary <- function(value) {
            if (is.infinite(value)) return(if (value < 0) "-Inf" else "Inf")
            format(signif(value, 6L), trim = TRUE, scientific = FALSE)
        }
        labels <- vapply(seq_len(regular_bins), function(i)
            paste0("(", format_boundary(left[i]), ", ",
                   format_boundary(right[i]), "]"), character(1L))
        if (nrow(result$summary) > regular_bins) {
            left <- c(left, NA_real_)
            right <- c(right, NA_real_)
            labels <- c(labels, "Missing")
        }
        result$summary <- cbind(
            bin = labels[seq_len(nrow(result$summary))],
            left = left[seq_len(nrow(result$summary))],
            right = right[seq_len(nrow(result$summary))],
            result$summary
        )
    }
    class(result) <- "distribution_comparison"
    result
}

#' Summarize a distribution comparison
#' @param object A `distribution_comparison` object.
#' @param ... Unused.
#' @return A data frame containing counts, proportions, cumulative proportions
#'   and PSI contribution for every shared bin.
#' @export
summary.distribution_comparison <- function(object, ...) object$summary

#' Plot a distribution comparison
#' @param x A `distribution_comparison` object.
#' @param kind `"density"` for paired bin proportions or `"cumulative"` for
#'   empirical step functions. Missing is omitted only from the latter.
#' @param ... Currently unused graphical arguments.
#' @return `x`, invisibly.
#' @export
plot.distribution_comparison <- function(x, kind = "density", ...) {
    old_par <- par(bg = "white", mar = c(7, 4, 4, 2) + 0.1)
    on.exit(par(old_par), add = TRUE)
    table <- x$summary
    labels <- if ("bin" %in% names(table)) table$bin else table$level
    colours <- c(Reference = "#4C78A8", Current = "#59A14F")
    if (kind == "density") {
        positions <- barplot(
            rbind(table$proportion_reference, table$proportion_current),
            beside = TRUE, col = unname(colours),
            names.arg = rep("", nrow(table)), xaxt = "n"
        )
        ticks <- colMeans(positions)
    } else if (kind == "cumulative") {
        # The empirical cumulative distribution is constant within a bin and
        # jumps at its boundary. Missing remains visible in the summary and
        # density plot, but—under the legacy display convention—is not a
        # numeric step.
        keep <- labels != "Missing"
        table <- table[keep, , drop = FALSE]
        labels <- labels[keep]
        ticks <- seq_len(nrow(table))
        left <- ticks - 0.5
        right <- ticks + 0.5
        values <- cbind(table$cumulative_reference, table$cumulative_current)
        graphics::plot(NA, xlim = range(c(left, right)), ylim = c(0, 1),
                       xaxt = "n", xlab = "",
                       ylab = "Cumulative proportion")
        for (series in seq_len(ncol(values))) {
            graphics::segments(left, values[, series], right, values[, series],
                               col = unname(colours[series]))
            if (nrow(values) > 1L)
                graphics::segments(
                    right[-nrow(values)], values[-nrow(values), series],
                    right[-nrow(values)], values[-1L, series],
                    col = unname(colours[series]), lty = 2
                )
            graphics::points(right, values[, series],
                             col = unname(colours[series]), pch = 19)
        }
    } else stop("kind debe ser 'density' o 'cumulative'")
    if (kind == "density")
        graphics::legend("topleft", legend = names(colours),
                         fill = unname(colours), bty = "n")
    else
        graphics::legend("topleft", legend = names(colours),
                         col = unname(colours), lty = 1, pch = 19, bty = "n")
    text(ticks, par("usr")[3] - 0.04 * diff(par("usr")[3:4]), labels,
         srt = 35, adj = 1, xpd = TRUE, cex = 0.8)
    mtext("Bin", side = 1, line = 5.5)
    invisible(x)
}

#' Compute Lorenz/ROC cumulative coordinates, AUC and Gini
#' @param x Numeric score; missing scores are ignored.
#' @param y Binary target encoded as zero and one. Both classes are required.
#' @return An object of class `varsculpt_lorenz` with scalar `auc`, scalar
#'   `gini`, a cumulative `summary` table, and `summary()`/`plot()` methods.
#' @examples
#' set.seed(123)
#' score <- rnorm(500)
#' target <- as.integer(score + rnorm(500, sd = 0.9) > 0)
#' curve <- lorenz_curve(score, target)
#' curve$auc
#' curve$gini
#' summary(curve)
#' plot(curve)
#' @export
lorenz_curve <- function(x, y) {
    native <- .Call(
        "varsculpt_lorenz_curve", as.numeric(x), as.integer(y), PACKAGE = "varsculpt"
    )
    result <- list(
        summary = as.data.frame(native$table), auc = native$auc, gini = native$gini
    )
    class(result) <- "varsculpt_lorenz"
    result
}

#' Summarize Lorenz/ROC coordinates
#' @param object A `varsculpt_lorenz` object.
#' @param ... Unused.
#' @return A data frame containing score values and cumulative event and
#'   non-event proportions.
#' @export
summary.varsculpt_lorenz <- function(object, ...) object$summary

#' Plot a Lorenz/ROC curve
#' @param x A `varsculpt_lorenz` object.
#' @param ... Currently unused graphical arguments.
#' @return `x`, invisibly.
#' @export
plot.varsculpt_lorenz <- function(x, ...) {
    old_par <- par(bg = "white")
    on.exit(par(old_par), add = TRUE)
    plot(c(0, x$summary$cumulative_non_event),
         c(0, x$summary$cumulative_event), type = "l",
         xlab = "Cumulative non-event", ylab = "Cumulative event",
         main = paste("Lorenz curve; Gini =", round(x$gini, 4)))
    abline(0, 1, lty = 2, col = "grey")
    invisible(x)
}
