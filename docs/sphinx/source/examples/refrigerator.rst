Refrigerator: an F2 example
===========================

.. domain-banner:: refrigerator_rule
   :title: Fidelity

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a refrigerator domain is wired into
both engines; it does not establish food safety for any real appliance.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Food
     - raw meat, ready to eat, produce, dairy
     - the contents were not identified
   * - Ambient
     - hot, normal, cold
     - the room temperature was not read

The Bayesian pack declares one categorical target, ``level``, over the three
cooling steps the rule engine can return.

Derived facts and conditions
----------------------------

No derived facts. The setpoint is a function of the level, so the level is the
only thing the decision produces; the page shows both because a reader needs the
number, not the label.

Decision cascade (rule engine)
------------------------------

Five food values by four ambient values is 20 cases, and the conformance suite
asserts the declared product equals the declared case count. Raw meat always
takes the coldest step. Ready-to-eat food and dairy take the middle step, one
colder when the room is hot. Produce takes the warmest step unless the room is
hot, which keeps it from freezing. Either unknown value returns the coldest step.

Inference topology (Bayesian engine)
------------------------------------

``RefrigeratorBayesPack`` declares one attribute with no conditioning dimensions
and a uniform prior, so every cell is empty and inference falls back to a uniform
``m0_alpha``; ``argmax`` returns the first index. ``coldest`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: refrigerator_bayes


Output vocabulary
-----------------

The rule engine returns a level, a setpoint in degrees Celsius, and a certainty.
The Bayesian engine returns the level as JSON. No per-field ``origin`` is
returned; unknown input is reported as ``Fallback`` certainty.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 4 °C
     - Safety
     - the cold-chain ceiling published by USDA/FDA; every step is at or below it
   * - 2 / 3 / 4 °C
     - Engineering
     - example setpoints, not a calibration of any appliance
   * - coldest step as the unknown fallback
     - Safety
     - never learnable: a preference cannot warm the fallback

Learning demonstration
----------------------

Neither pack learns. The uniform prior means no feedback can move a refrigerator
answer in this example, and the page says so rather than implying adaptation.

Provenance and assumptions
--------------------------

The 4 °C ceiling is from a published government food-storage chart, linked in the
manifest. The three setpoints are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish food safety, shelf life, energy performance, or
compliance with a safety standard. No certification, no food-safety claim, and no measured accuracy may be stated for it.
