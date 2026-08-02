// #include "varsculpt/mdlp.hpp"
#include "varsculpt/types.hpp"
#include <cmath>
#include <limits>

namespace varsculpt {

    Segment make_segment(const std::vector<Boundary>& B,
                        std::size_t L,
                        std::size_t R)
    {
        Segment seg{L, R, 0, 0, 0, 0};

        if (B.empty() || L >= R || R >= B.size()) {
            return seg;
        }
        seg.base_c0  = B[L].c0;
        seg.base_c1  = B[L].c1;
        seg.total_c0 = B[R].c0 - seg.base_c0;
        seg.total_c1 = B[R].c1 - seg.base_c1;
        // if (L == 0) {
        //     seg.total_c0 = B[R].c0;
        //     seg.total_c1 = B[R].c1;
        // } else {
        //     seg.base_c0  = B[L].c0;
        //     seg.base_c1  = B[L].c1;
        //     seg.total_c0 = B[R].c0 - seg.base_c0;
        //     seg.total_c1 = B[R].c1 - seg.base_c1;
        // }

        return seg;
    }

} // namespace varsculpt
