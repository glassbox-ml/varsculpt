# Métodos S3 para objetos devueltos por mdlp_full

interval_labels <- function(left, right, digits = 3) {
  fmt <- function(x) ifelse(is.infinite(x), ifelse(x < 0, "-Inf", "+Inf"), formatC(x, format = "f", digits = digits))
  ifelse(is.na(left) & is.na(right), "Missing",
         paste0("(", fmt(left), ", ", fmt(right), "]"))
}

#' Summarize a low-level MDLP fit
#' @param object An `mdlp_full` object.
#' @param include_missing Include the dedicated missing row; defaults to `TRUE`.
#' @param ... Unused.
#' @return The per-bin summary data frame.
#' @export
summary.mdlp_full <- function(object, include_missing = TRUE, ...) {
  cat("MDLP: splits evaluados\n")
  print(object$mdlp)
  cat("\nResumen de segmentos finales\n")
  s <- object$summary
  if (!include_missing) s <- s[!(is.na(s$left) & is.na(s$right)), , drop = FALSE]
  print(s)
  invisible(s)
}

#' Plot a low-level MDLP fit
#' @param x An `mdlp_full` object.
#' @param ... Currently unused graphical arguments.
#' @param include_missing Include the dedicated missing row; defaults to `TRUE`.
#' @param las_barplot Axis-label orientation passed to the bar plot.
#' @param col_bar Colour used for the count bars.
#' @param line_col Colour used for the event-rate line and labels.
#' @param digits Number of decimal places in interval labels.
#' @param label_angle Angle in degrees used for interval labels.
#' @return `x`, invisibly.
#' @export
plot.mdlp_full <- function(x, ..., include_missing = TRUE, las_barplot = 2,
                           col_bar = "steelblue3", line_col = "firebrick",
                           digits = 3, label_angle = 35) {
  s <- x$summary
  if (!include_missing) s <- s[!(is.na(s$left) & is.na(s$right)), , drop = FALSE]
  labs <- interval_labels(s$left, s$right, digits = digits)

  old_par <- par(no.readonly = TRUE)
  on.exit(par(old_par), add = TRUE)
  par(bg = "white", mar = c(7, 4, 4, 5) + 0.1)

  bar_positions <- barplot(s$total,
                           names.arg = rep("", length(labs)),
                           col = col_bar,
                           ylab = "Total",
                           main = "MDLP discretization")
  text(bar_positions, par("usr")[3], labels = labs, srt = label_angle,
       adj = 1, xpd = NA, cex = 0.8)

  par(new = TRUE)
  plot(bar_positions, s$event_rate, type = "b", pch = 19,
       col = line_col, lwd = 2, axes = FALSE, xlab = "", ylab = "",
       ylim = c(0, 1.08))
  ticks <- seq(0, 1, by = 0.2)
  axis(4, at = ticks, labels = paste0(round(ticks * 100), "%"))
  mtext("Event rate (%)", side = 4, line = 3)
  text(bar_positions, s$event_rate,
       labels = paste0(round(s$event_rate * 100, 1), "%"),
       pos = 3, cex = 1.1, col = line_col, font = 2, xpd = NA)

  invisible(NULL)
}
