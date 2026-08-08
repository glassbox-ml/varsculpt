#include "r_utils.h"

#include <R.h>
#include <Rinternals.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "varsculpt.hpp"

namespace {

varsculpt::SummaryStatistic summary_statistic(SEXP value) {
    const std::string name = CHAR(STRING_ELT(value, 0));
    if (name == "mean") return varsculpt::SummaryStatistic::Mean;
    if (name == "median") return varsculpt::SummaryStatistic::Median;
    Rf_error("representative debe ser 'mean' o 'median'");
    return varsculpt::SummaryStatistic::Median;
}

varsculpt::WidthRange width_range(SEXP value) {
    const std::string name = CHAR(STRING_ELT(value, 0));
    if (name == "full") return varsculpt::WidthRange::Full;
    if (name == "quantile") return varsculpt::WidthRange::Quantile;
    if (name == "iqr") return varsculpt::WidthRange::Iqr;
    Rf_error("range debe ser 'full', 'quantile' o 'iqr'");
    return varsculpt::WidthRange::Full;
}

std::vector<double> normalized_splits(SEXP splits) {
    if (!Rf_isReal(splits)) Rf_error("binning: splits debe ser numeric");
    return varsculpt::normalize_splits(
        REAL(splits), static_cast<std::size_t>(Rf_xlength(splits)));
}

std::vector<double> strict_splits(SEXP splits) {
    if (!Rf_isReal(splits)) Rf_error("binning: splits debe ser numeric");
    const auto* values = REAL(splits);
    const std::size_t size = static_cast<std::size_t>(Rf_xlength(splits));
    if (size == 0) return {};
    for (std::size_t i = 0; i < size; ++i) {
        if (!std::isfinite(values[i]) ||
            (i > 0 && !(values[i] > values[i - 1]))) {
            Rf_error("binning: los puntos de corte deben ser finitos, crecientes y únicos");
        }
    }
    return {values, values + size};
}

SEXP numeric_vector(const std::vector<double>& values) {
    SEXP result = Rf_allocVector(REALSXP, static_cast<R_xlen_t>(values.size()));
    for (std::size_t i = 0; i < values.size(); ++i) REAL(result)[i] = values[i];
    return result;
}

}  // namespace

extern "C" SEXP varsculpt_binning_splits(SEXP x, SEXP method_sexp,
                                      SEXP n_bins_sexp, SEXP range_sexp,
                                      SEXP lower_sexp, SEXP upper_sexp,
                                      SEXP k_sexp, SEXP custom_sexp) {
    VARSCULPT_R_BEGIN;
    try {
        if (!Rf_isReal(x)) Rf_error("binning: x debe ser numeric");
        const std::string method = CHAR(STRING_ELT(method_sexp, 0));
        const std::size_t n_bins = static_cast<std::size_t>(INTEGER(n_bins_sexp)[0]);
        std::vector<double> splits;
        if (method == "equal_width") {
            splits = varsculpt::equal_width_splits(
                REAL(x), static_cast<std::size_t>(Rf_xlength(x)), n_bins,
                width_range(range_sexp), REAL(lower_sexp)[0], REAL(upper_sexp)[0],
                REAL(k_sexp)[0]);
        } else if (method == "quantile") {
            splits = varsculpt::quantile_splits(
                REAL(x), static_cast<std::size_t>(Rf_xlength(x)), n_bins);
        } else if (method == "custom") {
            splits = strict_splits(custom_sexp);
        } else {
            Rf_error("binning: method no reconocido");
        }
        SEXP result = VARSCULPT_R_PROTECT(numeric_vector(splits));
        VARSCULPT_R_RETURN(result);
    } catch (const std::exception& exception) {
        Rf_error("%s", exception.what());
    }
    return R_NilValue;
}

extern "C" SEXP varsculpt_binning_transform(SEXP x, SEXP splits_sexp) {
    VARSCULPT_R_BEGIN;
    if (!Rf_isReal(x)) Rf_error("binning: x debe ser numeric");
    const auto splits = normalized_splits(splits_sexp);
    const auto codes = varsculpt::assign_bins(
        REAL(x), static_cast<std::size_t>(Rf_xlength(x)), splits);
    SEXP result = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, Rf_xlength(x)));
    for (R_xlen_t i = 0; i < Rf_xlength(x); ++i) {
        REAL(result)[i] = static_cast<double>(codes[static_cast<std::size_t>(i)]);
    }
    VARSCULPT_R_RETURN(result);
}

