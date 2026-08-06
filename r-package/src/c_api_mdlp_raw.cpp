#include "r_utils.h"

#include <R.h>
#include <Rinternals.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "varsculpt.hpp"

namespace {

varsculpt::VarSculptParams parse_params(SEXP values) {
    if (!Rf_isNewList(values) || Rf_xlength(values) < 6) {
        Rf_error("params debe ser una lista nativa de longitud 6");
    }
    varsculpt::VarSculptParams params;
    params.minobs = static_cast<std::int64_t>(INTEGER(VECTOR_ELT(values, 0))[0]);
    params.monotonicity = static_cast<varsculpt::MonotonicityMode>(
        INTEGER(VECTOR_ELT(values, 1))[0]);
    params.monotona_direction = INTEGER(VECTOR_ELT(values, 2))[0];
    params.cost.alpha_pos = REAL(VECTOR_ELT(values, 3))[0];
    params.cost.beta_struct = REAL(VECTOR_ELT(values, 4))[0];
    params.force_first_split = LOGICAL(VECTOR_ELT(values, 5))[0];
    return params;
}

std::optional<double> parse_value(SEXP value) {
    if (value == R_NilValue) return std::nullopt;
    if (!Rf_isReal(value) || Rf_xlength(value) != 1) {
        Rf_error("value debe ser NULL o numeric de longitud 1");
    }
    return REAL(value)[0];
}

void validate_raw(SEXP x, SEXP y, SEXP percentile, const char* name) {
    if (!Rf_isReal(x) || !Rf_isReal(y)) {
        Rf_error("%s: x e y deben ser numeric", name);
    }
    if (Rf_xlength(x) != Rf_xlength(y)) {
        Rf_error("%s: x e y deben tener la misma longitud", name);
    }
    if (!Rf_isReal(percentile) || Rf_xlength(percentile) != 1) {
        Rf_error("%s: percentile debe ser numeric de longitud 1", name);
    }
}

SEXP protect_value(SEXP value, int& count) {
    PROTECT(value);
    ++count;
    return value;
}

SEXP strategy_to_r(const std::vector<varsculpt::BestSplit>& rows, int& protect_count) {
    const R_xlen_t size = static_cast<R_xlen_t>(rows.size());
    SEXP output = protect_value(Rf_allocVector(VECSXP, 7), protect_count);
    SEXP names = protect_value(Rf_allocVector(STRSXP, 7), protect_count);
    const char* field_names[] = {
        "found", "pto", "gain", "cost_pos", "cost_struct", "cost", "idx"};
    for (int field = 0; field < 7; ++field) {
        SET_STRING_ELT(names, field, Rf_mkChar(field_names[field]));
        const SEXPTYPE type = field == 0 ? LGLSXP :
            (field == 6 ? INTSXP : REALSXP);
        SEXP values = protect_value(Rf_allocVector(type, size), protect_count);
        SET_VECTOR_ELT(output, field, values);
    }
    for (R_xlen_t i = 0; i < size; ++i) {
        const auto& row = rows[static_cast<std::size_t>(i)];
        LOGICAL(VECTOR_ELT(output, 0))[i] = row.found;
        REAL(VECTOR_ELT(output, 1))[i] = row.pto;
        REAL(VECTOR_ELT(output, 2))[i] = row.gain;
        REAL(VECTOR_ELT(output, 3))[i] = row.cost_pos;
        REAL(VECTOR_ELT(output, 4))[i] = row.cost_struct;
        REAL(VECTOR_ELT(output, 5))[i] = row.cost;
        INTEGER(VECTOR_ELT(output, 6))[i] = static_cast<int>(row.idx);
    }
    Rf_setAttrib(output, R_NamesSymbol, names);
    return output;
}

SEXP summary_to_r(const std::vector<varsculpt::BinningSummary>& rows,
                  int& protect_count) {
    const R_xlen_t size = static_cast<R_xlen_t>(rows.size());
    SEXP output = protect_value(Rf_allocVector(VECSXP, 8), protect_count);
    SEXP names = protect_value(Rf_allocVector(STRSXP, 8), protect_count);
    const char* field_names[] = {
        "left", "right", "count", "percentage", "c0", "c1",
        "event_rate", "representative"};
    for (int field = 0; field < 8; ++field) {
        SET_STRING_ELT(names, field, Rf_mkChar(field_names[field]));
        SEXP values = protect_value(Rf_allocVector(REALSXP, size), protect_count);
        SET_VECTOR_ELT(output, field, values);
    }
    for (R_xlen_t i = 0; i < size; ++i) {
        const auto& row = rows[static_cast<std::size_t>(i)];
        REAL(VECTOR_ELT(output, 0))[i] = row.left;
        REAL(VECTOR_ELT(output, 1))[i] = row.right;
        REAL(VECTOR_ELT(output, 2))[i] = static_cast<double>(row.count);
        REAL(VECTOR_ELT(output, 3))[i] = row.percentage;
        REAL(VECTOR_ELT(output, 4))[i] = static_cast<double>(row.c0);
        REAL(VECTOR_ELT(output, 5))[i] = static_cast<double>(row.c1);
        REAL(VECTOR_ELT(output, 6))[i] = row.event_rate;
        REAL(VECTOR_ELT(output, 7))[i] = row.representative;
    }
    Rf_setAttrib(output, R_NamesSymbol, names);
    return output;
}

SEXP metadata_to_r(const varsculpt::PreprocessMetadata& metadata,
                   int& protect_count) {
    SEXP output = protect_value(Rf_allocVector(VECSXP, 8), protect_count);
    SEXP names = protect_value(Rf_allocVector(STRSXP, 8), protect_count);
    const char* field_names[] = {"n_input", "n_used", "n_missing_x",
        "n_missing_y", "n_missing_both", "n_non_finite",
        "target_was_binary", "threshold"};
    const double values[] = {
        static_cast<double>(metadata.n_input),
        static_cast<double>(metadata.n_used),
        static_cast<double>(metadata.n_missing_x),
        static_cast<double>(metadata.n_missing_y),
        static_cast<double>(metadata.n_missing_both),
        static_cast<double>(metadata.n_non_finite)};
    for (int i = 0; i < 6; ++i) {
        SET_STRING_ELT(names, i, Rf_mkChar(field_names[i]));
        SEXP value = protect_value(Rf_ScalarReal(values[i]), protect_count);
        SET_VECTOR_ELT(output, i, value);
    }
    SET_STRING_ELT(names, 6, Rf_mkChar(field_names[6]));
    SEXP binary = protect_value(
        Rf_ScalarLogical(metadata.target_was_binary), protect_count);
    SET_VECTOR_ELT(output, 6, binary);
    SET_STRING_ELT(names, 7, Rf_mkChar(field_names[7]));
    SEXP threshold = protect_value(
        Rf_ScalarReal(metadata.threshold), protect_count);
    SET_VECTOR_ELT(output, 7, threshold);
    Rf_setAttrib(output, R_NamesSymbol, names);
    return output;
}

SEXP boundaries_to_r(const std::vector<varsculpt::Boundary>& rows,
                     int& protect_count) {
    const R_xlen_t size = static_cast<R_xlen_t>(rows.size());
    SEXP output = protect_value(Rf_allocVector(VECSXP, 3), protect_count);
    for (int field = 0; field < 3; ++field) {
        SEXP values = protect_value(Rf_allocVector(REALSXP, size), protect_count);
        SET_VECTOR_ELT(output, field, values);
    }
    for (R_xlen_t i = 0; i < size; ++i) {
        const auto& row = rows[static_cast<std::size_t>(i)];
        REAL(VECTOR_ELT(output, 0))[i] = row.pto_corte;
        REAL(VECTOR_ELT(output, 1))[i] = static_cast<double>(row.c0);
        REAL(VECTOR_ELT(output, 2))[i] = static_cast<double>(row.c1);
    }
    return output;
}

varsculpt::SummaryStatistic parse_summary_statistic(SEXP value) {
    if (!Rf_isString(value) || Rf_xlength(value) != 1) {
        Rf_error("representative debe ser character de longitud 1");
    }
    const std::string name = CHAR(STRING_ELT(value, 0));
    if (name == "mean") return varsculpt::SummaryStatistic::Mean;
    if (name == "median") return varsculpt::SummaryStatistic::Median;
    Rf_error("representative debe ser 'mean' o 'median'");
    return varsculpt::SummaryStatistic::Median;
}

}  // namespace

