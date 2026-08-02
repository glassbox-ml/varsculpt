from importlib.metadata import version as _distribution_version

from ._varsculpt import suma  # núcleo expuesto directamente
from .preprocess import preprocess_data
from .compute_boundaries import compute_boundaries
from .mdlp import evaluate_segment, mdlp, mdlp_full, resum_d
from .binning import BinningResult, binning
from .analytics import (
    DistributionComparison,
    LorenzResult,
    compare_distributions,
    lorenz_curve,
)
from .categories import as_ordinal, categorical_summary, order_levels

__version__ = _distribution_version("varsculpt")

__all__ = [
    "suma",
    "compute_boundaries",
    "preprocess_data",
    "evaluate_segment",
    "mdlp",
    "mdlp_full",
    "resum_d",
    "BinningResult",
    "binning",
    "DistributionComparison",
    "LorenzResult",
    "compare_distributions",
    "lorenz_curve",
    "categorical_summary",
    "order_levels",
    "as_ordinal",
    "__version__",
]
