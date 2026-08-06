"""Public, method-independent binning API.

Numerical work is delegated to the native C++ extension.  This module only
normalizes Python arguments and presents native arrays as pandas objects.
"""

from collections.abc import Mapping

import numpy as np
import pandas as pd

from ._varsculpt import binning_splits as _binning_splits_native
from ._varsculpt import binning_summary_binary as _binning_summary_native
from ._varsculpt import binning_summary_continuous as _binning_summary_continuous_native
from ._varsculpt import binning_transform as _binning_transform_native
from ._varsculpt import aggregate_membership_native as _aggregate_membership_native
from ._varsculpt import membership_native as _membership_native

__all__ = ["BinningResult", "binning"]

_METHODS = {"mdlp", "equal_width", "quantile", "custom"}


class BinningResult:
    """A fitted discretization returned by :func:`binning` or :func:`mdlp_full`.

    Users normally create this class through :func:`binning`, not by calling
    the constructor.  It stores only compact fitted results; the original
    observations are not retained.

    Attributes
    ----------
    method : str
        Fitted method: ``"mdlp"``, ``"equal_width"``, ``"quantile"`` or
        ``"custom"``.
    splits : numpy.ndarray
        Sorted finite cut points. Intervals follow ``(left, right]``.
    strategy : pandas.DataFrame
        Method-specific fitting details. MDLP exposes evaluated candidates;
        unsupervised methods expose the selected cuts.
    metadata : dict
        Compact information such as target type, input counts and missing
        counts when available.

    Notes
    -----
    Use :meth:`summary` for the per-bin table, :meth:`plot` for the standard
    diagnostic, :meth:`transform` to apply the fit to new data, and
    :meth:`full` to retrieve every component.

    Examples
    --------
    >>> import varsculpt
    >>> rng = np.random.default_rng(123)
    >>> x = rng.normal(size=500)
    >>> x[::100] = np.nan
    >>> fit = varsculpt.binning(x, method="equal_width",
    ...                         params={"n_bins": 5, "range": "iqr"})
    >>> fit.method == "equal_width" and len(fit.splits) == 4
    True
    >>> float(fit.summary().iloc[-1]["count"])
    5.0
    """

    def __init__(self, method, splits, strategy, summary, metadata=None):
        self.method = method
        self.splits = np.asarray(splits, dtype=np.float64)
        self.strategy = strategy
        self._summary = summary
        self.metadata = {} if metadata is None else dict(metadata)

    def _missing_mask(self):
        """Identify the dedicated missing bin without confusing empty bins."""
        return self._summary["left"].isna() & self._summary["right"].isna()

    def summary(self, include_missing=True):
        """Return one row per fitted bin.

        Parameters
        ----------
        include_missing : bool, default=True
            Include the dedicated ``Missing`` row when the training data
            contained missing values.

        Returns
        -------
        pandas.DataFrame
            Always includes interval bounds, counts, percentages and a
            representative value. Binary targets add ``c0``, ``c1`` and
            ``event_rate``; continuous targets add mean and quartiles.
        """
        if include_missing:
            return self._summary
        return self._summary.loc[~self._missing_mask()].reset_index(drop=True)

    def membership(self, x, include_missing=True):
        """Calculate fuzzy membership weights for new values.

        Parameters
        ----------
        x : array-like
            Numeric values to transform.
        include_missing : bool, default=True
            Keep the final column reserved for missing observations.

        Returns
        -------
        numpy.ndarray
            Matrix with one row per value and one column per regular bin, plus
            the optional missing column. Every row sums to one.
        """
        regular = ~self._missing_mask() & self._summary["representative"].notna()
        representatives = self._summary.loc[regular, "representative"].to_numpy()
        matrix = _membership_native(np.asarray(x, dtype=np.float64), representatives)
        return matrix if include_missing else matrix[:, :-1]

    def transform(self, x, output="indices", include_missing=True, missing_value=None):
        """Apply the fitted discretization to new values.

        Parameters
        ----------
        x : array-like
            Numeric values, including ``NaN`` when present.
        output : str, default="indices"
            ``"indices"`` returns zero-based crisp bin codes (missing is
            ``-1``); ``"membership"`` returns fuzzy weights;
            ``"representative"`` returns the learned representative;
            ``"event_rate"`` returns the fuzzy-weighted binary rate;
            ``"target_mean"``, ``"target_p25"``, ``"target_median"`` and
            ``"target_p75"`` use continuous-target summaries; and
            ``"standardized"`` standardizes the available target statistic.
        include_missing : bool, default=True
            Include the missing column for ``output="membership"``.
        missing_value : float or None, default=None
            Optional replacement for missing results. Learned missing-bin
            target statistics remain the default for aggregated target output.

        Returns
        -------
        numpy.ndarray
            One-dimensional values except for ``membership``, which returns a
            two-dimensional matrix.
        """
        x_array = np.asarray(x, dtype=np.float64)
        codes = _binning_transform_native(x_array, self.splits)
        if output == "indices":
            return codes
        membership = self.membership(x_array, include_missing=True)
        if output == "membership":
            return membership if include_missing else membership[:, :-1]
        missing_mask = self._missing_mask()
        regular_rows = ~missing_mask
        if output == "representative":
            values = self._summary.loc[regular_rows, "representative"].to_numpy(
                dtype=np.float64
            )
            transformed = np.full(x_array.shape, np.nan, dtype=np.float64)
            valid = codes >= 0
            transformed[valid] = values[codes[valid]]
            if missing_value is not None:
                transformed[codes < 0] = float(missing_value)
            return transformed
        target_outputs = {"target_mean", "target_p25", "target_median", "target_p75"}
        if output in {"event_rate", "standardized"} | target_outputs:
            if output in target_outputs:
                column = output
            elif output == "standardized":
                column = next(
                    (name for name in ("event_rate", "target_mean")
                     if name in self._summary),
                    "representative",
                )
            else:
                column = "event_rate"
            if column not in self._summary:
                raise ValueError(f"{column} no está disponible en este resultado")
            membership_rows = regular_rows & self._summary["representative"].notna()
            values = self._summary.loc[membership_rows, column].fillna(0.0).to_numpy(
                dtype=np.float64
            )
            missing = self._summary.loc[missing_mask, column].dropna().to_numpy(
                dtype=np.float64
            )
            missing_result = missing[0] if missing.size else 0.0
            if missing_value is not None:
                missing_result = float(missing_value)
            values = np.append(values, missing_result)
            return _aggregate_membership_native(
                membership, values, output == "standardized"
            )
        raise ValueError(
            "output debe ser indices, membership, representative, event_rate, "
            "target_mean/target_p25/target_median/target_p75 o standardized"
        )

    def full(self):
        """Return all fitted components without copying the original data.

        Returns
        -------
        dict
            Keys are ``method``, ``splits``, ``strategy``, ``summary`` and
            ``metadata``.
        """
        return {
            "method": self.method,
            "splits": self.splits,
            "strategy": self.strategy,
            "summary": self._summary,
            "metadata": self.metadata,
        }

    def gain(self):
        """Summarize information gains accepted by MDLP.

        Returns
        -------
        dict
            ``n``, ``total``, ``mean``, ``min`` and ``max``. Non-MDLP fits and
            MDLP fits without accepted cuts return zeros.
        """
        if "gain" not in self.strategy:
            return {"n": 0, "total": 0.0, "mean": 0.0, "min": 0.0, "max": 0.0}
        rows = self.strategy
        if "found" in rows:
            rows = rows.loc[rows["found"]]
        values = rows["gain"].dropna()
        if values.empty:
            return {"n": 0, "total": 0.0, "mean": 0.0, "min": 0.0, "max": 0.0}
        return {
            "n": int(values.size), "total": float(values.sum()),
            "mean": float(values.mean()), "min": float(values.min()),
            "max": float(values.max()),
        }

    def plot(self, include_missing=True):
        """Plot bin sizes and target rate, including missing values by default.

        Binary event rates use the secondary axis and are formatted as
        percentages, following the presentation of the historical VarSculpt plot.

        Parameters
        ----------
        include_missing : bool, default=True
            Display the dedicated missing bin when available.

        Returns
        -------
        matplotlib.figure.Figure
            A closed figure that can be displayed by a notebook or further
            customized through ``figure.axes``.
        """
        import matplotlib.pyplot as plt
        from matplotlib.ticker import PercentFormatter

        summary = self.summary(include_missing=include_missing)
        count_column = "count" if "count" in summary else "total"
        rate_column = "event_rate"
        positions = np.arange(len(summary))
        figure, axis = plt.subplots(figsize=(8, 4), facecolor="white")
        axis.set_facecolor("white")
        axis.bar(positions, summary[count_column], color="steelblue", alpha=0.7)
        axis.set_ylabel("Count")
        axis.set_xticks(positions)
        labels = []
        for left, right in zip(summary["left"], summary["right"]):
            if np.isnan(left) or np.isnan(right):
                labels.append("Missing")
                continue
            left_text = "-Inf" if not np.isfinite(left) else f"{left:.2f}"
            right_text = "+Inf" if not np.isfinite(right) else f"{right:.2f}"
            labels.append(f"({left_text}, {right_text}]")
        axis.set_xticklabels(labels, rotation=45, ha="right")
        if rate_column in summary:
            rate_axis = axis.twinx()
            rate_axis.set_facecolor("none")
            rate_axis.plot(
                positions, summary[rate_column], color="firebrick", marker="o"
            )
            rate_axis.set_ylim(0.0, 1.08)
            rate_axis.set_yticks(np.linspace(0.0, 1.0, 6))
            rate_axis.yaxis.set_major_formatter(PercentFormatter(xmax=1.0))
            rate_axis.set_ylabel("Event rate (%)")
            for position, rate in zip(positions, summary[rate_column]):
                if np.isfinite(rate):
                    rate_axis.annotate(
                        f"{rate:.1%}", (position, rate), xytext=(0, 7),
                        textcoords="offset points", ha="center",
                        color="firebrick", fontsize=9, fontweight="bold",
                    )
        axis.set_title(f"Binning ({self.method})")
        figure.tight_layout()
        plt.close(figure)
        return figure


