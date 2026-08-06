import numpy as np
import pandas as pd
from collections.abc import Mapping

from .preprocess import _native_input_arrays
from ._varsculpt import evaluate_segment as _evaluate_segment_native
from ._varsculpt import mdlp as _mdlp_native
from ._varsculpt import mdlp_full as _mdlp_full_native
from ._varsculpt import mdlp_raw as _mdlp_raw_native
from ._varsculpt import mdlp_full_raw as _mdlp_full_raw_native
from .binning import BinningResult

__all__ = ["evaluate_segment", "mdlp", "mdlp_full", "resum_d"]

_MONO_MAP = {
    "NONE": 0,
    "LOCAL": 1,
    "GLOBAL": 2,
    "LOCALANDGLOBAL": 3,
}


resum_d = BinningResult


def _normalize_params(params):
    if params is None:
        params = {}
    if not isinstance(params, Mapping):
        raise TypeError("params debe ser un mapping (dict, etc.)")

    defaults = dict(
        minobs=10,
        monotonicity="None",
        mono_dir=0,
        alpha_pos=1.0,
        beta_struct=1.0,
        force_first_split=False,
    )
    cfg = {**defaults, **params}

    minobs = int(cfg["minobs"])
    mono_dir = int(cfg["mono_dir"])
    if mono_dir not in (-1, 0, 1):
        raise ValueError("mono_dir debe ser -1, 0 o 1")

    mono_val = cfg["monotonicity"]
    if isinstance(mono_val, str):
        key = mono_val.upper()
        if key not in _MONO_MAP:
            raise ValueError('monotonicity debe ser uno de: "None","Local","Global","LocalAndGlobal" o 0..3')
        monotonicity = _MONO_MAP[key]
    else:
        monotonicity = int(mono_val)
        if monotonicity not in (0, 1, 2, 3):
            raise ValueError('monotonicity debe ser uno de: "None","Local","Global","LocalAndGlobal" o 0..3')

    alpha_pos = float(cfg["alpha_pos"])
    beta_struct = float(cfg["beta_struct"])
    force_first_split = cfg["force_first_split"]
    if not isinstance(force_first_split, (bool, np.bool_)):
        raise TypeError("force_first_split debe ser booleano")
    return (
        minobs, monotonicity, mono_dir, alpha_pos, beta_struct,
        bool(force_first_split),
    )


def _extract_B(B):
    if isinstance(B, pd.DataFrame):
        cols = B.columns
        if not {"pto_corte", "c0", "c1"}.issubset(set(cols)):
            raise ValueError("B debe tener columnas pto_corte, c0, c1")
        return (
            np.asarray(B["pto_corte"], dtype=np.float64),
            np.asarray(B["c0"], dtype=np.int64),
            np.asarray(B["c1"], dtype=np.int64),
        )
    if isinstance(B, Mapping):
        for key in ("pto_corte", "c0", "c1"):
            if key not in B:
                raise ValueError("B debe contener pto_corte, c0 y c1")
        return (
            np.asarray(B["pto_corte"], dtype=np.float64),
            np.asarray(B["c0"], dtype=np.int64),
            np.asarray(B["c1"], dtype=np.int64),
        )
    raise TypeError("B debe ser un DataFrame o mapping con pto_corte, c0, c1")


def evaluate_segment(B, L, R, params=None):
    """Evaluate the best MDLP cut inside one boundary segment.

    Parameters
    ----------
    B : pandas.DataFrame or mapping
        Boundary data with ``pto_corte``, cumulative ``c0`` and cumulative
        ``c1`` arrays, normally returned by :func:`compute_boundaries`.
    L, R : int
        Zero-based inclusive left and right boundary indices.
    params : mapping or None
        Optional ``minobs`` (10), ``monotonicity`` (``"None"``, ``"Local"``,
        ``"Global"`` or ``"LocalAndGlobal"``), ``mono_dir`` (-1, 0 or 1),
        ``alpha_pos`` (1), ``beta_struct`` (1) and ``force_first_split``
        (false). The last option is used by complete MDLP fits, not by this
        single-segment diagnostic.

    Returns
    -------
    dict
        ``found``, ``pto``, ``gain``, ``cost_pos``, ``cost_struct``, ``cost``
        and selected boundary ``idx``. This is an advanced diagnostic API.
    """
    pto_corte, c0, c1 = _extract_B(B)
    minobs, monotonicity, mono_dir, alpha_pos, beta_struct, _ = _normalize_params(params)
    res = _evaluate_segment_native(pto_corte, c0, c1, int(L), int(R), minobs, monotonicity, mono_dir, alpha_pos, beta_struct)
    return dict(
        found=bool(res["found"]),
        pto=float(res["pto"]),
        gain=float(res["gain"]),
        cost_pos=float(res["cost_pos"]),
        cost_struct=float(res["cost_struct"]),
        cost=float(res["cost"]),
        idx=int(res["idx"]),
    )


