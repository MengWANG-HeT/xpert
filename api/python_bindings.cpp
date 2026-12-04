#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "xpert/api/xpert_api.h"
#include "xpert/examples/washing_machine/washing_api.h"

namespace py = pybind11;

namespace {

/** 贝叶斯模型句柄包装（绑定 C ABI）。 */
class BayesModel {
  public:
    explicit BayesModel(const std::string& path) {
        xpert_err_t err = XPERT_OK;
        handle_ = xpert_bayes_load_model(path.c_str(), &err);
        if (handle_ == nullptr) {
            throw std::runtime_error(std::string("load_model failed: ") + xpert_err_str(err));
        }
    }

    ~BayesModel() {
        if (handle_ != nullptr) {
            xpert_bayes_free(handle_);
        }
    }

    BayesModel(const BayesModel&) = delete;
    BayesModel& operator=(const BayesModel&) = delete;

    std::string infer(const std::string& request_json) {
        char buf[65536];
        const xpert_err_t err = xpert_bayes_infer(handle_, request_json.c_str(), buf, sizeof(buf));
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("infer failed: ") + xpert_err_str(err));
        }
        return std::string(buf);
    }

    std::string distribution(const std::string& request_json) {
        // 完整输出域分布（12 属性 × 每属性 values+probs），上限远小于 256 KiB。
        std::string buf(262144, '\0');
        const xpert_err_t err =
            xpert_bayes_infer_full(handle_, request_json.c_str(), buf.data(), static_cast<uint32_t>(buf.size()));
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("infer_full failed: ") + xpert_err_str(err));
        }
        buf.resize(buf.find('\0'));
        return buf;
    }

    void adapt(const std::string& feedback_json) {
        const xpert_err_t err = xpert_bayes_adapt(handle_, feedback_json.c_str());
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("adapt failed: ") + xpert_err_str(err));
        }
    }

    py::bytes export_state() {
        // 后验 < 256 KiB（真实 model.bin ~106 KB + 头），预留余量。
        std::string buf(262144, '\0');
        uint32_t out_len = 0;
        const xpert_err_t err = xpert_bayes_export(handle_, buf.data(), static_cast<uint32_t>(buf.size()), &out_len);
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("export failed: ") + xpert_err_str(err));
        }
        return py::bytes(buf.data(), static_cast<std::size_t>(out_len));
    }

    void import_state(const py::bytes& data) {
        char* buf = nullptr;
        py::ssize_t len = 0;
        if (PyBytes_AsStringAndSize(data.ptr(), &buf, &len) != 0) {
            throw std::runtime_error("import_state: invalid bytes");
        }
        const xpert_err_t err = xpert_bayes_import(handle_, buf, static_cast<uint32_t>(len));
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("import failed: ") + xpert_err_str(err));
        }
    }

  private:
    xpert_bayes_model_t* handle_ = nullptr;
};

/** 规则引擎薄封装：Python dict → C 结构体 → C ABI → Python dict。 */
py::dict washing_evaluate(const py::dict& request) {
    const py::list items = request["items"].cast<py::list>();
    if (items.size() > XPERT_WASHING_MAX_ITEMS) {
        throw std::runtime_error("item count exceeds XPERT_WASHING_MAX_ITEMS");
    }

    xpert_washing_request_t creq{};
    creq.item_count = static_cast<uint32_t>(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        const py::dict it = items[i].cast<py::dict>();
        xpert_washing_item_t& c = creq.items[i];
        c.materials = it["materials"].cast<uint32_t>();
        c.category = it["category"].cast<int32_t>();
        const py::object weight = it["dry_weight_g"];
        c.dry_weight_g = weight.is_none() ? std::numeric_limits<float>::quiet_NaN() : weight.cast<float>();
        c.soil_level = it["soil_level"].cast<int32_t>();
        c.lint_giver = it["lint_giver"].cast<int32_t>();
        c.lint_taker = it["lint_taker"].cast<int32_t>();
        c.constructions = it["constructions"].cast<uint32_t>();
        c.bulk_or_fill = it["bulk_or_fill"].cast<int32_t>();
        c.special_finish = it["special_finish"].cast<uint32_t>();
        c.stain_type = it["stain_type"].cast<uint32_t>();
    }
    creq.color_strategy = request["color_strategy"].cast<int32_t>();
    creq.color_group = request["color_group"].cast<int32_t>();

    xpert_washing_result_t out{};
    const int32_t err = xpert_washing_evaluate(&creq, &out);
    if (err != XPERT_OK) {
        throw std::runtime_error(std::string("washing_evaluate failed: ") +
                                 xpert_err_str(static_cast<xpert_err_t>(err)));
    }

    py::dict result;
    result["status"] = out.status;
    result["program"] = out.program;
    result["program_name"] = out.program_name ? std::string(out.program_name) : std::string{};
    result["temperature_c"] = out.temperature_c;
    result["spin_rpm"] = out.spin_rpm;
    result["wash_duration_min"] = out.wash_duration_min;
    result["rinse_count"] = out.rinse_count;
    result["split_reasons"] = out.split_reasons;
    result["retry_prompt"] = out.retry_prompt ? py::cast(std::string(out.retry_prompt)) : py::none();
    result["reload_prompt"] = out.reload_prompt ? py::cast(std::string(out.reload_prompt)) : py::none();
    return result;
}

} // namespace

