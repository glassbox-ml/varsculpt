#' Summarize a categorical variable against a target
#' @param values Factor or vector of category values.
#' @param y Binary or continuous target.
#' @param order If `TRUE`, order rows by event rate or target mean.
#' @return A data frame with category `level`, counts, percentages and binary
#'   event statistics or continuous-target summaries. Missing values use a
#'   dedicated `Missing` level.
#' @examples
#' categorical_summary(c("b", "a", "b", NA), c(1L, 0L, 1L, 0L))
#' @export
categorical_summary <- function(values, y, order = FALSE) {
    factor_values <- factor(values)
    codes <- as.numeric(factor_values) - 1
    splits <- if (nlevels(factor_values) > 1L) seq(0.5, nlevels(factor_values) - 1.5, by = 1) else numeric()
    result <- binning(codes, y, "custom", list(splits = splits))
    labels <- levels(factor_values)
    if (nrow(result$summary) > length(labels)) labels <- c(labels, "Missing")
    table <- cbind(level = labels[seq_len(nrow(result$summary))], result$summary)
    if (order) {
        statistic <- if ("event_rate" %in% names(table)) "event_rate" else "target_mean"
        table <- table[order(table[[statistic]]), , drop = FALSE]
        rownames(table) <- NULL
    }
    table
}

#' Order category levels by their target event rate
#' @param values Factor or vector of category values.
#' @param y Binary or continuous target.
#' @return A character vector of non-missing levels ordered increasingly by
#'   event rate or target mean.
#' @examples
#' order_levels(c("b", "a", "b"), c(1L, 0L, 1L))
#' @export
order_levels <- function(values, y) {
    table <- categorical_summary(values, y, order = TRUE)
    table$level[table$level != "Missing"]
}

#' Encode categories following target event-rate order
#' @param values Factor or vector of category values.
#' @param y Binary target.
#' @param levels Optional explicit level order.
#' @return A zero-based integer vector. Missing and unknown levels receive `-1`.
#' @examples
#' as_ordinal(c("b", "a", NA), c(1L, 0L, 1L))
#' as_ordinal(c("b", "a", "c"), c(1L, 0L, 1L), levels = c("a", "b"))
#' @export
as_ordinal <- function(values, y, levels = NULL) {
    if (is.null(levels)) levels <- order_levels(values, y)
    result <- match(as.character(values), levels) - 1L
    result[is.na(result)] <- -1L
    result
}
