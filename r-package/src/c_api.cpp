#include "r_utils.h"
#include <R.h>
#include <Rinternals.h>
#include <vector>
#include <cstdint>
#include <stdexcept>

#include "varsculpt.hpp"
// #include "varsculpt/mdlp.hpp"
// #include "varsculpt/types.hpp"

static void ensure_lengths(SEXP x, SEXP y, const char *fname)
{
    if (Rf_xlength(x) != Rf_xlength(y))
    {
        Rf_error("%s: x e y deben tener misma longitud", fname);
    }
}

extern "C" SEXP varsculpt_mdlp(
    SEXP x_sexp,      // numeric
    SEXP y_sexp,      // integer 0/1
    SEXP params_list  // lista de parámetros
)
{
    VARSCULPT_R_BEGIN;

    if (!Rf_isReal(x_sexp))
        Rf_error("mdlp: x debe ser numeric");
    if (!Rf_isInteger(y_sexp))
        Rf_error("mdlp: y debe ser integer 0/1");
    if (Rf_xlength(x_sexp) != Rf_xlength(y_sexp))
        Rf_error("mdlp: x e y deben tener la misma longitud");

    const R_xlen_t n = Rf_xlength(x_sexp);
    const double* xptr = REAL(x_sexp);
    const int*    yptr = INTEGER(y_sexp);

    varsculpt::SortedView view;
    view.x = xptr;
    view.y = yptr;
    view.n = static_cast<std::size_t>(n);

    if (!Rf_isNewList(params_list))
        Rf_error("mdlp: params debe ser lista");

    varsculpt::VarSculptParams params;
    params.minobs = static_cast<std::int64_t>(
        INTEGER(VECTOR_ELT(params_list, 0))[0]
    );
    params.monotonicity =
        static_cast<varsculpt::MonotonicityMode>(
            INTEGER(VECTOR_ELT(params_list, 1))[0]
        );
    params.monotona_direction =
        INTEGER(VECTOR_ELT(params_list, 2))[0];
    params.cost.alpha_pos   = REAL(VECTOR_ELT(params_list, 3))[0];
    params.cost.beta_struct = REAL(VECTOR_ELT(params_list, 4))[0];
    params.force_first_split = LOGICAL(VECTOR_ELT(params_list, 5))[0];

    std::vector<varsculpt::BestSplit> evals = varsculpt::mdlp(view, params);
    const R_xlen_t m = static_cast<R_xlen_t>(evals.size());

    SEXP found = VARSCULPT_R_PROTECT(Rf_allocVector(LGLSXP, m));
    SEXP pto   = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP gain  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cpos  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cstr  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cost  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP idx   = VARSCULPT_R_PROTECT(Rf_allocVector(INTSXP, m));

    for (R_xlen_t i = 0; i < m; ++i) {
        LOGICAL(found)[i] = evals[i].found;
        REAL(pto)[i]      = evals[i].pto;
        REAL(gain)[i]     = evals[i].gain;
        REAL(cpos)[i]     = evals[i].cost_pos;
        REAL(cstr)[i]     = evals[i].cost_struct;
        REAL(cost)[i]     = evals[i].cost;
        INTEGER(idx)[i]   = static_cast<int>(evals[i].idx);
    }

    SEXP out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 7));
    SET_VECTOR_ELT(out, 0, found);
    SET_VECTOR_ELT(out, 1, pto);
    SET_VECTOR_ELT(out, 2, gain);
    SET_VECTOR_ELT(out, 3, cpos);
    SET_VECTOR_ELT(out, 4, cstr);
    SET_VECTOR_ELT(out, 5, cost);
    SET_VECTOR_ELT(out, 6, idx);

    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 7));
    SET_STRING_ELT(names, 0, Rf_mkChar("found"));
    SET_STRING_ELT(names, 1, Rf_mkChar("pto"));
    SET_STRING_ELT(names, 2, Rf_mkChar("gain"));
    SET_STRING_ELT(names, 3, Rf_mkChar("cost_pos"));
    SET_STRING_ELT(names, 4, Rf_mkChar("cost_struct"));
    SET_STRING_ELT(names, 5, Rf_mkChar("cost"));
    SET_STRING_ELT(names, 6, Rf_mkChar("idx"));
    Rf_setAttrib(out, R_NamesSymbol, names);

    VARSCULPT_R_RETURN(out);
}

