#include "r_utils.h"

#include <R.h>
#include <Rinternals.h>

#include <cstdint>
#include <vector>

#include "varsculpt.hpp"

extern "C" SEXP varsculpt_compare_distributions(SEXP reference, SEXP current,
                                             SEXP splits_sexp, SEXP epsilon) {
    VARSCULPT_R_BEGIN;
    const auto* split_pointer = REAL(splits_sexp);
    const std::size_t split_size =
        static_cast<std::size_t>(Rf_xlength(splits_sexp));
    const std::vector<double> splits = split_size == 0
        ? std::vector<double>{}
        : std::vector<double>(split_pointer, split_pointer + split_size);
    const auto result = varsculpt::compare_distributions(
        REAL(reference), static_cast<std::size_t>(Rf_xlength(reference)),
        REAL(current), static_cast<std::size_t>(Rf_xlength(current)),
        splits, REAL(epsilon)[0]);
    const R_xlen_t n = static_cast<R_xlen_t>(result.rows.size());
    SEXP table = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 7));
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 7));
    const char* labels[] = {"count_reference", "count_current",
        "proportion_reference", "proportion_current", "cumulative_reference",
        "cumulative_current", "psi_bin"};
    for (int j = 0; j < 7; ++j) {
        SEXP column = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, n));
        SET_VECTOR_ELT(table, j, column);
        SET_STRING_ELT(names, j, Rf_mkChar(labels[j]));
    }
    for (R_xlen_t i = 0; i < n; ++i) {
        const auto& row = result.rows[static_cast<std::size_t>(i)];
        REAL(VECTOR_ELT(table, 0))[i] = static_cast<double>(row.count_reference);
        REAL(VECTOR_ELT(table, 1))[i] = static_cast<double>(row.count_current);
        REAL(VECTOR_ELT(table, 2))[i] = row.proportion_reference;
        REAL(VECTOR_ELT(table, 3))[i] = row.proportion_current;
        REAL(VECTOR_ELT(table, 4))[i] = row.cumulative_reference;
        REAL(VECTOR_ELT(table, 5))[i] = row.cumulative_current;
        REAL(VECTOR_ELT(table, 6))[i] = row.psi;
    }
    Rf_setAttrib(table, R_NamesSymbol, names);
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 3));
    SEXP output_names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 3));
    SET_VECTOR_ELT(output, 0, table);
    SET_VECTOR_ELT(output, 1, Rf_ScalarReal(result.psi));
    SET_VECTOR_ELT(output, 2, Rf_ScalarReal(result.ks));
    SET_STRING_ELT(output_names, 0, Rf_mkChar("table"));
    SET_STRING_ELT(output_names, 1, Rf_mkChar("psi"));
    SET_STRING_ELT(output_names, 2, Rf_mkChar("ks"));
    Rf_setAttrib(output, R_NamesSymbol, output_names);
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_lorenz_curve(SEXP x, SEXP y) {
    VARSCULPT_R_BEGIN;
    if (Rf_xlength(x) != Rf_xlength(y)) Rf_error("lorenz_curve: longitudes distintas");
    const auto* y_pointer = reinterpret_cast<const std::int32_t*>(INTEGER(y));
    const auto result = varsculpt::lorenz_curve(
        REAL(x), y_pointer, static_cast<std::size_t>(Rf_xlength(x)));
    const R_xlen_t n = static_cast<R_xlen_t>(result.points.size());
    SEXP table = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 3));
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 3));
    const char* labels[] = {"value", "cumulative_non_event", "cumulative_event"};
    for (int j = 0; j < 3; ++j) {
        SEXP column = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, n));
        SET_VECTOR_ELT(table, j, column);
        SET_STRING_ELT(names, j, Rf_mkChar(labels[j]));
    }
    for (R_xlen_t i = 0; i < n; ++i) {
        const auto& point = result.points[static_cast<std::size_t>(i)];
        REAL(VECTOR_ELT(table, 0))[i] = point.value;
        REAL(VECTOR_ELT(table, 1))[i] = point.cumulative_non_event;
        REAL(VECTOR_ELT(table, 2))[i] = point.cumulative_event;
    }
    Rf_setAttrib(table, R_NamesSymbol, names);
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 3));
    SEXP output_names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 3));
    SET_VECTOR_ELT(output, 0, table);
    SET_VECTOR_ELT(output, 1, Rf_ScalarReal(result.auc));
    SET_VECTOR_ELT(output, 2, Rf_ScalarReal(result.gini));
    SET_STRING_ELT(output_names, 0, Rf_mkChar("table"));
    SET_STRING_ELT(output_names, 1, Rf_mkChar("auc"));
    SET_STRING_ELT(output_names, 2, Rf_mkChar("gini"));
    Rf_setAttrib(output, R_NamesSymbol, output_names);
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_membership(SEXP x, SEXP representatives) {
    VARSCULPT_R_BEGIN;
    const std::size_t n = static_cast<std::size_t>(Rf_xlength(x));
    const std::size_t k = static_cast<std::size_t>(Rf_xlength(representatives));
    const auto values = varsculpt::membership_matrix(REAL(x), n, REAL(representatives), k);
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocMatrix(REALSXP, n, k + 1));
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j <= k; ++j) {
            REAL(output)[i + n * j] = values[i * (k + 1) + j];
        }
    }
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_aggregate_membership(SEXP matrix, SEXP values,
                                            SEXP standardize) {
    VARSCULPT_R_BEGIN;
    SEXP dimensions = Rf_getAttrib(matrix, R_DimSymbol);
    const std::size_t n = static_cast<std::size_t>(INTEGER(dimensions)[0]);
    const std::size_t k = static_cast<std::size_t>(INTEGER(dimensions)[1]);
    if (Rf_xlength(values) != static_cast<R_xlen_t>(k)) Rf_error("dimensiones incompatibles");
    // Convert R column-major input once to the row-major core representation.
    std::vector<double> row_major(n * k);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < k; ++j)
            row_major[i * k + j] = REAL(matrix)[i + n * j];
    const auto result = varsculpt::aggregate_membership(
        row_major.data(), n, k, REAL(values), LOGICAL(standardize)[0]);
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, n));
    for (std::size_t i = 0; i < n; ++i) REAL(output)[i] = result[i];
    VARSCULPT_R_RETURN(output);
}