def mdlp(x, y, sorted=False, params=None, value=None, percentile=50):
    """Run the low-level MDLP strategy and return evaluated cuts.

    Parameters
    ----------
    x, y : array-like
        Numeric feature and binary or continuous target.
    sorted : bool, default=False
        If true, inputs must already be finite, binary and sorted.
    params : mapping or None
        MDLP parameters described by :func:`evaluate_segment`.
    value : float or None, default=None
        Explicit threshold for a non-binary target.
    percentile : float, default=50
        Threshold percentile when ``value`` is absent.

    Returns
    -------
    pandas.DataFrame
        Evaluated cuts with ``found``, ``pto``, ``gain``, ``cost_pos``,
        ``cost_struct``, ``cost`` and ``idx``. Prefer :func:`binning` when a
        reusable fitted object with summary and methods is required.
    """
    if sorted:
        x_arr = np.asarray(x, dtype=np.float64)
        y_arr = np.asarray(y, dtype=np.int32)
        native = _mdlp_native
    else:
        x_arr, y_arr = _native_input_arrays(x, y)
        native = _mdlp_raw_native

    config = _normalize_params(params)
    minobs, monotonicity, mono_dir, alpha_pos, beta_struct, force_first_split = config
    native_args = (
        x_arr, y_arr, minobs, monotonicity, mono_dir, alpha_pos, beta_struct,
        force_first_split,
    )
    res = native(*native_args) if sorted else native(
        *native_args, value, float(percentile)
    )
    return pd.DataFrame(
        {
            "found": res["found"],
            "pto": res["pto"],
            "gain": res["gain"],
            "cost_pos": res["cost_pos"],
            "cost_struct": res["cost_struct"],
            "cost": res["cost"],
            "idx": res["idx"],
        }
    )


def mdlp_full(x, y, sorted=False, params=None, value=None, percentile=50,
              representative="median"):
    """Fit MDLP and build its missing-aware summary in one native call.

    ``representative`` accepts ``"median"`` or ``"mean"``. With raw binary
    targets, preparation, ordering, MDLP and summary remain in C++ and only
    the compact final result crosses back to Python.

    Parameters
    ----------
    x, y : array-like
        Feature and binary or continuous target.
    sorted : bool, default=False
        Declare that inputs are already finite, binary and ordered. The raw
        default is safer and retains missing metadata.
    params : mapping or None
        ``minobs`` (10), ``monotonicity``, ``mono_dir``, ``alpha_pos``,
        ``beta_struct`` and ``force_first_split`` (false). When enabled and
        no cut passes MDLP, the valid root candidate becomes the only split.
    value : float or None
        Explicit threshold for a non-binary target.
    percentile : float, default=50
        Threshold percentile when ``value`` is absent.
    representative : {"median", "mean"}, default="median"
        Statistic stored for each regular interval.

    Returns
    -------
    BinningResult
        MDLP fit with ``strategy``, ``splits``, ``metadata`` and the methods
        ``summary()``, ``plot()``, ``transform()``, ``membership()``,
        ``gain()`` and ``full()``.

    Examples
    --------
    >>> import varsculpt
    >>> rng = np.random.default_rng(123)
    >>> x = rng.normal(size=1_000)
    >>> y = (x + rng.normal(scale=0.7, size=x.size) > 0).astype(np.int32)
    >>> x[::200] = np.nan
    >>> result = varsculpt.mdlp_full(x, y, params={"minobs": 20})
    >>> len(result.splits) >= 2
    True
    >>> int(result.summary().iloc[-1]["count"])
    5
    """
    if sorted:
        x_arr = np.asarray(x, dtype=np.float64)
        y_arr = np.asarray(y, dtype=np.int32)
        native = _mdlp_full_native
    else:
        x_arr, y_arr = _native_input_arrays(x, y)
        native = _mdlp_full_raw_native

    config = _normalize_params(params)
    minobs, monotonicity, mono_dir, alpha_pos, beta_struct, force_first_split = config
    native_args = (
        x_arr, y_arr, minobs, monotonicity, mono_dir, alpha_pos, beta_struct,
        force_first_split,
    )
    res = native(*native_args) if sorted else native(
        *native_args, value, float(percentile), str(representative).lower()
    )
    mdlp_df = pd.DataFrame(
        {
            "found": res["mdlp"]["found"],
            "pto": res["mdlp"]["pto"],
            "gain": res["mdlp"]["gain"],
            "cost_pos": res["mdlp"]["cost_pos"],
            "cost_struct": res["mdlp"]["cost_struct"],
            "cost": res["mdlp"]["cost"],
            "idx": res["mdlp"]["idx"],
        }
    )
    # The algorithm records accepted cuts in exploration order. Public cuts
    # are ordered because every downstream binning operation requires that
    # interval representation; the strategy table preserves core order.
    accepted_splits = np.sort(
        mdlp_df.loc[mdlp_df["found"], "pto"].to_numpy()
    )
    if sorted:
        # The low-level sorted API has no access to discarded missing rows.
        summary_data = {
            "left": res["summary"]["left"], "right": res["summary"]["right"],
            "c0": res["summary"]["c0"], "c1": res["summary"]["c1"],
            "count": res["summary"]["total"],
            "event_rate": res["summary"]["p1"],
        }
        common_summary = pd.DataFrame(summary_data)
        total = common_summary["count"].sum()
        common_summary["percentage"] = (
            common_summary["count"] / total if total else 0.0
        )
        common_summary["representative"] = np.nan
    else:
        common_summary = pd.DataFrame(res["summary"])
    # ``total`` remains as the historical count alias. ``p1`` is deliberately
    # not exposed because ``event_rate`` contains exactly the same value.
    common_summary["total"] = common_summary["count"]
    return BinningResult(
        "mdlp", accepted_splits, mdlp_df, common_summary,
        {
            "n_bins": len(common_summary), "has_target": True,
            "force_first_split": force_first_split,
            **({} if sorted else dict(res["metadata"])),
        },
    )
