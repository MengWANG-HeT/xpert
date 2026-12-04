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


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("refrigerator_rule")                      = [5, 4]
   x.rule_decide("refrigerator_rule", [0, 0])             = "coldest"
   x.rule_decide("refrigerator_rule", [4, 3])             = "coldest"

   blob = x.bayes_uniform_model("refrigerator_bayes")
   open("/tmp/refrigerator_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/refrigerator_rule.bin")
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

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(food band x ambient band) with a uniform prior, so ``adapt()`` does move the cell the last
observation picked while the empty-cell fallback stays frozen. Nothing here is calibrated:
the prior is uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.


Provenance and assumptions
--------------------------

The 4 °C ceiling is from a published government food-storage chart, linked in the
manifest. The three setpoints are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish food safety, shelf life, energy performance, or
compliance with a safety standard. No certification, no food-safety claim, and no measured accuracy may be stated for it.
