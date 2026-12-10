Maintenance decision
====================

.. domain-banner:: maintenance_rule
   :title: Status of this example

Condition-based maintenance exists because two identical readings can demand
different responses: the reading says how sick the machine is, and the
machine's role says what being sick costs.

The reader brings a monitoring result and the consequence of that machine
stopping. The decision is one of three actions: immediate, scheduled, or
monitor.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: not the gentlest action but the most expensive
one, because an unread machine is an unknown risk rather than a small one.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a condition-based maintenance decision is
wired into both engines; it does not establish equipment reliability, availability, or
compliance with any inspection regime.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Condition
     - critical, degraded, nominal
     - no condition monitoring result was available
   * - Criticality
     - line_stopping, supporting, non_essential
     - the consequence of this machine failing was not classified

Criticality is a property of the machine, not of the reading: the same reading on two
identical fans can call for different action, which is the point of the domain. The
Bayesian pack declares one categorical target, ``action``, over the three actions the rule
engine can return.

Two dimensions, four conditions by four criticalities. The header a reader
would open is ``include/xpert/examples/maintenance.hpp``; the ``Values``
column below is the ``Condition`` and ``Criticality`` enumerators verbatim —
``line_stopping`` and ``non_essential`` are identifiers, not prose, because
the same strings become the figure's axis labels.

Derived facts and conditions
----------------------------

No derived facts. The action is a function of condition and criticality, so it is the only
thing the decision produces.

Decision cascade (rule engine)
------------------------------

Four condition values by four criticality values is 16 cases, and the conformance suite
asserts the declared product equals the declared case count. A nominal machine is only
monitored whatever it supports. A critical machine is attended immediately unless it is
non-essential, where the work is scheduled instead. A degraded machine is scheduled unless
it is non-essential, where monitoring continues.

The sweep test asserts the property the citation makes: for a fixed condition, a
line-stopping machine never gets a weaker action than a non-essential one. That is the
reliability-centred idea that maintenance is chosen by the consequence of failure, not by
the reading alone.

Either unknown value returns ``immediate``. The conservative choice is to send someone now:
an unnecessary visit can be absorbed, while a machine that should have stopped and did not
cannot.

Sixteen cases. The program walks ``input_case()`` from 0 to 15, counts the
actions and names cases 0 and 15; the enumeration writes ``maintenance.csv``.
Dimension 0 varies fastest, so case ``i`` is column ``i % 4`` and row
``i / 4``.

.. literalinclude:: ../../examples/maintenance.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/maintenance.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_maintenance_decision.png
   :alt: the sixteen maintenance cases, coloured by the action the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Nine of the sixteen return
   ``immediate``: the seven cells where one of the two fields is ``unknown``,
   plus the two where a critical machine is line-stopping or supporting. **It
   does not show a cost, a downtime or a confidence** — the colour is an
   action, and two ``immediate`` cells are the same instruction for different
   reasons.

.. literalinclude:: ../../examples/maintenance.csv
   :language: text
   :caption: examples/maintenance.csv — the sixteen rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``MaintenanceBayesPack`` declares two conditioning dimensions — condition and
criticality — and one categorical target, so the model holds sixteen cells
rather than one. The prior is uniform because no data was used: every cell
starts at ``1.0`` and ``argmax`` therefore returns index 0. The schema lists
``immediate`` first and declares ``support.conservative_index: 0`` beside that
order, so the fallback is the conservative value rather than whichever value
happened to be written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: maintenance_bayes

``make_uniform_model()`` returns that model in memory, so the transcript below
runs against the pack itself rather than against a file.

.. literalinclude:: ../../examples/maintenance.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/maintenance.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns an action and a certainty. The Bayesian engine returns
the action as JSON, with ``values`` for the argmax and ``dists`` for the
three-way distribution. No per-field ``origin`` is returned; unknown input is
reported as ``Fallback`` certainty, and in this domain that label accompanies
the expensive answer rather than a cautious one.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - a critical reading on a line-stopping machine
     - Safety
     - never learnable: no preference may keep a failing essential machine
       running
   * - three condition bands
     - Engineering
     - example bands, not a vibration or thermography threshold from any
       standard
   * - unknown input returns immediate
     - Safety
     - never learnable: a preference cannot turn a missing reading into "carry
       on"

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default
       ``MaintenanceOut``: ``immediate``, ``Fallback``
       (``maintenance.hpp:109``). Cases 3, 7 and 11 to 15 are that answer.
   * - Conflicting input
     - a nominal machine whose failure would stop a line. The
       ``Condition::Nominal`` return happens before criticality is read at all,
       so case ``2,0`` is ``monitor``: the reading wins over the consequence,
       and that ordering is the one thing on this page most likely to surprise
       a reader.
   * - Out-of-range input
     - ``input_case(16)`` wraps to case 0 and answers ``immediate``;
       ``xpert_rule_decide`` refuses the index with ``XPERT_ERR_RANGE``.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (condition band x criticality) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. That split matters more here than elsewhere:
a deployment whose *fallback* learned "we usually keep running" from past
deferrals would learn exactly the wrong thing, so the fallback is the one part
that is not allowed to move.

``immediate``, ``scheduled`` and ``monitor`` start at ``0.3333``. A feedback
selecting ``scheduled`` for a degraded machine that only supports a line lifts
that cell to ``0.5000`` and leaves the other two at ``0.2500``. With no
observation the three are ``0.3333`` again, and the argmax is ``immediate``.
The learned preference cannot reach the unread case, which is exactly what a
maintenance policy needs: nobody's habit may downgrade a machine nobody has
inspected.

.. literalinclude:: ../../examples/maintenance.expected
   :language: text
   :caption: examples/maintenance.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``degraded`` and ``supporting``.
The rule engine reads that cell of the decision table and returns
``scheduled`` — case 5 of ``maintenance.csv``. The Bayesian engine is handed
the same two values as observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``degraded``/``supporting``
     - ``scheduled``
     - a degraded machine that only supports a line is scheduled, not attended
   * - Bayesian, prior
     - ``immediate``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``scheduled``
     - the feedback named ``scheduled``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``immediate``
     - the frozen fallback, unchanged by that feedback

``degraded`` and ``supporting`` is one of the three cells the cascade
schedules, while a uniform prior returns ``immediate`` — also the unknown-input
answer. After one feedback the two agree at ``0.5000``. The last line is the
policy statement: a machine nobody inspected still gets ``immediate``, however
often this site has chosen to defer.

Provenance and assumptions
--------------------------

The four-way maintenance taxonomy (reactive, preventive, predictive,
reliability-centred) comes from the US DOE FEMP operations-and-maintenance
guide, and the consequence-based choice of strategy — an identical fan
supporting a restroom versus a smoke-purge system — comes from the NASA
reliability-centred maintenance guide, both linked in the manifest with an
access date. The three condition bands, the three criticality classes and the
mapping between them are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish equipment reliability, availability, failure
probability, or compliance with ISO 13374-1 or IEC 60079-17. No certification,
no failure-rate claim, and no measured accuracy may be stated for it.
