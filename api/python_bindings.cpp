#include <pybind11/pybind11.h>

#include <string>

#include "xpert/api/xpert_api.h"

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

    void adapt(const std::string& feedback_json) {
        const xpert_err_t err = xpert_bayes_adapt(handle_, feedback_json.c_str());
        if (err != XPERT_OK) {
            throw std::runtime_error(std::string("adapt failed: ") + xpert_err_str(err));
        }
    }

private:
    xpert_bayes_model_t* handle_ = nullptr;
};

}  // namespace

PYBIND11_MODULE(xpert_python, m) {
    m.doc() = "xpert expert-system framework (C ABI binding)";

    m.def("abi_version", &xpert_abi_version, "Return the compiled ABI version.");
    m.def("version_string", &xpert_version_string, "Return the library version string.");
    m.def("err_str", &xpert_err_str, "Return the static description of an error code.");
    m.attr("__version__") = xpert_version_string();

    py::class_<BayesModel>(m, "BayesModel", "Bayesian adaptive engine (load_model / infer / adapt).")
        .def(py::init<const std::string&>(), py::arg("path"))
        .def("infer", &BayesModel::infer, py::arg("request_json"))
        .def("adapt", &BayesModel::adapt, py::arg("feedback_json"));
}
