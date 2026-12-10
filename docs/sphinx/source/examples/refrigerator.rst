Refrigerator
============

.. domain-banner:: refrigerator_rule
   :title: Status of this example

A refrigerator is one setpoint serving foods with incompatible wants. Raw meat
wants cold, produce freezes, and the room the cabinet stands in keeps changing
which of the two wins.

The reader brings what is in the drawer and how warm the kitchen is. The
decision is one of three cooling steps and the setpoint that goes with it.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: the coldest step, which protects the food that
spoils rather than the food that freezes.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a refrigerator domain is wired into
both engines; it does not establish food safety for any real appliance.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Food
     - raw_meat, ready_to_eat, produce, dairy
     - the contents were not identified
   * - Ambient
     - hot, normal, cold
     - the room temperature was not read

The Bayesian pack declares one categorical target, ``level``, over the three
cooling steps the rule engine can return.

Two dimensions, five food types by four ambient bands. The header a reader
would open is ``include/xpert/examples/refrigerator.hpp``; the ``Values``
column below is the ``Food`` and ``Ambient`` enumerators verbatim —
``raw_meat`` and ``ready_to_eat`` are identifiers, not prose, because the same
strings become the figure's axis labels.

Derived facts and conditions
----------------------------

No derived facts. The setpoint is a function of the level, so the level is the
only thing the decision produces; the page shows both because a reader needs the
number, not the label.

Decision cascade (rule engine)
------------------------------

Five food values by four ambient values is 20 cases, and the conformance suite
asserts the declared product equals the declared case count. Raw meat always
takes the coldest step. Ready-to-eat food and dairy take the middle step, one
colder when the room is hot. Produce takes the warmest step unless the room is
hot, which keeps it from freezing. Either unknown value returns the coldest step.

Twenty cases. The program walks ``input_case()`` from 0 to 19, counts the
levels and names cases 0 and 19; the enumeration writes ``refrigerator.csv``.
Dimension 0 varies fastest, so case ``i`` is column ``i % 5`` and row
``i / 5``.

.. literalinclude:: ../../examples/refrigerator.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/refrigerator.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_refrigerator_decision.png
   :alt: the twenty refrigerator cases, coloured by the cooling step the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Thirteen of the twenty return
   ``coldest``: the whole raw-meat column, the whole ``unknown`` food column,
   the row where the ambient was not read, and the two cells where
   ready-to-eat food or dairy meets a hot kitchen. **It does not show a
   temperature in degrees, a shelf life or a confidence** — the colours are
   steps, and two ``coldest`` cells are the same step rather than the same
   measurement.

.. literalinclude:: ../../examples/refrigerator.csv
   :language: text
   :caption: examples/refrigerator.csv — the twenty rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``RefrigeratorBayesPack`` declares two conditioning dimensions — food and
ambient band — and one categorical target, so the model holds twenty cells
rather than one. The prior is uniform because no data was used: every cell
starts at ``1.0`` and ``argmax`` therefore returns index 0. The schema lists
``coldest`` first and declares ``support.conservative_index: 0`` beside that
order, so the fallback is the conservative value rather than whichever value
happened to be written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: refrigerator_bayes

``make_uniform_model()`` returns that model in memory; the three levels and
their order come from the pack, not from a serialised copy of it.

.. literalinclude:: ../../examples/refrigerator.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/refrigerator.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a cooling level, a setpoint in degrees Celsius and a
certainty. The Bayesian engine returns the level as JSON, with ``values`` for
the argmax and ``dists`` for the three-way distribution. No per-field
``origin`` is returned; unknown input is reported as ``Fallback`` certainty.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 4 °C
     - Safety
     - the cold-chain ceiling published by USDA/FDA; every step is at or below
       it
   * - 2 / 3 / 4 °C
     - Engineering
     - example setpoints, not a calibration of any appliance
   * - coldest step as the unknown fallback
     - Safety
     - never learnable: a preference cannot warm the fallback

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``CoolOut``:
       ``coldest``, a 2 °C setpoint, ``Fallback`` (``refrigerator.hpp:104`` and
       the struct at ``:74``). Cases 15 to 19 are that answer.
   * - Conflicting input
     - produce must not freeze while a hot kitchen argues for colder. The
       ``Produce`` branch steps one level colder and no further, so case
       ``2,0`` is ``cold`` and never ``coldest``: the food's own limit wins
       over the ambient.
   * - Out-of-range input
     - ``input_case(20)`` wraps to case 0 and answers ``coldest``;
       ``xpert_rule_decide`` returns ``XPERT_ERR_RANGE``.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (food band x ambient band) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. Nothing here is calibrated: the prior is
uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.

``coldest``, ``cold`` and ``normal`` start at ``0.3333``. A feedback selecting
``coldest`` for raw meat in a hot kitchen lifts that cell to ``0.5000`` and
leaves the other two at ``0.2500``. Here the argmax was already ``coldest``,
so the learning appears as a sharper distribution rather than a different
answer — a reminder that a moved probability and a changed decision are two
different observations. With no observation the three are ``0.3333`` again.

.. literalinclude:: ../../examples/refrigerator.expected
   :language: text
   :caption: examples/refrigerator.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``raw_meat`` and ``hot``. The rule
engine reads that cell of the decision table and returns ``coldest`` — case 0
of ``refrigerator.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``raw_meat``/``hot``
     - ``coldest``
     - the raw-meat branch takes the coldest step before the ambient is read
   * - Bayesian, prior
     - ``coldest``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``coldest``
     - the feedback named ``coldest``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``coldest``
     - the frozen fallback, unchanged by that feedback

All four lines agree, and that is the least informative thing on the page:
the prior's argmax is index 0 by construction, and this domain's conservative
answer happens to be index 0 too, so the agreement is a property of the label
order. What the numbers do show is the shape of learning — ``0.3333`` becomes
``0.5000`` without changing a decision. A moved probability and a changed
answer are two different observations.

Provenance and assumptions
--------------------------

The 4 °C ceiling is from a published government food-storage chart, linked in
the manifest. The three setpoints are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish food safety, shelf life, energy performance,
or compliance with a safety standard. No certification, no food-safety claim,
and no measured accuracy may be stated for it.