extern "C" SEXP varsculpt_mdlp_full(
    SEXP x_sexp,
    SEXP y_sexp,
    SEXP params_list
)
{
    VARSCULPT_R_BEGIN;

    if (!Rf_isReal(x_sexp))
        Rf_error("mdlp_full: x debe ser numeric");
    if (!Rf_isInteger(y_sexp))
        Rf_error("mdlp_full: y debe ser integer 0/1");
    if (Rf_xlength(x_sexp) != Rf_xlength(y_sexp))
        Rf_error("mdlp_full: x e y deben tener la misma longitud");
    if (!Rf_isNewList(params_list))
        Rf_error("mdlp_full: params debe ser lista");

    const R_xlen_t n = Rf_xlength(x_sexp);
    const double* xptr = REAL(x_sexp);
    const int* yptr = INTEGER(y_sexp);

    varsculpt::SortedView view;
    view.x = xptr;
    view.y = yptr;
    view.n = static_cast<std::size_t>(n);

    varsculpt::VarSculptParams params;
    params.minobs = static_cast<std::int64_t>(
        INTEGER(VECTOR_ELT(params_list, 0))[0]
    );
    params.monotonicity =
        static_cast<varsculpt::MonotonicityMode>(
            INTEGER(VECTOR_ELT(params_list, 1))[0]
        );
    params.monotona_direction =
        INTEGER(VECTOR_ELT(params_list, 2))[0];
    params.cost.alpha_pos   = REAL(VECTOR_ELT(params_list, 3))[0];
    params.cost.beta_struct = REAL(VECTOR_ELT(params_list, 4))[0];
    params.force_first_split = LOGICAL(VECTOR_ELT(params_list, 5))[0];

    varsculpt::MdlpFullResult res = varsculpt::mdlp_full(view, params);

    // mdpl component
    const R_xlen_t m = static_cast<R_xlen_t>(res.splits.size());
    SEXP found = VARSCULPT_R_PROTECT(Rf_allocVector(LGLSXP, m));
    SEXP pto   = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP gain  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cpos  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cstr  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP cost  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP idx   = VARSCULPT_R_PROTECT(Rf_allocVector(INTSXP, m));

    for (R_xlen_t i = 0; i < m; ++i) {
        LOGICAL(found)[i] = res.splits[i].found;
        REAL(pto)[i]      = res.splits[i].pto;
        REAL(gain)[i]     = res.splits[i].gain;
        REAL(cpos)[i]     = res.splits[i].cost_pos;
        REAL(cstr)[i]     = res.splits[i].cost_struct;
        REAL(cost)[i]     = res.splits[i].cost;
        INTEGER(idx)[i]   = static_cast<int>(res.splits[i].idx);
    }

    SEXP mdpl_out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 7));
    SET_VECTOR_ELT(mdpl_out, 0, found);
    SET_VECTOR_ELT(mdpl_out, 1, pto);
    SET_VECTOR_ELT(mdpl_out, 2, gain);
    SET_VECTOR_ELT(mdpl_out, 3, cpos);
    SET_VECTOR_ELT(mdpl_out, 4, cstr);
    SET_VECTOR_ELT(mdpl_out, 5, cost);
    SET_VECTOR_ELT(mdpl_out, 6, idx);

    // summary component
    const R_xlen_t s = static_cast<R_xlen_t>(res.segments.size());
    SEXP left  = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));
    SEXP right = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));
    SEXP c0    = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));
    SEXP c1    = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));
    SEXP total = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));
    SEXP p1    = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, s));

    for (R_xlen_t i = 0; i < s; ++i) {
        REAL(left)[i]  = res.segments[i].left;
        REAL(right)[i] = res.segments[i].right;
        REAL(c0)[i]    = static_cast<double>(res.segments[i].c0);
        REAL(c1)[i]    = static_cast<double>(res.segments[i].c1);
        REAL(total)[i] = static_cast<double>(res.segments[i].total);
        REAL(p1)[i]    = res.segments[i].p1;
    }

    SEXP summary_out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 6));
    SET_VECTOR_ELT(summary_out, 0, left);
    SET_VECTOR_ELT(summary_out, 1, right);
    SET_VECTOR_ELT(summary_out, 2, c0);
    SET_VECTOR_ELT(summary_out, 3, c1);
    SET_VECTOR_ELT(summary_out, 4, total);
    SET_VECTOR_ELT(summary_out, 5, p1);

    SEXP out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 2));
    SET_VECTOR_ELT(out, 0, mdpl_out);
    SET_VECTOR_ELT(out, 1, summary_out);

    VARSCULPT_R_RETURN(out);
}
extern "C" SEXP varsculpt_mdlp_opt(
    SEXP x_sexp,      // numeric
    SEXP y_sexp,      // integer
    SEXP sorted_sexp, // logical
    SEXP params_list  // lista de parámetros
);

