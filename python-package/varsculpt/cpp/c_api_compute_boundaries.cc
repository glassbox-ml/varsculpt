#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <cstring>
#include <optional>
#include "varsculpt.hpp"

namespace py = pybind11;
using namespace pybind11::literals;  // habilita "pto_corte"_a, etc.

void InitCapiComputeBoundaries(pybind11::module_& m) {
    m.def("compute_boundaries",
          [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
             py::array_t<std::int32_t, py::array::c_style | py::array::forcecast> y,
             bool sorted) {
              auto xbuf = x.request();
              auto ybuf = y.request();
              if (xbuf.size != ybuf.size) {
                  throw std::invalid_argument("compute_boundaries: x e y deben tener la misma longitud");
              }
              if (!sorted) {
                  throw std::invalid_argument("compute_boundaries: usa sorted=True (los datos deben venir ya limpios y ordenados)");
              }

              std::size_t n = static_cast<std::size_t>(xbuf.size);
              varsculpt::SortedView view;
              view.x = static_cast<const double*>(xbuf.ptr);
              view.y = static_cast<const std::int32_t*>(ybuf.ptr);
              view.n = n;

              std::vector<varsculpt::Boundary> B = varsculpt::compute_boundaries(view);
              std::size_t mlen = B.size();
              py::array_t<double> pto(mlen);
              py::array_t<long long> c0(mlen);
              py::array_t<long long> c1(mlen);
              for (std::size_t i = 0; i < mlen; ++i) {
                  pto.mutable_at(i) = B[i].pto_corte;
                  c0.mutable_at(i)  = B[i].c0;
                  c1.mutable_at(i)  = B[i].c1;
              }
              return py::dict("pto_corte"_a = pto, "c0"_a = c0, "c1"_a = c1);
          },
          py::arg("x"), py::arg("y"),
          py::arg("sorted") = true,
          "Calcula boundaries; requiere que x,y ya vengan limpios/ordenados (sorted=True)");

    m.def("compute_boundaries_raw",
          [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
             py::array_t<double, py::array::c_style | py::array::forcecast> y,
             py::object value, double percentile) {
              const auto xbuf = x.request();
              const auto ybuf = y.request();
              if (xbuf.size != ybuf.size) {
                  throw std::invalid_argument(
                      "compute_boundaries: x e y deben tener la misma longitud");
              }
              const auto threshold = value.is_none()
                  ? std::optional<double>{}
                  : std::optional<double>{value.cast<double>()};
              std::vector<varsculpt::Boundary> boundaries;
              {
                  py::gil_scoped_release release;
                  boundaries = varsculpt::compute_boundaries_from_raw(
                      static_cast<const double*>(xbuf.ptr),
                      static_cast<const double*>(ybuf.ptr),
                      static_cast<std::size_t>(xbuf.size), threshold, percentile);
              }
              py::array_t<double> pto(boundaries.size());
              py::array_t<long long> c0(boundaries.size()), c1(boundaries.size());
              for (std::size_t i = 0; i < boundaries.size(); ++i) {
                  pto.mutable_at(i) = boundaries[i].pto_corte;
                  c0.mutable_at(i) = boundaries[i].c0;
                  c1.mutable_at(i) = boundaries[i].c1;
              }
              return py::dict("pto_corte"_a = pto, "c0"_a = c0, "c1"_a = c1);
          },
          py::arg("x"), py::arg("y"), py::arg("value") = py::none(),
          py::arg("percentile") = 50.0,
          "Prepara y calcula boundaries en una única llamada nativa");
}
