import numpy as np
import pytest

import varsculpt


@pytest.mark.parametrize(
    ("method", "expected"),
    [
        ("equal_width", [1.5]),
        ("quantile", [1.5]),
        ("custom", [1.5]),
    ],
)
def test_binning_methods(method, expected):
    params = {"n_bins": 2}
    if method == "custom":
        params["splits"] = expected
    result = varsculpt.binning([0.0, 1.0, 2.0, 3.0], [0, 0, 1, 1], method, params)

    assert isinstance(result, varsculpt.BinningResult)
    np.testing.assert_allclose(result.splits, expected)
    np.testing.assert_array_equal(result.transform([0.0, 1.5, 3.0]), [0, 0, 1])
    assert result.summary()["count"].tolist() == [2, 2]
    assert result.summary()["event_rate"].tolist() == [0.0, 1.0]


def test_unsupervised_binning_drops_target_columns_and_handles_missing():
    result = varsculpt.binning([0.0, 1.0, np.nan, 3.0], method="quantile", params={"n_bins": 2})

    assert "event_rate" not in result.summary()
    assert result.summary()["count"].sum() == 4
    np.testing.assert_array_equal(result.transform([np.nan]), [-1])


def test_mdlp_dispatch_uses_general_result():
    result = varsculpt.binning(
        [1.0, 1.0, 2.0, 3.0], [0, 0, 1, 1], method="mdlp", params={"minobs": 1}
    )

    assert result.method == "mdlp"
    assert isinstance(result, varsculpt.BinningResult)


def test_unknown_method_is_rejected():
    with pytest.raises(ValueError, match="method"):
        varsculpt.binning([1.0], method="unknown")


def test_equal_width_range_strategies_and_iqr_outliers():
    x = [0.0, 1.0, 2.0, 3.0, 100.0, np.nan]
    robust = varsculpt.binning(
        x, method="equal_width",
        params={"n_bins": 3, "range": "iqr", "k": 1.5},
    )
    np.testing.assert_allclose(robust.splits, [2.0, 4.0])
    assert robust.metadata["range"] == "iqr"

    quantile_range = varsculpt.binning(
        [0.0, 1.0, 2.0, 3.0], method="equal_width",
        params={"n_bins": 2, "range": "quantile",
                "lower_quantile": 0.25, "upper_quantile": 0.75},
    )
    np.testing.assert_allclose(quantile_range.splits, [1.5])


def test_equal_width_full_is_independent_of_input_order_and_non_finite_values():
    random = np.random.default_rng(20260809).normal(size=1_000)
    expected = varsculpt.binning(
        random, method="equal_width", params={"n_bins": 7, "range": "full"}
    ).splits

    for values in (np.sort(random), np.sort(random)[::-1]):
        result = varsculpt.binning(
            values, method="equal_width", params={"n_bins": 7, "range": "full"}
        )
        np.testing.assert_array_equal(result.splits, expected)

    with_non_finite = np.concatenate(([np.nan, -np.inf], random, [np.inf]))
    result = varsculpt.binning(
        with_non_finite, method="equal_width",
        params={"n_bins": 7, "range": "full"},
    )
    np.testing.assert_array_equal(result.splits, expected)


def test_equal_width_full_repeated_values_match_finite_extrema():
    result = varsculpt.binning(
        [1, 1, 1, 4, 4, 4], method="equal_width",
        params={"n_bins": 3, "range": "full"},
    )
    np.testing.assert_array_equal(result.splits, [2.0, 3.0])


def test_equal_width_full_matches_sklearn_uniform_boundaries():
    preprocessing = pytest.importorskip("sklearn.preprocessing")
    x = np.random.default_rng(20260809).normal(size=1_000)
    expected = preprocessing.KBinsDiscretizer(
        n_bins=7, encode="ordinal", strategy="uniform", subsample=None,
    ).fit(x.reshape(-1, 1)).bin_edges_[0][1:-1]
    result = varsculpt.binning(
        x, method="equal_width", params={"n_bins": 7, "range": "full"}
    )
    np.testing.assert_array_equal(result.splits, expected)


