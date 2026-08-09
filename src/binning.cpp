#include "varsculpt/binning.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace varsculpt {
namespace {

std::vector<double> finite_sorted(const double* x, std::size_t n) {
    std::vector<double> values;
    values.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (std::isfinite(x[i])) values.push_back(x[i]);
    }
    if (values.empty()) {
        throw std::invalid_argument("binning: x no contiene valores finitos");
    }
    std::sort(values.begin(), values.end());
    return values;
}

// R type-7 / NumPy linear quantile, implemented once for identical results.
double linear_quantile(const std::vector<double>& values, double probability) {
    if (probability < 0.0 || probability > 1.0) {
        throw std::invalid_argument("binning: los cuantiles deben estar entre 0 y 1");
    }
    if (values.size() == 1) return values.front();
    const double index = probability * static_cast<double>(values.size() - 1);
    const std::size_t lower = static_cast<std::size_t>(std::floor(index));
    const std::size_t upper = static_cast<std::size_t>(std::ceil(index));
    const double weight = index - static_cast<double>(lower);
    return values[lower] + weight * (values[upper] - values[lower]);
}

void validate_n_bins(std::size_t n_bins) {
    if (n_bins < 1) {
        throw std::invalid_argument("binning: n_bins debe ser al menos 1");
    }
}

double representative_value(std::vector<double>& values, double sum,
                            SummaryStatistic statistic) {
    if (values.empty()) return std::numeric_limits<double>::quiet_NaN();
    if (statistic == SummaryStatistic::Mean) {
        return sum / static_cast<double>(values.size());
    }
    std::sort(values.begin(), values.end());
    return linear_quantile(values, 0.5);
}

}  // namespace

std::vector<double> normalize_splits(const double* splits, std::size_t n) {
    std::vector<double> result;
    result.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        if (!std::isfinite(splits[i])) {
            throw std::invalid_argument("binning: los puntos de corte deben ser finitos");
        }
        result.push_back(splits[i]);
    }
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

std::vector<double> equal_width_splits(const double* x, std::size_t n,
                                       std::size_t n_bins, WidthRange range,
                                       double lower_quantile,
                                       double upper_quantile, double iqr_k) {
    validate_n_bins(n_bins);
    double lower = 0.0;
    double upper = 0.0;
    if (range == WidthRange::Full) {
        bool found_finite = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (!std::isfinite(x[i])) continue;
            if (!found_finite) {
                lower = upper = x[i];
                found_finite = true;
            } else {
                lower = std::min(lower, x[i]);
                upper = std::max(upper, x[i]);
            }
        }
        if (!found_finite) {
            throw std::invalid_argument("binning: x no contiene valores finitos");
        }
    } else {
        const auto values = finite_sorted(x, n);
        lower = values.front();
        upper = values.back();
        if (range == WidthRange::Quantile) {
            if (lower_quantile < 0.0 || upper_quantile > 1.0 ||
                lower_quantile >= upper_quantile) {
                throw std::invalid_argument(
                    "binning: lower_quantile debe ser menor que upper_quantile");
            }
            lower = linear_quantile(values, lower_quantile);
            upper = linear_quantile(values, upper_quantile);
        } else if (range == WidthRange::Iqr) {
            if (!std::isfinite(iqr_k) || iqr_k < 0.0) {
                throw std::invalid_argument("binning: k debe ser finito y no negativo");
            }
            const double q1 = linear_quantile(values, 0.25);
            const double q3 = linear_quantile(values, 0.75);
            const double iqr = q3 - q1;
            // Match historical VarSculpt: a zero IQR falls back to the full range.
            if (iqr > 0.0) {
                lower = std::max(values.front(), q1 - iqr_k * iqr);
                upper = std::min(values.back(), q3 + iqr_k * iqr);
            }
        }
    }
    if (n_bins == 1 || lower == upper) return {};
    std::vector<double> splits;
    splits.reserve(n_bins - 1);
    const double width = (upper - lower) / static_cast<double>(n_bins);
    for (std::size_t i = 1; i < n_bins; ++i) {
        const double split = lower + width * static_cast<double>(i);
        if (std::isfinite(split) &&
            (splits.empty() || split > splits.back())) {
            splits.push_back(split);
        }
    }
    return splits;
}

std::vector<double> quantile_splits(const double* x, std::size_t n,
                                    std::size_t n_bins) {
    validate_n_bins(n_bins);
    const auto values = finite_sorted(x, n);
    if (n_bins == 1 || values.front() == values.back()) return {};
    std::vector<double> splits;
    splits.reserve(n_bins - 1);
    for (std::size_t i = 1; i < n_bins; ++i) {
        const double split = linear_quantile(
            values, static_cast<double>(i) / static_cast<double>(n_bins));
        if (std::isfinite(split) && split >= values.front() &&
            split < values.back() &&
            (splits.empty() || split > splits.back())) {
            splits.push_back(split);
        }
    }
    return splits;
}