extern "C" SEXP varsculpt_mdlp_full(
    SEXP x_sexp,
    SEXP y_sexp,
    SEXP params_list
);
// -------------------------------------------
// compute_boundaries:
//  - NO convierte tipos
//  - NO reordena datos
//  - NO hace copias de x ni y
//  - Asume que R ya ha preparado los datos:
//        x = numeric sorted
//        y = integer 0/1 sorted in parallel
// -------------------------------------------

extern "C" SEXP varsculpt_compute_boundaries(SEXP x_sexp, SEXP y_sexp)
{
    VARSCULPT_R_BEGIN;

    // 1) Validar tipos SIN copiar:
    if (!Rf_isReal(x_sexp))
        Rf_error("compute_boundaries: x debe ser un vector numeric (double)");

    if (!Rf_isInteger(y_sexp))
        Rf_error("compute_boundaries: y debe ser un vector integer 0/1");

    // 2) Validar longitudes:
    if (Rf_xlength(x_sexp) != Rf_xlength(y_sexp))
        Rf_error("compute_boundaries: x e y deben tener la misma longitud");

    const R_xlen_t n = Rf_xlength(x_sexp);

    const double *xptr = REAL(x_sexp);
    const int *yptr = INTEGER(y_sexp);

    // 3) Crear vista sin copia:
    varsculpt::SortedView view;
    view.x = xptr;
    view.y = yptr;
    view.n = static_cast<std::size_t>(n);

    // 4) Llamar al core C++:
    std::vector<varsculpt::Boundary> B = varsculpt::compute_boundaries(view);

    const R_xlen_t m = static_cast<R_xlen_t>(B.size());

    // 5) Construir salida R (SIEMPRE double para c1/c0 porque son int64_t):
    SEXP pto = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP c0 = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));
    SEXP c1 = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, m));

    for (R_xlen_t i = 0; i < m; ++i)
    {
        REAL(pto)
        [i] = B[i].pto_corte;
        REAL(c0)
        [i] = static_cast<double>(B[i].c0);
        REAL(c1)
        [i] = static_cast<double>(B[i].c1);
    }

    // 6) Empaquetar en lista:
    SEXP out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 3));
    SET_VECTOR_ELT(out, 0, pto);
    SET_VECTOR_ELT(out, 1, c0);
    SET_VECTOR_ELT(out, 2, c1);

    // // 7) Añadir nombres:
    // SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 3));
    // SET_STRING_ELT(names, 0, Rf_mkChar("pto_corte"));
    // SET_STRING_ELT(names, 1, Rf_mkChar("c0"));
    // SET_STRING_ELT(names, 2, Rf_mkChar("c1"));

    // Rf_setAttrib(out, R_NamesSymbol, names);

    // 8) Salida segura:
    VARSCULPT_R_RETURN(out);
}