PYBIND11_MODULE(xpert_python, m) {
    m.doc() = "xpert expert-system framework (C ABI binding)";

    m.def("abi_version", &xpert_abi_version, "Return the compiled ABI version.");
    m.def("version_string", &xpert_version_string, "Return the library version string.");
    // 用 int 入参避免 pybind11 把 C enum 当成严格类型（Python 侧直接传 0/1/2…）。
    m.def(
        "err_str", [](int err) { return xpert_err_str(static_cast<xpert_err_t>(err)); }, py::arg("err"),
        "Return the static description of an error code.");
    m.attr("__version__") = xpert_version_string();

    py::class_<BayesModel>(m, "BayesModel", "Bayesian adaptive engine (load_model / infer / adapt / export / import).")
        .def(py::init<const std::string&>(), py::arg("path"))
        .def("infer", &BayesModel::infer, py::arg("request_json"))
        .def("distribution", &BayesModel::distribution, py::arg("request_json"),
             "Full output-domain distribution per attribute (values + probs).")
        .def("adapt", &BayesModel::adapt, py::arg("feedback_json"))
        .def("export_state", &BayesModel::export_state,
             "Serialize the current posterior (model.bin bytes) for persistence.")
        .def("import_state", &BayesModel::import_state, py::arg("data"),
             "Restore a posterior from exported model.bin bytes.");

    m.def("washing_evaluate", &washing_evaluate, py::arg("request"),
          "Deterministic washing rule engine: dict in → dict out (via C ABI).");

    m.def(
        "rule_shape",
        [](const std::string& pack) {
            std::uint32_t shape[8] = {};
            std::uint32_t dims = 0;
            const xpert_err_t err = xpert_rule_shape(pack.c_str(), shape, 8, &dims);
            if (err != XPERT_OK) {
                throw std::runtime_error("rule_shape(" + pack + ") failed: " + std::to_string(err));
            }
            std::vector<std::uint32_t> out(shape, shape + dims);
            return out;
        },
        py::arg("pack"), "Per-dimension value counts for a rule pack (empty → not a generic pack).");

    m.def(
        "rule_decide",
        [](const std::string& pack, const std::vector<std::uint16_t>& indices) {
            char label[64] = {};
            const xpert_err_t err = xpert_rule_decide(pack.c_str(), indices.data(),
                                                      static_cast<std::uint16_t>(indices.size()), label, sizeof(label));
            if (err != XPERT_OK) {
                throw std::runtime_error("rule_decide(" + pack + ") failed: " + std::to_string(err));
            }
            return std::string(label);
        },
        py::arg("pack"), py::arg("indices"),
        "Decide with a rule pack by per-dimension indices (via C ABI). The flagship is not one of "
        "these: it takes a garment array through washing_evaluate.");

    m.def(
        "bayes_uniform_model",
        [](const std::string& pack) {
            std::uint32_t needed = 0;
            xpert_err_t err = xpert_bayes_uniform_export(pack.c_str(), nullptr, 0, &needed);
            if (err != XPERT_OK) {
                throw std::runtime_error("bayes_uniform_model(" + pack + ") failed: " + std::to_string(err));
            }
            std::vector<char> bytes(needed);
            std::uint32_t written = 0;
            err = xpert_bayes_uniform_export(pack.c_str(), bytes.data(), needed, &written);
            if (err != XPERT_OK) {
                throw std::runtime_error("bayes_uniform_model(" + pack + ") export failed: " + std::to_string(err));
            }
            return py::bytes(bytes.data(), written);
        },
        py::arg("pack"),
        "model.bin bytes for an F2 domain's uniform prior. Without this a C/Python user could never "
        "load one of them: xpert_bayes_load_model only takes a path.");
}
