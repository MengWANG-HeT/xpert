Verification and limits
=======================

This page separates what xpert has **proved**, what it has only **built**, and
what it has **not done**. A statement about a machine is a statement about
*that* machine; the three claims below are deliberately not interchangeable.

What has actually been run
--------------------------

* **Host and simulated runs** — the project has run host tests on x86-64
  Linux and known-answer tests in QEMU and Renode. Consult the corresponding
  test descriptions for the exact target and covered cases.
* **Cross-compiled** — Cortex-M (M3/M4/M7/M23/M33) and RISC-V 64 targets
  compile and link. That is what the cross-compile gate proves: the code
  *builds* for the architecture. It does not prove the code *runs* there.
* **Not run on silicon** — no target board has executed this library. Not one
  measurement was taken on hardware.

Reproducing the numbers
-----------------------

The verified numbers come from the repository's own gates. From the repository
root:

.. code-block:: text

   # build, test, and coverage
   conan create . -s build_type=Debug --build=missing

   # software-in-the-loop (QEMU)
   ./test_package/qemu/build_kat.sh rule_kat m4
   python3 test_package/qemu/run_kat.py m4-an386 \
     /tmp/xpert-qemu/rule_kat_m4.bin --chain rule_k1

   # software-in-the-loop (Renode, release-local)
   test_package/renode/run_all.sh

These commands have separate prerequisites. See ``test_package/qemu/README.md``
and ``test_package/renode/README.md`` for toolchains, additional cases and
the model file required by the Bayesian tests. A reproducible run is not
independent verification.

Native quality gates
--------------------

The repository's own quality gates are runnable locally with the same script
the CI uses:

.. code-block:: text

   # clang-format (WarningsAsErrors, .h routes to C and .hpp to C++)
   python3 .github/misc/gates.py format

   # clang-tidy (WarningsAsErrors over include/ and src/)
   python3 .github/misc/gates.py tidy

   # include-guard layering
   python3 .github/misc/gates.py guard

The ``tidy`` gate needs ``clang-tidy`` on ``PATH`` and the ETL headers
exposed as ``ETL_INC`` (CI derives both from ``conandata.yml``). The CI runs
clang-tidy 18; a local toolchain that ships only ``clang-tidy-17`` (or
``clang-tidy-18``) can be pointed at the gate by linking it to ``clang-tidy``.
The same ``.github/misc/.clang-tidy`` configuration drives every version.

The four gaps money cannot buy
------------------------------

Four things remain unverifiable by this project alone, no matter how many
gates pass:

1. **Independent verification & validation (IV&V)** — one person plus tooling
   produces reproducibility; it cannot produce independence.
2. **Tool confidence** — the compiler, static analysers, coverage, and mutation
   tools are not themselves qualified.
3. **Hardware and field evidence** — no in-the-loop board and no real user
   data.
4. **Knowledge-acquisition validity** — the rules come from a single source;
   no independent expert-consensus check (e.g. Cohen's κ) has been performed.

The fourth gap is specific to the expert-system genre and is the most
important difference between this page and a control-library compliance page.

Claims this project does not make
---------------------------------

xpert does **not** claim, and does not pretend to verify:

* washing, sterilising, shrinkage, deformation, or no-damage outcomes;
* that temperature or weight limits are enforced anywhere but the control
  layer;
* Class B, SIL, ASIL, PL, or any medical-device classification;
* "AI-driven" behaviour or automatic learning of user habits.

For the sentences the project *may* and *may not* say, per industry, see the
compliance pages (:doc:`/compliance/third-party` today; the full eight-industry
cards arrive with the compliance milestone).
