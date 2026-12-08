Choosing an engine for this task
=================================

The library offers a deterministic rule pipeline and a Bayesian one, and they
are not two implementations of one thing: a rule pack is driven by an engine,
while a Bayesian pack is a schema read by free functions. This page answers
which of them your evidence supports. It does not answer how to build a model
file, and it does not claim the two produce the same answers.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer holding a policy table or a pile of feedback, deciding
       which to encode
     - **Question**
     - rule engine or Bayesian engine, for this decision, on this machine?
   * - **Before you start**
     - the ``include/`` tree, a C++17 compiler and the ETL headers
     - **After this page**
     - you can name the engine your evidence supports, and what the other one
       costs you
   * - **Evidence**
     - ``interface-split-is-declared``, ``rule-engine-zero-heap``,
       ``f2-bayes-observation-discriminates``
     - **Out of range**
     - building or loading a model file; see :doc:`../reference/bayes` until
       that page exists

The task
--------

A policy that somebody can write down — "glass and thin plastic never go above
fifty degrees" — is a rule table. A decision that depends on counts nobody has
written down, and that should move when a user corrects it, is a model. Most
domains here carry both, as two packs over one vocabulary.

They fail differently, which is why the choice is worth making explicitly. A
wrong rule table is wrong the same way every time; a model with no evidence is
not wrong, it is empty, and it answers anyway. You are done here when you can
say which failure you can afford, having run the comparison below.

.. list-table:: Which engine the evidence supports
   :header-rows: 1
   :widths: 32 32 36

   * - What you have
     - Engine
     - What it costs
   * - a signed policy table, and identical input that must decide
       identically
     - a rule pack driven by ``rule::RuleEngine``
     - the table must cover every combination you enumerate, and it never
       learns
   * - counts or corrections, and a willingness to call the prior empty
     - a Bayesian pack plus ``bayes::infer`` / ``bayes::update``
     - it is a schema read by free functions, so no compiler checks that your
       pack is well formed
   * - both, because part of the decision is declared and part is learned
     - two packs over one vocabulary
     - two artefacts to keep in step, and a rule for which half owns a cell
   * - neither: the decision needs a fact nobody recorded
     - stop
     - an engine will still return something, which is the failure this table
       exists to prevent

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/engine/rule/rule.hpp``
     - the pipeline. It calls the pack's ``parse``, ``evaluate`` and
       ``write_decision`` into a fixed 64-slot buffer, and returns the fields
       the pack says it wrote. It owns the buffer, not the domain.
   * - ``xpert/engine/bayes/infer.hpp``
     - inference as a free function over a ``Model``: locate the cell,
       normalise, take the mode, apply gate and mask. It is a function, not a
       class your pack satisfies.
   * - ``xpert/engine/bayes/update.hpp``
     - ``apply_feedback``, the only thing that changes what a model answers
       tomorrow.
   * - ``xpert/pack/uniform_model.hpp``
     - the builder that turns a domain's declarations into a model where
       every cell is equal — what a domain with no data can honestly start
       from.
   * - ``xpert/examples/dishwasher.hpp``
     - the pair this page runs: one domain, both halves, one header.

A minimal program
-----------------

One program decides the same twenty cells with both engines. Two programs, one
per engine, would let one side drift and still print a table.

.. literalinclude:: ../../examples/choose_engine.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/choose_engine.cxx — one domain, both engines
   :start-after: // [compare]
   :end-before: // [/compare]

It prints:

.. literalinclude:: ../../examples/choose_engine.expected
   :language: text
   :caption: docs/sphinx/examples/choose_engine.expected — the two halves, side by side

Twelve cells agree and eight do not: the eight are the four known wares of the
``heavy`` row, plus ceramic and steel against a light or medium soil. The
``unknown`` band agrees everywhere, in both directions, because both engines
answer their gentlest value when nothing is observed. It is not noise — the
uniform prior answers the first declared programme in every cell.

