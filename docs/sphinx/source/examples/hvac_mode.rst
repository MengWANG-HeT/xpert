Air conditioner
===============

.. domain-banner:: hvac_mode_rule
   :title: Status of this example

An occupant asks an air conditioner for a mode, not a temperature. The machine
therefore has to decide whether the request is still worth honouring for the
room it is actually standing in.

The reader brings the requested mode and a comfort band rather than a
thermometer reading. The decision is the mode that runs, plus a fan speed and,
for cooling and heating, a setpoint. The ``has_setpoint`` flag exists because
zero is a legal temperature and "no setpoint" cannot be encoded as a number.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: the fallback is fan with no setpoint at all,
the one answer that cannot drive the room somewhere nobody asked for.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how an air-conditioner mode domain is wired
into both engines; it does not establish comfort, energy performance, or compliance
with any appliance standard for a real unit.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Mode
     - cool, heat, dry, fan
     - the requested mode was not received or not recognised
   * - Room temperature
     - hot, comfortable, cold
     - nothing measured the room

Room temperature is relative comfort, not an absolute scale: the example reads a band,
not a thermometer. The Bayesian pack declares one categorical target, ``mode``, over the
four modes the rule engine can return.

Two dimensions, five modes by four bands. The header a reader would open is
``include/xpert/examples/hvac_mode.hpp``. Two things in this domain are called
``mode``: the condition dimension has five values — ``cool``, ``heat``,
``dry``, ``fan``, ``unknown`` — and the target attribute has four in a
different order — ``fan``, ``cool``, ``heat``, ``dry``. It works, because
observations are keyed by field name and distributions by attribute id, but a
reader who assumes one list serves both will misread every number on this
page.

Derived facts and conditions
----------------------------

No derived facts. The setpoint is a function of mode and band, so the mode is the only
thing the decision produces; the page shows the number as well because a reader needs it.

Decision cascade (rule engine)
------------------------------

Five mode values by four bands is 20 cases, and the conformance suite asserts the declared
product equals the declared case count. ``cool`` on a cold room, ``heat`` on a hot room,
and ``dry`` on a cold room all degrade to ``fan``, because continuing would push the room
past what was asked for. Otherwise the cascade picks a setpoint inside the cited range:
24 °C for cooling a hot room, 26 °C for cooling a comfortable one, 20 °C for heating.

Either unknown value returns ``fan`` at low speed with **no setpoint at all**. That is the
conservative choice for this domain: with no setpoint there is no control error and no
way to drive the room to a temperature nobody requested.

Twenty cases. The program walks ``input_case()`` from 0 to 19, counts the
modes and names cases 0 and 19; the enumeration writes ``hvac_mode.csv``.
Dimension 0 varies fastest, so case ``i`` is column ``i % 5`` and row
``i / 5``.

.. literalinclude:: ../../examples/hvac_mode.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/hvac_mode.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_hvac_mode_decision.png
   :alt: the twenty HVAC cases, coloured by the mode the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Fourteen of the twenty return
   ``fan``: the whole row where the room was not measured, the whole ``fan``
   request column, the whole ``unknown`` request column, and the three
   requests that would push the room past its band — ``cool`` in a cold room,
   ``heat`` in a hot one, ``dry`` in a cold one. **It does not show a
   setpoint, a fan speed or a confidence** — the colour is the mode, and one
   ``fan`` cell can differ from another in everything except the mode.

.. literalinclude:: ../../examples/hvac_mode.csv
   :language: text
   :caption: examples/hvac_mode.csv — the twenty rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``Hvac_modeBayesPack`` declares two conditioning dimensions — mode and
room-temperature band — and one categorical target, so the model holds twenty
cells rather than one. The prior is uniform because no data was used: every
cell starts at ``1.0`` and ``argmax`` therefore returns index 0. The schema
lists ``fan`` first and declares ``support.conservative_index: 0`` beside that
order, so the fallback is the conservative value rather than whichever value
happened to be written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: hvac_mode_bayes

The target order puts ``fan`` first, so a uniform prior's argmax agrees with
the rule engine's fallback without anything having to reorder a list.
``make_uniform_model()`` returns that model in memory.

.. literalinclude:: ../../examples/hvac_mode.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/hvac_mode.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a mode, a fan speed, a setpoint with its
``has_setpoint`` flag, and a certainty. The Bayesian engine returns the mode
as JSON, keyed by the attribute id ``mode`` — not by the condition dimension
of the same name — with ``values`` for the argmax and ``dists`` for the
four-way distribution. Unknown input is reported as ``Fallback`` certainty.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 24–26 °C cooling, 20 °C heating
     - Engineering
     - the interval the sources recommend; example constants, not a calibration
   * - unknown input returns fan with no setpoint
     - Safety
     - never learnable: a preference cannot turn a missing measurement into a
       setpoint
   * - degrade to fan rather than over-condition
     - Safety
     - never learnable: a preference cannot be allowed to overrule it

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``HvacOut``:
       ``fan``, low speed, ``has_setpoint`` false, ``Fallback``
       (``hvac_mode.hpp:115`` and the struct at ``:79``). Cases 15 to 19 are
       that answer.
   * - Conflicting input
     - ``cool`` on a room that is already cold. The cool branch sees
       ``RoomTemp::Cold`` and degrades, so case ``0,2`` is ``fan``: the
       measurement wins over the request.
   * - Out-of-range input
     - ``input_case(20)`` wraps to case 0 and answers ``cool``;
       ``xpert_rule_decide`` returns ``XPERT_ERR_RANGE`` instead of wrapping.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (mode x room temperature) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. Nothing here is calibrated: the prior is
uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.

``fan``, ``cool``, ``heat`` and ``dry`` start at ``0.2500`` apiece, in the
pack's order and not the condition list's. A feedback selecting ``cool`` for a
cooling request in a hot room lifts that cell to ``0.4000`` and leaves the
other three at ``0.2000``. With no observation they are ``0.2500`` again, and
the argmax is ``fan``: the model has learned what this occupant asks for and
still answers fan for a room it cannot read.

.. literalinclude:: ../../examples/hvac_mode.expected
   :language: text
   :caption: examples/hvac_mode.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``cool`` and ``hot``. The rule
engine reads that cell of the decision table and returns ``cool`` — case 0 of
``hvac_mode.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``cool``/``hot``
     - ``cool``
     - the cool branch holds a 24 °C setpoint for a hot room
   * - Bayesian, prior
     - ``fan``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``cool``
     - the feedback named ``cool``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``fan``
     - the frozen fallback, unchanged by that feedback

The prior picks ``fan`` — also the answer for a room nobody measured — while
the cascade reads the request and the band and commits to cooling. The third
line matches only because that was the selection fed in. The target order
differs from the condition list here (``fan`` first, ``cool`` second), which is
why a uniform prior looks cautious even when the request is not.

Provenance and assumptions
--------------------------

The mode semantics and both temperature intervals come from two public
installer and retailer guides, linked in the manifest with an access date. The
fan-speed steps, the dry setpoint, and the degradation rules are assumptions
and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish comfort, energy savings, equipment lifetime,
or compliance with IEC 60335-2-40. No certification, no efficiency claim, and
no measured accuracy may be stated for it.
