import numpy as np

import varsculpt


def test_categorical_summary_and_ordering():
    values = ["b", "a", "b", "c", None]
    y = [1, 0, 1, 0, 1]
    table = varsculpt.categorical_summary(values, y)

    assert table["level"].tolist() == ["a", "b", "c", "Missing"]
    assert table["count"].tolist() == [1, 2, 1, 1]
    assert varsculpt.order_levels(values, y) == ["a", "c", "b"]
    np.testing.assert_array_equal(varsculpt.as_ordinal(values, y), [2, 0, 2, 1, -1])


def test_categorical_summary_continuous_target():
    table = varsculpt.categorical_summary(["a", "a", "b"], [10.0, 20.0, 30.0])
    assert table["target_mean"].tolist() == [15.0, 30.0]
