One load, step by step
======================

Two engines live in this library and no domain declares both of them in a form
one object can drive. This page follows a single dishwasher load — steel ware,
heavy soil — through seven steps, and the last one measures that gap instead of
papering over it. Every number below is printed by the program on this page.
What it does not answer is whether either answer is right for a real machine, and
it does not answer how to build a model file.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer tracing one decision end to end, before writing either engine
       into an application
     - **Question**
     - what happens, in what order, and which of the two engines can I actually
       reach for this domain?
   * - **Before you start**
     - the ``include/`` tree, the five translation units under ``src/``, a C++17
       compiler and the ETL headers
     - **After this page**
     - you can say which steps are library work the pack answers, which are
       dispatch, and which engine is unreachable and why
   * - **Evidence**
     - ``f2-rule-decidable-from-c``, ``f2-bayes-observation-discriminates``,
       ``interface-split-is-declared``, ``rule-engine-zero-heap``
     - **Out of range**
     - a domain driven by ``rule::RuleEngine`` and ``bayes::infer`` at once; no
       registered domain can do that. See :doc:`choose-engine` for the choice and
       :doc:`../framework/engines` for the split

The task
--------

A load arrives as observations, becomes a case, and leaves as a label. Between
those two ends sit seven things that can each be wrong independently, and the
order matters: the index you pass is only meaningful after the shape, the
feedback is only meaningful after the cell, and the label is only meaningful
against the vocabulary that names it.

Dishwasher is the domain this page uses because its two halves are one header
with one vocabulary — the four programmes are listed in the same order on both
sides, so a label can be compared with a label. It is also the domain that
exposes the honest limit: the rule half is reachable through the C dispatch, and
the Bayesian half is reachable as a model, and neither is reachable through the
engine that would drive both.

You are done when you can name, for each of the seven steps, the header that
performs it and the artefact that would go red if it were wrong.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/examples/dishwasher.hpp``
     - the pair: ``DishwasherRulePack`` with its five enumerators and the seven
       decision-table members, ``DishwasherBayesPack`` with the uniform model
       builder call
   * - ``xpert/api/xpert_api.h``
     - ``xpert_rule_shape`` and ``xpert_rule_decide``: the by-id dispatch over
       ``RulePackList``. This is what the program calls, not
       ``DishwasherRulePack::evaluate``
   * - ``xpert/engine/bayes/infer.hpp``
     - ``infer``: locate the cell, marginalise, gate, mask, take the argmax. A
       free function over a ``Model``, not a class the pack satisfies
   * - ``xpert/engine/bayes/update.hpp``
     - ``apply_feedback``: the only thing that changes what the model answers on
       the next call
   * - ``xpert/pack/conformance.hpp``
     - the decision-table contract, and the fidelity gate in front of it: it runs
       only for a ``Skeleton`` pack
   * - ``xpert/pack/domain_list.hpp``
     - the two registers. Step 7 walks them, and the registration of a Bayesian
       pack is what makes a domain answerable by both engines

A minimal program
-----------------

The first three steps, in order — observation, case, and the rule path through
the shipped dispatch:

.. literalinclude:: ../../examples/walkthrough.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/walkthrough.cxx — steps 1 to 3, ending at the C entry point
   :start-after: // [rule]
   :end-before: // [/rule]

and the seventh, which is the one that decides what this page may say:

.. literalinclude:: ../../examples/walkthrough.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/walkthrough.cxx — step 7, the reachability count
   :start-after: // [coverage]
   :end-before: // [/coverage]

It prints:

.. literalinclude:: ../../examples/walkthrough.expected
   :language: text
   :caption: docs/sphinx/examples/walkthrough.expected — one load, seven steps

Step by step, then. **1 — two fields.** The load is an ``Observation`` with two
names set, ``ware`` and ``soil``. Two is the count of names the program sets, and
it is also the count the pack declares dimensions for; a third field would be
carried and ignored, and a missing one would read as unknown rather than as an
error.

**2 — twenty cases.** ``input_case_count()`` is ``kWareCount * kSoilCount``, five
times four, printed as the product rather than as a literal. Twenty is not a
number anybody typed: it moves when either enumerator gains a value, and the
conformance check compares it against ``input_dim_sizes()`` for exactly that
reason.

**3 — one shape, then one label.** ``xpert_rule_shape`` returns ``XPERT_OK`` and
two dimensions, five and four. The index pair ``{3, 2}`` is case 13 because
dimension 0 varies fastest — the convention the pack's own ``input_case`` uses and
the one ``xpert_rule_decide`` documents. The dispatch then looks the id up in
``RulePackList``, re-projects the indices to a linear index, and calls
``evaluate`` and ``output_label`` itself. The programme is ``intensive70``.

**4 — zero failures.** The conformance check enumerated all twenty cells, found
every declared label reachable, and found every unknown input conservative. It
also reported zero skipped, and that is the interesting half: the check ran at
all only because this pack's fidelity is ``Skeleton``, since a ``Frozen`` pack
returns from the same function before the enumeration and leaves a report whose
``failures`` and ``skipped`` are both empty.

**5 — four categories, one quarter each.** The Bayesian half is a uniform prior:
``alpha = 1.0`` in every cell for all four programmes, normalised to ``0.25`` each.
``infer`` on that cell has no reason to prefer anything, and ``argmax`` breaks the
tie at the lowest index, so the answer before any feedback is ``glass40`` — the
first declared programme, and here also the conservative one.

