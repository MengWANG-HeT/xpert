EV charging: an F2 example
==========================

.. domain-banner:: ev_charging_rule
   :title: Fidelity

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

Inference topology (Bayesian engine)
------------------------------------

``EvChargingBayesPack`` declares one attribute with no conditioning dimensions and a
uniform prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``trickle`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: ev_charging_bayes


Output vocabulary
-----------------

The rule engine returns a plan, a target state of charge, and a certainty. The Bayesian
engine returns the plan as JSON. No per-field ``origin`` is returned; unknown input is
reported as ``Fallback`` certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("ev_charging_rule")                      = [4, 4]
   x.rule_decide("ev_charging_rule", [0, 0])             = "standard"
   x.rule_decide("ev_charging_rule", [3, 3])             = "trickle"

   blob = x.bayes_uniform_model("ev_charging_bayes")
   open("/tmp/ev_charging_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/ev_charging_rule.bin")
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
   * - 80 % daily ceiling
     - Engineering
     - the upper edge of the band the sources recommend keeping to on ordinary days
   * - fast charging only under a short window
     - Engineering
     - follows the cited finding that charging slows near full to protect the pack
   * - unknown input returns trickle
     - Safety
     - never learnable: a preference cannot turn a missing reading into a fast charge

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(state of charge x departure window) with a uniform prior, so ``adapt()`` does move the cell the
last observation picked while the empty-cell fallback stays frozen. Nothing here is
calibrated: the prior is uniform and no training data was used, so what learning shows is
that the loop is wired, not that a charging preference is worth following.


Provenance and assumptions
--------------------------

The three charging levels, the "charging slows near full" finding and the 20–80 % daily
band come from a US Department of Transportation page and a consumer charging guide, both
linked in the manifest with an access date. The three charge bands, the three windows, the
80 % ceiling and the choice of trickle as the fallback are assumptions and are marked as
such.

Disclaimer and "may not say"
----------------------------

This example does not establish battery life, range, charging time, or compliance with
IEC 61851-1 or ISO 15118-1. No certification, no battery-degradation claim, and no measured
accuracy may be stated for it.
