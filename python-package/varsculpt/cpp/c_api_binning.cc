#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "varsculpt.hpp"

namespace py = pybind11;
using namespace pybind11::literals;

namespace {

varsculpt::SummaryStatistic summary_statistic(const std::string& value) {
    if (value == "mean") return varsculpt::SummaryStatistic::Mean;
    if (value == "median") return varsculpt::SummaryStatistic::Median;
    throw std::invalid_argument("representative debe ser 'mean' o 'median'");
}

varsculpt::WidthRange width_range(const std::string& value) {
    if (value == "full") return varsculpt::WidthRange::Full;
    if (value == "quantile") return varsculpt::WidthRange::Quantile;
    if (value == "iqr") return varsculpt::WidthRange::Iqr;
    throw std::invalid_argument("range debe ser 'full', 'quantile' o 'iqr'");
}

std::vector<double> vector_from_array(
    const py::array_t<double, py::array::c_style | py::array::forcecast>& values) {
    const auto buffer = values.request();
    const auto* pointer = static_cast<const double*>(buffer.ptr);
    if (buffer.size == 0) return {};
    return varsculpt::normalize_splits(pointer, static_cast<std::size_t>(buffer.size));
}

std::vector<double> strict_vector_from_array(
    const py::array_t<double, py::array::c_style | py::array::forcecast>& values) {
    const auto buffer = values.request();
    if (buffer.ndim != 1) {
        throw std::invalid_argument(
            "binning: los puntos de corte deben ser unidimensionales");
    }
    const auto* pointer = static_cast<const double*>(buffer.ptr);
    if (buffer.size == 0) return {};
    for (py::ssize_t i = 0; i < buffer.size; ++i) {
        if (!std::isfinite(pointer[i]) ||
            (i > 0 && !(pointer[i] > pointer[i - 1]))) {
            throw std::invalid_argument(
                "binning: los puntos de corte deben ser finitos, crecientes y únicos");
        }
    }
    return {pointer, pointer + buffer.size};
}

py::array_t<double> splits_to_array(const std::vector<double>& splits) {
    py::array_t<double> output(splits.size());
    auto mutable_output = output.mutable_unchecked<1>();
    for (std::size_t i = 0; i < splits.size(); ++i) mutable_output(i) = splits[i];
    return output;
}

}  // namespace

