#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace varsculpt {

struct DistributionRow {
    std::int64_t count_reference;
    std::int64_t count_current;
    double proportion_reference;
    double proportion_current;
    double cumulative_reference;
    double cumulative_current;
    double psi;
};

struct DistributionComparisonResult {
    std::vector<DistributionRow> rows;
    double psi;
    double ks;
};

DistributionComparisonResult compare_distributions(
    const double* reference, std::size_t n_reference,
    const double* current, std::size_t n_current,
    const std::vector<double>& splits, double epsilon = 1e-12);

struct LorenzPoint {
    double value;
    double cumulative_non_event;
    double cumulative_event;
};

struct LorenzResult {
    std::vector<LorenzPoint> points;
    double auc;
    double gini;
};

LorenzResult lorenz_curve(const double* x, const std::int32_t* y, std::size_t n);

// Row-major n x (k + 1) matrix; the final column represents missing values.
std::vector<double> membership_matrix(const double* x, std::size_t n,
                                      const double* representatives,
                                      std::size_t k);

std::vector<double> aggregate_membership(
    const double* membership, std::size_t n, std::size_t k,
    const double* values, bool standardize);

}  // namespace varsculpt
