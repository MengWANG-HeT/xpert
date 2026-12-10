Applying feedback
=================

One call to ``apply_feedback`` increments counts. Which counts is the whole
subject: the same call writes two different arrays depending on a flag inside
the model, writes neither of them when the input cannot be placed, and can
return an error after having already written one. This page answers what a
single feedback changes and what it refuses. It does not answer how to pick a
prior strength for your domain, and it does not claim that feedback makes a
model correct.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer wiring the "that was wrong, it should be this" button behind
       a recommendation
     - **Question**
     - what does one feedback change, and what does it silently not change?
   * - **Before you start**
     - a loaded model, a C++17 compiler and the ETL headers
     - **After this page**
     - you can say which array moves on the next call, and which stays frozen
   * - **Evidence**
     - ``f2-bayes-frozen-fallback``, ``dishwasher_bayes-uniform-prior-fallback``
     - **Out of range**
     - calibrating a model or choosing a prior for a real appliance; see
       :doc:`../reference/bayes` for the entry points only

The task
--------

The loop is: recommend, someone disagrees, record what they chose instead. The
record has to survive the next request or the model is not adaptive, and it has
to be one integer wide per count or it will not fit where the library runs.

A feedback is a request to move evidence, not a request to be right. The call
walks a fixed path and each step can end it:

.. list-table:: One call, five decisions
   :header-rows: 1
   :widths: 26 30 44

   * - Step
     - What decides
     - What happens to the model
   * - validate the observation
     - ``validate_request`` against the model's own schema
     - nothing is written; a required dimension that is absent or out of
       vocabulary returns ``XPERT_ERR_FEEDBACK_RANGE`` (``update.hpp:133``)
   * - check the selections for contradiction
     - ``structural_conflicts``, which knows five washing-machine field names
     - nothing is written; a contradiction returns
       ``XPERT_ERR_FEEDBACK_INCONSISTENT`` (``update.hpp:139``)
   * - skip a gated sentinel
     - the attribute's ``gate.else_value``
     - that selection is dropped before any counting (``update.hpp:155``)
   * - map the value to a bin
     - ``support_index`` over the attribute's own support
     - outside the support returns ``XPERT_ERR_FEEDBACK_RANGE``
       (``update.hpp:160``)
   * - increment
     - ``m0_frozen``, then whether the cell can be located
     - ``m0_alpha[bin] += 1`` unless frozen (``update.hpp:170``);
       ``alpha[cell, bin] += 1`` only if every observed dimension was found
       (``update.hpp:216``)

Nothing else changes. There is no version counter, no timestamp, no record of
what was fed, and no way to undo a call. The model in memory is the only
evidence that a feedback ever happened, and it is a row of floats.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 36 64

   * - Header
     - What it is responsible for
   * - ``xpert/engine/bayes/update.hpp``
     - ``BayesFeedback``, ``apply_feedback``, and the two helpers that decide
       whether a selection reaches a count at all
   * - ``xpert/engine/bayes/prior.hpp``
     - ``inject_direct_prior``, the only place ``prior_strength`` appears
   * - ``xpert/engine/bayes/infer.hpp``
     - ``infer``, so each state can be shown answering rather than only counted
   * - ``xpert/examples/dishwasher.hpp``
     - ``DishwasherBayesPack::make_uniform_model()``, a delivered model to
       update, so the page is not also a lesson in building one

A minimal program
-----------------

The model is the delivered dishwasher pack, and the cell is ceramic ware on
light soil — one of twenty. Four scenarios run over that one cell because the
same call means four different things depending on how the attribute was
declared.

.. literalinclude:: ../../examples/apply_feedback.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/apply_feedback.cxx — four scenarios over one cell
   :start-after: // [scenarios]
   :end-before: // [/scenarios]

It prints:

.. literalinclude:: ../../examples/apply_feedback.expected
   :language: text
   :caption: docs/sphinx/examples/apply_feedback.expected — the row, and the answer, after each call

Scenario A is the whole update in one line: ``[1 1 1 1]`` becomes
``[1 2 1 1]`` and the answer moves from ``glass40`` to ``eco50``. Scenario B
shows what an expert prior costs. Scenario C is the one worth stopping on: five
feedback calls, six prints of ``glass40``, and a row that never moved.
Scenario D is C with one boolean changed.

