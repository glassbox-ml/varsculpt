"""Categorical conveniences; aggregation remains in the native binning core."""

import numpy as np
import pandas as pd

from .binning import binning

__all__ = ["categorical_summary", "order_levels", "as_ordinal"]


def categorical_summary(values, y, order=False):
    """Summarize categories against a binary or continuous target.

    Parameters
    ----------
    values : array-like
        Category values, including optional missing observations.
    y : array-like
        Equal-length binary or continuous target.
    order : bool, default=False
        Sort rows increasingly by event rate or target mean.

    Returns
    -------
    pandas.DataFrame
        Category level, counts, percentages and target statistics, with a
        separate ``Missing`` level when required.

    Examples
    --------
    >>> import varsculpt
    >>> table = varsculpt.categorical_summary(["b", "a", "b"], [1, 0, 1])
    >>> table[["level", "count"]].to_dict("records")
    [{'level': 'a', 'count': 1}, {'level': 'b', 'count': 2}]
    """
    categorical = pd.Categorical(values)
    codes = categorical.codes.astype(np.float64)
    codes[codes < 0] = np.nan
    splits = np.arange(len(categorical.categories) - 1, dtype=np.float64) + 0.5
    result = binning(codes, y, method="custom", params={"splits": splits})
    labels = list(categorical.categories)
    if len(result.summary()) > len(labels):
        labels.append("Missing")
    table = result.summary().copy()
    table.insert(0, "level", labels[: len(table)])
    if order:
        statistic = "event_rate" if "event_rate" in table else "target_mean"
        table = table.sort_values(statistic, kind="stable").reset_index(drop=True)
    return table


def order_levels(values, y):
    """Return non-missing levels ordered by event rate or target mean.

    ``values`` and equal-length target ``y`` are passed to
    :func:`categorical_summary`. The return value is a Python list.
    """
    table = categorical_summary(values, y, order=True)
    return table.loc[table["level"] != "Missing", "level"].tolist()


def as_ordinal(values, y, levels=None):
    """Encode categories as zero-based ordered integers.

    Parameters
    ----------
    values : array-like
        Categories to encode.
    y : array-like
        Target used to learn the order when ``levels`` is absent.
    levels : sequence or None, default=None
        Explicit category order; otherwise learned from ``values`` and ``y``.

    Returns
    -------
    numpy.ndarray
        Zero-based integer codes. Unknown and missing values receive ``-1``.
    """
    if levels is None:
        levels = order_levels(values, y)
    mapping = {level: index for index, level in enumerate(levels)}
    return np.asarray([mapping.get(value, -1) for value in values], dtype=np.int64)
