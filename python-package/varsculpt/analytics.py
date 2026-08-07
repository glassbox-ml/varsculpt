"""Distribution diagnostics backed by the shared native core."""

import numpy as np
import pandas as pd

from ._varsculpt import compare_distributions_native as _compare_native
from ._varsculpt import lorenz_curve_native as _lorenz_native
from .binning import binning

__all__ = [
    "DistributionComparison",
    "LorenzResult",
    "compare_distributions",
    "lorenz_curve",
]


class DistributionComparison:
    """PSI and KS comparison of two samples evaluated on common bins.

    Instances are returned by :func:`compare_distributions`. Public attributes
    are ``splits``, total ``psi`` and maximum cumulative-distance ``ks``.
    Use :meth:`summary` for bin-level diagnostics and :meth:`plot` for density
    or cumulative views.
    """

    def __init__(self, splits, table, psi, ks):
        self.splits = np.asarray(splits, dtype=np.float64)
        self._summary = table
        self.psi = float(psi)
        self.ks = float(ks)

    def summary(self):
        """Return the bin-level comparison table as a pandas DataFrame.

        The table contains counts, proportions, cumulative proportions and PSI
        contribution for each sample. Numeric inputs also expose ``bin``,
        ``left`` and ``right``; missing observations use a separate row.
        """
        return self._summary

    def plot(self, kind="density"):
        """Plot per-bin proportions or cumulative step functions.

        Parameters
        ----------
        kind : {"density", "cumulative"}, default="density"
            ``density`` draws paired proportions. ``cumulative`` draws the two
            empirical cumulative distributions as bin-wise step functions.

        Returns
        -------
        matplotlib.figure.Figure
            Figure using the common Reference/Current palette. The non-numeric
            missing bin is omitted only from the cumulative view.
        """
        import matplotlib.pyplot as plt

        figure, axis = plt.subplots(figsize=(8, 4), facecolor="white")
        axis.set_facecolor("white")
        positions = np.arange(len(self._summary))
        label_column = "bin" if "bin" in self._summary else "level"
        labels = self._summary[label_column].astype(str)
        colours = {"Reference": "#4C78A8", "Current": "#59A14F"}
        if kind == "density":
            width = 0.4
            axis.bar(positions - width / 2, self._summary["proportion_reference"],
                     width, label="Reference", color=colours["Reference"])
            axis.bar(positions + width / 2, self._summary["proportion_current"],
                     width, label="Current", color=colours["Current"])
        elif kind == "cumulative":
            # A cumulative distribution is constant inside each fitted bin and
            # changes only at a boundary. Match the legacy display convention
            # with horizontal segments instead of interpolating diagonal lines.
            cumulative = self._summary.loc[labels != "Missing"]
            labels = labels.loc[cumulative.index]
            positions = np.arange(len(cumulative))
            edges = np.arange(len(cumulative) + 1, dtype=float) - 0.5
            for column, legend in (
                ("cumulative_reference", "Reference"),
                ("cumulative_current", "Current"),
            ):
                values = cumulative[column].to_numpy()
                colour = colours[legend]
                axis.step(edges, np.r_[values, values[-1]], where="post",
                          label=legend, color=colour)
                axis.plot(edges[1:], values, linestyle="none", marker="o",
                          color=colour)
            axis.set_xlim(edges[0], edges[-1])
        else:
            raise ValueError("kind debe ser 'density' o 'cumulative'")
        axis.set_xticks(positions, labels, rotation=35, ha="right")
        axis.set_xlabel("Bin")
        axis.legend()
        axis.set_title(f"Distribution comparison (PSI={self.psi:.4f}, KS={self.ks:.4f})")
        figure.tight_layout()
        plt.close(figure)
        return figure


def _format_boundary(value):
    """Format a cut compactly while retaining enough precision for display."""
    if np.isneginf(value):
        return "-Inf"
    if np.isposinf(value):
        return "Inf"
    return f"{value:.6g}"


def _add_numeric_bin_columns(table, splits):
    """Add display labels and machine-readable bounds without scanning samples."""
    regular_bins = len(splits) + 1
    left = np.r_[-np.inf, splits]
    right = np.r_[splits, np.inf]
    labels = [
        f"({_format_boundary(lower)}, {_format_boundary(upper)}]"
        for lower, upper in zip(left, right)
    ]
    if len(table) > regular_bins:
        left = np.r_[left, np.nan]
        right = np.r_[right, np.nan]
        labels.append("Missing")
    table.insert(0, "right", right[:len(table)])
    table.insert(0, "left", left[:len(table)])
    table.insert(0, "bin", labels[:len(table)])
    return table


class LorenzResult:
    """Lorenz/ROC coordinates returned by :func:`lorenz_curve`.

    Attributes are ``auc`` and ``gini``. Use :meth:`summary` for cumulative
    coordinates and :meth:`plot` for the curve.
    """

    def __init__(self, table, auc, gini):
        self._summary = table
        self.auc = float(auc)
        self.gini = float(gini)

    def summary(self):
        """Return value and cumulative event/non-event coordinates."""
        return self._summary

    def plot(self):
        """Return a square Matplotlib Lorenz/ROC figure with diagonal reference."""
        import matplotlib.pyplot as plt

        figure, axis = plt.subplots(figsize=(6, 6), facecolor="white")
        axis.set_facecolor("white")
        axis.plot(
            np.r_[0.0, self._summary["cumulative_non_event"]],
            np.r_[0.0, self._summary["cumulative_event"]],
            color="steelblue",
        )
        axis.plot([0, 1], [0, 1], linestyle="--", color="grey")
        axis.set(xlabel="Cumulative non-event", ylabel="Cumulative event",
                 title=f"Lorenz curve (Gini={self.gini:.4f})")
        figure.tight_layout()
        plt.close(figure)
        return figure