Where the numbers come from
---------------------------

The base is one float per label (``uniform_model.hpp:179``), so a cell with no
evidence holds ``[1 1 1 1]`` and each call adds exactly ``1.0`` to one
position (``update.hpp:216``). That is why one call is one count: there is no
weight, no learning rate and no decay anywhere in the path.

``prior_strength`` is not part of the update. It belongs to
``inject_direct_prior`` (``prior.hpp:26``), which writes one cell's row as
``base_prior`` everywhere plus ``prior_strength`` on the preferred label
(``prior.hpp:30``). With the base at 1 and a strength of 4, the row is
``[1 5 1 1]``, which sums to 8 — the arithmetic of four imaginary observations,
not a different mechanism. The rival label needs six counts to overtake five,
so it takes five calls, and the fifth is the one that matters:

- at four calls the row is ``[1 5 1 5]``, a tie, and a tie goes to the lower
  index (``infer.hpp:156``), which is why ``eco50`` still answers;
- at five calls it is ``[1 5 1 6]`` and ``intensive70`` wins.

Scenario C is frozen because ``UniformModelBuilder`` sets ``m0_frozen`` on
every attribute it emits (``uniform_model.hpp:171``). The flag is not a
property of the role or the label; it is a boolean in the header, defaulting to
false when absent (``model.hpp:67``), and D shows that clearing it makes an
unreadable input learnable in one call. That is the mechanism the threshold
page calls "Safety does not learn", and it is worth being precise: the flag is
not derived from a safety class and nothing prevents a writer from clearing it.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 38 36

   * - Symptom
     - Cause
     - Check
   * - a call returns 31 and the posterior has already changed
     - the loop edits the model as it iterates and there is no rollback, so an
       error on a later attribute leaves the earlier increments in place
       (``update.hpp:160``, ``update.hpp:216``)
     - snapshot the rows before the call. The program adds an attribute that
       sorts after ``program``, and prints the row before and after a refusal
   * - feedback on an input you could not read changes nothing, and reports 0
     - the increment is guarded twice: ``m0_frozen`` skips the fallback row
       (``update.hpp:167``), and a missing observation skips the cell
       (``update.hpp:188``)
     - print both arrays. Both unchanged means the freeze is on *and* the cell
       was never located; the program prints both cases side by side
   * - a selection equal to the gate's ``else_value`` is dropped without a word
     - the sentinel branch continues before counting (``update.hpp:155``), so
       the record is accepted and nothing moves
     - compare counts, not the return code. A return of 0 is not a promise that
       anything was incremented
   * - a rival overtakes one call earlier or later than you predicted
     - the tie-break is strict greater-than (``infer.hpp:156``), so a row at
       equal counts keeps the lower index, and the number of calls depends on
       where the rival's index sits relative to the leader's
     - predict with the tie-break in mind, or pick a rival with a higher index
       as this page does

Evidence
--------

Two claim ids cover part of this page. ``f2-bayes-frozen-fallback`` is exactly
scenario C: in a delivered pack the observed cell learns while the
missing-observation fallback does not. ``dishwasher_bayes-uniform-prior-fallback``
covers the starting state that makes A readable — the uniform prior answers its
first declared category.

No claim in the ledger covers the update itself: there is no id for "one call
is one count", none for "a call is not transactional", and none for the
conflict check being written against one domain. This page does not claim that
feedback makes a model correct or calibrated, and it does not claim that a
refusal left the model untouched — the program prints a case where it did not.

Figure
------

.. figure:: ../../images/OUT_apply_feedback_decision.png
   :alt: three learning lanes over six feedback counts, coloured by the answer each returns
   :width: 900
   :align: center

   Columns are the number of calls and rows are the three scenarios that
   differ; ``no-prior`` sits at the bottom because that is index 0. The bottom
   row moves on the first call, the middle one on the fifth, the top one never —
   the same call, three different costs. **It does not
   show that the model becomes right: the labels are the model's own answers
   after counting, the counts come from a uniform prior, and nothing here was
   compared against a real dishwasher.**

.. literalinclude:: ../../examples/apply_feedback.csv
   :language: text
   :caption: docs/sphinx/examples/apply_feedback.csv — the eighteen rows behind the figure