std::vector<std::int64_t> assign_bins(const double* x, std::size_t n,
                                      const std::vector<double>& splits) {
    std::vector<std::int64_t> codes(n, -1);
    for (std::size_t i = 0; i < n; ++i) {
        if (std::isnan(x[i])) continue;
        codes[i] = static_cast<std::int64_t>(
            std::lower_bound(splits.begin(), splits.end(), x[i]) - splits.begin());
    }
    return codes;
}

std::vector<BinningSummary> summarize_binary(
    const double* x, const std::int32_t* y, std::size_t n,
    const std::vector<double>& splits, SummaryStatistic representative) {
    const std::size_t n_regular = splits.size() + 1;
    std::vector<std::int64_t> counts(n_regular + 1, 0);
    std::vector<std::int64_t> c0(n_regular + 1, 0);
    std::vector<std::int64_t> c1(n_regular + 1, 0);
    std::vector<double> sums(n_regular + 1, 0.0);
    std::vector<std::vector<double>> x_values(n_regular + 1);
    bool has_missing = false;

    for (std::size_t i = 0; i < n; ++i) {
        if (y[i] != 0 && y[i] != 1) {
            throw std::invalid_argument("binning: y debe contener solo 0 y 1");
        }
        std::size_t bin = n_regular;
        if (!std::isnan(x[i])) {
            bin = static_cast<std::size_t>(
                std::lower_bound(splits.begin(), splits.end(), x[i]) - splits.begin());
            sums[bin] += x[i];
            x_values[bin].push_back(x[i]);
        } else {
            has_missing = true;
        }
        ++counts[bin];
        if (y[i] == 0) ++c0[bin]; else ++c1[bin];
    }

    std::vector<BinningSummary> result;
    result.reserve(n_regular + (has_missing ? 1 : 0));
    const double infinity = std::numeric_limits<double>::infinity();
    for (std::size_t bin = 0; bin < n_regular; ++bin) {
        const double count = static_cast<double>(counts[bin]);
        result.push_back({
            bin == 0 ? -infinity : splits[bin - 1],
            bin == splits.size() ? infinity : splits[bin],
            counts[bin], n == 0 ? 0.0 : count / static_cast<double>(n),
            c0[bin], c1[bin], count == 0.0 ? 0.0 : static_cast<double>(c1[bin]) / count,
            representative_value(x_values[bin], sums[bin], representative)
        });
    }
    if (has_missing) {
        const double count = static_cast<double>(counts[n_regular]);
        result.push_back({
            std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::quiet_NaN(), counts[n_regular],
            count / static_cast<double>(n), c0[n_regular], c1[n_regular],
            count == 0.0 ? 0.0 : static_cast<double>(c1[n_regular]) / count,
            std::numeric_limits<double>::quiet_NaN()
        });
    }
    return result;
}

std::vector<ContinuousBinningSummary> summarize_continuous(
    const double* x, const double* y, std::size_t n,
    const std::vector<double>& splits, SummaryStatistic representative_statistic) {
    const std::size_t n_regular = splits.size() + 1;
    std::vector<std::vector<double>> x_values(n_regular + 1);
    std::vector<std::vector<double>> y_values(n_regular + 1);
    bool has_missing = false;
    std::size_t valid_count = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (std::isnan(y[i])) continue;
        const std::size_t bin = std::isnan(x[i])
            ? n_regular
            : static_cast<std::size_t>(std::lower_bound(
                  splits.begin(), splits.end(), x[i]) - splits.begin());
        if (bin == n_regular) has_missing = true;
        else x_values[bin].push_back(x[i]);
        y_values[bin].push_back(y[i]);
        ++valid_count;
    }
    std::vector<ContinuousBinningSummary> result;
    const std::size_t output_bins = n_regular + (has_missing ? 1 : 0);
    result.reserve(output_bins);
    const double infinity = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (std::size_t bin = 0; bin < output_bins; ++bin) {
        auto& targets = y_values[bin];
        std::sort(targets.begin(), targets.end());
        const double count = static_cast<double>(targets.size());
        const double target_mean = targets.empty()
            ? nan : std::accumulate(targets.begin(), targets.end(), 0.0) / count;
        const double x_sum = std::accumulate(
            x_values[bin].begin(), x_values[bin].end(), 0.0);
        const double representative = representative_value(
            x_values[bin], x_sum, representative_statistic);
        result.push_back({
            bin == n_regular ? nan : (bin == 0 ? -infinity : splits[bin - 1]),
            bin == n_regular ? nan : (bin == splits.size() ? infinity : splits[bin]),
            static_cast<std::int64_t>(targets.size()),
            valid_count == 0 ? 0.0 : count / static_cast<double>(valid_count),
            representative, target_mean,
            targets.empty() ? nan : linear_quantile(targets, 0.25),
            targets.empty() ? nan : linear_quantile(targets, 0.50),
            targets.empty() ? nan : linear_quantile(targets, 0.75)
        });
    }
    return result;
}

}  // namespace varsculpt