Where the numbers come from
---------------------------

Twenty is not a number anybody typed. It is ``input_case_count()``, which is
``kWareCount * kSoilCount`` in ``include/xpert/examples/dishwasher.hpp``;
``input_dim_sizes()`` returns the same two factors so the conformance check can
compare product with count. The figure's axis labels are the model's own
``vocabularies``, read out of ``model.shared`` in ``--csv``, not a second list
written beside the chart.

The four programme names come from a different place on each side, which is
worth knowing before you write a comparison of your own. ``output_labels()``
returns a ``static constexpr`` array in the rule pack. The Bayesian side's
labels are the ``support.categories`` list of the target attribute, written by
``add_categorical`` when the model is built; they are not in
``shared.vocabularies``, which holds only the conditioning dimensions.

Retyping those names into a comparison table is how a second machine appears:
right the day it was written, wrong the first time a programme was renamed,
and derived from nothing.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - the Bayesian column is one label repeated, in every cell
     - every cell of a uniform model holds the same counts and the mode is
       taken at the lowest index, so with no evidence the answer cannot be
       anything but the first declared value
     - run both halves over ``input_case_count()`` and count the verdicts, as
       the program does: twelve of twenty here. A model that agrees everywhere
       is either trained or not reading its observation
   * - feedback changes nothing and reports nothing
     - ``RuleEngine::adapt`` has an empty body; the rule path discards
       feedback while still satisfying the expert-system interface
     - send feedback to ``bayes::apply_feedback`` on the Bayesian half only.
       On the rule half there is no state to change
   * - ``apply_feedback`` returns 31
     - the selection was passed wrapped, ``{"available":1,"value":...}``,
       where the function expects the bare value; observations are wrapped and
       selections are not
     - read the return code: a wrapped selection answers 31, a bare one 0,
       and neither is an exception you would see in a log
   * - the same index decides ``cool`` on one engine and ``fan`` on the other
     - the halves declare output values in different orders, and both are
       legal: in ``hvac_mode.hpp`` the rule labels start ``cool`` while
       ``add_categorical`` starts ``fan``
     - compare by label text, never by enumerator value or array position. A
       pack whose halves disagree on order still compiles, still passes
       conformance, and disagrees about what it recommended

Evidence
--------

Three claim ids cover part of this page. ``interface-split-is-declared`` covers
the fact that the rule engine implements the expert-system interface on a
pack's behalf and the Bayesian side does not. ``rule-engine-zero-heap`` covers
the rule engine's allocation behaviour and its determinism.
``f2-bayes-observation-discriminates`` covers the claim that a delivered
Bayesian pack is a conditional model rather than a dimensionless uniform prior
— which is exactly what this page's own example does *not* yet show, because
its model is uniform on purpose.

No claim in the ledger covers the comparison itself: the twenty-cell table is
produced by this page's program, not measured against a reference. This page
does not claim either engine decides correctly for a real appliance, and it
does not claim a rule pack and a Bayesian model over one domain agree on any
case — the eight disagreements are the evidence against that reading.

Figure
------

.. figure:: ../../images/OUT_choose_engine_decision.png
   :alt: the twenty dishwasher cells, coloured by whether the two engines agree
   :width: 900
   :align: center

   Each cell is one call to each engine over the same pair of values;
   ``same`` and ``differs`` are verdicts, not a scale. The ``unknown`` row and
   column agree because both sides fall back to the gentlest programme; the
   ``heavy`` row disagrees because the rule table raises the temperature while
   the untrained model cannot. The name
   ``OUT_choose_engine_decision.png`` follows the convention for every figure
   drawn from a decision table, though its subject is a comparison. **It does
   not show a trained model, a probability or a confidence: the Bayesian column
   is the uniform prior's mode, which cannot leave the first declared value.**

.. literalinclude:: ../../examples/choose_engine.csv
   :language: text
   :caption: docs/sphinx/examples/choose_engine.csv — the twenty rows behind the figure