**6 — one feedback, one cell.** ``apply_feedback`` (``update.hpp:132``) with the
selection ``intensive70`` returns ``XPERT_OK`` and increments ``alpha`` in exactly one of
the twenty cells: the one the observation locates. Re-inferring the same load
answers ``intensive70``; the other nineteen cells still answer ``glass40``,
because a count in one cell says nothing about its neighbours. Zero of the other
nineteen moved, and nineteen of twenty remain on the first declared programme.

**7 — one pack declares a parse, and none of them registers a Bayes half.** The
last step walks ``RulePackList`` and asks, by SFINAE, which packs declare
``parse`` — the first hook ``rule::RuleEngine::decide`` calls. The answer is one:
``washing_machine``. Then it asks whether that domain has a ``<domain>_bayes``
entry in ``BayesPackList`` (``domain_list.hpp:49``). The answer is zero. ``DishwasherRulePack``, meanwhile,
satisfies ``is_rule_pack_v`` — five member type names — and the engine still
cannot drive it.

Where the numbers come from
---------------------------

Two, twenty, four, zero, four, nineteen, zero. Each is a printed consequence of a
declaration rather than a constant: the observed field count is the number of keys
the program set; twenty is ``kWareCount * kSoilCount``; four is the length of the
target's ``support.categories``; zero is ``report.failures.size()`` and
``report.skipped.size()``; the quarters are one divided by that same four; and
nineteen is twenty minus the one cell the update reached.

Step 7's numbers come from two different places, which is the point. One is a
count over ``RulePackList`` — ten types walked, of which some declare ``parse``.
The other is ``find_bayes_manifest`` over ``BayesPackList`` — nine types, none of
them the washing machine. Neither list is written here: add a pack and the
transcript changes.

The four programme names are read from ``model.attributes.at("program").support``,
not from a list kept beside the chart, and not from ``output_labels()``. The two
happen to agree for this domain; ``hvac_mode`` is the one where the orders differ,
and comparing by array position rather than by label text is the bug that costs
you a page load.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - ``rule::RuleEngine<DishwasherRulePack>`` does not compile
     - ``decide`` calls ``RulePack::parse`` first. The nine example rule packs
       declare the decision-table surface and ``evaluate``, but neither ``parse``
       nor ``write_decision``, so the compiler stops at the first missing name
     - this is why the program calls ``xpert_rule_decide``. Read step 7: one
       pack in ten declares ``parse``, and it is the one with no Bayesian half
   * - the Bayesian answer is the same programme in every cell
     - a uniform model gives every cell equal counts and ``argmax`` takes the
       lowest index, so with no evidence the answer cannot be anything but the
       first declared value
     - count the labels before any feedback. Step 5 prints four equal
       probabilities; step 6 is the only place a cell differs, and it differs
       because a count was added there
   * - feedback returns ``XPERT_OK`` and the answer does not move
     - the selection is correct but the observation did not locate a cell: an
       unobserved dimension leaves the update to ``m0_alpha`` and skips ``alpha``
       entirely. A wrapped selection where a bare one is expected is the other
       way to be accepted and change nothing
     - re-infer the same load and compare. If it did not move, print the return
       code and the cell; ``XPERT_ERR_FEEDBACK_RANGE`` names the wrapped case and
       a silent no-op names the other
   * - the same index means different things to the two halves
     - the rule side indexes ``Ware`` enumerators, the Bayesian side indexes the
       vocabulary strings in ``shared.vocabularies``, and nothing in the type
       system ties one order to the other
     - compare the two spellings, as steps 1 and 4 print them. A reordered
       enumerator still compiles, still conforms, and silently answers for the
       wrong material

Evidence
--------

Four claim ids cover part of this page. ``f2-rule-decidable-from-c`` covers step
3: the by-id dispatch reaches every example rule pack from C, and out-of-range
indices are refused rather than clamped. ``f2-bayes-observation-discriminates`` covers
step 6: the exported model has conditioning dimensions, so an observation can
separate two cells and a feedback can change one without changing the others.
``interface-split-is-declared`` covers steps 4 and 7 — the split is a declared
mode with a probe per engine, not a shared implementation.
``rule-engine-zero-heap`` covers the determinism step 3 relies on, at the level a
host measurement supports.

No claim id covers the seven-step sequence, the numbers 2, 20, 4, 0, 4, 19 and 0,
or the reachability count in step 7 — those are printed by this page's own
program and measured against nothing. This page does not claim a dual-engine
walkthrough: no registered domain is drivable by ``rule::RuleEngine`` and
``bayes::infer`` at once, and step 7 is the measurement rather than a caveat. It
does not claim the rule answer and the Bayesian answer agree after feedback — they
agree here because the feedback was taken from the rule answer, which is a
demonstration of the update and not of agreement.

Figure
------

.. figure:: ../../images/OUT_walkthrough_decision.png
   :alt: the twenty dishwasher cells after one feedback, coloured by the programme returned
   :width: 900
   :align: center

   The Bayesian half over all twenty cells after step 6. One cell is
   ``intensive70`` — ``steel + heavy``, the load this page follows — and the other
   nineteen are ``glass40``, because the update incremented one cell's ``alpha``
   and left its neighbours untouched. **It does not show a probability, a
   confidence or a rule table: every cell is an argmax over a distribution whose
   non-zero evidence, if any, sits in exactly one of them.**

.. literalinclude:: ../../examples/walkthrough.csv
   :language: text
   :caption: docs/sphinx/examples/walkthrough.csv — the twenty cells behind the figure
