#include <R.h>
#include <Rinternals.h>
#include <R_ext/Rdynload.h>

extern SEXP varsculpt_compute_boundaries(SEXP x, SEXP y);

extern SEXP varsculpt_evaluate_segment(
    SEXP B_list,
    SEXP L_sexp,
    SEXP R_sexp,
    SEXP params_list
);

extern SEXP varsculpt_mdlp(
    SEXP x_sexp,
    SEXP y_sexp,
    SEXP params_list
);

extern SEXP varsculpt_mdlp_full(
    SEXP x_sexp,
    SEXP y_sexp,
    SEXP params_list
);
extern SEXP varsculpt_binning_splits(SEXP, SEXP, SEXP, SEXP, SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_binning_transform(SEXP, SEXP);
extern SEXP varsculpt_binning_summary_binary(SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_binning_summary_continuous(SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_compare_distributions(SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_lorenz_curve(SEXP, SEXP);
extern SEXP varsculpt_membership(SEXP, SEXP);
extern SEXP varsculpt_aggregate_membership(SEXP, SEXP, SEXP);
extern SEXP varsculpt_preprocess_data_cpp(SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_compute_boundaries_raw(SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_mdlp_raw(SEXP, SEXP, SEXP, SEXP, SEXP);
extern SEXP varsculpt_mdlp_full_raw(SEXP, SEXP, SEXP, SEXP, SEXP, SEXP);

static const R_CallMethodDef CallEntries[] = {
    {"varsculpt_compute_boundaries", (DL_FUNC) &varsculpt_compute_boundaries, 2},
    {"varsculpt_evaluate_segment", (DL_FUNC) &varsculpt_evaluate_segment, 4},
    {"varsculpt_mdlp", (DL_FUNC) &varsculpt_mdlp, 3},
    {"varsculpt_mdlp_full", (DL_FUNC) &varsculpt_mdlp_full, 3},
    {"varsculpt_binning_splits", (DL_FUNC) &varsculpt_binning_splits, 8},
    {"varsculpt_binning_transform", (DL_FUNC) &varsculpt_binning_transform, 2},
    {"varsculpt_binning_summary_binary", (DL_FUNC) &varsculpt_binning_summary_binary, 4},
    {"varsculpt_binning_summary_continuous", (DL_FUNC) &varsculpt_binning_summary_continuous, 4},
    {"varsculpt_compare_distributions", (DL_FUNC) &varsculpt_compare_distributions, 4},
    {"varsculpt_lorenz_curve", (DL_FUNC) &varsculpt_lorenz_curve, 2},
    {"varsculpt_membership", (DL_FUNC) &varsculpt_membership, 2},
    {"varsculpt_aggregate_membership", (DL_FUNC) &varsculpt_aggregate_membership, 3},
    {"varsculpt_preprocess_data_cpp", (DL_FUNC) &varsculpt_preprocess_data_cpp, 4},
    {"varsculpt_compute_boundaries_raw", (DL_FUNC) &varsculpt_compute_boundaries_raw, 4},
    {"varsculpt_mdlp_raw", (DL_FUNC) &varsculpt_mdlp_raw, 5},
    {"varsculpt_mdlp_full_raw", (DL_FUNC) &varsculpt_mdlp_full_raw, 6},
    {NULL, NULL, 0}
};



// static const R_CallMethodDef CallEntries[] = {
//     {"varsculpt_evaluate_segment", (DL_FUNC) &varsculpt_evaluate_segment, 4},
//     {NULL, NULL, 0}
// };

void R_init_varsculpt(DllInfo *dll) {
    R_registerRoutines(dll, NULL, CallEntries, NULL, NULL);
    R_useDynamicSymbols(dll, FALSE);
}
