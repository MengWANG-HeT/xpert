Irrigation
==========

.. domain-banner:: irrigation_rule
   :title: Status of this example

An irrigation controller decides one thing — whether to open a valve, and for
how long — from two readings that disagree more often than they agree: how dry
the soil is, and whether it is about to rain.

The reader brings a probe reading and a forecast. The decision is a plan:
skip, ten minutes, or twenty-five.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: skip. Water that has been applied cannot be
taken back, so the fallback is the one that spends nothing.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a soil-moisture irrigation domain is wired
into both engines; it does not establish crop health, water savings, or compliance with any
local watering restriction for a real controller.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Soil moisture
     - dry, adequate, wet
     - no probe reading was available
   * - Weather
     - clear, cloudy, rain
     - no forecast or rain sensor was available

The Bayesian pack declares one categorical target, ``plan``, over the three plans the rule
engine can return.

Two dimensions, four soil states by four weather states. The header a reader
would open is ``include/xpert/examples/irrigation.hpp``; the ``Values`` column
below is the ``Soil`` and ``Weather`` enumerators verbatim, and the same list
becomes the figure's axis labels.

Derived facts and conditions
----------------------------

No derived facts. The duration is a function of the plan, so the plan is the only thing the
decision produces; the page shows the minutes as well because a reader needs them.

Decision cascade (rule engine)
------------------------------

Four soil values by four weather values is 16 cases, and the conformance suite asserts the
declared product equals the declared case count. ``adequate``, ``wet`` and ``rain`` all
return ``skip``: the soil does not need water, or the sky is about to supply it. A dry soil
gets 25 minutes when the weather is clear and 10 minutes when it is merely cloudy.

Either unknown value returns ``skip``. Water applied is water that cannot be taken back,
while a missed cycle can be run tomorrow, so the conservative choice is not to irrigate.

Sixteen cases. The program walks ``input_case()`` from 0 to 15, counts the
plans and names cases 0 and 15; that enumeration writes ``irrigation.csv``.
Dimension 0 varies fastest, so case ``i`` is column ``i % 4`` and row
``i / 4``.

.. literalinclude:: ../../examples/irrigation.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/irrigation.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_irrigation_decision.png
   :alt: the sixteen irrigation cases, coloured by the plan the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Fourteen of the sixteen return
   ``skip``, and they form a contiguous block rather than a border, which is
   the honest picture of a rule that needs two specific conditions before it
   waters at all. **It does not show soil moisture, a water saving or a
   probability** — one ``skip`` cell and another are the same instruction.

.. literalinclude:: ../../examples/irrigation.csv
   :language: text
   :caption: examples/irrigation.csv — the sixteen rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``IrrigationBayesPack`` declares two conditioning dimensions — soil and
weather — and one categorical target, so the model holds sixteen cells rather
than one. The prior is uniform because no data was used: every cell starts at
``1.0`` and ``argmax`` therefore returns index 0. The schema lists ``skip``
first and declares ``support.conservative_index: 0`` beside that order, so the
fallback is the conservative value rather than whichever value happened to be
written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: irrigation_bayes

``make_uniform_model()`` returns that model by value, so the transcript below
runs against the pack and not against a copy of it on disk.

.. literalinclude:: ../../examples/irrigation.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/irrigation.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a plan, a duration in minutes and a certainty. The
Bayesian engine returns the plan as JSON, with ``values`` for the argmax and
``dists`` for the three-way distribution. No per-field ``origin`` is returned;
unknown input is reported as ``Fallback`` certainty, which in this domain
happens to be the same label as the answer.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - skip when the soil is adequate or wet, or when it rains
     - Safety
     - never learnable: a preference cannot be allowed to water soil that is
       already wet
   * - 10 / 25 minutes
     - Engineering
     - example durations, not the output of a crop or evapotranspiration model
   * - skip as the unknown fallback
     - Safety
     - never learnable: a preference cannot turn a missing probe reading into
       watering

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default
       ``IrrigationOut``: ``skip``, ``Fallback`` (``irrigation.hpp:111``). Cases
       12 to 15 are that answer.
   * - Conflicting input
     - dry soil wants water while rain says it is coming. The ``Rain || Wet ||
       Adequate`` test runs before the dry branch, so case ``0,2`` is ``skip``:
       the sky wins over the probe.
   * - Out-of-range input
     - ``input_case(16)`` wraps to case 0 and answers ``long`` — the one place
       in this domain where wrapping is not conservative, and the reason
       ``xpert_rule_decide`` refuses the index with ``XPERT_ERR_RANGE``
       instead.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (soil band x weather) with a uniform prior, so ``adapt()``
does move the cell the last observation picked while the empty-cell fallback
stays frozen -- an unreadable soil probe keeps getting the conservative
schedule rather than the one the season has been nudging towards.

``skip``, ``medium`` and ``long`` start at ``0.3333``. A feedback selecting
``long`` for dry soil under a clear sky lifts that cell to ``0.5000`` and
leaves the other two at ``0.2500``. With no observation the three are
``0.3333`` again. Here the frozen line is a safety property rather than a
nicety: a probe that fails on the day it rains must not carry yesterday's
learned enthusiasm for watering.

.. literalinclude:: ../../examples/irrigation.expected
   :language: text
   :caption: examples/irrigation.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``dry`` and ``clear``. The rule
engine reads that cell of the decision table and returns ``long`` — case 0 of
``irrigation.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``dry``/``clear``
     - ``long``
     - dry soil under a clear sky is the one combination that earns 25 minutes
   * - Bayesian, prior
     - ``skip``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``long``
     - the feedback named ``long``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``skip``
     - the frozen fallback, unchanged by that feedback

The cascade waters at case 0; a uniform prior has no reason to prefer
``long``. The third line matches because ``long`` is what the feedback selected,
not because two models converged. The fourth is the domain's point: ``skip``
survives the learning, so a probe that fails on a wet day keeps the
conservative schedule.

Provenance and assumptions
--------------------------

The "cancel a scheduled cycle when the moisture threshold is met" behaviour
and the "skip or postpone when the soil is wet enough" capability come from
two public government sources, linked in the manifest with an access date. The
two durations and the moisture bands are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish crop yield, plant health, water savings, or
compliance with any watering restriction. No certification, no
water-conservation claim, and no measured accuracy may be stated for it.
