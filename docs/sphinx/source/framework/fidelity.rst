Understanding F1 and F2
=======================

F1 and F2 describe the maturity of a **domain example**, not the quality of
an entire engine or a safety certification.

.. list-table::
   :header-rows: 1

   * - Label
     - What it means
     - What it does not establish
   * - F1: reference-aligned
     - The domain's rule specification is frozen and its implementation is
       compared against that reference.
     - Whether the reference is correct for every machine or produces the
       desired result in the real world.
   * - F2: experimental skeleton
     - An uncalibrated example illustrating integration and extension, with
       its assumptions stated.
     - Accuracy, effectiveness or suitability for production use.

The washing-machine rule example is F1; its Bayesian model is F2 and is
trained on synthetic data. The dryer is F2: its rule example executes, while
its Bayesian pack currently declares placeholder types rather than providing
a working dryer model. The F2 label alone does not imply both paths are
available. Consult each example before relying on it.

Reference agreement answers “does this implementation match its reference?”.
Real-world validation answers a different question: “does the reference work
for this application?”. The former does not prove the latter.