def compare_distributions(reference, current, method=None, params=None, *,
                          splits=None, epsilon=1e-12):
    """Compare reference and current samples with PSI and KS.

    Parameters
    ----------
    reference, current : array-like
        Samples to compare. Numeric inputs share fitted intervals; categorical
        inputs share the union of observed levels. Missing values are retained.
    method : {"equal_width", "quantile", "custom"} or None, default=None
        Method fitted on ``reference``. The default is ``"quantile"``.
    params : mapping or None, default=None
        Options passed to :func:`binning`, such as ``{"n_bins": 10}`` or
        equal-width range options.
    splits : array-like or None, keyword-only
        Explicit finite increasing cuts, commonly ``fitted.splits`` from MDLP.
        Cannot be combined with ``method`` or non-empty ``params``.
    epsilon : float, default=1e-12
        Positive smoothing used only inside PSI logarithms for empty bins.

    Returns
    -------
    DistributionComparison
        Object with ``psi``, ``ks``, ``splits``, ``summary()`` and
        ``plot(kind="density"|"cumulative")``.

    Examples
    --------
    >>> import varsculpt
    >>> rng = np.random.default_rng(321)
    >>> reference = rng.normal(size=1_000)
    >>> current = rng.normal(loc=0.35, scale=1.1, size=1_000)
    >>> reference[::250] = np.nan
    >>> current[::200] = np.nan
    >>> comparison = varsculpt.compare_distributions(
    ...     reference, current, params={"n_bins": 10})
    >>> comparison.psi >= 0 and comparison.ks >= 0
    True
    >>> table = comparison.summary()
    >>> table.iloc[-1]["bin"], int(table.iloc[-1]["count_current"])
    ('Missing', 5)
    >>> figure = comparison.plot(kind="cumulative")
    """
    reference_array = np.asarray(reference)
    current_array = np.asarray(current)
    categorical_labels = None
    if splits is not None and (method is not None or params):
        raise ValueError("splits no puede combinarse con method o params")
    try:
        numeric_reference = reference_array.astype(np.float64)
        numeric_current = current_array.astype(np.float64)
    except (TypeError, ValueError):
        if splits is not None:
            raise ValueError("splits explícitos requieren muestras numéricas")
        combined = pd.Categorical(np.concatenate([reference_array, current_array]))
        categorical_labels = list(combined.categories)
        mapping = {value: index for index, value in enumerate(categorical_labels)}
        numeric_reference = np.asarray(
            [mapping.get(value, np.nan) for value in reference_array], dtype=np.float64
        )
        numeric_current = np.asarray(
            [mapping.get(value, np.nan) for value in current_array], dtype=np.float64
        )
        method = "custom"
        params = {"splits": np.arange(len(categorical_labels) - 1) + 0.5}
    if splits is None:
        fitted = binning(
            numeric_reference, method="quantile" if method is None else method,
            params=params,
        )
        comparison_splits = fitted.splits
    else:
        comparison_splits = np.asarray(splits, dtype=np.float64)
    native = _compare_native(
        numeric_reference, numeric_current, comparison_splits, float(epsilon)
    )
    table = pd.DataFrame({key: value for key, value in native.items()
                          if key not in {"psi", "ks"}})
    if categorical_labels is not None:
        if len(table) > len(categorical_labels):
            categorical_labels.append("Missing")
        table.insert(0, "level", categorical_labels[: len(table)])
    else:
        table = _add_numeric_bin_columns(table, comparison_splits)
    return DistributionComparison(
        comparison_splits, table, native["psi"], native["ks"]
    )


def lorenz_curve(x, y):
    """Compute cumulative Lorenz/ROC coordinates, AUC and Gini.

    Parameters
    ----------
    x : array-like
        Numeric score; missing scores are ignored.
    y : array-like
        Binary target encoded as zero and one. Both classes are required.

    Returns
    -------
    LorenzResult
        Object with ``auc``, ``gini``, ``summary()`` and ``plot()``.

    Examples
    --------
    >>> import varsculpt
    >>> rng = np.random.default_rng(123)
    >>> score = rng.normal(size=500)
    >>> target = (score + rng.normal(scale=0.9, size=500) > 0).astype(np.int32)
    >>> result = varsculpt.lorenz_curve(score, target)
    >>> 0 < result.gini < 1
    True
    >>> figure = result.plot()
    """
    native = _lorenz_native(
        np.asarray(x, dtype=np.float64), np.asarray(y, dtype=np.int32)
    )
    table = pd.DataFrame({key: value for key, value in native.items()
                          if key not in {"auc", "gini"}})
    return LorenzResult(table, native["auc"], native["gini"])
