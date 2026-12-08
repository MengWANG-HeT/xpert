Three API surfaces and the error model
======================================

xpert exposes C++ headers, a C11 API, and an optional Python module that binds
the C API. C functions report errors using ``xpert_err_t`` codes; Python
bindings raise exceptions for failed operations.

.. list-table:: Three API surfaces
   :header-rows: 1

   * - Surface
     - Header / entry
     - Consumer
   * - C11 ABI
     - ``api/xpert_types.h`` + ``api/xpert_api.h``
     - Non-C++ controllers, scripts, third-party firmware
   * - C++ (headers)
     - ``include/xpert/**``
     - C++ library consumers
   * - Python
     - ``import xpert_python``
     - Simulation, data analysis, case authoring

The frozen C11 ABI
------------------

``xpert_types.h`` is consumable from C11. The washing request and result
structures are declared in ``xpert/examples/washing_machine/washing_api.h``;
they do not currently contain a size field. C consumers must link the C++
runtime.

* **ABI version** — ``XPERT_ABI_VERSION = 100``; a compatibility marker rather
  than a library version, and it increments on a breaking change.
* **Prefix separation** — ``xpert_*`` for the rule side, ``xpert_bayes_*`` for
  the Bayesian side (a split-reservation).

C++ error handling
------------------

The core layer forbids C++ exceptions: fallible functions return
``etl::expected<T, xpert_err_t>``, infallible functions return a bare value and
are ``noexcept``. The C ABI layer maps ``expected`` onto an ``xpert_err_t``
return code.

The five error-code families
----------------------------

.. list-table:: xpert_err_t (``api/xpert_types.h``)
   :header-rows: 1

   * - Family
     - Codes
     - Meaning
   * - General
     - ``XPERT_OK`` / ``XPERT_ERR_NULL`` / ``XPERT_ERR_RANGE`` / ``XPERT_ERR_STATE``
     - null pointer / out of range / state error
   * - Model
     - ``XPERT_ERR_MODEL_SCHEMA`` / ``MODEL_VERSION`` / ``MODEL_SHAPE``
     - model.bin contract mismatch / version mismatch / shape out of range
   * - State
     - ``XPERT_ERR_STATE_VERSION`` / ``STATE_CORRUPT``
     - StateBlob version mismatch / corrupt data
   * - Feedback
     - ``XPERT_ERR_FEEDBACK_INCONSISTENT`` / ``FEEDBACK_RANGE``
     - self-contradictory feedback / out of range
   * - Role
     - ``XPERT_ERR_ROLE``
     - a Safety/Engineering threshold entered the updatable channel

Python bindings
---------------

``xpert_python`` binds the C ABI directly (it does not reimplement logic): the
rule engine's ``washing_evaluate`` and the Bayesian engine's ``BayesModel``
(``infer``/``adapt``/``distribution``/``export_state``/``import_state``).
Simulation and case authoring use this as their sole entry point; the Python
reference implementation serves only as a correctness oracle.