void InitCapiBinning(py::module_& module) {
    module.def(
        "binning_splits",
        [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
           const std::string& method, std::size_t n_bins,
           const std::string& range,
           double lower_quantile, double upper_quantile,
           double iqr_k,
           py::array_t<double, py::array::c_style | py::array::forcecast> custom) {
            const auto x_buffer = x.request();
            const auto* x_pointer = static_cast<const double*>(x_buffer.ptr);
            const std::size_t n = static_cast<std::size_t>(x_buffer.size);
            // Inspect Python-owned arrays while the GIL is held. The native
            // computation below can then run without touching Python objects.
            const auto custom_splits = method == "custom"
                ? strict_vector_from_array(custom) : std::vector<double>{};
            std::vector<double> splits;
            {
                py::gil_scoped_release release;
                if (method == "equal_width") {
                    splits = varsculpt::equal_width_splits(
                        x_pointer, n, n_bins, width_range(range),
                        lower_quantile, upper_quantile, iqr_k);
                } else if (method == "quantile") {
                    splits = varsculpt::quantile_splits(x_pointer, n, n_bins);
                } else if (method == "custom") {
                    splits = custom_splits;
                } else {
                    throw std::invalid_argument("binning: method no reconocido");
                }
            }
            return splits_to_array(splits);
        },
        py::arg("x"), py::arg("method"), py::arg("n_bins"),
        py::arg("range"),
        py::arg("lower_quantile"), py::arg("upper_quantile"),
        py::arg("k"),
        py::arg("custom_splits"));

    module.def(
        "binning_transform",
        [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
           py::array_t<double, py::array::c_style | py::array::forcecast> split_array) {
            const auto x_buffer = x.request();
            const auto* x_pointer = static_cast<const double*>(x_buffer.ptr);
            const auto splits = vector_from_array(split_array);
            std::vector<std::int64_t> codes;
            {
                py::gil_scoped_release release;
                codes = varsculpt::assign_bins(
                    x_pointer, static_cast<std::size_t>(x_buffer.size), splits);
            }
            py::array_t<std::int64_t> output(codes.size());
            auto mutable_output = output.mutable_unchecked<1>();
            for (std::size_t i = 0; i < codes.size(); ++i) mutable_output(i) = codes[i];
            return output;
        },
        py::arg("x"), py::arg("splits"));

    module.def(
        "binning_summary_binary",
        [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
           py::array_t<std::int32_t, py::array::c_style | py::array::forcecast> y,
           py::array_t<double, py::array::c_style | py::array::forcecast> split_array,
           const std::string& representative_name) {
            const auto x_buffer = x.request();
            const auto y_buffer = y.request();
            if (x_buffer.size != y_buffer.size) {
                throw std::invalid_argument("binning: x e y deben tener la misma longitud");
            }
            const auto splits = vector_from_array(split_array);
            std::vector<varsculpt::BinningSummary> summary;
            {
                py::gil_scoped_release release;
                summary = varsculpt::summarize_binary(
                    static_cast<const double*>(x_buffer.ptr),
                    static_cast<const std::int32_t*>(y_buffer.ptr),
                    static_cast<std::size_t>(x_buffer.size), splits,
                    summary_statistic(representative_name));
            }
            const std::size_t size = summary.size();
            py::array_t<double> left(size), right(size), percentage(size),
                event_rate(size), representative(size);
            py::array_t<std::int64_t> count(size), c0(size), c1(size);
            for (std::size_t i = 0; i < size; ++i) {
                left.mutable_at(i) = summary[i].left;
                right.mutable_at(i) = summary[i].right;
                count.mutable_at(i) = summary[i].count;
                percentage.mutable_at(i) = summary[i].percentage;
                c0.mutable_at(i) = summary[i].c0;
                c1.mutable_at(i) = summary[i].c1;
                event_rate.mutable_at(i) = summary[i].event_rate;
                representative.mutable_at(i) = summary[i].representative;
            }
            return py::dict(
                "left"_a = left, "right"_a = right, "count"_a = count,
                "percentage"_a = percentage, "c0"_a = c0, "c1"_a = c1,
                "event_rate"_a = event_rate,
                "representative"_a = representative);
        },
        py::arg("x"), py::arg("y"), py::arg("splits"),
        py::arg("representative") = "median");

    module.def(
        "binning_summary_continuous",
        [](py::array_t<double, py::array::c_style | py::array::forcecast> x,
           py::array_t<double, py::array::c_style | py::array::forcecast> y,
           py::array_t<double, py::array::c_style | py::array::forcecast> split_array,
           const std::string& representative_name) {
            const auto x_buffer = x.request();
            const auto y_buffer = y.request();
            if (x_buffer.size != y_buffer.size) {
                throw std::invalid_argument("binning: x e y deben tener la misma longitud");
            }
            const auto splits = vector_from_array(split_array);
            std::vector<varsculpt::ContinuousBinningSummary> summary;
            {
                py::gil_scoped_release release;
                summary = varsculpt::summarize_continuous(
                    static_cast<const double*>(x_buffer.ptr),
                    static_cast<const double*>(y_buffer.ptr),
                    static_cast<std::size_t>(x_buffer.size), splits,
                    summary_statistic(representative_name));
            }
            const std::size_t size = summary.size();
            py::array_t<double> left(size), right(size), percentage(size),
                representative(size), target_mean(size), target_p25(size),
                target_median(size), target_p75(size);
            py::array_t<std::int64_t> count(size);
            for (std::size_t i = 0; i < size; ++i) {
                left.mutable_at(i) = summary[i].left;
                right.mutable_at(i) = summary[i].right;
                count.mutable_at(i) = summary[i].count;
                percentage.mutable_at(i) = summary[i].percentage;
                representative.mutable_at(i) = summary[i].representative;
                target_mean.mutable_at(i) = summary[i].target_mean;
                target_p25.mutable_at(i) = summary[i].target_p25;
                target_median.mutable_at(i) = summary[i].target_median;
                target_p75.mutable_at(i) = summary[i].target_p75;
            }
            return py::dict(
                "left"_a = left, "right"_a = right, "count"_a = count,
                "percentage"_a = percentage,
                "representative"_a = representative,
                "target_mean"_a = target_mean, "target_p25"_a = target_p25,
                "target_median"_a = target_median, "target_p75"_a = target_p75);
        },
        py::arg("x"), py::arg("y"), py::arg("splits"),
        py::arg("representative") = "median");
}
