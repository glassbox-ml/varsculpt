#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>
#include "varsculpt/mdlp.hpp"
#include "varsculpt/types.hpp"
#include "varsculpt/binning.hpp"
#include "varsculpt/analytics.hpp"
#include "varsculpt/preprocess.hpp"
#include "varsculpt/mdlp_fit.hpp"


int main() {
    {
        const std::vector<double> x{3.0, NAN, 1.0, 2.0};
        const std::vector<double> y{1.0, 0.0, 0.0, 1.0};
        const auto prepared = varsculpt::preprocess_data(x.data(), y.data(), x.size());
        assert((prepared.x == std::vector<double>{1.0, 2.0, 3.0}));
        assert((prepared.y == std::vector<std::int32_t>{0, 1, 1}));
        assert(prepared.missing.count == 1);
        assert(prepared.missing.c0 == 1 && prepared.missing.c1 == 0);
        assert(prepared.metadata.n_used == 3);
    }

    // The high-level raw-data route must preserve the validated MDLP core
    // output exactly while adding the Missing row without rescanning raw data.
    {
        const std::vector<double> raw_x{3.0, NAN, -1.0, 0.0, 2.0, 1.0, 4.0, -2.0};
        const std::vector<double> raw_y{1.0, 1.0, 0.0, 0.0, 1.0, 1.0, 1.0, 0.0};
        const auto prepared = varsculpt::preprocess_data(
            raw_x.data(), raw_y.data(), raw_x.size());
        const varsculpt::SortedView view{
            prepared.x.data(), prepared.y.data(), prepared.x.size()};
        varsculpt::VarSculptParams params;
        params.minobs = 1;
        const auto low_level = varsculpt::mdlp_full(view, params);
        const auto high_level = varsculpt::fit_mdlp_full_from_raw(
            raw_x.data(), raw_y.data(), raw_x.size(), params);
        assert(high_level.algorithm.splits.size() == low_level.splits.size());
        for (std::size_t i = 0; i < low_level.splits.size(); ++i) {
            assert(high_level.algorithm.splits[i].found == low_level.splits[i].found);
            assert(high_level.algorithm.splits[i].pto == low_level.splits[i].pto);
            assert(high_level.algorithm.splits[i].gain == low_level.splits[i].gain);
            assert(high_level.algorithm.splits[i].cost == low_level.splits[i].cost);
            assert(high_level.algorithm.splits[i].idx == low_level.splits[i].idx);
        }
        assert(high_level.summary.size() == low_level.segments.size() + 1);
        const auto& missing = high_level.summary.back();
        assert(std::isnan(missing.left) && std::isnan(missing.right));
        assert(missing.count == 1 && missing.c0 == 0 && missing.c1 == 1);
    }
    // compute_boundaries: caso simple con datos ya ordenados
    {
        std::vector<double> x{1.0, 1.0, 3.0, 4.0};
        std::vector<std::int32_t> y{0, 0, 1, 1};

        varsculpt::SortedView view{ x.data(), y.data(), x.size() };
        auto b = varsculpt::compute_boundaries(view);
        assert(b.size() == 3);
    }

    // The algorithm runs normally and only its single rejected root candidate
    // is accepted afterwards when explicitly requested.
    {
        std::vector<double> x;
        std::vector<std::int32_t> y;
        for (int i = 1; i <= 20; ++i) {
            x.push_back(static_cast<double>(i));
            y.push_back(static_cast<std::int32_t>((i + 1) % 2));
        }
        const varsculpt::SortedView view{x.data(), y.data(), x.size()};
        varsculpt::VarSculptParams normal;
        const auto rejected = varsculpt::mdlp(view, normal);
        assert(rejected.size() == 1 && rejected[0].has_candidate);
        assert(!rejected[0].found);

        varsculpt::VarSculptParams forced;
        forced.force_first_split = true;
        const auto accepted = varsculpt::mdlp(view, forced);
        assert(accepted.size() == 1);
        assert(accepted[0].found);
        assert(accepted[0].pto == rejected[0].pto);
    }

    // Forcing cannot manufacture a split when minobs leaves no valid candidate.
    {
        const std::vector<double> x{1.0, 2.0, 3.0, 4.0};
        const std::vector<std::int32_t> y{0, 1, 0, 1};
        const varsculpt::SortedView view{x.data(), y.data(), x.size()};
        varsculpt::VarSculptParams params;
        params.minobs = 10;
        params.force_first_split = true;
        const auto result = varsculpt::mdlp(view, params);
        assert(result.size() == 1);
        assert(!result[0].has_candidate && !result[0].found);
    }

    {
        const std::vector<double> reference{0.0, 1.0, 2.0, 3.0};
        const std::vector<double> current{0.0, 0.0, 2.0, 3.0};
        const std::vector<double> splits{1.5};
        const auto comparison = varsculpt::compare_distributions(
            reference.data(), reference.size(), current.data(), current.size(), splits);
        assert(comparison.rows.size() == 3);
        assert(comparison.ks == 0.0);

        const std::vector<double> separated_reference{0.0, 1.0, 2.0};
        const std::vector<double> separated_current{10.0, 11.0, 12.0};
        const std::vector<double> separating_split{5.0};
        const auto separated = varsculpt::compare_distributions(
            separated_reference.data(), separated_reference.size(),
            separated_current.data(), separated_current.size(), separating_split);
        assert(separated.ks == 1.0);

        const std::vector<std::int32_t> y{0, 0, 1, 1};
        const auto lorenz = varsculpt::lorenz_curve(reference.data(), y.data(), y.size());
        assert(lorenz.auc == 1.0 && lorenz.gini == 1.0);

        const std::vector<double> representatives{0.0, 2.0};
        const auto membership = varsculpt::membership_matrix(
            reference.data(), reference.size(), representatives.data(), representatives.size());
        assert(membership[3] == 0.5 && membership[4] == 0.5);
    }

    // Generic binning methods share deterministic cut and transform semantics.
    {
        std::vector<double> x{0.0, 1.0, 2.0, 3.0};
        std::vector<std::int32_t> y{0, 0, 1, 1};
        const auto splits = varsculpt::equal_width_splits(x.data(), x.size(), 2);
        assert(splits.size() == 1 && splits[0] == 1.5);
        const std::vector<double> reversed{x.rbegin(), x.rend()};
        assert(varsculpt::equal_width_splits(
            reversed.data(), reversed.size(), 2) == splits);
        const std::vector<double> missing_and_non_finite{
            NAN, INFINITY, 0.0, 3.0, -INFINITY};
        assert(varsculpt::equal_width_splits(
            missing_and_non_finite.data(), missing_and_non_finite.size(), 2) ==
            splits);
        const std::vector<double> repeated_width{0.0, 0.0, 3.0, 3.0};
        assert(varsculpt::equal_width_splits(
            repeated_width.data(), repeated_width.size(), 2) == splits);
        const auto codes = varsculpt::assign_bins(x.data(), x.size(), splits);
        assert((codes == std::vector<std::int64_t>{0, 0, 1, 1}));
        const auto summary = varsculpt::summarize_binary(
            x.data(), y.data(), x.size(), splits);
        assert(summary.size() == 2);
        assert(summary[0].count == 2 && summary[0].event_rate == 0.0);
        assert(summary[1].count == 2 && summary[1].event_rate == 1.0);
        const std::vector<double> skewed_x{0.0, 1.0, 10.0};
        const std::vector<std::int32_t> skewed_y{0, 0, 1};
        const auto median_summary = varsculpt::summarize_binary(
            skewed_x.data(), skewed_y.data(), skewed_x.size(), {},
            varsculpt::SummaryStatistic::Median);
        assert(median_summary[0].representative == 1.0);

        const std::vector<double> outliers{0.0, 1.0, 2.0, 3.0, 100.0};
        const auto robust = varsculpt::equal_width_splits(
            outliers.data(), outliers.size(), 3, varsculpt::WidthRange::Iqr,
            0.05, 0.95, 1.5);
        assert((robust == std::vector<double>{2.0, 4.0}));
        const auto quantile_range = varsculpt::equal_width_splits(
            x.data(), x.size(), 2, varsculpt::WidthRange::Quantile,
            0.25, 0.75, 1.5);
        assert(quantile_range.size() == 1 && quantile_range[0] == 1.5);

        const std::vector<double> constant(20, 1.0);
        assert(varsculpt::quantile_splits(
            constant.data(), constant.size(), 5).empty());
        for (const auto range : {varsculpt::WidthRange::Full,
                                 varsculpt::WidthRange::Quantile,
                                 varsculpt::WidthRange::Iqr}) {
            assert(varsculpt::equal_width_splits(
                constant.data(), constant.size(), 5, range).empty());
        }

        const std::vector<double> repeated{1.0, 1.0, 1.0, 2.0, 2.0, 2.0};
        for (const std::size_t n_bins : {3, 5}) {
            const auto repeated_splits = varsculpt::quantile_splits(
                repeated.data(), repeated.size(), n_bins);
            assert((repeated_splits == std::vector<double>{1.0}));
            const auto repeated_codes = varsculpt::assign_bins(
                repeated.data(), repeated.size(), repeated_splits);
            assert((repeated_codes ==
                    std::vector<std::int64_t>{0, 0, 0, 1, 1, 1}));
        }

        const std::vector<double> three_values{1.0, 1.0, 2.0, 2.0, 3.0, 3.0};
        assert((varsculpt::quantile_splits(
            three_values.data(), three_values.size(), 5) ==
            std::vector<double>{1.0, 2.0}));
    }

    return 0;
}