@pytest.mark.parametrize(
    "params",
    [
        {"range": "unknown"},
        {"range": "iqr", "k": -1},
        {"range": "quantile", "lower_quantile": 0.8, "upper_quantile": 0.2},
    ],
)
def test_equal_width_rejects_invalid_range_options(params):
    with pytest.raises((ValueError, RuntimeError)):
        varsculpt.binning([0.0, 1.0, 2.0], method="equal_width", params=params)


def test_custom_splits_must_be_strictly_increasing():
    with pytest.raises((ValueError, RuntimeError), match="crecientes"):
        varsculpt.binning(
            [0.0, 1.0], method="custom", params={"splits": [2.0, 1.0]}
        )


@pytest.mark.parametrize("method", ["quantile", "equal_width"])
@pytest.mark.parametrize("width_range", ["full", "iqr", "quantile"])
def test_constant_values_produce_one_regular_bin(method, width_range):
    x = np.ones(20)
    params = {"n_bins": 5}
    if method == "equal_width":
        params["range"] = width_range

    result = varsculpt.binning(x, method=method, params=params)
    summary = result.summary()

    assert result.splits.size == 0
    assert len(summary) == 1
    assert summary["count"].sum() == 20
    assert summary["percentage"].sum() == pytest.approx(1.0)
    assert (summary["count"] > 0).all()
    np.testing.assert_array_equal(result.transform(x), np.zeros(20))


@pytest.mark.parametrize(
    ("x", "expected_counts"),
    [
        (np.array([1.0, 1.0, 1.0, np.nan]), [3, 1]),
        (np.array([1.0]), [1]),
        (np.array([1.0, np.nan]), [1, 1]),
    ],
)
def test_quantile_minimal_degenerate_inputs(x, expected_counts):
    result = varsculpt.binning(x, method="quantile", params={"n_bins": 5})
    assert result.splits.size == 0
    assert result.summary()["count"].tolist() == expected_counts


@pytest.mark.parametrize("n_bins", [3, 5])
def test_quantile_repeated_values_keep_useful_minimum_cut(n_bins):
    x = np.array([1, 1, 1, 2, 2, 2], dtype=float)
    result = varsculpt.binning(x, method="quantile", params={"n_bins": n_bins})
    np.testing.assert_array_equal(result.splits, [1.0])
    assert result.summary()["count"].tolist() == [3, 3]


def test_quantile_skewed_repeated_values_keep_minimum_cut():
    x = np.array([0] * 90 + [1] * 10, dtype=float)
    result = varsculpt.binning(x, method="quantile", params={"n_bins": 5})
    np.testing.assert_array_equal(result.splits, [0.0])
    assert result.summary()["count"].tolist() == [90, 10]


def test_quantile_three_repeated_values_keep_ordered_useful_cuts():
    x = np.array([1, 1, 2, 2, 3, 3], dtype=float)
    result = varsculpt.binning(x, method="quantile", params={"n_bins": 5})
    np.testing.assert_array_equal(result.splits, [1.0, 2.0])
    assert result.summary()["count"].tolist() == [2, 2, 2]


def test_quantile_continuous_values_keep_previous_splits():
    x = np.random.default_rng(20260808).normal(size=100)
    result = varsculpt.binning(x, method="quantile", params={"n_bins": 5})
    np.testing.assert_array_equal(
        result.splits,
        [-0.6568285870147982, -0.283129247466756,
         0.1667870156383843, 0.7295192791751551],
    )


@pytest.mark.parametrize(
    "splits",
    [[1.0, 1.0], [2.0, 1.0], [np.nan], [np.inf], [-np.inf]],
)
def test_custom_rejects_invalid_splits(splits):
    with pytest.raises(ValueError, match="finitos|crecientes"):
        varsculpt.binning([0.0, 1.0], method="custom", params={"splits": splits})


