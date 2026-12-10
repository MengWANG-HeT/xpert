Work-item triage
================

.. domain-banner:: triage_rule
   :title: Status of this example

**This is not a medical device, and it does not triage patients.** It triages service-desk
and field-service work items. The inputs are how many people are affected and whether their
work is stopped; no clinical information enters the vocabulary at all.

A service desk receives work items faster than it can serve them, so every
item is given a rung on a ladder before anyone knows whether the rung was
deserved.

The reader brings how many people are affected and whether their work has
stopped. The decision is one of four priorities, and the reach of a fault
counts for more than the loudness of its reporter.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: ``immediate``, the one domain here where the
safe answer and the urgent answer are the same thing.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a work-item triage domain is wired into both
engines; it does not establish service levels, response times, or agreement with any
organisation's priority scheme.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Impact
     - widespread, department, single
     - the reach of the fault was not established
   * - Blocking
     - blocked, degraded, cosmetic
     - the reporter could not say whether work had stopped

Both dimensions are ordinary service-desk facts. There is no severity-of-illness field, no
symptom field and no patient field: the non-medical statement at the top of this page is
true of the vocabulary, not just of a disclaimer. The Bayesian pack declares one categorical
target, ``priority``, over the four priorities the rule engine can return.

Two dimensions, four impacts by four blocking degrees. The header a reader
would open is ``include/xpert/examples/triage.hpp``; the ``Values`` column
below is the ``Impact`` and ``Blocking`` enumerators verbatim, and the same
list becomes the figure's axis labels.

Derived facts and conditions
----------------------------

No derived facts. The priority is a function of impact and blocking, so it is the only
thing the decision produces.

Decision cascade (rule engine)
------------------------------

Four impact values by four blocking values is 16 cases, and the conformance suite asserts
the declared product equals the declared case count. Blocked work on a widespread impact is
immediate; blocked work anywhere else is high. Degraded work is high when widespread and
normal otherwise. Cosmetic work is normal when widespread — many people noticing the same
cosmetic fault is still a signal — and deferred otherwise.

Either unknown value returns ``immediate``. This is the one domain in this library where
the conservative answer is also the most urgent one: the cost of waking somebody for a
ticket that could have waited is a few minutes, while the cost of leaving a global outage
in a queue behind a cosmetic one is the outage. A page that assumed "conservative means
gentle" would get this domain exactly backwards, which is why the fallback is stated rather
than inherited.

Sixteen cases. The program walks ``input_case()`` from 0 to 15, counts the
priorities and names cases 0 and 15; the enumeration writes ``triage.csv``.
Dimension 0 varies fastest, so case ``i`` is column ``i % 4`` and row
``i / 4``.

.. literalinclude:: ../../examples/triage.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/triage.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_triage_decision.png
   :alt: the sixteen triage cases, coloured by the priority the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Eight of the sixteen return
   ``immediate``: the whole ``unknown`` impact column, the whole ``unknown``
   blocking row, and the single cell where a blocked item affects everyone.
   **It does not show a response time, a service-level objective or a
   confidence; the ladder is an example, and how much a rung costs is not in
   this figure.**

.. literalinclude:: ../../examples/triage.csv
   :language: text
   :caption: examples/triage.csv — the sixteen rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``TriageBayesPack`` declares two conditioning dimensions — impact and blocking
degree — and one categorical target, so the model holds sixteen cells rather
than one. The prior is uniform because no data was used: every cell starts at
``1.0`` and ``argmax`` therefore returns index 0. The schema lists
``immediate`` first and declares ``support.conservative_index: 0`` beside that
order, so the fallback is the conservative value rather than whichever value
happened to be written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: triage_bayes

``make_uniform_model()`` returns that model in memory, and the transcript
below runs against the pack itself.

.. literalinclude:: ../../examples/triage.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/triage.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a priority and a certainty. The Bayesian engine
returns the priority as JSON, with ``values`` for the argmax and ``dists`` for
the four-way distribution. No per-field ``origin`` is returned; unknown input
is reported as ``Fallback`` certainty, and this is the one domain where that
label accompanies the most urgent priority rather than the mildest.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - blocked work on a widespread impact
     - Safety
     - never learnable: no preference may let a global outage be queued as
       routine
   * - unknown input returns immediate
     - Safety
     - never learnable: a preference cannot turn a missing field into "it can
       wait"
   * - high / normal / deferred boundaries
     - Engineering
     - the ladder is an example; it is not calibrated to any service-level
       objective

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``TriageOut``:
       ``immediate``, ``Fallback`` (``triage.hpp:107``). Cases 3, 7 and 11 to 15
       are that answer.
   * - Conflicting input
     - a cosmetic fault that affects everyone. The last rung tests impact
       rather than blocking, so case ``0,2`` is ``normal``: many people
       noticing the same cosmetic fault outranks one person noticing a stopped
       one, and the ordering is deliberate.
   * - Out-of-range input
     - ``input_case(16)`` wraps to case 0 and answers ``immediate``;
       ``xpert_rule_decide`` refuses the index with ``XPERT_ERR_RANGE``.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (impact x blocking degree) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. The frozen fallback is the part that
matters: a queue that learned from its own deferrals would digitise its
backlog rather than clear it, so an unreadable work item keeps the urgent
answer.

``immediate``, ``high``, ``normal`` and ``deferred`` start at ``0.2500``. A
feedback selecting ``immediate`` for blocked work that affects everyone lifts
that cell to ``0.4000`` and leaves the other three at ``0.2000``. With no
observation the four are ``0.2500`` again, and the argmax is ``immediate``.

.. literalinclude:: ../../examples/triage.expected
   :language: text
   :caption: examples/triage.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``widespread`` and ``blocked``. The
rule engine reads that cell of the decision table and returns ``immediate`` —
case 0 of ``triage.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``widespread``/``blocked``
     - ``immediate``
     - blocked work affecting everyone is the top rung
   * - Bayesian, prior
     - ``immediate``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``immediate``
     - the feedback named ``immediate``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``immediate``
     - the frozen fallback, unchanged by that feedback

``blocked`` on ``widespread`` is the single cell the ladder puts at the top,
and all four lines say ``immediate``. That agreement is cheap here: ``immediate``
is both index 0 and the fallback, so a uniform prior could hardly report
anything else. The feedback sharpens ``0.2500`` to ``0.4000`` without moving the
answer, which is a wiring check rather than validation.

Provenance and assumptions
--------------------------

The priority-matrix idea, that an internal priority is looked up from impact
and urgency rather than reported by the requester, comes from a vendor's
service-management documentation and a service-desk guide, both linked in the
manifest with an access date. Replacing urgency with blocking degree, the
three impact bands and the four-rung ladder are assumptions and are marked as
such.

Disclaimer and "may not say"
----------------------------

**This is not a medical device.** It does not triage patients, does not assess
the severity of any condition, and must not be deployed in any clinical
pathway. Beyond that, this example does not establish service levels, response
times, or compliance with ISO/IEC 20000-1. No certification, no clinical-use
claim, and no measured accuracy may be stated for it.
