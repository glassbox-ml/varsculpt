import numpy as np
import pandas as pd
from .preprocess import _native_input_arrays
from ._varsculpt import compute_boundaries as _compute_boundaries_native
from ._varsculpt import compute_boundaries_raw as _compute_boundaries_raw_native

__all__ = ["compute_boundaries"]


def compute_boundaries(x, y, sorted=False, value=None, percentile=50):
    """Build cumulative class-count boundaries used internally by MDLP.

    Parameters
    ----------
    x, y : array-like
        Feature and binary/convertible target with equal lengths.
    sorted : bool, default=False
        If true, inputs must already be finite, binary and ordered exactly as
        returned by :func:`preprocess_data`.
    value : float or None, default=None
        Explicit target threshold when raw ``y`` is not binary.
    percentile : float, default=50
        Threshold percentile used when ``value`` is absent.

    Returns
    -------
    pandas.DataFrame
        Columns ``pto_corte``, cumulative ``c0`` and cumulative ``c1``.

    Notes
    -----
    This is an advanced diagnostic API. :func:`binning` and :func:`mdlp_full`
    already perform boundary construction internally without wrapper rescans.

    Examples
    --------
    >>> import varsculpt
    >>> boundaries = varsculpt.compute_boundaries([5, 1, 3, 2, 4, 6],
    ...                                          [1, 0, 0, 0, 1, 1])
    >>> boundaries.shape[0] > 0
    True
    """
    if sorted:
        x_arr = np.asarray(x, dtype=np.float64)
        y_arr = np.asarray(y, dtype=np.int32)
        res = _compute_boundaries_native(x_arr, y_arr, True)
    else:
        x_arr, y_arr = _native_input_arrays(x, y)
        res = _compute_boundaries_raw_native(
            x_arr, y_arr, value, float(percentile)
        )
    return pd.DataFrame(
        {
            "pto_corte": res["pto_corte"],
            "c0": res["c0"],
            "c1": res["c1"],
        }
    )
