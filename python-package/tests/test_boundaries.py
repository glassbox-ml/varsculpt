import numpy as np
import varsculpt


def test_compute_boundaries_sorted():
    x = np.array([1.0, 1.0, 3.0, 4.0])
    y = np.array([0, 0, 1, 1], dtype=np.int32)
    res = varsculpt.compute_boundaries(x, y, sorted=True)
    assert np.allclose(res["pto_corte"].to_numpy(), np.array([1.0, 2.0, 4.0]))
    assert np.array_equal(res["c0"].to_numpy(), np.array([0, 2, 2]))
    assert np.array_equal(res["c1"].to_numpy(), np.array([0, 0, 2]))


def test_compute_boundaries_unsorted():
    x = np.array([3.0, 1.0, 2.0, 1.0])
    y = np.array([1, 0, 1, 1], dtype=np.int32)
    res = varsculpt.compute_boundaries(x, y, sorted=False)
    # debería coincidir con el camino ordenado manualmente
    res_sorted = varsculpt.compute_boundaries(
        np.array([1.0, 1.0, 2.0, 3.0]),
        np.array([0, 1, 1, 1], dtype=np.int32),
        sorted=True,
    )
    assert np.allclose(res["pto_corte"].to_numpy(), res_sorted["pto_corte"].to_numpy())
    assert np.array_equal(res["c0"].to_numpy(), res_sorted["c0"].to_numpy())
    assert np.array_equal(res["c1"].to_numpy(), res_sorted["c1"].to_numpy())