extern "C" SEXP varsculpt_evaluate_segment(
    SEXP B_list,     // lista con pto_corte, c0 ,c1
    SEXP L_sexp,     // integer(1)
    SEXP R_sexp,     // integer(1)
    SEXP params_list // lista de parámetros
)
{
    VARSCULPT_R_BEGIN;

    // 1) Validaciones básicas
    if (!Rf_isNewList(B_list))
        Rf_error("evaluate_segment: B debe ser una lista");

    if (!Rf_isInteger(L_sexp) || !Rf_isInteger(R_sexp))
        Rf_error("evaluate_segment: L y R deben ser integer");

    const int L = INTEGER(L_sexp)[0];
    const int R = INTEGER(R_sexp)[0];

    // Vectores dentro de B_list
    SEXP pto_vec = VECTOR_ELT(B_list, 0);
    SEXP c0_vec = VECTOR_ELT(B_list, 1);
    SEXP c1_vec = VECTOR_ELT(B_list, 2);

    if (!Rf_isReal(pto_vec) ||
        !Rf_isReal(c0_vec) ||
        !Rf_isReal(c1_vec))
    {
        Rf_error("evaluate_segment: elementos de B deben ser numeric");
    }

    const R_xlen_t m = Rf_xlength(pto_vec);

    if (Rf_xlength(c1_vec) != m || Rf_xlength(c0_vec) != m)
        Rf_error("evaluate_segment: vectores de B deben tener igual longitud");

    // 2) Reconstruir vector<Boundary>
    std::vector<varsculpt::Boundary> B;
    B.reserve(static_cast<std::size_t>(m));

    const double *pto_ptr = REAL(pto_vec);
    const double *c0_ptr = REAL(c0_vec);
    const double *c1_ptr = REAL(c1_vec);

    for (R_xlen_t i = 0; i < m; ++i)
    {
        varsculpt::Boundary b;
        b.pto_corte = pto_ptr[i];
        b.c1 = static_cast<std::int64_t>(c1_ptr[i]);
        b.c0 = static_cast<std::int64_t>(c0_ptr[i]);
        B.push_back(b);
    }

    // 3) Construcción del segmento usando make_segment()
    varsculpt::Segment seg = varsculpt::make_segment(
        B,
        static_cast<std::size_t>(L),
        static_cast<std::size_t>(R));

    // 4) Construir VarSculptParams desde params_list
    if (!Rf_isNewList(params_list))
        Rf_error("evaluate_segment: params debe ser lista");

    varsculpt::VarSculptParams params;

    params.minobs = static_cast<std::int64_t>(
        INTEGER(VECTOR_ELT(params_list, 0))[0]);

    params.monotonicity =
        static_cast<varsculpt::MonotonicityMode>(
            INTEGER(VECTOR_ELT(params_list, 1))[0]);

    params.monotona_direction =
        INTEGER(VECTOR_ELT(params_list, 2))[0];

    params.cost.alpha_pos = REAL(VECTOR_ELT(params_list, 3))[0];
    params.cost.beta_struct = REAL(VECTOR_ELT(params_list, 4))[0];

    // 5) Llamar al core (SIN tol)
    varsculpt::BestSplit best = varsculpt::evaluate_segment(B, seg, params);

    // 6) Construir salida R
    // 5) Construir salida R (cada valor en su SEXP independiente)
    SEXP found = VARSCULPT_R_PROTECT(Rf_allocVector(LGLSXP, 1));
    SEXP pto = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, 1));
    SEXP gain = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, 1));
    SEXP cost_pos = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, 1));
    SEXP cost_struct = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, 1));
    SEXP cost = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, 1));
    SEXP idx = VARSCULPT_R_PROTECT(Rf_allocVector(INTSXP, 1));

    // 6) Rellenar los valores (accediendo directamente a best.campo)
    LOGICAL(found)
    [0] = best.found;
    REAL(pto)
    [0] = best.pto;
    REAL(gain)
    [0] = best.gain;
    REAL(cost_pos)
    [0] = best.cost_pos;
    REAL(cost_struct)
    [0] = best.cost_struct;
    REAL(cost)
    [0] = best.cost;
    INTEGER(idx)
    [0] = best.idx;

    // 7) Empaquetar en lista:
    SEXP out = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 7));
    SET_VECTOR_ELT(out, 0, found);
    SET_VECTOR_ELT(out, 1, pto);
    SET_VECTOR_ELT(out, 2, gain);
    SET_VECTOR_ELT(out, 3, cost_pos);
    SET_VECTOR_ELT(out, 4, cost_struct);
    SET_VECTOR_ELT(out, 5, cost);
    SET_VECTOR_ELT(out, 6, idx);

    // 8) Añadir nombres:
    // SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 7));
    // SET_STRING_ELT(names, 0, Rf_mkChar("found"));
    // SET_STRING_ELT(names, 1, Rf_mkChar("pto"));
    // SET_STRING_ELT(names, 2, Rf_mkChar("gain"));
    // SET_STRING_ELT(names, 3, Rf_mkChar("cost_pos"));
    // SET_STRING_ELT(names, 4, Rf_mkChar("cost_struct"));
    // SET_STRING_ELT(names, 5, Rf_mkChar("cost"));
    // SET_STRING_ELT(names, 6, Rf_mkChar("idx"));

    // Rf_setAttrib(out, R_NamesSymbol, names);

    VARSCULPT_R_RETURN(out);
}
