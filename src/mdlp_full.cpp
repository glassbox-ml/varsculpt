#include <vector>
#include <algorithm>
#include <limits>
#include "varsculpt/mdlp.hpp"
#include "varsculpt/types.hpp"

namespace varsculpt {

static SummaryInterval make_interval(double left, double right,
                                     std::int64_t c0, std::int64_t c1) {
    SummaryInterval seg;
    seg.left  = left;
    seg.right = right;
    seg.c0    = c0;
    seg.c1    = c1;
    seg.total = c0 + c1;
    seg.p1    = (seg.total > 0) ? static_cast<double>(seg.c1) / static_cast<double>(seg.total) : 0.0;
    return seg;
}

MdlpFullResult mdlp_full(
    const SortedView& view,
    const VarSculptParams& params)
{
    MdlpFullResult out;
    std::vector<Boundary> B = compute_boundaries(view);

    if (B.empty()) {
        return out;
    }

    out.splits = compute_splits(B, params);

    // índices de splits aceptados (found=true)
    std::vector<std::size_t> idx;
    idx.reserve(out.splits.size());
    for (const auto& s : out.splits) {
        if (s.found) {
            idx.push_back(s.idx);
        }
    }

    if (idx.empty()) {
        const Boundary& last = B.back();
        out.segments.push_back(
            make_interval(-std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::infinity(),
                          last.c0, last.c1));
        return out;
    }

    std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
        return B[a].pto_corte < B[b].pto_corte;
    });
    idx.erase(std::unique(idx.begin(), idx.end()), idx.end());

    double left = -std::numeric_limits<double>::infinity();
    std::int64_t prev_c0 = 0;
    std::int64_t prev_c1 = 0;

    for (std::size_t k : idx) {
        const Boundary& bk = B[k];
        std::int64_t c0_seg = bk.c0 - prev_c0;
        std::int64_t c1_seg = bk.c1 - prev_c1;
        out.segments.push_back(
            make_interval(left, bk.pto_corte, c0_seg, c1_seg));
        left = bk.pto_corte;
        prev_c0 = bk.c0;
        prev_c1 = bk.c1;
    }

    const Boundary& last = B.back();
    std::int64_t c0_last = last.c0 - prev_c0;
    std::int64_t c1_last = last.c1 - prev_c1;
    out.segments.push_back(
        make_interval(left, std::numeric_limits<double>::infinity(), c0_last, c1_last));

    return out;
}

} // namespace varsculpt
