Air conditioner: an F2 example
==============================

.. domain-banner:: hvac_mode_rule
   :title: Fidelity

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

Inference topology (Bayesian engine)
------------------------------------

``HvacBayesPack`` declares one attribute with no conditioning dimensions and a uniform
prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``fan`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: hvac_mode_bayes


Output vocabulary
-----------------

The rule engine returns a mode, a fan speed, a setpoint in degrees Celsius with an
explicit ``has_setpoint`` flag, and a certainty. The flag exists because zero is a valid
temperature, so "no setpoint" cannot be encoded as a number. The Bayesian engine returns
the mode as JSON. No per-field ``origin`` is returned; unknown input is reported as
``Fallback`` certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("hvac_mode_rule")                      = [5, 4]
   x.rule_decide("hvac_mode_rule", [0, 0])             = "cool"
   x.rule_decide("hvac_mode_rule", [4, 3])             = "fan"

   blob = x.bayes_uniform_model("hvac_mode_bayes")
   open("/tmp/hvac_mode_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/hvac_mode_rule.bin")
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
   * - 24–26 °C cooling, 20 °C heating
     - Engineering
     - the interval the sources recommend; example constants, not a calibration
   * - unknown input returns fan with no setpoint
     - Safety
     - never learnable: a preference cannot turn a missing measurement into a setpoint
   * - degrade to fan rather than over-condition
     - Safety
     - never learnable: a preference cannot be allowed to overrule it

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(mode x room temperature) with a uniform prior, so ``adapt()`` does move the cell the last
observation picked while the empty-cell fallback stays frozen. Nothing here is calibrated:
the prior is uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.


Provenance and assumptions
--------------------------

The mode semantics and both temperature intervals come from two public installer and
retailer guides, linked in the manifest with an access date. The fan-speed steps, the dry
setpoint, and the degradation rules are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish comfort, energy savings, equipment lifetime, or compliance
with IEC 60335-2-40. No certification, no efficiency claim, and no measured accuracy may be
stated for it.
