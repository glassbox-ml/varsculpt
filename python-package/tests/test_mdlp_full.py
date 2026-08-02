import numpy as np
import pandas as pd
import varsculpt
import pytest


def test_mdlp_full_basic():
    x = np.array([1.0, 1.0, 2.0, 3.0, 4.0])
    y = np.array([0, 0, 1, 1, 1], dtype=np.int32)
    result = varsculpt.mdlp_full(x, y, sorted=False, params={"minobs": 1})

    assert isinstance(result, varsculpt.resum_d)
    assert isinstance(result.strategy, pd.DataFrame)
    assert "found" in result.strategy.columns
    assert len(result.summary()) >= 1
    assert {"left", "right", "c0", "c1", "total", "event_rate"}.issubset(result.summary().columns)
    assert "p1" not in result.summary().columns
    assert result.full()["strategy"] is result.strategy


def test_mdlp_full_summary_retains_missing_x():
    result = varsculpt.mdlp_full(
        [0.0, 1.0, 2.0, np.nan], [0, 0, 1, 1], params={"minobs": 1}
    )
    missing = result.summary().iloc[-1]
    assert np.isnan(missing["left"]) and missing["count"] == 1
    assert missing["event_rate"] == 1.0
    assert result.metadata["n_input"] == 4
    assert result.metadata["n_used"] == 3
    assert result.metadata["n_missing_x"] == 1
    assert result.full()["summary"] is result.summary()


def test_raw_native_route_matches_explicit_preparation_exactly():
    x = np.array([3.0, np.nan, -1.0, 0.0, 2.0, 1.0, 4.0, -2.0])
    y = np.array([1, 0, 0, 0, 1, 1, 1, 0], dtype=np.int32)
    params = {"minobs": 1}
    prepared = varsculpt.preprocess_data(x, y)

    raw = varsculpt.mdlp(x, y, sorted=False, params=params)
    explicit = varsculpt.mdlp(prepared.x, prepared.y, sorted=True, params=params)
    pd.testing.assert_frame_equal(raw, explicit, check_exact=True)

    raw_boundaries = varsculpt.compute_boundaries(x, y, sorted=False)
    explicit_boundaries = varsculpt.compute_boundaries(
        prepared.x, prepared.y, sorted=True
    )
    pd.testing.assert_frame_equal(raw_boundaries, explicit_boundaries,
                                  check_exact=True)


def test_mdlp_representative_is_computed_natively():
    result = varsculpt.mdlp_full(
        [0.0, 1.0, 10.0], [0, 0, 1], params={"minobs": 10},
        representative="mean",
    )
    assert result.summary().iloc[0]["representative"] == pytest.approx(11 / 3)


def test_all_missing_x_is_summarized_without_entering_mdlp():
    result = varsculpt.mdlp_full([np.nan, np.nan], [0, 1])
    assert result.strategy.empty
    assert len(result.summary()) == 1
    missing = result.summary().iloc[0]
    assert missing["count"] == 2
    assert missing["c0"] == 1 and missing["c1"] == 1
    assert missing["event_rate"] == 0.5
    assert result.metadata["n_used"] == 0


def test_mdlp_full_plot():
    plt = pytest.importorskip("matplotlib.pyplot")
    result = varsculpt.mdlp_full([1.0, 2.0, 3.0], [0, 1, 1], params={"minobs": 1})

    figure = result.plot()

    assert len(figure.axes) == 2
    assert figure.number not in plt.get_fignums()
    plt.close(figure)