def test_custom_rejects_multidimensional_splits():
    with pytest.raises(ValueError, match="unidimensionales"):
        varsculpt.binning(
            [0.0, 1.0], method="custom", params={"splits": [[0.5], [1.5]]}
        )


@pytest.mark.parametrize("splits", [[-10.0, 10.0], [-1.0, 0.5, 2.0], [0, 10, 20, 100]])
def test_custom_preserves_valid_splits_even_with_empty_bins(splits):
    result = varsculpt.binning([10, 12, 15, 18], method="custom",
                               params={"splits": splits})
    np.testing.assert_array_equal(result.splits, splits)


@pytest.mark.parametrize("x", [np.array([]), np.array([np.nan, np.nan])])
def test_quantile_without_finite_values_keeps_existing_error(x):
    with pytest.raises(ValueError, match="no contiene valores finitos"):
        varsculpt.binning(x, method="quantile", params={"n_bins": 5})


@pytest.mark.parametrize("method", ["equal_width", "mdlp"])
def test_continuous_target_summary(method):
    params = {"n_bins": 2} if method == "equal_width" else {"minobs": 1}
    result = varsculpt.binning(
        [0.0, 1.0, 2.0, 3.0], [10.0, 20.0, 30.0, 40.0], method, params
    )

    assert result.metadata["target_type"] == "continuous"
    assert {"target_mean", "target_p25", "target_median", "target_p75"}.issubset(
        result.summary().columns
    )
    assert result.summary()["count"].sum() == 4


def test_binary_target_missing_values_are_excluded_from_summary():
    result = varsculpt.binning(
        [0.0, 1.0, 2.0], [0.0, np.nan, 1.0], "equal_width", {"n_bins": 2}
    )
    assert result.summary()["count"].sum() == 2


def test_representative_statistic_is_configurable():
    median = varsculpt.binning(
        [0.0, 1.0, 10.0], [0, 0, 1], "custom", {"representative": "median"}
    )
    mean = varsculpt.binning(
        [0.0, 1.0, 10.0], [0, 0, 1], "custom", {"representative": "mean"}
    )
    assert median.summary().loc[0, "representative"] == 1.0
    assert mean.summary().loc[0, "representative"] == 11.0 / 3.0


def test_missing_bin_is_visible_and_transformed():
    result = varsculpt.binning(
        [0.0, 1.0, np.nan, 3.0], [0, 0, 1, 1],
        "custom", {"splits": [1.5]},
    )

    assert len(result.summary()) == 3
    assert len(result.summary(include_missing=False)) == 2
    missing = result.summary().iloc[-1]
    assert np.isnan(missing["left"]) and np.isnan(missing["right"])
    assert missing["count"] == 1
    assert missing["event_rate"] == 1.0

    membership = result.transform([np.nan], output="membership")
    np.testing.assert_array_equal(membership, [[0.0, 0.0, 1.0]])
    np.testing.assert_array_equal(
        result.transform([np.nan], output="membership", include_missing=False),
        [[0.0, 0.0]],
    )
    np.testing.assert_allclose(
        result.transform([np.nan], output="event_rate"), [1.0]
    )
    assert np.isnan(result.transform([np.nan], output="representative")[0])
    np.testing.assert_allclose(
        result.transform([np.nan], output="representative", missing_value=-99),
        [-99.0],
    )


def test_representative_is_hard_lookup_and_standardized_uses_event_rate():
    result = varsculpt.binning(
        [0.0, 1.0, 2.0, 3.0], [0, 0, 1, 1],
        "custom", {"splits": [1.5]},
    )
    values = [0.25, 2.75]
    np.testing.assert_allclose(
        result.transform(values, output="representative"), [0.5, 2.5]
    )
    rates = result.transform(values, output="event_rate")
    expected = (rates - rates.mean()) / rates.std(ddof=1)
    np.testing.assert_allclose(
        result.transform(values, output="standardized"), expected
    )
