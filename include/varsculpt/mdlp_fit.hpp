#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "varsculpt/binning.hpp"
#include "varsculpt/mdlp.hpp"
#include "varsculpt/preprocess.hpp"

namespace varsculpt {

// High-level native result used by R/Python when raw observations are passed.
// Prepared vectors remain local to C++; only final compact results cross the
// language boundary.
struct MdlpFitResult {
    MdlpFullResult algorithm;
    std::vector<BinningSummary> summary;
    PreprocessMetadata metadata;
};

std::vector<Boundary> compute_boundaries_from_raw(
    const double* x, const double* y, std::size_t n,
    std::optional<double> value = std::nullopt, double percentile = 50.0);

std::vector<BestSplit> fit_mdlp_from_raw(
    const double* x, const double* y, std::size_t n,
    const VarSculptParams& params, std::optional<double> value = std::nullopt,
    double percentile = 50.0);

MdlpFitResult fit_mdlp_full_from_raw(
    const double* x, const double* y, std::size_t n,
    const VarSculptParams& params, std::optional<double> value = std::nullopt,
    double percentile = 50.0,
    SummaryStatistic representative = SummaryStatistic::Median);

}  // namespace varsculpt
