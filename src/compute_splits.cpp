#include <vector>
#include "varsculpt/mdlp.hpp"
#include "varsculpt/types.hpp"

namespace varsculpt {

std::vector<BestSplit> compute_splits(
    const std::vector<Boundary>& B,
    const VarSculptParams&            params)
{
    std::vector<BestSplit> evaluated;

    if (B.size() < 2) {
        return evaluated;
    }

    struct Seg {
        std::size_t L;
        std::size_t R;
    };

    std::vector<Seg> stack;
    stack.push_back(Seg{0, B.size() - 1});

    while (!stack.empty()) {
        Seg s = stack.back();
        stack.pop_back();

        // Segmentos sin puntos internos no se evalúan
        if (s.R <= s.L + 1) {
            continue;
        }

        Segment seg = make_segment(B, s.L, s.R);
        BestSplit best = evaluate_segment(B, seg, params);
        evaluated.push_back(best);

        if (best.found) {
            Seg sl{ s.L, best.idx };
            Seg sr{ best.idx, s.R };
            stack.push_back(sr);
            stack.push_back(sl);
        }
    }

    if (params.force_first_split && evaluated.size() == 1 &&
        evaluated.front().has_candidate && !evaluated.front().found) {
        evaluated.front().found = true;
    }

    return evaluated;
}

} // namespace varsculpt
