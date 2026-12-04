Work-item triage: an F2 example
===============================

.. domain-banner:: triage_rule
   :title: Fidelity

**This is not a medical device, and it does not triage patients.** It triages service-desk
and field-service work items. The inputs are how many people are affected and whether their
work is stopped; no clinical information enters the vocabulary at all.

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

Inference topology (Bayesian engine)
------------------------------------

``TriageBayesPack`` declares one attribute with no conditioning dimensions and a uniform
prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``immediate`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate — here the first
index is also the top of the priority ladder.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: triage_bayes


Output vocabulary
-----------------

The rule engine returns a priority and a certainty. The Bayesian engine returns the priority
as JSON. No per-field ``origin`` is returned; unknown input is reported as ``Fallback``
certainty.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - blocked work on a widespread impact
     - Safety
     - never learnable: no preference may let a global outage be queued as routine
   * - unknown input returns immediate
     - Safety
     - never learnable: a preference cannot turn a missing field into "it can wait"
   * - high / normal / deferred boundaries
     - Engineering
     - the ladder is an example; it is not calibrated to any service-level objective

Learning demonstration
----------------------

Neither pack learns. The uniform prior means no feedback can move a triage answer in this
example, and the page says so rather than implying adaptation — which is the right posture
here too, because a queue that learned "we usually defer these" from its own deferrals would
digitise its backlog rather than clear it.

Provenance and assumptions
--------------------------

The priority-matrix idea, that an internal priority is looked up from impact and urgency
rather than reported by the requester, comes from a vendor's service-management
documentation and a service-desk guide, both linked in the manifest with an access date.
Replacing urgency with blocking degree, the three impact bands and the four-rung ladder are
assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

**This is not a medical device.** It does not triage patients, does not assess the severity
of any condition, and must not be deployed in any clinical pathway. Beyond that, this example
does not establish service levels, response times, or compliance with ISO/IEC 20000-1. No
certification, no clinical-use claim, and no measured accuracy may be stated for it.
