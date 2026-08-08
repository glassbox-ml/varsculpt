import numpy as np
import pytest

import varsculpt


def test_distribution_comparison_identical_samples():
    sample = np.arange(10, dtype=float)
    result = varsculpt.compare_distributions(
        sample, sample, method="quantile", params={"n_bins": 2}
    )

    assert result.psi == 0.0
    assert result.ks == 0.0
    assert result.summary()["count_reference"].sum() == len(sample)


def test_quantile_comparison_keeps_minimum_cut_for_repeated_values():
    reference = np.array([0] * 90 + [1] * 10, dtype=float)
    current = np.array([0] * 50 + [1] * 50, dtype=float)
    result = varsculpt.compare_distributions(
        reference, current, method="quantile", params={"n_bins": 5}
    )

    np.testing.assert_array_equal(result.splits, [0.0])
    assert result.ks == pytest.approx(0.4)
    assert result.psi > 0


def test_distribution_comparison_finds_complete_separation():
    result = varsculpt.compare_distributions(
        [0, 1, 2], [10, 11, 12], method="custom", params={"splits": [5]}
    )

    assert result.ks == 1.0


def test_cumulative_distribution_plot_uses_steps():
    result = varsculpt.compare_distributions(
        [0, 1, 2, np.nan], [1, 2, 3, np.nan], splits=[1, 2]
    )

    figure = result.plot(kind="cumulative")
    axis = figure.axes[0]
    step_lines = [line for line in axis.lines if line.get_drawstyle() == "steps-post"]

    assert len(step_lines) == 2
    assert [tick.get_text() for tick in axis.get_xticklabels()] == [
        "(-Inf, 1]", "(1, 2]", "(2, Inf]"
    ]
    assert [line.get_color() for line in step_lines] == ["#4C78A8", "#59A14F"]
    marker_lines = [line for line in axis.lines if line.get_marker() == "o"]
    assert [line.get_color() for line in marker_lines] == ["#4C78A8", "#59A14F"]


def test_density_distribution_plot_uses_shared_comparison_colours():
    result = varsculpt.compare_distributions([0, 1, 2], [1, 2, 3], splits=[1, 2])

    axis = result.plot(kind="density").axes[0]
    legend_colours = [handle.get_facecolor() for handle in axis.get_legend().legend_handles]

    np.testing.assert_allclose(legend_colours[0][:3], [76 / 255, 120 / 255, 168 / 255])
    np.testing.assert_allclose(legend_colours[1][:3], [89 / 255, 161 / 255, 79 / 255])


def test_numeric_distribution_summary_identifies_intervals_and_missing():
    result = varsculpt.compare_distributions(
        [0, 1, np.nan], [1, 2, np.nan], splits=[1]
    )
    table = result.summary()

    assert table["bin"].tolist() == ["(-Inf, 1]", "(1, Inf]", "Missing"]
    np.testing.assert_array_equal(table["left"].iloc[:2], [-np.inf, 1])
    np.testing.assert_array_equal(table["right"].iloc[:2], [1, np.inf])
    assert np.isnan(table["left"].iloc[-1])
    assert np.isnan(table["right"].iloc[-1])


def test_distribution_comparison_accepts_prior_splits():
    fitted = varsculpt.binning(
        [0, 1, 2, 3], [0, 0, 1, 1], "mdlp", {"minobs": 1}
    )
    result = varsculpt.compare_distributions(
        [0, 1, 2, 3], [1, 2, 3, 4], splits=fitted.splits
    )
    np.testing.assert_array_equal(result.splits, fitted.splits)

    with np.testing.assert_raises_regex(ValueError, "no puede combinarse"):
        varsculpt.compare_distributions(
            [0, 1], [1, 2], method="quantile", splits=[0.5]
        )


def test_distribution_comparison_rejects_invalid_explicit_splits():
    for splits in ([2.0, 1.0], [1.0, 1.0], [np.nan]):
        with pytest.raises((ValueError, RuntimeError)):
            varsculpt.compare_distributions([0, 1], [1, 2], splits=splits)


def test_lorenz_perfect_separation():
    result = varsculpt.lorenz_curve([0, 1, 2, 3], [0, 0, 1, 1])

    assert result.auc == 1.0
    assert result.gini == 1.0


def test_membership_and_aggregation():
    result = varsculpt.binning(
        [0, 1, 2, 3], [0, 0, 1, 1], "equal_width", {"n_bins": 2}
    )

    membership = result.transform([0.5, 1.5, np.nan], output="membership")
    np.testing.assert_allclose(membership.sum(axis=1), 1.0)
    assert membership[-1, -1] == 1.0
    transformed = result.transform([0.5, 2.5], output="event_rate")
    assert transformed[0] < transformed[1]


def test_categorical_distribution_comparison_uses_shared_levels():
    result = varsculpt.compare_distributions(["a", "b", "a"], ["b", "c", "c"])
    assert result.summary()["level"].tolist() == ["a", "b", "c"]
    assert result.summary()["count_reference"].tolist() == [2, 1, 0]
    assert result.summary()["count_current"].tolist() == [0, 1, 2]
