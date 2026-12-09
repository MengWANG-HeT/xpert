MCU and SoC benchmark status
============================

The target split is not yet a performance claim. The project has no MCU or
SoC hardware measurements for these cases. A simulator can check behaviour,
but cannot supply the physical timing or memory evidence needed to decide
whether a target meets its budget.

Current cases
-------------

The benchmark entry contains washing-rule cases for one and eight garments,
plus isolated derivation and routing cases. Their inputs are prepared before
timing. The pipeline cases call ``WashingRulePack::evaluate`` directly; they
do not include application-level input acquisition or hardware control.

Linux builds also include synthetic-model Bayesian cases: in-memory model
loading, normalisation, marginalisation, feedback and state serialisation.
The feedback case includes resetting the test value after each update.
``bayes_load_model_bytes`` measures parsing an in-memory blob, not filesystem
I/O. The fixtures are illustrative, not the washing reference model.

Bare-metal builds omit the Bayesian cases by default. The experimental
``XPERT_BENCH_BAYES`` define includes them only on a target with a working
C++ runtime, dynamic allocation and static-object initialisation. It does not
establish that those requirements are met. Capture the model allocation,
state size and section sizes separately; timing output alone does not measure
RAM or ROM.

Host baseline
-------------

These are the only measured numbers in this repository, and they are **not
target numbers**. They were taken on an x86-64 desktop so that the benchmark
harness has a recorded value to compare against later, and so that a change in
the harness or in the engines shows up as a number rather than as nothing.
Nothing below answers the question a target budget asks: what your part does.

.. list-table:: Measured on this host, not a target
   :header-rows: 1
   :widths: 34 14 46

   * - Case
     - ns per call (measured, not a target)
     - what it runs
   * - ``rule_pipeline_1``
     - 46
     - one-garment ``WashingRulePack::evaluate``, full cascade
   * - ``rule_pipeline_8``
     - 143
     - eight-garment cascade (inputs prepared before timing)
   * - ``rule_derive_only``
     - 3
     - load derivation only
   * - ``rule_route_only``
     - 35
     - program routing only
   * - ``bayes_normalize``
     - 81
     - posterior normalisation over one attribute
   * - ``bayes_marginalize``
     - 1003
     - marginalisation across an upstream dimension
   * - ``bayes_update_alpha``
     - 187
     - one ``apply_feedback``
   * - ``bayes_load_model_bytes``
     - 15471
     - parsing an in-memory model blob (not filesystem I/O)
   * - ``state_export``
     - 4059
     - serialising the posterior

Measurement conditions, because a number without them is not a measurement:
Intel Core i7-14650HX, Linux 7.0.0-28-generic, gcc 13.3.0, ``Release``,
``-O2`` as the conan profile provides it, single run per repeat block, three
consecutive runs agreeing within 2% (the table quotes the middle run). The
Bayesian fixtures are illustrative, not the washing reference model, and the
binary is executed in place rather than deployed.

.. code-block:: sh

   python3 benchmark/script/run_bench.py \
     --config host/bench_config_host_x86_64.json

That command needs no workaround, and the fact that it once needed two is the
point of it. The first attempt failed twice over -- no ``etl`` include path for a
C++ consumer, and ``gcov`` symbols missing from a ``Release`` build -- and both
were properties of the packaging rather than of the benchmark. They are fixed in
the declared ``conanfile.py`` fork (see the last bullet under Known limitations),
so this run is now also the packaging regression proof: it links only
``xpert::xpert_cpp`` and adds no include path of its own.

What this baseline does **not** support: any statement about an MCU or SoC. A
desktop core with an out-of-order pipeline and a deep cache is not a stand-in
for a 64 MHz Cortex-M4, and the ratio between the two is not a constant.

Known limitations
-----------------

* The rule-engine headers are freestanding-clean: they no longer include
  ``<cmath>``. The remaining ``-ffreestanding`` conflict in the benchmark
  template comes from the pinned etl 20.47.1, whose ``limits.h`` includes
  ``<math.h>`` unconditionally. The rule engine's Cortex-M readiness is
  already demonstrated by the QEMU vector build (``--specs=nosys.specs``, no
  ``-ffreestanding``); the benchmark template's flag set is a separate,
  template-owned compatibility question.
* The benchmark framework emits ``CASE_ERROR`` for a failed case and withholds
  that case's ``RESULT`` line; its exit status is non-zero if any case failed.
  This paragraph used to say the opposite -- that the return value reflected only
  the last case -- which was true until that behaviour was fixed and became a
  limitation the page kept reporting after it had stopped existing.
* File-based ``load_model``, heap-allocation measurements and full benchmark
  image linking remain to be verified on each target.
* A **C++ consumer could not link the package at all**, and the two reasons are worth
  keeping because neither was visible from inside this repository. The generated
  ``xpert_cpp`` component carried no ``etl`` dependency: its ``requires`` was built from the
  metadata target name ``etl::etl``, which Conan reads as package ``etl`` plus component
  ``etl``, and it checks only the package half -- a header-only dependency that declares no
  components therefore contributed nothing, silently. The requires also passed no
  ``transitive_headers``, so the includes were not propagated either. Measured with a
  minimal consumer that links only ``xpert::xpert_cpp``: ``fatal error: etl/span.h: no such
  file or directory``, and no ``etl-config.cmake`` among its generators. In the same run,
  ``conan install --requires=xpert --build=missing`` in ``Release`` produced a library full
  of ``__gcov_init`` calls, because instrumentation ignored the build type. Both are fixed in
  a declared fork of ``conanfile.py``, and ``packaging_gate.py`` reds if either fix is
  removed. The behavioural proof stays here rather than in CI, since it needs a built package
  and a compiler: the host baseline above links only ``xpert::xpert_cpp`` and adds no include
  path of its own, so it cannot compile unless the propagation works.

Acceptance remains pending
--------------------------

For the rule path the plan's acceptance limits are at most 100 µs per
decision, 16 KiB static RAM, no heap and no ``exp``/``log`` on the decision
path. The stricter 50 µs / 8 KiB numbers are performance targets. Measurements
must record the board, toolchain, configuration and workload. No conclusion
about Bayesian execution on an MCU is possible until those measurements exist.
