#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <vector>
#include <cstdint>
#include <optional>
#include "varsculpt.hpp"

namespace py = pybind11;
using namespace pybind11::literals;

// Convierte entero 0..3 a enum, con validación
static varsculpt::MonotonicityMode to_mono_enum(int monotonicity) {
    switch (monotonicity) {
        case 0: return varsculpt::MonotonicityMode::None;
        case 1: return varsculpt::MonotonicityMode::Local;
        case 2: return varsculpt::MonotonicityMode::Global;
        case 3: return varsculpt::MonotonicityMode::LocalAndGlobal;
        default:
            throw std::invalid_argument("monotonicity debe estar en 0..3");
    }
}

static varsculpt::SummaryStatistic to_summary_statistic(const std::string& value) {
    if (value == "mean") return varsculpt::SummaryStatistic::Mean;
    if (value == "median") return varsculpt::SummaryStatistic::Median;
    throw std::invalid_argument("representative debe ser 'mean' o 'median'");
}

void InitCapiMdlp(pybind11::module_& m) {
    m.def(
        "evaluate_segment",
        [](
            py::array_t<double, py::array::c_style | py::array::forcecast> pto_corte,
            py::array_t<long long, py::array::c_style | py::array::forcecast> c0,
            py::array_t<long long, py::array::c_style | py::array::forcecast> c1,
            std::size_t L,
            std::size_t R,
            std::int64_t minobs,
            int monotonicity,
            int mono_dir,
            double alpha_pos,
            double beta_struct
        ) {
            auto pto_buf = pto_corte.request();
            auto c0_buf  = c0.request();
            auto c1_buf  = c1.request();

            if (pto_buf.size != c0_buf.size || c0_buf.size != c1_buf.size) {
                throw std::invalid_argument("evaluate_segment: pto_corte, c0 y c1 deben tener la misma longitud");
            }
            const std::size_t m = static_cast<std::size_t>(pto_buf.size);
            if (m == 0) {
                throw std::invalid_argument("evaluate_segment: no hay boundaries en B");
            }
            if (L >= R || R >= m) {
                throw std::invalid_argument("evaluate_segment: L y R deben cumplir L < R < length(B)");
            }
            varsculpt::VarSculptParams params;
            params.minobs = minobs;
            params.monotonicity = to_mono_enum(monotonicity);
            params.monotona_direction = mono_dir;
            params.cost.alpha_pos = alpha_pos;
            params.cost.beta_struct = beta_struct;

            std::vector<varsculpt::Boundary> B;
            B.reserve(m);
            const double* pto_ptr = static_cast<const double*>(pto_buf.ptr);
            const long long* c0_ptr = static_cast<const long long*>(c0_buf.ptr);
            const long long* c1_ptr = static_cast<const long long*>(c1_buf.ptr);
            for (std::size_t i = 0; i < m; ++i) {
                varsculpt::Boundary b;
                b.pto_corte = pto_ptr[i];
                b.c0 = static_cast<std::int64_t>(c0_ptr[i]);
                b.c1 = static_cast<std::int64_t>(c1_ptr[i]);
                B.push_back(b);
            }

            varsculpt::Segment seg = varsculpt::make_segment(B, L, R);
            varsculpt::BestSplit best = varsculpt::evaluate_segment(B, seg, params);

            return py::dict(
                "found"_a = best.found,
                "pto"_a = best.pto,
                "gain"_a = best.gain,
                "cost_pos"_a = best.cost_pos,
                "cost_struct"_a = best.cost_struct,
                "cost"_a = best.cost,
                "idx"_a = static_cast<long long>(best.idx)
            );
        },
        py::arg("pto_corte"),
        py::arg("c0"),
        py::arg("c1"),
        py::arg("L"),
        py::arg("R"),
        py::arg("minobs"),
        py::arg("monotonicity"),
        py::arg("mono_dir"),
        py::arg("alpha_pos"),
        py::arg("beta_struct"),
        "Evalúa un segmento concreto (datos ya preprocesados y boundaries ya calculados)"
    );

    m.def(
        "mdlp_full",
        [](
            py::array_t<double, py::array::c_style | py::array::forcecast> x,
            py::array_t<std::int32_t, py::array::c_style | py::array::forcecast> y,
            std::int64_t minobs,
            int monotonicity,
            int mono_dir,
            double alpha_pos,
            double beta_struct,
            bool force_first_split
        ) {
            auto xbuf = x.request();
            auto ybuf = y.request();
            if (xbuf.size != ybuf.size) {
                throw std::invalid_argument("mdlp_with_summary: x e y deben tener la misma longitud");
            }
            const std::size_t n = static_cast<std::size_t>(xbuf.size);
            varsculpt::SortedView view;
            view.x = static_cast<const double*>(xbuf.ptr);
            view.y = static_cast<const std::int32_t*>(ybuf.ptr);
            view.n = n;

            varsculpt::VarSculptParams params;
            params.minobs = minobs;
            params.monotonicity = to_mono_enum(monotonicity);
            params.monotona_direction = mono_dir;
            params.cost.alpha_pos = alpha_pos;
            params.cost.beta_struct = beta_struct;
            params.force_first_split = force_first_split;

            varsculpt::MdlpFullResult res = varsculpt::mdlp_full(view, params);

            // mdpl part
            const std::size_t m = res.splits.size();
            py::array_t<bool> found(m);
            py::array_t<double> pto(m);
            py::array_t<double> gain(m);
            py::array_t<double> cost_pos(m);
            py::array_t<double> cost_struct(m);
            py::array_t<double> cost(m);
            py::array_t<long long> idx(m);

            for (std::size_t i = 0; i < m; ++i) {
                found.mutable_at(i) = res.splits[i].found;
                pto.mutable_at(i) = res.splits[i].pto;
                gain.mutable_at(i) = res.splits[i].gain;
                cost_pos.mutable_at(i) = res.splits[i].cost_pos;
                cost_struct.mutable_at(i) = res.splits[i].cost_struct;
                cost.mutable_at(i) = res.splits[i].cost;
                idx.mutable_at(i) = static_cast<long long>(res.splits[i].idx);
            }

            // summary part
            const std::size_t s = res.segments.size();
            py::array_t<double> left(s);
            py::array_t<double> right(s);
            py::array_t<long long> c0(s);
            py::array_t<long long> c1(s);
            py::array_t<long long> total(s);
            py::array_t<double> p1(s);
            for (std::size_t i = 0; i < s; ++i) {
                left.mutable_at(i)  = res.segments[i].left;
                right.mutable_at(i) = res.segments[i].right;
                c0.mutable_at(i)    = res.segments[i].c0;
                c1.mutable_at(i)    = res.segments[i].c1;
                total.mutable_at(i) = res.segments[i].total;
                p1.mutable_at(i)    = res.segments[i].p1;
            }

            return py::dict(
                "mdlp"_a = py::dict(
                    "found"_a = found,
                    "pto"_a = pto,
                    "gain"_a = gain,
                    "cost_pos"_a = cost_pos,
                    "cost_struct"_a = cost_struct,
                    "cost"_a = cost,
                    "idx"_a = idx
                ),
                "summary"_a = py::dict(
                    "left"_a = left,
                    "right"_a = right,
                    "c0"_a = c0,
                    "c1"_a = c1,
                    "total"_a = total,
                    "p1"_a = p1
                )
            );
        },
        py::arg("x"),
        py::arg("y"),
        py::arg("minobs"),
        py::arg("monotonicity"),
        py::arg("mono_dir"),
        py::arg("alpha_pos"),
        py::arg("beta_struct"),
        py::arg("force_first_split"),
        "Algoritmo MDLP completo + resumen de segmentos finales"
    );

    m.def(
        "mdlp",
        [](
            py::array_t<double, py::array::c_style | py::array::forcecast> x,
            py::array_t<std::int32_t, py::array::c_style | py::array::forcecast> y,
            std::int64_t minobs,
            int monotonicity,
            int mono_dir,
            double alpha_pos,
            double beta_struct,
            bool force_first_split
        ) {
            auto xbuf = x.request();
            auto ybuf = y.request();
            if (xbuf.size != ybuf.size) {
                throw std::invalid_argument("mdlp: x e y deben tener la misma longitud");
            }
            const std::size_t n = static_cast<std::size_t>(xbuf.size);
            varsculpt::SortedView view;
            view.x = static_cast<const double*>(xbuf.ptr);
            view.y = static_cast<const std::int32_t*>(ybuf.ptr);
            view.n = n;

            varsculpt::VarSculptParams params;
            params.minobs = minobs;
            params.monotonicity = to_mono_enum(monotonicity);
            params.monotona_direction = mono_dir;
            params.cost.alpha_pos = alpha_pos;
            params.cost.beta_struct = beta_struct;
            params.force_first_split = force_first_split;

            std::vector<varsculpt::BestSplit> evals = varsculpt::mdlp(view, params);
            const std::size_t m = evals.size();

            py::array_t<bool> found(m);
            py::array_t<double> pto(m);
            py::array_t<double> gain(m);
            py::array_t<double> cost_pos(m);
            py::array_t<double> cost_struct(m);
            py::array_t<double> cost(m);
            py::array_t<long long> idx(m);

            for (std::size_t i = 0; i < m; ++i) {
                found.mutable_at(i) = evals[i].found;
                pto.mutable_at(i) = evals[i].pto;
                gain.mutable_at(i) = evals[i].gain;
                cost_pos.mutable_at(i) = evals[i].cost_pos;
                cost_struct.mutable_at(i) = evals[i].cost_struct;
                cost.mutable_at(i) = evals[i].cost;
                idx.mutable_at(i) = static_cast<long long>(evals[i].idx);
            }

            return py::dict(
                "found"_a = found,
                "pto"_a = pto,
                "gain"_a = gain,
                "cost_pos"_a = cost_pos,
                "cost_struct"_a = cost_struct,
                "cost"_a = cost,
                "idx"_a = idx
            );
        },
        py::arg("x"),
        py::arg("y"),
        py::arg("minobs"),
        py::arg("monotonicity"),
        py::arg("mono_dir"),
        py::arg("alpha_pos"),
        py::arg("beta_struct"),
        py::arg("force_first_split"),
        "Algoritmo MDLP completo (datos ya limpios/ordenados)"
    );

    m.def(
        "mdlp_raw",
        [](
            py::array_t<double, py::array::c_style | py::array::forcecast> x,
            py::array_t<double, py::array::c_style | py::array::forcecast> y,
            std::int64_t minobs, int monotonicity, int mono_dir,
            double alpha_pos, double beta_struct, bool force_first_split,
            py::object value,
            double percentile
        ) {
            const auto xbuf = x.request();
            const auto ybuf = y.request();
            if (xbuf.size != ybuf.size) {
                throw std::invalid_argument("mdlp: x e y deben tener la misma longitud");
            }
            varsculpt::VarSculptParams params;
            params.minobs = minobs;
            params.monotonicity = to_mono_enum(monotonicity);
            params.monotona_direction = mono_dir;
            params.cost.alpha_pos = alpha_pos;
            params.cost.beta_struct = beta_struct;
            params.force_first_split = force_first_split;
            const auto threshold = value.is_none()
                ? std::optional<double>{}
                : std::optional<double>{value.cast<double>()};
            std::vector<varsculpt::BestSplit> evaluations;
            {
                py::gil_scoped_release release;
                evaluations = varsculpt::fit_mdlp_from_raw(
                    static_cast<const double*>(xbuf.ptr),
                    static_cast<const double*>(ybuf.ptr),
                    static_cast<std::size_t>(xbuf.size), params, threshold,
                    percentile);
            }
            const std::size_t size = evaluations.size();
            py::array_t<bool> found(size);
            py::array_t<double> pto(size), gain(size), cost_pos(size),
                cost_struct(size), cost(size);
            py::array_t<long long> idx(size);
            for (std::size_t i = 0; i < size; ++i) {
                found.mutable_at(i) = evaluations[i].found;
                pto.mutable_at(i) = evaluations[i].pto;
                gain.mutable_at(i) = evaluations[i].gain;
                cost_pos.mutable_at(i) = evaluations[i].cost_pos;
                cost_struct.mutable_at(i) = evaluations[i].cost_struct;
                cost.mutable_at(i) = evaluations[i].cost;
                idx.mutable_at(i) = static_cast<long long>(evaluations[i].idx);
            }
            return py::dict(
                "found"_a = found, "pto"_a = pto, "gain"_a = gain,
                "cost_pos"_a = cost_pos, "cost_struct"_a = cost_struct,
                "cost"_a = cost, "idx"_a = idx);
        },
        py::arg("x"), py::arg("y"), py::arg("minobs"),
        py::arg("monotonicity"), py::arg("mono_dir"), py::arg("alpha_pos"),
        py::arg("beta_struct"), py::arg("force_first_split"),
        py::arg("value") = py::none(),
        py::arg("percentile") = 50.0,
        "Prepara y ejecuta MDLP en una única llamada nativa"
    );

    m.def(
        "mdlp_full_raw",
        [](
            py::array_t<double, py::array::c_style | py::array::forcecast> x,
            py::array_t<double, py::array::c_style | py::array::forcecast> y,
            std::int64_t minobs, int monotonicity, int mono_dir,
            double alpha_pos, double beta_struct, bool force_first_split,
            py::object value,
            double percentile, const std::string& representative
        ) {
            const auto xbuf = x.request();
            const auto ybuf = y.request();
            if (xbuf.size != ybuf.size) {
                throw std::invalid_argument(
                    "mdlp_full: x e y deben tener la misma longitud");
            }
            varsculpt::VarSculptParams params;
            params.minobs = minobs;
            params.monotonicity = to_mono_enum(monotonicity);
            params.monotona_direction = mono_dir;
            params.cost.alpha_pos = alpha_pos;
            params.cost.beta_struct = beta_struct;
            params.force_first_split = force_first_split;
            const auto threshold = value.is_none()
                ? std::optional<double>{}
                : std::optional<double>{value.cast<double>()};
            varsculpt::MdlpFitResult result;
            {
                py::gil_scoped_release release;
                result = varsculpt::fit_mdlp_full_from_raw(
                    static_cast<const double*>(xbuf.ptr),
                    static_cast<const double*>(ybuf.ptr),
                    static_cast<std::size_t>(xbuf.size), params, threshold,
                    percentile, to_summary_statistic(representative));
            }
            const std::size_t strategy_size = result.algorithm.splits.size();
            py::array_t<bool> found(strategy_size);
            py::array_t<double> pto(strategy_size), gain(strategy_size),
                cost_pos(strategy_size), cost_struct(strategy_size),
                cost(strategy_size);
            py::array_t<long long> idx(strategy_size);
            for (std::size_t i = 0; i < strategy_size; ++i) {
                const auto& row = result.algorithm.splits[i];
                found.mutable_at(i) = row.found;
                pto.mutable_at(i) = row.pto;
                gain.mutable_at(i) = row.gain;
                cost_pos.mutable_at(i) = row.cost_pos;
                cost_struct.mutable_at(i) = row.cost_struct;
                cost.mutable_at(i) = row.cost;
                idx.mutable_at(i) = static_cast<long long>(row.idx);
            }
            const std::size_t summary_size = result.summary.size();
            py::array_t<double> left(summary_size), right(summary_size),
                percentage(summary_size), event_rate(summary_size),
                representative_values(summary_size);
            py::array_t<long long> count(summary_size), c0(summary_size),
                c1(summary_size);
            for (std::size_t i = 0; i < summary_size; ++i) {
                const auto& row = result.summary[i];
                left.mutable_at(i) = row.left;
                right.mutable_at(i) = row.right;
                count.mutable_at(i) = row.count;
                percentage.mutable_at(i) = row.percentage;
                c0.mutable_at(i) = row.c0;
                c1.mutable_at(i) = row.c1;
                event_rate.mutable_at(i) = row.event_rate;
                representative_values.mutable_at(i) = row.representative;
            }
            return py::dict(
                "mdlp"_a = py::dict(
                    "found"_a = found, "pto"_a = pto, "gain"_a = gain,
                    "cost_pos"_a = cost_pos, "cost_struct"_a = cost_struct,
                    "cost"_a = cost, "idx"_a = idx),
                "summary"_a = py::dict(
                    "left"_a = left, "right"_a = right, "count"_a = count,
                    "percentage"_a = percentage, "c0"_a = c0, "c1"_a = c1,
                    "event_rate"_a = event_rate,
                    "representative"_a = representative_values),
                "metadata"_a = py::dict(
                    "n_input"_a = result.metadata.n_input,
                    "n_used"_a = result.metadata.n_used,
                    "n_missing_x"_a = result.metadata.n_missing_x,
                    "n_missing_y"_a = result.metadata.n_missing_y,
                    "n_missing_both"_a = result.metadata.n_missing_both,
                    "n_non_finite"_a = result.metadata.n_non_finite,
                    "target_was_binary"_a = result.metadata.target_was_binary,
                    "threshold"_a = result.metadata.threshold));
        },
        py::arg("x"), py::arg("y"), py::arg("minobs"),
        py::arg("monotonicity"), py::arg("mono_dir"), py::arg("alpha_pos"),
        py::arg("beta_struct"), py::arg("force_first_split"),
        py::arg("value") = py::none(),
        py::arg("percentile") = 50.0, py::arg("representative") = "median",
        "Prepara, ejecuta MDLP y resume missing en una única llamada nativa"
    );
}
