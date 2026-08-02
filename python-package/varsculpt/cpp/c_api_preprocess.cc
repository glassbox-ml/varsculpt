#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>

#include "varsculpt/preprocess.hpp"

namespace py = pybind11;
using namespace pybind11::literals;

void InitCapiPreprocess(py::module_& module) {
    module.def(
        "preprocess_data_native",
        [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
           py::array_t<double, py::array::c_style | py::array::forcecast> y,
           py::object value, double percentile) {
            const auto x_buffer = x.request();
            const auto y_buffer = y.request();
            if (x_buffer.size != y_buffer.size) {
                throw std::invalid_argument(
                    "preprocess_data: x e y deben tener la misma longitud");
            }
            const auto threshold = value.is_none()
                ? std::optional<double>{}
                : std::optional<double>{value.cast<double>()};
            const auto result = varsculpt::preprocess_data(
                static_cast<const double*>(x_buffer.ptr),
                static_cast<const double*>(y_buffer.ptr),
                static_cast<std::size_t>(x_buffer.size), threshold, percentile);

            py::array_t<double> x_output(result.x.size());
            py::array_t<std::int32_t> y_output(result.y.size());
            auto* x_pointer = x_output.mutable_data();
            auto* y_pointer = y_output.mutable_data();
            std::copy(result.x.begin(), result.x.end(), x_pointer);
            std::copy(result.y.begin(), result.y.end(), y_pointer);
            return py::dict("x"_a = x_output, "y"_a = y_output);
        },
        py::arg("x"), py::arg("y"), py::arg("value") = py::none(),
        py::arg("percentile") = 50.0,
        "Preprocesado compartido: filtra, binariza y ordena en C++");
}
