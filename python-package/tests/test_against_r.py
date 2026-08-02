import io
import shutil
import subprocess
import textwrap

import numpy as np
import pandas as pd
import pytest

import varsculpt


def _r_package_available() -> bool:
    """Return true only when both Rscript and the renamed R package exist."""
    executable = shutil.which("Rscript")
    if executable is None:
        return False
    probe = subprocess.run(
        [executable, "-e", 'quit(status=!requireNamespace("varsculpt", quietly=TRUE))'],
        capture_output=True,
        check=False,
    )
    return probe.returncode == 0


R_AVAILABLE = _r_package_available()


def _run_r(expr: str) -> str:
    res = subprocess.run(
        ["Rscript", "-e", expr],
        check=True,
        capture_output=True,
        text=True,
    )
    return res.stdout


@pytest.mark.skipif(not R_AVAILABLE, reason="Rscript no está disponible en PATH")
def test_compute_boundaries_matches_r():
    x = [5, 1, 3, 2, 4, 6]
    y = [1, 0, 0, 0, 1, 1]
    py_df = varsculpt.compute_boundaries(x, y, sorted=False).reset_index(drop=True)

    r_expr = textwrap.dedent(
        f"""
        suppressMessages(library(varsculpt))
        x <- c({", ".join(map(str, x))})
        y <- c({", ".join(map(str, y))})
        res <- compute_boundaries(x, y, sorted=FALSE)
        write.table(res, row.names=FALSE, col.names=FALSE, sep=",")
        """
    )
    out = _run_r(r_expr)
    r_df = pd.read_csv(io.StringIO(out), header=None, names=["pto_corte", "c0", "c1"])
    pd.testing.assert_frame_equal(py_df, r_df, check_dtype=False)


@pytest.mark.skipif(not R_AVAILABLE, reason="Rscript no está disponible en PATH")
def test_evaluate_segment_matches_r():
    x = [0.5, 1.0, 2.0, 3.0, 4.0, 5.0]
    y = [0, 0, 1, 1, 1, 0]
    B = varsculpt.compute_boundaries(x, y, sorted=False)
    L, R = 0, len(B) - 1
    py_res = varsculpt.evaluate_segment(B, L, R, params={"minobs": 1})

    r_expr = textwrap.dedent(
        f"""
        suppressMessages(library(varsculpt))
        x <- c({", ".join(map(str, x))})
        y <- c({", ".join(map(str, y))})
        B <- compute_boundaries(x, y, sorted=FALSE)
        res <- evaluate_segment(B, {L}, {R}, params=list(minobs=1, monotonicity="None", mono_dir=0, alpha_pos=1, beta_struct=1))
        cat(res$found, res$pto, res$gain, res$cost_pos, res$cost_struct, res$cost, res$idx, sep=",")
        """
    )
    out = _run_r(r_expr).strip().split(",")
    r_res = dict(
        found=out[0].strip().upper() == "TRUE",
        pto=float(out[1]),
        gain=float(out[2]),
        cost_pos=float(out[3]),
        cost_struct=float(out[4]),
        cost=float(out[5]),
        idx=int(float(out[6])),
    )
    assert py_res["found"] == r_res["found"]
    assert py_res["idx"] == r_res["idx"]
    for key in ("pto", "gain", "cost_pos", "cost_struct", "cost"):
        assert py_res[key] == pytest.approx(r_res[key])


@pytest.mark.skipif(not R_AVAILABLE, reason="Rscript no está disponible en PATH")
def test_mdlp_matches_r():
    x = [5, 1, 3, 2, 4, 6]
    y = [1, 0, 0, 0, 1, 1]
    params = {"minobs": 1, "monotonicity": "None", "mono_dir": 0, "alpha_pos": 1.0, "beta_struct": 1.0}
    py_df = varsculpt.mdlp(x, y, sorted=False, params=params).reset_index(drop=True)

    r_expr = textwrap.dedent(
        f"""
        suppressMessages(library(varsculpt))
        x <- c({", ".join(map(str, x))})
        y <- c({", ".join(map(str, y))})
        res <- mdlp(x, y, sorted=FALSE, params=list(minobs=1, monotonicity="None", mono_dir=0, alpha_pos=1, beta_struct=1))
        write.table(res, row.names=FALSE, col.names=FALSE, sep=",")
        """
    )
    out = _run_r(r_expr)
    r_df = pd.read_csv(
        io.StringIO(out),
        header=None,
        names=["found", "pto", "gain", "cost_pos", "cost_struct", "cost", "idx"],
    )
    # bools llegan como strings "TRUE"/"FALSE"
    r_df["found"] = r_df["found"].astype(bool)
    pd.testing.assert_frame_equal(py_df, r_df, check_dtype=False, atol=1e-10)


@pytest.mark.skipif(not R_AVAILABLE, reason="Rscript no está disponible en PATH")
def test_mdlp_correlated_synthetic_matches_r(tmp_path):
    # Moderately correlated deterministic data exercises several MDLP cuts.
    rng = np.random.default_rng(123)
    n = 2000
    signal = rng.normal(0, 1, n)
    noise = rng.normal(0, 0.5, n)
    x = signal + noise
    prob = 1 / (1 + np.exp(-1.2 * x))
    y = rng.binomial(1, prob).astype(np.int32)
    params = {"minobs": 10, "monotonicity": "None", "mono_dir": 0, "alpha_pos": 1.0, "beta_struct": 1.0}

    py_df = varsculpt.mdlp(x, y, sorted=False, params=params).reset_index(drop=True)

    csv_path = tmp_path / "data.csv"
    pd.DataFrame({"x": x, "y": y}).to_csv(csv_path, index=False)
    r_expr = textwrap.dedent(
        f"""
        suppressMessages(library(varsculpt))
        df <- read.csv("{csv_path}")
        res <- mdlp(df$x, df$y, sorted=FALSE, params=list(minobs=10, monotonicity="None", mono_dir=0, alpha_pos=1, beta_struct=1))
        write.table(res, row.names=FALSE, col.names=FALSE, sep=",")
        """
    )
    out = _run_r(r_expr)
    r_df = pd.read_csv(
        io.StringIO(out),
        header=None,
        names=["found", "pto", "gain", "cost_pos", "cost_struct", "cost", "idx"],
    )
    r_df["found"] = r_df["found"].astype(bool)
    pd.testing.assert_frame_equal(py_df, r_df, check_dtype=False, atol=1e-10)
