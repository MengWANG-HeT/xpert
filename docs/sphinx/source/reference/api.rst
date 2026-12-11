C and Python API
================

The frozen C surface callers outside C++ link against, and the Python module that
binds it. Two headers, one stable ABI, and a Python module built on top of it.

Three surfaces, one set of engines
----------------------------------

xpert exposes the same two engines through three surfaces. None of them is a
reimplementation: each one hands its work to the layer below it.

.. list-table::
   :header-rows: 1
   :widths: 18 34 48

   * - Surface
     - Header or entry
     - Who calls it
   * - C11 ABI
     - ``api/xpert_types.h`` + ``api/xpert_api.h``
     - non-C++ controllers, scripts, third-party firmware; a C caller still
       links the C++ runtime, because the declarations are C and the bodies
       are C++ (``xpert_api.h:13``)
   * - C++ headers
     - ``include/xpert/**``
     - C++ consumers that can instantiate the rule engine over their own pack
   * - Python
     - ``import xpert_python``
     - simulation and case authoring; the module binds the C ABI and adds no
       logic of its own

The exported names carry the split: ``xpert_*`` is the rule side and
``xpert_bayes_*`` is the Bayesian side, so a linker error names which half is
missing.

This group serves
-----------------

Read this page when you are calling the library from C, from another language, or
from Python. If you are writing C++, the C++ pages apply instead: this surface
exists so the same engines can be reached without a C++ compiler at the call
site.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 26 20 20 34

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``xpert_abi_version``
     - nothing
     - the ABI number compiled into the library
     - cannot fail; it returns a constant
   * - ``xpert_version_string``
     - nothing
     - a static string
     - cannot fail; the string is a literal
   * - ``xpert_err_str``
     - an error code
     - its description
     - cannot fail; an unrecognised code gets its own fallback string
   * - ``xpert_rule_shape``
     - a pack id and a buffer
     - the number of dimensions and their sizes
     - ``XPERT_ERR_NULL`` for a missing argument, ``XPERT_ERR_RANGE`` for an unknown id or a buffer too small (``bridge.cpp:165``)
   * - ``xpert_rule_decide``
     - a pack id, per-dimension indices and a label buffer
     - one output label
     - ``XPERT_ERR_NULL``, or ``XPERT_ERR_RANGE`` for an out-of-range index or a short buffer
   * - ``xpert_bayes_uniform_export``
     - a pack id and a buffer
     - the pack's uniform model, as model.bin bytes
     - ``XPERT_ERR_NULL``, or ``XPERT_ERR_RANGE`` for an unknown id or a short buffer
   * - ``xpert_pack_manifest_json``
     - a pack id and a buffer
     - that pack's manifest as JSON
     - ``XPERT_ERR_NULL``, or ``XPERT_ERR_RANGE`` for an unknown id or a short buffer (``bridge.cpp:383``)
   * - ``xpert_bayes_load_model``
     - a path
     - a handle, or a null pointer
     - ``XPERT_ERR_NULL`` for a missing path; otherwise the loader's own code is written through the out-parameter (``bridge.cpp:263``)
   * - ``xpert_bayes_infer``
     - a handle, request JSON and an output buffer
     - the recommended values as JSON
     - ``XPERT_ERR_NULL`` for a missing argument, ``XPERT_ERR_FEEDBACK_RANGE`` for text that does not parse or a request the model refuses (``bridge.cpp:291``), ``XPERT_ERR_RANGE`` for a short buffer
   * - ``xpert_bayes_adapt``
     - a handle and feedback JSON
     - a status code
     - ``XPERT_ERR_NULL``, ``XPERT_ERR_FEEDBACK_RANGE`` for text that does not parse, and whatever the update itself returns (``bridge.cpp:336``)

These ten rows are a selection: ``xpert_api.h`` declares fourteen functions, and
``xpert_types.h`` declares none — it holds the types they exchange. The
remaining four are ``xpert_bayes_free``, ``xpert_bayes_infer_full``,
``xpert_bayes_export`` and ``xpert_bayes_import``, each following the same
pattern — null check first, then the engine's own code passed through.

The Python module is a consumer of this surface, not a fourth implementation. It
is built from ``api/python_bindings.cpp`` and calls these C functions, so a
behaviour fixed here is fixed for Python too.

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 26 30 22 22

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - ``xpert_err_t``
     - one of the declared status codes
     - a classification, not a quantity
     - zero is success; every other value is a refusal
   * - ``xpert_bayes_model_t``
     - an opaque handle to a loaded model
     - no unit; the model carries the domain's vocabulary
     - a null pointer, which every call but ``xpert_bayes_free`` rejects
   * - the ABI version constant
     - the interface number this build exposes
     - a compatibility marker, not a library version
     - not applicable; it is a compile-time literal in the header
   * - JSON text in and out
     - the caller owns both buffers
     - byte strings; the library writes a terminator into the output
     - an empty buffer is legal only when the function is asked for its size

A caller supplies every output buffer and its capacity. The library never
allocates an output buffer on the caller's behalf, and a too-small buffer is a
refusal rather than a partial write.

The five error-code families
----------------------------

``xpert_err_t`` is one enumeration with a decade per family, so a code's number
says which layer produced it.

.. list-table:: ``xpert_err_t`` (``api/xpert_types.h``)
   :header-rows: 1
   :widths: 14 34 22 30

   * - Family
     - Codes
     - Numbers
     - What it means
   * - General
     - ``XPERT_OK`` / ``_NULL`` / ``_RANGE`` / ``_STATE``
     - 0–3
     - success, a missing pointer, an out-of-range value, a state error
   * - Model
     - ``XPERT_ERR_MODEL_SCHEMA`` / ``_VERSION`` / ``_SHAPE``
     - 10–12
     - the model file contradicts the contract, its version, or its shape
   * - State
     - ``XPERT_ERR_STATE_VERSION`` / ``_STATE_CORRUPT``
     - 20–21
     - an imported state blob from another version, or unreadable
   * - Feedback
     - ``XPERT_ERR_FEEDBACK_INCONSISTENT`` / ``_RANGE``
     - 30–31
     - self-contradictory feedback, or a value outside the vocabulary
   * - Role
     - ``XPERT_ERR_ROLE``
     - 40
     - a frozen threshold entered the updatable channel

Two of these families are almost entirely unused, and the header says so
itself: ``XPERT_ERR_STATE``, ``XPERT_ERR_MODEL_VERSION`` and
``XPERT_ERR_STATE_VERSION`` are declared, stringified by ``xpert_err_str`` and
produced by nothing in the library (``error.hpp:13``). A branch on one cannot
fire. :doc:`../evidence/boundaries` carries that as a limitation.

When it says no
---------------

.. list-table::
   :header-rows: 1
   :widths: 30 40 30

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_NULL``
     - a required pointer is null (``bridge.cpp:264``)
     - pass the argument; for a load, a null path cannot be recovered
   * - ``XPERT_ERR_RANGE``
     - an unknown pack id, an index outside the pack's shape, or an output buffer too small
     - query the shape first, then size the buffer from the answer
   * - ``XPERT_ERR_FEEDBACK_RANGE``
     - request or feedback text does not parse, or the model rejects the observation (``bridge.cpp:291``)
     - fix the JSON, or supply a value the model's vocabulary contains
   * - ``XPERT_ERR_MODEL_SCHEMA``
     - the model file cannot be read or its header is malformed, surfaced through ``xpert_bayes_load_model``
     - check the path and that the file is complete
   * - ``XPERT_ERR_STATE_CORRUPT``
     - a stored distribution cannot be normalised during inference
     - reload the model; the stored state is the problem, not the call

The enum declares more codes than the surface returns today.
``XPERT_ERR_MODEL_VERSION``, ``XPERT_ERR_STATE_VERSION`` and ``XPERT_ERR_STATE``
have no producer in this library, so a caller branching on one of them branches
on a case that does not arise yet.

What this group does not do
---------------------------

- It does not hide the C++ runtime. A C program still links the C++ library, as
  the header states.
- It does not offer a per-domain wrapper for each rule pack; one indexed entry
  serves the packs that declare their shape.
- It does not list internals: the bridges and their dispatch are outside the
  contract.
- It does not promise cycle counts or accuracy.

Related
-------

- the values these calls exchange: :doc:`core`
- the engine behind the handle: :doc:`bayes`
- what a manifest contains: :doc:`pack`
- the surfaces and the error families in prose: this page

Two claim ids cover part of this page. ``f2-rule-decidable-from-c`` covers the
indexed rule entry: a delivered rule pack is decidable from C without a
hand-written wrapper per domain. ``bounded-containers-refuse`` covers the buffer
rule: a short output buffer is refused, not truncated. No claim in the ledger
covers the version, error-string or manifest functions; those are read from
``xpert_api.h`` and ``src/version.c``.
