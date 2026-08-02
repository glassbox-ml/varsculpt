#include <pybind11/pybind11.h>
#include "varsculpt.hpp"

// c_api entry points (similar a xgboost)
void InitCapiComputeBoundaries(pybind11::module_& m);
void InitCapiMdlp(pybind11::module_& m);
void InitCapiPreprocess(pybind11::module_& m);
void InitCapiBinning(pybind11::module_& m);
void InitCapiAnalytics(pybind11::module_& m);

static void InitCAPI(pybind11::module_& m) {
    InitCapiComputeBoundaries(m);
    InitCapiMdlp(m);
    InitCapiPreprocess(m);
    InitCapiBinning(m);
    InitCapiAnalytics(m);
}

PYBIND11_MODULE(_varsculpt, m) {
    m.doc() = "Python c_api bindings for the varsculpt C++ library";
    m.def("suma", &varsculpt::suma, "Suma dos valores");
    InitCAPI(m);
}
