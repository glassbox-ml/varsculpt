#include "varsculpt/preprocess.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace varsculpt {
namespace {

double compute_percentile(std::vector<double>& values, double percentile) {
    if (values.empty()) return std::numeric_limits<double>::quiet_NaN();
    if (percentile < 0.0 || percentile > 100.0) {
        throw std::invalid_argument("preprocess_data: percentile debe estar entre 0 y 100");
    }
    const double position = (static_cast<double>(values.size()) - 1.0) *
                            percentile / 100.0;
    const auto lower = static_cast<std::size_t>(std::floor(position));
    const double fraction = position - static_cast<double>(lower);
    std::nth_element(values.begin(), values.begin() + lower, values.end());
    const double lower_value = values[lower];
    if (fraction == 0.0 || lower + 1 == values.size()) return lower_value;
    std::nth_element(values.begin(), values.begin() + lower + 1, values.end());
    return lower_value + fraction * (values[lower + 1] - lower_value);
}

}  // namespace

PreprocessResult preprocess_data(
    const double* x, const double* y, std::size_t n,
    std::optional<double> value, double percentile) {
    PreprocessResult result;
    result.metadata.n_input = n;
    std::vector<std::pair<double, double>> filtered;
    std::vector<double> missing_x_targets;
    filtered.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (std::isfinite(x[i]) && std::isfinite(y[i])) {
            filtered.emplace_back(x[i], y[i]);
        } else if (std::isnan(x[i]) && std::isfinite(y[i])) {
            ++result.metadata.n_missing_x;
            missing_x_targets.push_back(y[i]);
        } else if (std::isfinite(x[i]) && std::isnan(y[i])) {
            ++result.metadata.n_missing_y;
        } else if (std::isnan(x[i]) && std::isnan(y[i])) {
            ++result.metadata.n_missing_both;
        } else {
            ++result.metadata.n_non_finite;
        }
    }

    bool already_binary = true;
    for (const auto& observation : filtered) {
        if (observation.second != 0.0 && observation.second != 1.0) {
            already_binary = false;
            break;
        }
    }

    double threshold = 0.0;
    if (!already_binary) {
        if (value.has_value()) {
            threshold = *value;
        } else {
            std::vector<double> target_values;
            target_values.reserve(filtered.size());
            for (const auto& observation : filtered) {
                target_values.push_back(observation.second);
            }
            threshold = compute_percentile(target_values, percentile);
        }
    }
    result.metadata.target_was_binary = already_binary;
    result.metadata.threshold = threshold;

    // Missing x rows never enter MDLP, but their binary-target aggregates are
    // retained for the final Missing summary row. For continuous targets the
    // exact MDLP threshold is applied after it has been learned from valid
    // pairs; memory is proportional only to the number of missing x values.
    for (const double target_value : missing_x_targets) {
        const std::int32_t target = already_binary
            ? static_cast<std::int32_t>(target_value)
            : static_cast<std::int32_t>(target_value > threshold);
        if (target != 0 && target != 1) continue;
        ++result.missing.count;
        if (target == 0) ++result.missing.c0; else ++result.missing.c1;
    }

    std::vector<std::pair<double, std::int32_t>> observations;
    observations.reserve(filtered.size());
    for (const auto& observation : filtered) {
        const std::int32_t target = already_binary
            ? static_cast<std::int32_t>(observation.second)
            : static_cast<std::int32_t>(observation.second > threshold);
        if (target != 0 && target != 1) {
            throw std::invalid_argument("preprocess_data: y debe quedar en 0/1");
        }
        observations.emplace_back(observation.first, target);
    }
    std::stable_sort(
        observations.begin(), observations.end(),
        [](const auto& lhs, const auto& rhs) {
            if (lhs.first != rhs.first) return lhs.first < rhs.first;
            return lhs.second < rhs.second;
        });

    result.x.reserve(observations.size());
    result.y.reserve(observations.size());
    for (const auto& observation : observations) {
        result.x.push_back(observation.first);
        result.y.push_back(observation.second);
    }
    result.metadata.n_used = result.x.size();
    return result;
}

}  // namespace varsculpt
