#include "varsculpt/mdlp_fit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace varsculpt {
namespace {

SortedView sorted_view(const PreprocessResult& prepared) {
    return {prepared.x.data(), prepared.y.data(), prepared.x.size()};
}

double sorted_representative(const std::vector<double>& values,
                             std::size_t begin, std::size_t end,
                             SummaryStatistic statistic) {
    if (begin == end) return std::numeric_limits<double>::quiet_NaN();
    if (statistic == SummaryStatistic::Mean) {
        double sum = 0.0;
        for (std::size_t i = begin; i < end; ++i) sum += values[i];
        return sum / static_cast<double>(end - begin);
    }
    const std::size_t size = end - begin;
    const std::size_t middle = begin + size / 2;
    if (size % 2 == 1) return values[middle];
    return values[middle - 1] + (values[middle] - values[middle - 1]) * 0.5;
}

std::vector<BinningSummary> complete_summary(
    const PreprocessResult& prepared, const MdlpFullResult& result,
    SummaryStatistic representative) {
    std::vector<BinningSummary> summary;
    summary.reserve(result.segments.size() +
                    (prepared.missing.count > 0 ? 1 : 0));
    const std::int64_t denominator =
        static_cast<std::int64_t>(prepared.x.size()) + prepared.missing.count;
    std::size_t begin = 0;
    for (const auto& segment : result.segments) {
        std::size_t end = prepared.x.size();
        if (std::isfinite(segment.right)) {
            end = static_cast<std::size_t>(std::upper_bound(
                prepared.x.begin() + static_cast<std::ptrdiff_t>(begin),
                prepared.x.end(), segment.right) - prepared.x.begin());
        }
        if (static_cast<std::int64_t>(end - begin) != segment.total) {
            throw std::logic_error(
                "fit_mdlp_full: el resumen no coincide con los segmentos MDLP");
        }
        summary.push_back({
            segment.left, segment.right, segment.total,
            denominator == 0 ? 0.0 :
                static_cast<double>(segment.total) /
                    static_cast<double>(denominator),
            segment.c0, segment.c1, segment.p1,
            sorted_representative(prepared.x, begin, end, representative)
        });
        begin = end;
    }
    if (prepared.missing.count > 0) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        summary.push_back({
            nan, nan, prepared.missing.count,
            denominator == 0 ? 0.0 :
                static_cast<double>(prepared.missing.count) /
                    static_cast<double>(denominator),
            prepared.missing.c0, prepared.missing.c1,
            static_cast<double>(prepared.missing.c1) /
                static_cast<double>(prepared.missing.count),
            nan
        });
    }
    return summary;
}

}  // namespace

std::vector<Boundary> compute_boundaries_from_raw(
    const double* x, const double* y, std::size_t n,
    std::optional<double> value, double percentile) {
    const auto prepared = preprocess_data(x, y, n, value, percentile);
    return compute_boundaries(sorted_view(prepared));
}

std::vector<BestSplit> fit_mdlp_from_raw(
    const double* x, const double* y, std::size_t n,
    const VarSculptParams& params, std::optional<double> value,
    double percentile) {
    const auto prepared = preprocess_data(x, y, n, value, percentile);
    return mdlp(sorted_view(prepared), params);
}

MdlpFitResult fit_mdlp_full_from_raw(
    const double* x, const double* y, std::size_t n,
    const VarSculptParams& params, std::optional<double> value,
    double percentile, SummaryStatistic representative) {
    const auto prepared = preprocess_data(x, y, n, value, percentile);
    MdlpFitResult output;
    output.algorithm = mdlp_full(sorted_view(prepared), params);
    output.summary = complete_summary(prepared, output.algorithm, representative);
    output.metadata = prepared.metadata;
    return output;
}

}  // namespace varsculpt