extern "C" SEXP varsculpt_binning_summary_binary(SEXP x, SEXP y,
                                               SEXP splits_sexp,
                                               SEXP representative_sexp) {
    VARSCULPT_R_BEGIN;
    if (!Rf_isReal(x)) Rf_error("binning: x debe ser numeric");
    if (!Rf_isInteger(y)) Rf_error("binning: y debe ser integer");
    if (Rf_xlength(x) != Rf_xlength(y)) {
        Rf_error("binning: x e y deben tener la misma longitud");
    }
    const auto splits = normalized_splits(splits_sexp);
    const auto* y_pointer = reinterpret_cast<const std::int32_t*>(INTEGER(y));
    const auto summary = varsculpt::summarize_binary(
        REAL(x), y_pointer, static_cast<std::size_t>(Rf_xlength(x)), splits,
        summary_statistic(representative_sexp));
    const R_xlen_t size = static_cast<R_xlen_t>(summary.size());
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 8));
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 8));
    const char* field_names[] = {"left", "right", "count", "percentage",
                                 "c0", "c1", "event_rate", "representative"};
    for (int field = 0; field < 8; ++field) {
        SET_STRING_ELT(names, field, Rf_mkChar(field_names[field]));
        SEXP values = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, size));
        SET_VECTOR_ELT(output, field, values);
    }
    for (R_xlen_t i = 0; i < size; ++i) {
        const auto& row = summary[static_cast<std::size_t>(i)];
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
    VARSCULPT_R_RETURN(output);
}

extern "C" SEXP varsculpt_binning_summary_continuous(SEXP x, SEXP y,
                                                   SEXP splits_sexp,
                                                   SEXP representative_sexp) {
    VARSCULPT_R_BEGIN;
    if (!Rf_isReal(x) || !Rf_isReal(y)) Rf_error("binning: x e y deben ser numeric");
    if (Rf_xlength(x) != Rf_xlength(y)) Rf_error("binning: longitudes distintas");
    const auto splits = normalized_splits(splits_sexp);
    const auto summary = varsculpt::summarize_continuous(
        REAL(x), REAL(y), static_cast<std::size_t>(Rf_xlength(x)), splits,
        summary_statistic(representative_sexp));
    const R_xlen_t size = static_cast<R_xlen_t>(summary.size());
    SEXP output = VARSCULPT_R_PROTECT(Rf_allocVector(VECSXP, 9));
    SEXP names = VARSCULPT_R_PROTECT(Rf_allocVector(STRSXP, 9));
    const char* field_names[] = {"left", "right", "count", "percentage",
        "representative", "target_mean", "target_p25", "target_median", "target_p75"};
    for (int field = 0; field < 9; ++field) {
        SEXP values = VARSCULPT_R_PROTECT(Rf_allocVector(REALSXP, size));
        SET_VECTOR_ELT(output, field, values);
        SET_STRING_ELT(names, field, Rf_mkChar(field_names[field]));
    }
    for (R_xlen_t i = 0; i < size; ++i) {
        const auto& row = summary[static_cast<std::size_t>(i)];
        REAL(VECTOR_ELT(output, 0))[i] = row.left;
        REAL(VECTOR_ELT(output, 1))[i] = row.right;
        REAL(VECTOR_ELT(output, 2))[i] = static_cast<double>(row.count);
        REAL(VECTOR_ELT(output, 3))[i] = row.percentage;
        REAL(VECTOR_ELT(output, 4))[i] = row.representative;
        REAL(VECTOR_ELT(output, 5))[i] = row.target_mean;
        REAL(VECTOR_ELT(output, 6))[i] = row.target_p25;
        REAL(VECTOR_ELT(output, 7))[i] = row.target_median;
        REAL(VECTOR_ELT(output, 8))[i] = row.target_p75;
    }
    Rf_setAttrib(output, R_NamesSymbol, names);
    VARSCULPT_R_RETURN(output);
}
