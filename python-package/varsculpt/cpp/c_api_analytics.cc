#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "varsculpt.hpp"

namespace py = pybind11;
using namespace pybind11::literals;

void InitCapiAnalytics(py::module_& module) {
    module.def("compare_distributions_native", [](
        py::array_t<double, py::array::c_style | py::array::forcecast> reference,
        py::array_t<double, py::array::c_style | py::array::forcecast> current,
        py::array_t<double, py::array::c_style | py::array::forcecast> split_array,
        double epsilon) {
        const auto reference_buffer = reference.request();
        const auto current_buffer = current.request();
        const auto split_buffer = split_array.request();
        const auto* split_pointer = static_cast<const double*>(split_buffer.ptr);
        const std::vector<double> splits = split_buffer.size == 0
            ? std::vector<double>{}
            : std::vector<double>(split_pointer, split_pointer + split_buffer.size);
        const auto result = varsculpt::compare_distributions(
            static_cast<const double*>(reference_buffer.ptr),
            static_cast<std::size_t>(reference_buffer.size),
            static_cast<const double*>(current_buffer.ptr),
            static_cast<std::size_t>(current_buffer.size), splits, epsilon);
        const std::size_t size = result.rows.size();
        py::array_t<std::int64_t> count_reference(size), count_current(size);
        py::array_t<double> proportion_reference(size), proportion_current(size),
            cumulative_reference(size), cumulative_current(size), psi_bin(size);
        for (std::size_t i = 0; i < size; ++i) {
            const auto& row = result.rows[i];
            count_reference.mutable_at(i) = row.count_reference;
            count_current.mutable_at(i) = row.count_current;
            proportion_reference.mutable_at(i) = row.proportion_reference;
            proportion_current.mutable_at(i) = row.proportion_current;
            cumulative_reference.mutable_at(i) = row.cumulative_reference;
            cumulative_current.mutable_at(i) = row.cumulative_current;
            psi_bin.mutable_at(i) = row.psi;
        }
        return py::dict(
            "count_reference"_a = count_reference, "count_current"_a = count_current,
            "proportion_reference"_a = proportion_reference,
            "proportion_current"_a = proportion_current,
            "cumulative_reference"_a = cumulative_reference,
            "cumulative_current"_a = cumulative_current,
            "psi_bin"_a = psi_bin, "psi"_a = result.psi, "ks"_a = result.ks);
    }, py::arg("reference"), py::arg("current"), py::arg("splits"),
       py::arg("epsilon") = 1e-12);

    module.def("lorenz_curve_native", [](
        py::array_t<double, py::array::c_style | py::array::forcecast> x,
        py::array_t<std::int32_t, py::array::c_style | py::array::forcecast> y) {
        const auto x_buffer = x.request();
        const auto y_buffer = y.request();
        if (x_buffer.size != y_buffer.size) {
            throw std::invalid_argument("lorenz_curve: x e y deben tener la misma longitud");
        }
        const auto result = varsculpt::lorenz_curve(
            static_cast<const double*>(x_buffer.ptr),
            static_cast<const std::int32_t*>(y_buffer.ptr),
            static_cast<std::size_t>(x_buffer.size));
        const std::size_t size = result.points.size();
        py::array_t<double> value(size), cumulative_non_event(size), cumulative_event(size);
        for (std::size_t i = 0; i < size; ++i) {
            value.mutable_at(i) = result.points[i].value;
            cumulative_non_event.mutable_at(i) = result.points[i].cumulative_non_event;
            cumulative_event.mutable_at(i) = result.points[i].cumulative_event;
        }
        return py::dict("value"_a = value,
                        "cumulative_non_event"_a = cumulative_non_event,
                        "cumulative_event"_a = cumulative_event,
                        "auc"_a = result.auc, "gini"_a = result.gini);
    }, py::arg("x"), py::arg("y"));

    module.def("membership_native", [](
        py::array_t<double, py::array::c_style | py::array::forcecast> x,
        py::array_t<double, py::array::c_style | py::array::forcecast> representatives) {
        const auto x_buffer = x.request();
        const auto representative_buffer = representatives.request();
        const std::size_t n = static_cast<std::size_t>(x_buffer.size);
        const std::size_t k = static_cast<std::size_t>(representative_buffer.size);
        const auto result = varsculpt::membership_matrix(
            static_cast<const double*>(x_buffer.ptr), n,
            static_cast<const double*>(representative_buffer.ptr), k);
        py::array_t<double> output({n, k + 1});
        auto mutable_output = output.mutable_unchecked<2>();
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j <= k; ++j) {
                mutable_output(i, j) = result[i * (k + 1) + j];
            }
        }
        return output;
    }, py::arg("x"), py::arg("representatives"));

    module.def("aggregate_membership_native", [](
        py::array_t<double, py::array::c_style | py::array::forcecast> membership,
        py::array_t<double, py::array::c_style | py::array::forcecast> values,
        bool standardize) {
        const auto matrix = membership.request();
        const auto value_buffer = values.request();
        if (matrix.ndim != 2 || matrix.shape[1] != value_buffer.size) {
            throw std::invalid_argument("aggregate_membership: dimensiones incompatibles");
        }
        const auto result = varsculpt::aggregate_membership(
            static_cast<const double*>(matrix.ptr),
            static_cast<std::size_t>(matrix.shape[0]),
            static_cast<std::size_t>(matrix.shape[1]),
            static_cast<const double*>(value_buffer.ptr), standardize);
        py::array_t<double> output(result.size());
        for (std::size_t i = 0; i < result.size(); ++i) output.mutable_at(i) = result[i];
        return output;
    }, py::arg("membership"), py::arg("values"), py::arg("standardize") = false);
}