extern "C" SEXP varsculpt_compute_boundaries_raw(
    SEXP x, SEXP y, SEXP value, SEXP percentile) {
    VARSCULPT_R_BEGIN;
    validate_raw(x, y, percentile, "compute_boundaries");
    const auto result = varsculpt::compute_boundaries_from_raw(
        REAL(x), REAL(y), static_cast<std::size_t>(Rf_xlength(x)),
        parse_value(value), REAL(percentile)[0]);
    SEXP output = boundaries_to_r(result, varsculpt_r_protect_count);
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_mdlp_raw(
    SEXP x, SEXP y, SEXP params, SEXP value, SEXP percentile) {
    VARSCULPT_R_BEGIN;
    validate_raw(x, y, percentile, "mdlp");
    const auto result = varsculpt::fit_mdlp_from_raw(
        REAL(x), REAL(y), static_cast<std::size_t>(Rf_xlength(x)),
        parse_params(params), parse_value(value), REAL(percentile)[0]);
    SEXP output = strategy_to_r(result, varsculpt_r_protect_count);
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_mdlp_full_raw(
    SEXP x, SEXP y, SEXP params, SEXP value, SEXP percentile,
    SEXP representative) {
    VARSCULPT_R_BEGIN;
    validate_raw(x, y, percentile, "mdlp_full");
    const auto result = varsculpt::fit_mdlp_full_from_raw(
        REAL(x), REAL(y), static_cast<std::size_t>(Rf_xlength(x)),
        parse_params(params), parse_value(value), REAL(percentile)[0],
        parse_summary_statistic(representative));
    SEXP strategy = strategy_to_r(
        result.algorithm.splits, varsculpt_r_protect_count);
    SEXP summary = summary_to_r(result.summary, varsculpt_r_protect_count);
    SEXP metadata = metadata_to_r(result.metadata, varsculpt_r_protect_count);
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 3));
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 3));
    SET_VECTOR_ELT(output, 0, strategy);
    SET_VECTOR_ELT(output, 1, summary);
    SET_VECTOR_ELT(output, 2, metadata);
    SET_STRING_ELT(names, 0, Rf_mkChar("mdlp"));
    SET_STRING_ELT(names, 1, Rf_mkChar("summary"));
    SET_STRING_ELT(names, 2, Rf_mkChar("metadata"));
    Rf_setAttrib(output, R_NamesSymbol, names);
    VARSCULPT_R_RETURN(output);
}
