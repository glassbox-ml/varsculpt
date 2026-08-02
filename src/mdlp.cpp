#include <vector>
#include "varsculpt/mdlp.hpp"
#include "varsculpt/types.hpp"

namespace varsculpt {

std::vector<BestSplit> mdlp(
    const SortedView& view,
    const VarSculptParams& params)
{
    std::vector<Boundary> B = compute_boundaries(view);

    if (B.size() < 2) {
        return {};
    }

    return compute_splits(B, params);
}

} // namespace varsculpt
