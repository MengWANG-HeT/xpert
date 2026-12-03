Evidence levels and the four gaps
=================================

This page is the **evidence half** of the claim: the four evidence levels that
every public capability is anchored to, and the four gaps that no amount of
tooling in this repository can close. It answers one question honestly: which
sentences are backed by which evidence, and which sentences no tooling can back
yet.

The four evidence levels (E1–E4)
--------------------------------

Because xpert is ported from a verified Python reference rather than from a
physical model, its evidence model is "differential equivalence against that
reference" (E1–E4), not the L1–L4 ladder of a control library.

.. list-table::
   :header-rows: 1
   :widths: 10 26 28 36

   * - Level
     - Question it answers
     - Form of evidence
     - This project's tools
   * - **E1 constructive**
     - Can it be written wrong?
     - violated → compile / gate failure
     - strong types, ``static_assert``, negative-compile probes, no-heap /
       no-exception gates
   * - **E2 spec-conformance**
     - Does it match the spec / reference line by line?
     - line-by-line diff + rule-base completeness + differential equivalence
     - golden vectors (5,000 committed; exhaustive corpus local-only),
       decision-table completeness, rule mutation,
       Bayesian differential equivalence / golden samples
   * - **E3 uncertainty & boundary**
     - Do unknown / contradictory / out-of-range converge to defined behaviour?
     - modal matrix + boundary + property
     - ``Unknown``/``NotApplicable`` matrix, boundaries, over-limit, fuzz,
       posterior convergence / clamping / rollback, confirmation-bias observable
   * - **E4 run-time & human**
     - Is it usable in the field?
     - statistics and experience
     - acceptance / override rate, explanation adequacy, latency and RAM/ROM

Three disciplines from the reference project are kept unchanged: a criterion is
written **before** it is measured, every claim names its **falsifier** (what
result would overturn it), and the project states **what it does not claim**.

The four gaps money cannot buy
------------------------------

Four things remain unverifiable by this project alone, no matter how many
gates pass:

1. **Independent verification & validation (IV&V)** — one person plus tooling
   produces reproducibility; it cannot produce independence.
2. **Tool confidence** — the compiler, static analysers, coverage, and mutation
   tools are not themselves qualified.
3. **Hardware and field evidence** — no in-the-loop board and no real user data.
4. **Knowledge-acquisition validity** — the rules come from a single source; no
   independent expert-consensus check (e.g. Cohen's κ) has been performed.

The fourth gap is specific to the expert-system genre and is the most important
difference between this page and a control-library compliance page.
