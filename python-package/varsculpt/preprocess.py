import numpy as np
import pandas as pd
from pandas.api.types import CategoricalDtype
from collections import namedtuple
from ._varsculpt import preprocess_data_native

__all__ = ["preprocess_data"]

PreprocessResult = namedtuple("PreprocessResult", ["x", "y"])


def _as_numeric(array_like):
    # acepta pandas Series/Categorical/Index o secuencias
    if isinstance(array_like, (pd.Series, pd.Index)):
        return array_like.to_numpy()
    if isinstance(array_like, pd.Categorical):
        return array_like.to_numpy()
    return array_like


def _maybe_categorical_codes(y):
    if isinstance(y, (pd.Series, pd.Index)) and isinstance(y.dtype, CategoricalDtype):
        return y.cat.codes.to_numpy()
    if isinstance(y, pd.Categorical):
        return y.codes
    return y


def _native_input_arrays(x, y):
    """Return contiguous-compatible numeric inputs without fitting anything."""
    x_arr = np.asarray(_as_numeric(x), dtype=np.float64)
    categorical = (
        isinstance(y, (pd.Series, pd.Index)) and
        isinstance(y.dtype, CategoricalDtype)
    ) or isinstance(y, pd.Categorical)
    if isinstance(y, (pd.Series, pd.Index)) and isinstance(y.dtype, CategoricalDtype):
        if len(y.dtype.categories) != 2:
            raise ValueError("la clase factor/categorical debe tener exactamente 2 niveles")
    if isinstance(y, pd.Categorical) and len(y.categories) != 2:
        raise ValueError("la clase factor/categorical debe tener exactamente 2 niveles")
    y_arr = _maybe_categorical_codes(y)
    y_arr = np.asarray(_as_numeric(y_arr))
    if categorical and np.issubdtype(
        y_arr.dtype, np.signedinteger
    ):
        y_arr = y_arr.astype(np.float64, copy=False)
        y_arr[y_arr < 0] = np.nan
    if y_arr.dtype == np.bool_:
        y_arr = y_arr.astype(np.int32, copy=False)
    return x_arr, y_arr.astype(np.float64, copy=False)


def preprocess_data(x, y, value=None, percentile=50):
    """Filter, binarize and stably order inputs for low-level MDLP calls.

    Parameters
    ----------
    x : array-like
        Numeric feature.
    y : array-like
        Binary, boolean, continuous or two-level pandas categorical target.
    value : float or None, default=None
        Explicit threshold for a non-binary target; values strictly above it
        become one.
    percentile : float, default=50
        Percentile used as threshold when ``value`` is absent.

    Returns
    -------
    PreprocessResult
        Named tuple ``(x, y)`` containing finite paired observations, sorted by
        ``x`` with ``y`` as stable tie-breaker. ``y`` is integer zero/one.

    Notes
    -----
    Most users should call :func:`binning`; this function is exposed for
    diagnostics and advanced low-level workflows.

    Examples
    --------
    >>> import varsculpt
    >>> prepared = varsculpt.preprocess_data([3, float("nan"), 1, 2],
    ...                                      [1, 0, 0, 1])
    >>> prepared.x.tolist(), prepared.y.tolist()
    ([1.0, 2.0, 3.0], [0, 1, 1])
    """
    x_arr, y_arr = _native_input_arrays(x, y)

    res = preprocess_data_native(x_arr, y_arr, value, float(percentile))
    return PreprocessResult(
        res["x"],
        res["y"],
    )
