#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace varsculpt {

struct MissingBinarySummary {
    std::int64_t count = 0;
    std::int64_t c0 = 0;
    std::int64_t c1 = 0;
};

struct PreprocessMetadata {
    std::size_t n_input = 0;
    std::size_t n_used = 0;
    std::size_t n_missing_x = 0;
    std::size_t n_missing_y = 0;
    std::size_t n_missing_both = 0;
    std::size_t n_non_finite = 0;
    bool target_was_binary = true;
    double threshold = 0.0;
};

// Owning output of MDLP preparation. x/y retain exactly the established
// filtering, binarization and stable ordering. The added aggregates are
// constant-size metadata; only targets belonging to missing x values are held
// temporarily while a continuous-target threshold is being determined.
struct PreprocessResult {
    std::vector<double> x;
    std::vector<std::int32_t> y;
    MissingBinarySummary missing;
    PreprocessMetadata metadata;
};

// Filter non-finite pairs, optionally binarize y, then stably sort by x and y.
PreprocessResult preprocess_data(
    const double* x, const double* y, std::size_t n,
    std::optional<double> value = std::nullopt, double percentile = 50.0);

}  // namespace varsculpt
