#pragma once

#include <vector>
#include <cstdint>
#include <cstddef>

namespace varsculpt {

struct SortedView {
    const double* x;
    const std::int32_t* y;
    std::size_t n;
};

struct Boundary {
    double pto_corte;
    std::int64_t c0; // acumulado de clases 0 hasta el corte (inclusive)
    std::int64_t c1; // acumulado de clases 1 hasta el corte (inclusive)
};

struct Segment {
    std::size_t  L;
    std::size_t  R;
    std::int64_t base_c0;
    std::int64_t base_c1;
    std::int64_t total_c0;
    std::int64_t total_c1;
};

struct BestSplit {
    bool        found = false;
    bool        has_candidate = false;
    double      pto   = 0.0;
    double      gain  = 0.0;

    double      cost_pos    = 0.0;
    double      cost_struct = 0.0;
    double      cost        = 0.0;   // total: alpha*C_pos + beta*C_struct

    std::size_t idx  = 0;   // índice en el vector de boundaries
};

struct CostParams {
    double alpha_pos   = 1.0;
    double beta_struct = 1.0;
};

enum class MonotonicityMode {
    None,
    Local,
    Global,
    LocalAndGlobal
};

struct VarSculptParams {
    CostParams        cost;
    std::int64_t      minobs       = 0;
    int               monotona_direction = 0; // -1, 0, +1
    MonotonicityMode  monotonicity = MonotonicityMode::None;
    bool              force_first_split = false;
};

struct SummaryInterval {
    double      left;
    double      right;
    std::int64_t c0;
    std::int64_t c1;
    std::int64_t total;
    double      p1;
};

} // namespace varsculpt
