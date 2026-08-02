#pragma once

#include <vector>
#include <cstdint>
#include <cstddef>
#include "types.hpp"

namespace varsculpt {

// Busqueda de boundaries points + conteo de clases
std::vector<Boundary> compute_boundaries(const SortedView& sorted);

// Construcción de un segmento a partir de boundaries
Segment make_segment(const std::vector<Boundary>& B,
                     std::size_t L,
                     std::size_t R);

// Mejor punto de corte interno de un segmento
BestSplit evaluate_segment(
    const std::vector<Boundary>& B,
    const Segment&              seg,
    const VarSculptParams&           params);

// Búsqueda iterativa de cortes óptimos sobre todos los segmentos
std::vector<BestSplit> compute_splits(
    const std::vector<Boundary>& B,
    const VarSculptParams&            params);

// Pipeline completo: boundaries + evaluate_segment iterativo
std::vector<BestSplit> mdlp(
    const SortedView& view,
    const VarSculptParams& params);

struct MdlpFullResult {
    std::vector<BestSplit>      splits;
    std::vector<SummaryInterval> segments;
};

// MDLP + resumen de segmentos finales a partir de los splits aceptados
MdlpFullResult mdlp_full(
    const SortedView& view,
    const VarSculptParams& params);

} // namespace varsculpt
