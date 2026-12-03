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

Known limitations
-----------------

* The rule-engine headers are freestanding-clean: they no longer include
  ``<cmath>``. The remaining ``-ffreestanding`` conflict in the benchmark
  template comes from the pinned etl 20.47.1, whose ``limits.h`` includes
  ``<math.h>`` unconditionally. The rule engine's Cortex-M readiness is
  already demonstrated by the QEMU KAT build (``--specs=nosys.specs``, no
  ``-ffreestanding``); the benchmark template's flag set is a separate,
  template-owned compatibility question.
* The benchmark framework emits ``CASE_ERROR`` for a failed case and withholds
  that case's ``RESULT`` line; its exit status is non-zero if any case failed.
  This paragraph used to say the opposite -- that the return value reflected only
  the last case -- which was true until that behaviour was fixed and became a
  limitation the page kept reporting after it had stopped existing.
* File-based ``load_model``, heap-allocation measurements and full benchmark
  image linking remain to be verified on each target.

Acceptance remains pending
--------------------------

For the rule path the plan's acceptance limits are at most 100 µs per
decision, 16 KiB static RAM, no heap and no ``exp``/``log`` on the decision
path. The stricter 50 µs / 8 KiB numbers are performance targets. Measurements
must record the board, toolchain, configuration and workload. No conclusion
about Bayesian execution on an MCU is possible until those measurements exist.
