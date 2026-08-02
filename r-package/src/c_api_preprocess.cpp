#include "r_utils.h"

#include <R.h>
#include <Rinternals.h>

#include <cstddef>
#include <optional>

#include "varsculpt/preprocess.hpp"

extern "C" SEXP varsculpt_preprocess_data_cpp(
    SEXP x, SEXP y, SEXP value, SEXP percentile) {
    VARSCULPT_R_BEGIN;
    if (!Rf_isReal(x) || !Rf_isReal(y)) {
        Rf_error("preprocess_data_cpp: x e y deben ser numeric");
    }
    if (Rf_xlength(x) != Rf_xlength(y)) {
        Rf_error("preprocess_data_cpp: x e y deben tener la misma longitud");
    }
    if (!Rf_isReal(percentile) || Rf_xlength(percentile) != 1) {
        Rf_error("preprocess_data_cpp: percentile debe ser un numeric escalar");
    }
    std::optional<double> threshold;
    if (value != R_NilValue) {
        if (!Rf_isReal(value) || Rf_xlength(value) != 1) {
            Rf_error("preprocess_data_cpp: value debe ser NULL o un numeric escalar");
        }
        threshold = REAL(value)[0];
    }

    const auto result = varsculpt::preprocess_data(
        REAL(x), REAL(y), static_cast<std::size_t>(Rf_xlength(x)), threshold,
        REAL(percentile)[0]);
    const auto size = static_cast<R_xlen_t>(result.x.size());
    SEXP x_output = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, size));
    SEXP y_output = VARSCULPT_R_PROTECT(Rf_allocVector(INTSXP, size));
    for (R_xlen_t i = 0; i < size; ++i) {
        REAL(x_output)[i] = result.x[static_cast<std::size_t>(i)];
        INTEGER(y_output)[i] = result.y[static_cast<std::size_t>(i)];
    }
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 2));
    SET_VECTOR_ELT(output, 0, x_output);
    SET_VECTOR_ELT(output, 1, y_output);
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 2));
    SET_STRING_ELT(names, 0, Rf_mkChar("x"));
    SET_STRING_ELT(names, 1, Rf_mkChar("y"));
    Rf_setAttrib(output, R_NamesSymbol, names);
    VARSCULPT_R_RETURN(output);
}
