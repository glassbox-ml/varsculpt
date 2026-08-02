#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace varsculpt {

enum class SummaryStatistic { Mean, Median };
enum class WidthRange { Full, Quantile, Iqr };

// Statistics for one interval. Intervals use the convention (left, right].
struct BinningSummary {
    double left;
    double right;
    std::int64_t count;
    double percentage;
    std::int64_t c0;
    std::int64_t c1;
    double event_rate;
    double representative;
};

struct ContinuousBinningSummary {
    double left;
    double right;
    std::int64_t count;
    double percentage;
    double representative;
    double target_mean;
    double target_p25;
    double target_median;
    double target_p75;
};

// Cut generators shared by the R and Python interfaces.
std::vector<double> equal_width_splits(const double* x, std::size_t n,
                                       std::size_t n_bins,
                                       WidthRange range = WidthRange::Full,
                                       double lower_quantile = 0.05,
                                       double upper_quantile = 0.95,
                                       double iqr_k = 1.5);
std::vector<double> quantile_splits(const double* x, std::size_t n,
                                    std::size_t n_bins);
std::vector<double> normalize_splits(const double* splits, std::size_t n);

// Missing x values receive code -1; regular bins are numbered from zero.
std::vector<std::int64_t> assign_bins(const double* x, std::size_t n,
                                      const std::vector<double>& splits);

// Builds the standard binary-target summary in one native pass.
std::vector<BinningSummary> summarize_binary(
    const double* x, const std::int32_t* y, std::size_t n,
    const std::vector<double>& splits,
    SummaryStatistic representative = SummaryStatistic::Mean);

std::vector<ContinuousBinningSummary> summarize_continuous(
    const double* x, const double* y, std::size_t n,
    const std::vector<double>& splits,
    SummaryStatistic representative = SummaryStatistic::Mean);

}  // namespace varsculpt
