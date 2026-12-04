Irrigation: an F2 example
=========================

.. domain-banner:: irrigation_rule
   :title: Fidelity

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

Inference topology (Bayesian engine)
------------------------------------

``IrrigationBayesPack`` declares one attribute with no conditioning dimensions and a uniform
prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``skip`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: irrigation_bayes


Output vocabulary
-----------------

The rule engine returns a plan, a duration in minutes, and a certainty. The Bayesian engine
returns the plan as JSON. No per-field ``origin`` is returned; unknown input is reported as
``Fallback`` certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("irrigation_rule")                      = [4, 4]
   x.rule_decide("irrigation_rule", [0, 0])             = "long"
   x.rule_decide("irrigation_rule", [3, 3])             = "skip"

   blob = x.bayes_uniform_model("irrigation_bayes")
   open("/tmp/irrigation_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/irrigation_rule.bin")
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
   * - skip when the soil is adequate or wet, or when it rains
     - Safety
     - never learnable: a preference cannot be allowed to water soil that is already wet
   * - 10 / 25 minutes
     - Engineering
     - example durations, not the output of a crop or evapotranspiration model
   * - skip as the unknown fallback
     - Safety
     - never learnable: a preference cannot turn a missing probe reading into watering

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(soil band x weather) with a uniform prior, so ``adapt()`` does move the cell the last
observation picked while the empty-cell fallback stays frozen -- an unreadable soil probe
keeps getting the conservative schedule rather than the one the season has been nudging
towards.


Provenance and assumptions
--------------------------

The "cancel a scheduled cycle when the moisture threshold is met" behaviour and the
"skip or postpone when the soil is wet enough" capability come from two public government
sources, linked in the manifest with an access date. The two durations and the moisture
bands are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish crop yield, plant health, water savings, or compliance with
any watering restriction. No certification, no water-conservation claim, and no measured
accuracy may be stated for it.
