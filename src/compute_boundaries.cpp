#include <vector>
#include <cstdint>
#include <cstddef>
#include "varsculpt/types.hpp"
#include "varsculpt/mdlp.hpp"

namespace varsculpt {

std::vector<Boundary> compute_boundaries(const SortedView& sorted)
{
    const double* x = sorted.x;
    const std::int32_t* y = sorted.y;
    const std::size_t n = sorted.n;

    if (n == 0) {
        return {};  
    }       

    std::vector<Boundary> out;
    out.reserve(n);   // máximo posible
    // iniciamos contadores a cero
    std::int64_t c0 = 0;
    std::int64_t c1 = 0;

    double prev_x  = x[0];
    int    prev_y = y[0];

       // --- Primera entrada: se incluye siempre como  boundary inicial ---
    {
        Boundary b0;
        b0.pto_corte = prev_x;  // mismo valor inicial que tenías en R
        b0.c0        = c0;
        b0.c1        = c1;
        out.push_back(b0);
    }

    // Tras añadir actualizamos los contadores
    if (prev_y == 0) ++c0; else ++c1;

    // --- Primera entrada: no hay corte aún, pero la ponemos por
    //     compatibilidad con tu R (posición inicial)
    // {
    //     Boundary b;
    //     b.pto_corte = prev_x;  // mismo valor inicial que tenías en R
    //     b.c0        = c0;
    //     b.c1        = c1;
    //     out.push_back(b);
    // }

    // --- Bucle principal: O(n), todo inline ---
    for (std::size_t i = 1; i < n; ++i)
    {
        const double  xi = x[i];
        const std::int32_t yi = y[i];

        // // prefix sums inline
        // if (yi == 0) ++c0; else ++c1;

        // boundary si cambia x Y cambia y
        // if-friendly (una sola condición simple)
        if (xi != prev_x && yi != prev_y)
        {
            Boundary b;
            b.pto_corte = 0.5 * (prev_x + xi); // EXACTO a tu R
            b.c0        = c0;
            b.c1        = c1;
            out.push_back(b);
        }
        // prefix sums inline
        if (yi == 0) ++c0; else ++c1;
        prev_x = xi;
        prev_y = yi;
    }
    // ÚLTIMO BOUNDARY (crucial)
    // representa los totales: clase0.inf = c0, clase1.inf = c1
    
    { 
        Boundary b ;
        b.pto_corte=x[n-1];
        b.c0=c0;
        b.c1=c1;
        out.push_back(b);
    }
    
    return out;
}

} // namespace varsculpt
