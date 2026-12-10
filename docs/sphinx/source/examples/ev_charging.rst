EV charging
===========

.. domain-banner:: ev_charging_rule
   :title: Status of this example

A charger is asked to answer two questions with one current: how much charge
the pack already holds, and how long until the next trip. The wrong answer to
either strands the driver or wears the pack.

The reader brings the state of charge and the length of the parking window.
The decision is a plan; the current and the target charge follow from the plan
rather than from the request.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: trickling is not "do nothing much", it is the
only step that can neither strand the driver nor stress the cells.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how an electric-vehicle charging domain is
wired into both engines; it does not establish battery life, range, charging time, or
compatibility with any vehicle or charger.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - State of charge
     - low, medium, high
     - nothing reported the pack's charge
   * - Charging window
     - overnight, short, unavailable
     - the time available before the next trip was not known

``unavailable`` is a fact, not an unknown: it says there is no charging opportunity at
all, and it is answered differently from ``unknown`` on purpose. The Bayesian pack
declares one categorical target, ``plan``, over the four plans the rule engine can return.

Two dimensions, four charge bands by four windows. The header a reader would
open is ``include/xpert/examples/ev_charging.hpp``; the ``Values`` column
below is the ``Soc`` and ``Window`` enumerators verbatim.

Derived facts and conditions
----------------------------

No derived facts. The target charge is a constant of the domain — the daily ceiling —
rather than a function of the inputs, so the plan is the only thing the decision produces.

Decision cascade (rule engine)
------------------------------

Four charge values by four window values is 16 cases, and the conformance suite asserts
the declared product equals the declared case count. ``unavailable`` defers, and so does a
high state of charge: both mean there is nothing worth doing. A short window on a low or
medium pack is the only path to fast charging, because that is the only case where the
time saved is worth the extra current. Everything else is a standard charge overnight.

Either unknown value returns ``trickle``. The conservative choice here is not "do nothing":
deferring could strand the driver, and fast charging could wear the pack. Trickling is the
only step that can neither strand nor stress, which is why it is the fallback rather than
the mildest label in a ranking.

Sixteen cases. The program walks ``input_case()`` from 0 to 15, counts the
plans and names cases 0 and 15; the enumeration is what writes
``ev_charging.csv``. Dimension 0 varies fastest, so case ``i`` is column
``i % 4``, row ``i / 4``. Note that ``unavailable`` is a fourth window value
and not another spelling of ``unknown``: one says there is no opportunity, the
other says nobody looked.

.. literalinclude:: ../../examples/ev_charging.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/ev_charging.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_ev_charging_decision.png
   :alt: the sixteen charging cases, coloured by the plan the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Seven of the sixteen return
   ``trickle``, and they form the last window row plus the last charge column
   — which is what a fallback looks like when the fallback is also a real plan
   somebody might want. **It does not show a current, a target charge or a
   probability; the grid is the decision table, not a risk map.**

.. literalinclude:: ../../examples/ev_charging.csv
   :language: text
   :caption: examples/ev_charging.csv — the sixteen rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``Ev_chargingBayesPack`` declares two conditioning dimensions — state of
charge and window — and one categorical target, so the model holds sixteen
cells rather than one. The prior is uniform because no data was used: every
cell starts at ``1.0`` and ``argmax`` therefore returns index 0. The schema
lists ``trickle`` first and declares ``support.conservative_index: 0`` beside
that order, so the fallback is the conservative value rather than whichever
value happened to be written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: ev_charging_bayes

``make_uniform_model()`` builds the model in memory; the ``/tmp`` export the
old listing wrote is gone, and with it the case where the file name and the
pack name disagreed.

.. literalinclude:: ../../examples/ev_charging.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/ev_charging.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a plan, a target state of charge and a certainty. The
Bayesian engine returns the plan as JSON, with ``values`` for the argmax and
``dists`` for the four-way distribution. No per-field ``origin`` is returned;
unknown input is reported as ``Fallback`` certainty, and the figure's colour
carries no probability.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 80 % daily ceiling
     - Engineering
     - the upper edge of the band the sources recommend keeping to on ordinary
       days
   * - fast charging only under a short window
     - Engineering
     - follows the cited finding that charging slows near full to protect the
       pack
   * - unknown input returns trickle
     - Safety
     - never learnable: a preference cannot turn a missing reading into a fast
       charge

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``ChargeOut``:
       ``trickle``, an 80 % target, ``Fallback`` (``ev_charging.hpp:114``).
       Cases 12 to 15 are that answer.
   * - Conflicting input
     - a high state of charge says there is nothing to do, a short window says
       charge hard. The ``Soc::High`` test precedes the ``Window::Short`` test,
       so case ``2,1`` is ``defer``: the pack's state wins over the hurry.
   * - Out-of-range input
     - ``input_case(16)`` wraps to case 0 and answers ``standard``;
       ``xpert_rule_decide`` refuses the index with ``XPERT_ERR_RANGE``.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (state of charge x departure window) with a uniform prior,
so ``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. Nothing here is calibrated: the prior is
uniform and no training data was used, so what learning shows is that the loop
is wired, not that a charging preference is worth following.

``trickle``, ``standard``, ``fast`` and ``defer`` start at ``0.2500``. A
feedback selecting ``fast`` for a medium pack in a short window lifts that
cell to ``0.4000`` and leaves the rest at ``0.2000``. With no observation the
four are ``0.2500`` again. The frozen line is what stops the learning from
being a hazard: a driver whose charge level could not be read still gets
``trickle`` however often this household has chosen ``fast``.

.. literalinclude:: ../../examples/ev_charging.expected
   :language: text
   :caption: examples/ev_charging.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``medium`` and ``short``. The rule
engine reads that cell of the decision table and returns ``fast`` — case 5 of
``ev_charging.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``medium``/``short``
     - ``fast``
     - a short window on a low or medium pack is one of the two paths to fast charging
   * - Bayesian, prior
     - ``trickle``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``fast``
     - the feedback named ``fast``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``trickle``
     - the frozen fallback, unchanged by that feedback

``medium`` in a ``short`` window is one of the two cells the cascade
fast-charges (``low`` in the same window is the other), and a uniform prior has
no reason to prefer either. The feedback lifts ``fast`` to
``0.4000`` and the two agree — again because the selection was the rule's
answer. The fourth line is ``trickle``, not ``defer``: the fallback is the only
step that neither strands the driver nor stresses the pack, and learning does
not move it.

Provenance and assumptions
--------------------------

The three charging levels, the "charging slows near full" finding and the
20–80 % daily band come from a US Department of Transportation page and a
consumer charging guide, both linked in the manifest with an access date. The
three charge bands, the three windows, the 80 % ceiling and the choice of
trickle as the fallback are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish battery life, range, charging time, or
compliance with IEC 61851-1 or ISO 15118-1. No certification, no
battery-degradation claim, and no measured accuracy may be stated for it.
