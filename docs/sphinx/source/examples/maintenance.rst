Maintenance decision: an F2 example
===================================

.. domain-banner:: maintenance_rule
   :title: Fidelity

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
     - line stopping, supporting, non-essential
     - the consequence of this machine failing was not classified

Criticality is a property of the machine, not of the reading: the same reading on two
identical fans can call for different action, which is the point of the domain. The
Bayesian pack declares one categorical target, ``action``, over the three actions the rule
engine can return.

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

Inference topology (Bayesian engine)
------------------------------------

``MaintenanceBayesPack`` declares one attribute with no conditioning dimensions and a
uniform prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``immediate`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: maintenance_bayes


Output vocabulary
-----------------

The rule engine returns an action and a certainty. The Bayesian engine returns the action
as JSON. No per-field ``origin`` is returned; unknown input is reported as ``Fallback``
certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("maintenance_rule")                      = [4, 4]
   x.rule_decide("maintenance_rule", [0, 0])             = "immediate"
   x.rule_decide("maintenance_rule", [3, 3])             = "immediate"

   blob = x.bayes_uniform_model("maintenance_bayes")
   open("/tmp/maintenance_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/maintenance_rule.bin")
   model.infer("{}")                           # no observation: frozen prior

Indices are per dimension with dimension 0 varying fastest, the same convention the pack's
own ``input_case()`` uses. An out-of-range index raises instead of being clamped, because a
clamped index answers a different question than the one that was asked.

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
     - never learnable: no preference may keep a failing essential machine running
   * - three condition bands
     - Engineering
     - example bands, not a vibration or thermography threshold from any standard
   * - unknown input returns immediate
     - Safety
     - never learnable: a preference cannot turn a missing reading into "carry on"

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(condition band x criticality) with a uniform prior, so ``adapt()`` does move the cell the
last observation picked while the empty-cell fallback stays frozen. That split matters more
here than elsewhere: a deployment whose *fallback* learned "we usually keep running" from
past deferrals would learn exactly the wrong thing, so the fallback is the one part that is
not allowed to move.


Provenance and assumptions
--------------------------

The four-way maintenance taxonomy (reactive, preventive, predictive, reliability-centred)
comes from the US DOE FEMP operations-and-maintenance guide, and the consequence-based
choice of strategy — an identical fan supporting a restroom versus a smoke-purge system —
comes from the NASA reliability-centred maintenance guide, both linked in the manifest with
an access date. The three condition bands, the three criticality classes and the mapping
between them are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish equipment reliability, availability, failure probability,
or compliance with ISO 13374-1 or IEC 60079-17. No certification, no failure-rate claim,
and no measured accuracy may be stated for it.
