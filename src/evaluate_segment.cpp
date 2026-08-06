#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include <algorithm>

#include "varsculpt/constants.hpp"  // constexpr double varsculpt::LOG2_7 = std::log2(7.0);
#include "varsculpt/types.hpp"     // BestSplit, Segment, Boundary, VarSculptParams
#include "varsculpt/mdlp.hpp"

namespace varsculpt {

// =============================================================
// Entropía binaria H(n0, n1)
// =============================================================
static inline double entropy(std::int64_t n0, std::int64_t n1)
{
    const std::int64_t n = n0 + n1;
    if (n == 0 || n0 == 0 || n1 == 0)
        return 0.0;

    const double d  = static_cast<double>(n);
    const double p0 = static_cast<double>(n0) / d;
    const double p1 = static_cast<double>(n1) / d;

    return -(p0 * std::log2(p0) + p1 * std::log2(p1));
}

// =============================================================
// Devuelve SOLO el mejor punto de corte que cumpla:
//  - minobs
//  - monotonía local (si aplica)
//  - gain > cost  (criterio MDLP)
//
// Además devuelve:
//  - gain
//  - cost_pos
//  - cost_struct
//  - cost_total = alpha*C_pos + beta*C_struct
// =============================================================
BestSplit evaluate_segment(const std::vector<Boundary>& B,
                           const Segment&              seg,
                           const VarSculptParams&           params)
{
    BestSplit best; // found = false por defecto

    const std::size_t L = seg.L;
    const std::size_t R = seg.R;

    // cheques básicos
    if (B.empty() || L >= R || R >= B.size())
        return best;

    const std::int64_t total_c0 = seg.total_c0;
    const std::int64_t total_c1 = seg.total_c1;
    const std::int64_t N        = total_c0 + total_c1;

    if (N <= 1)
        return best;

    const double Nd = static_cast<double>(N);

    // Entropía total del segmento completo
    const double ent_total = entropy(total_c0, total_c1);

    // Coste posicional C_pos
    const double C_pos = (N > 1)
        ? std::log2(Nd - 1.0) / Nd
        : 0.0;

    // Parámetros del método
    const double alpha_pos   = params.cost.alpha_pos;
    const double beta_struct = params.cost.beta_struct;
    const std::int64_t minobs     = params.minobs;
    const int          mono_dir   = params.monotona_direction;

    const bool use_local_mono =
        (params.monotonicity == MonotonicityMode::Local ||
         params.monotonicity == MonotonicityMode::LocalAndGlobal);

    // Selección del mejor corte
    double best_ent_ind    = std::numeric_limits<double>::infinity();
    double best_gain       = 0.0;
    double best_cost       = 0.0;
    double best_cost_pos   = 0.0;
    double best_cost_struct= 0.0;
    double best_pto        = 0.0;

    // Rango de candidatos: SOLO internos
    const std::size_t i_begin = L + 1;
    const std::size_t i_end   = R - 1;

    if (i_begin > i_end)
        return best;

    // =========================================================
    // Bucle principal
    // =========================================================
    for (std::size_t i = i_begin; i <= i_end; ++i)
    {
        // Conteos Left
        const std::int64_t n0_L = B[i].c0 - seg.base_c0;
        const std::int64_t n1_L = B[i].c1 - seg.base_c1;
        const std::int64_t n_L  = n0_L + n1_L;

        // Conteos Right
        const std::int64_t n0_R = total_c0 - n0_L;
        const std::int64_t n1_R = total_c1 - n1_L;
        const std::int64_t n_R  = n0_R + n1_R;

        // Restricción minobs
        if (n_L <= minobs || n_R <= minobs)
            continue;

        // Entropías de cada lado
        const double ent_L = entropy(n0_L, n1_L);
        const double ent_R = entropy(n0_R, n1_R);

        // Entropía inducida
        const double ent_ind =
            (static_cast<double>(n_L) * ent_L +
             static_cast<double>(n_R) * ent_R) / Nd;

        // Ganancia
        const double gain = ent_total - ent_ind;

        // Coste estructural Δ/N
        const double delta =
            varsculpt::LOG2_7 - 2.0 * (ent_total - ent_L - ent_R);

        const double C_struct = delta / Nd;

        // Coste total MDLP
        const double cost_total =
            alpha_pos * C_pos + beta_struct * C_struct;

        // Monotonía local (si aplica)
        // if (use_local_mono && mono_dir != 0)
        // {
        //     const __int128 left_ratio =
        //         static_cast<__int128>(n1_R) * static_cast<__int128>(n_L);
        //     const __int128 right_ratio =
        //         static_cast<__int128>(n1_L) * static_cast<__int128>(n_R);

        //     bool mono_ok = true;

        //     if (mono_dir > 0) {      // creciente
        //         if (left_ratio < right_ratio)
        //             mono_ok = false;
        //     } else {                 // decreciente
        //         if (left_ratio > right_ratio)
        //             mono_ok = false;
        //     }

        //     if (!mono_ok)
        //         continue;
        // }
        
        if (use_local_mono && mono_dir != 0)
        {
            double rate_R = static_cast<double>(n1_R) / static_cast<double>(n_R);
            double rate_L = static_cast<double>(n1_L) / static_cast<double>(n_L);

            bool mono_ok =
                (mono_dir > 0) ? (rate_R >= rate_L)
                            : (rate_R <= rate_L);

            if (!mono_ok)
                continue;
        }

        // Seleccionar el mejor (mínima entropía inducida)
        if (ent_ind < best_ent_ind)
        {
            best_ent_ind     = ent_ind;
            best_gain        = gain;
            best_cost_pos    = C_pos;
            best_cost_struct = C_struct;
            best_cost        = cost_total;
            best_pto         = B[i].pto_corte;
            best.idx         = i;
        }
    }

    // =========================================================
    // Aceptación final → criterio MDLP: gain > cost
    // =========================================================
    if (best_ent_ind < std::numeric_limits<double>::infinity())
    {
        best.has_candidate = true;
        best.gain        = best_gain;
        best.cost        = best_cost;
        best.cost_pos    = best_cost_pos;
        best.cost_struct = best_cost_struct;
        best.pto         = best_pto;

        // el criterio REAL de aceptación
        best.found = (best_gain > best_cost);
    }

    return best;
}

} // namespace varsculpt