def _options(params):
    if params is None:
        return {}
    if not isinstance(params, Mapping):
        raise TypeError("params debe ser un mapping (dict, etc.)")
    return dict(params)


def _target_type(y):
    values = np.asarray(y)
    finite = values[~pd.isna(values)]
    try:
        numeric = finite.astype(np.float64)
    except (TypeError, ValueError):
        return "binary" if np.unique(finite).size == 2 else "categorical"
    return "binary" if np.all(np.isin(numeric, [0.0, 1.0])) else "continuous"


def binning(x, y=None, method="mdlp", params=None, value=None, percentile=50):
    """Fit a discretization and return a reusable :class:`BinningResult`.

    Parameters
    ----------
    x : array-like
        Numeric feature to discretize. Missing values are excluded while cuts
        are fitted and retained in a dedicated summary/transform bin.
    y : array-like or None, default=None
        Optional binary or continuous target. It is required by ``mdlp`` and
        enriches summaries for the unsupervised methods.
    method : {"mdlp", "equal_width", "quantile", "custom"}, default="mdlp"
        Discretization algorithm. ``mdlp`` is supervised; the others learn
        cuts from ``x`` only.
    params : mapping or None, default=None
        Method options. ``mdlp`` accepts ``minobs``, ``monotonicity``,
        ``mono_dir``, ``alpha_pos``, ``beta_struct``, ``force_first_split``
        and ``representative``. If enabled, ``force_first_split`` keeps the
        valid root candidate when no cut passes the MDLP stopping criterion.
        ``quantile`` accepts ``n_bins``. ``custom`` requires ``splits``.
        ``equal_width`` accepts ``n_bins`` and ``range`` (``"full"``,
        ``"quantile"`` or ``"iqr"``); quantile ranges also accept
        ``lower_quantile``/``upper_quantile`` and IQR accepts ``k``.
    value : float or None, default=None
        Explicit threshold used to binarize a non-binary target for MDLP.
    percentile : float, default=50
        Target percentile used as the MDLP threshold when ``value`` is absent.

    Returns
    -------
    BinningResult
        Fitted object with ``summary()``, ``plot()``, ``transform()``,
        ``membership()``, ``gain()`` and ``full()`` methods.

    Examples
    --------
    >>> import varsculpt
    >>> rng = np.random.default_rng(123)
    >>> x = rng.normal(size=1_000)
    >>> y = (x + rng.normal(scale=0.7, size=x.size) > 0).astype(np.int32)
    >>> x[::200] = np.nan
    >>> fit = varsculpt.binning(x, y, method="mdlp",
    ...                         params={"minobs": 20})
    >>> fit.method == "mdlp" and len(fit.splits) >= 2
    True
    >>> float(fit.summary().iloc[-1]["count"])
    5.0
    >>> int(fit.transform([-1.0, 0.0, 1.0, float("nan")], output="indices")[-1])
    -1

    >>> custom = varsculpt.binning([0, 1, 2, 3], method="custom",
    ...                            params={"splits": [1.5]})
    >>> custom.splits
    array([1.5])
    """
    method = str(method).lower()
    if method not in _METHODS:
        raise ValueError(f"method debe ser uno de: {', '.join(sorted(_METHODS))}")
    options = _options(params)

    if method == "mdlp":
        if y is None:
            raise ValueError("y es obligatorio cuando method='mdlp'")
        # Local import avoids a module cycle and preserves the validated MDLP path.
        from .mdlp import mdlp_full

        result = mdlp_full(
            x, y, sorted=False, params=options, value=value,
            percentile=percentile,
            representative=str(options.get("representative", "median")).lower(),
        )
        target_type = (
            "binary" if result.metadata.get("target_was_binary", True)
            else "continuous"
        )
        if target_type == "continuous":
            raw_target = np.asarray(y)
            result._summary = pd.DataFrame(
                _binning_summary_continuous_native(
                    np.asarray(x, dtype=np.float64),
                    np.asarray(y, dtype=np.float64), result.splits
                )
            )
            result.metadata["target_type"] = "continuous"
        else:
            result.metadata["target_type"] = "binary"
        return result

    x_array = np.asarray(x, dtype=np.float64)
    n_bins = int(options.get("n_bins", 5))
    width_range = str(options.get("range", "full")).lower()
    lower_quantile = float(options.get("lower_quantile", 0.05))
    upper_quantile = float(options.get("upper_quantile", 0.95))
    iqr_k = float(options.get("k", 1.5))
    custom_splits = np.asarray(options.get("splits", []), dtype=np.float64)
    representative = str(options.get("representative", "median")).lower()
    splits = _binning_splits_native(
        x_array, method, n_bins, width_range, lower_quantile, upper_quantile,
        iqr_k, custom_splits
    )

    has_target = y is not None
    target_type = None
    if has_target:
        raw_target = np.asarray(y)
        if raw_target.size != x_array.size:
            raise ValueError("x e y deben tener la misma longitud")
        target_type = _target_type(raw_target)
        if target_type == "categorical":
            raise ValueError("y categórico debe tener exactamente dos niveles")
    if not has_target:
        y_array = np.zeros(x_array.size, dtype=np.int32)
        native_summary = _binning_summary_native(
            x_array, y_array, splits, representative
        )
    elif target_type == "binary":
        valid_target = ~pd.isna(raw_target)
        try:
            y_array = np.asarray(raw_target[valid_target], dtype=np.int32)
        except (TypeError, ValueError):
            y_array = pd.Categorical(raw_target[valid_target]).codes.astype(np.int32)
        native_summary = _binning_summary_native(
            x_array[valid_target], y_array, splits, representative
        )
    else:
        native_summary = _binning_summary_continuous_native(
            x_array, np.asarray(raw_target, dtype=np.float64), splits, representative
        )
    summary = pd.DataFrame(native_summary)
    if not has_target:
        summary = summary.drop(columns=["c0", "c1", "event_rate"])

    strategy = pd.DataFrame({"split": splits})
    metadata = {
        "n_bins": len(splits) + 1,
        "has_target": has_target,
        "target_type": target_type,
    }
    if method == "equal_width":
        metadata["range"] = width_range
    return BinningResult(method, splits, strategy, summary, metadata)
