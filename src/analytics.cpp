#include "varsculpt/analytics.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace varsculpt {

DistributionComparisonResult compare_distributions(
    const double* reference, std::size_t n_reference,
    const double* current, std::size_t n_current,
    const std::vector<double>& splits, double epsilon) {
    if (n_reference == 0 || n_current == 0 || epsilon <= 0.0) {
        throw std::invalid_argument("compare_distributions: muestras vacías o epsilon inválido");
    }
    for (std::size_t i = 0; i < splits.size(); ++i) {
        if (!std::isfinite(splits[i]) ||
            (i > 0 && !(splits[i] > splits[i - 1]))) {
            throw std::invalid_argument(
                "compare_distributions: splits deben ser finitos, crecientes y únicos");
        }
    }
    const std::size_t bins = splits.size() + 2;  // regular bins plus missing
    std::vector<std::int64_t> reference_counts(bins, 0), current_counts(bins, 0);
    bool has_missing = false;
    const auto accumulate = [&](const double* values, std::size_t n,
                                std::vector<std::int64_t>& counts) {
        for (std::size_t i = 0; i < n; ++i) {
            const bool missing = std::isnan(values[i]);
            if (missing) has_missing = true;
            const std::size_t bin = missing ? bins - 1 : static_cast<std::size_t>(
                std::lower_bound(splits.begin(), splits.end(), values[i]) - splits.begin());
            ++counts[bin];
        }
    };
    accumulate(reference, n_reference, reference_counts);
    accumulate(current, n_current, current_counts);

    DistributionComparisonResult result{{}, 0.0, 0.0};
    const std::size_t output_bins = bins - (has_missing ? 0 : 1);
    result.rows.reserve(output_bins);
    double cumulative_reference = 0.0;
    double cumulative_current = 0.0;
    for (std::size_t i = 0; i < output_bins; ++i) {
        const double pr = static_cast<double>(reference_counts[i]) /
                          static_cast<double>(n_reference);
        const double pc = static_cast<double>(current_counts[i]) /
                          static_cast<double>(n_current);
        cumulative_reference += pr;
        cumulative_current += pc;
        const double safe_pr = std::max(pr, epsilon);
        const double safe_pc = std::max(pc, epsilon);
        const double contribution = (pr - pc) * std::log(safe_pr / safe_pc);
        result.psi += contribution;
        result.ks = std::max(result.ks,
                             std::abs(cumulative_reference - cumulative_current));
        result.rows.push_back({reference_counts[i], current_counts[i], pr, pc,
                               cumulative_reference, cumulative_current,
                               contribution});
    }
    return result;
}

LorenzResult lorenz_curve(const double* x, const std::int32_t* y, std::size_t n) {
    std::vector<std::pair<double, std::int32_t>> observations;
    observations.reserve(n);
    std::int64_t total_non_event = 0;
    std::int64_t total_event = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (std::isnan(x[i])) continue;
        if (y[i] != 0 && y[i] != 1) {
            throw std::invalid_argument("lorenz_curve: y debe contener solo 0 y 1");
        }
        observations.emplace_back(x[i], y[i]);
        if (y[i] == 0) ++total_non_event; else ++total_event;
    }
    if (observations.empty() || total_non_event == 0 || total_event == 0) {
        throw std::invalid_argument("lorenz_curve: se necesitan ambas clases");
    }
    std::stable_sort(observations.begin(), observations.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    LorenzResult result{{}, 0.0, 0.0};
    std::int64_t cumulative_non_event = 0;
    std::int64_t cumulative_event = 0;
    double previous_x = 0.0;
    double previous_y = 0.0;
    double area = 0.0;
    std::size_t i = 0;
    while (i < observations.size()) {
        const double value = observations[i].first;
        do {
            if (observations[i].second == 0) ++cumulative_non_event;
            else ++cumulative_event;
            ++i;
        } while (i < observations.size() && observations[i].first == value);
        const double point_x = static_cast<double>(cumulative_non_event) /
                               static_cast<double>(total_non_event);
        const double point_y = static_cast<double>(cumulative_event) /
                               static_cast<double>(total_event);
        area += (point_x - previous_x) * (point_y + previous_y) / 2.0;
        result.points.push_back({value, point_x, point_y});
        previous_x = point_x;
        previous_y = point_y;
    }
    result.auc = 1.0 - area;
    result.gini = 2.0 * result.auc - 1.0;
    return result;
}

std::vector<double> membership_matrix(const double* x, std::size_t n,
                                      const double* representatives,
                                      std::size_t k) {
    if (k == 0) throw std::invalid_argument("membership: faltan representantes");
    for (std::size_t j = 1; j < k; ++j) {
        if (!(representatives[j] > representatives[j - 1])) {
            throw std::invalid_argument("membership: representantes deben ser crecientes y únicos");
        }
    }
    std::vector<double> result(n * (k + 1), 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        double* row = result.data() + i * (k + 1);
        if (std::isnan(x[i])) {
            row[k] = 1.0;
            continue;
        }
        if (k == 1 || x[i] <= representatives[0]) {
            row[0] = 1.0;
            continue;
        }
        if (x[i] >= representatives[k - 1]) {
            row[k - 1] = 1.0;
            continue;
        }
        const auto upper = std::upper_bound(representatives, representatives + k, x[i]);
        const std::size_t right = static_cast<std::size_t>(upper - representatives);
        const std::size_t left = right - 1;
        const double weight_right = (x[i] - representatives[left]) /
                                    (representatives[right] - representatives[left]);
        row[left] = 1.0 - weight_right;
        row[right] = weight_right;
    }
    return result;
}

std::vector<double> aggregate_membership(
    const double* membership, std::size_t n, std::size_t k,
    const double* values, bool standardize) {
    if (k == 0) throw std::invalid_argument("aggregate_membership: k debe ser positivo");
    std::vector<double> result(n, 0.0);
    for (std::size_t i = 0; i < n; ++i) {
        result[i] = std::inner_product(membership + i * k,
                                       membership + (i + 1) * k, values, 0.0);
    }
    if (standardize && n > 1) {
        const double mean = std::accumulate(result.begin(), result.end(), 0.0) /
                            static_cast<double>(n);
        double sum_squares = 0.0;
        for (double value : result) sum_squares += (value - mean) * (value - mean);
        const double deviation = std::sqrt(sum_squares / static_cast<double>(n - 1));
        if (deviation > 0.0) {
            for (double& value : result) value = (value - mean) / deviation;
        }
    }
    return result;
}

}  // namespace varsculpt
