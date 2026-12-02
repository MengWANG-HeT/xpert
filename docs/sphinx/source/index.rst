xpert — an expert-system framework
==================================

**xpert** is a general-purpose expert-system framework for the closed loop
*observe → decide → feedback-adapt*. It ships **two engines per domain** —
a deterministic rule engine and a Bayesian adaptive engine — behind **one
shared interface**.

One engineering constraint drives every design choice: **an engine's decision
path must be predictable.** No heap on the rule engine's hot path, no C++
exceptions anywhere, no hidden allocation, no virtual dispatch in the code
that runs on a microcontroller. The Bayesian engine relaxes this only where it
must — a single, bounded allocation at ``load_model`` — and keeps the
per-inference path allocation-free.

One core, three faces
---------------------

.. list-table:: Three consumer faces, one implementation
   :header-rows: 1

   * - Face
     - Header / module
     - Who it is for
   * - C++17
     - ``include/xpert/**``
     - Library consumers: compose a domain pack and own every field.
   * - C11
     - ``api/xpert_types.h`` + ``api/xpert_api.h``
     - Non-C++ firmware, glue code, scripted tests: a frozen ABI over the same core.
   * - Python
     - ``import xpert_python`` (optional)
     - Host-side simulation and data analysis, built on the C ABI.

Where to start
--------------

The site is organised by **what you are trying to do**, not by what the
project did. Four doors, one per reader:

.. list-table::
   :header-rows: 1

   * - If you are…
     - Read
     - Because
   * - New to the library
     - :doc:`framework/index`
     - the concepts and the two engines, in dependency order
   * - Wiring a domain
     - :doc:`examples/washing_machine`
     - the flagship domain, worked end to end with both engines
   * - Deciding whether to use it
     - :doc:`framework/verification`
     - the honest limits: what runs, what only compiles, what is deferred
   * - Auditing a claim
     - :doc:`framework/api-surfaces` and the glossary
     - the ABI contract, the error model, and the exact meaning of each term

What has actually been run
--------------------------

Three sentences, because each is a different claim and only the first is
evidence:

* **Verified** — x86-64 Linux, gcc 13: the unit suite, the rule/Bayesian
  equivalence checks, and the software-in-the-loop (SiL) runs on QEMU and
  Renode. The washing-machine rule engine matches its Python reference with
  zero divergence.
* **Cross-compiled** — Cortex-M (M3/M4/M7/M23/M33) and RISC-V 64 targets
  compile and link; that is what the cross-compile gate proves. It proves the
  code *builds* for the architecture, not that it *runs* there.
* **Not run on silicon** — no target board has executed this library yet. The
  gap between the second and third sentence is where a porting project does
  its work.

Honest limits
-------------

xpert does **not** claim, and does not pretend to verify, the following:

* **Accuracy of the Bayesian engine** — verified correct (the implementation
  matches its contract), not verified accurate (trained on synthetic data).
* **Real-world efficacy** — no washing, sterilising, or care outcome is
  promised; threshold values are suggestions, enforced only in a control
  layer.
* **Safety certification** — the recommender is a Class A software item under
  IEC 60730-1; it is not Class B, not SIL, not ASIL.
* **Independent validation** — the numbers are reproducible by one person plus
  tooling; reproducibility is not independence.

Project structure
-----------------

.. code-block:: text

   xpert/
   ├── include/xpert/   # public headers: core / engine (rule, bayes) / pack
   ├── src/             # implementation, paired one-to-one with the headers
   ├── api/             # C11 ABI + pybind11 bindings (compiled only when enabled)
   ├── test_package/    # Conan test package: unit, equivalence, SiL (QEMU + Renode)
   ├── metadata.json    # single source of truth for the build switches
   └── docs/            # Doxygen + Sphinx pipeline (this site)

Contents
--------

.. toctree::
   :maxdepth: 2
   :caption: Framework

   framework/index
   framework/core-abstractions
   framework/engines
   framework/vocabulary
   framework/api-surfaces
   framework/methodology
   framework/verification
   framework/glossary

.. toctree::
   :maxdepth: 2
   :caption: Domains

   examples/washing_machine
   examples/dryer

.. toctree::
   :maxdepth: 2
   :caption: Compliance

   compliance/third-party
