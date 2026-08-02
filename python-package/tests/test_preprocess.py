import numpy as np
import pandas as pd
import varsculpt


def test_preprocess_accepts_categorical():
    x = pd.Series([3.0, 1.0, 2.0, 4.0])
    y = pd.Series(pd.Categorical(["a", "b", "a", "b"]))
    res = varsculpt.preprocess_data(x, y)
    # ordena por x, desempata por y
    assert np.allclose(res.x, np.array([1.0, 2.0, 3.0, 4.0]))
    assert np.array_equal(res.y, np.array([1, 0, 0, 1], dtype=np.int32))


def test_shared_preprocess_filters_binarizes_and_sorts():
    result = varsculpt.preprocess_data(
        [3.0, np.nan, 1.0, 2.0], [30.0, 40.0, 10.0, 20.0], percentile=50
    )
    np.testing.assert_array_equal(result.x, [1.0, 2.0, 3.0])
    np.testing.assert_array_equal(result.y, np.array([0, 0, 1], dtype=np.int32))
