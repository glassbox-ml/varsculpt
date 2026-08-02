"""Keep the public Python help useful and its examples executable."""

import doctest
import inspect
from importlib import import_module

import varsculpt


PUBLIC_MODULES = tuple(import_module(name) for name in (
    "varsculpt.binning",
    "varsculpt.analytics",
    "varsculpt.categories",
    "varsculpt.compute_boundaries",
    "varsculpt.mdlp",
    "varsculpt.preprocess",
))


PUBLIC_CALLABLES = (
    varsculpt.binning,
    varsculpt.BinningResult,
    varsculpt.BinningResult.summary,
    varsculpt.BinningResult.plot,
    varsculpt.BinningResult.transform,
    varsculpt.BinningResult.membership,
    varsculpt.BinningResult.full,
    varsculpt.BinningResult.gain,
    varsculpt.preprocess_data,
    varsculpt.compute_boundaries,
    varsculpt.evaluate_segment,
    varsculpt.mdlp,
    varsculpt.mdlp_full,
    varsculpt.compare_distributions,
    varsculpt.DistributionComparison,
    varsculpt.DistributionComparison.summary,
    varsculpt.DistributionComparison.plot,
    varsculpt.lorenz_curve,
    varsculpt.LorenzResult,
    varsculpt.LorenzResult.summary,
    varsculpt.LorenzResult.plot,
    varsculpt.categorical_summary,
    varsculpt.order_levels,
    varsculpt.as_ordinal,
)


def test_public_python_api_has_interactive_help():
    for callable_object in PUBLIC_CALLABLES:
        documentation = inspect.getdoc(callable_object)
        assert documentation, f"Missing help for {callable_object.__qualname__}"


def test_python_help_examples_execute():
    for module in PUBLIC_MODULES:
        failures, _ = doctest.testmod(module, optionflags=doctest.ELLIPSIS)
        assert failures == 0
