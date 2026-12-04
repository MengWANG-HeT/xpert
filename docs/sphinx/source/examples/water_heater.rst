Water heater: an F2 example
===========================

.. domain-banner:: water_heater_rule
   :title: Fidelity

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a domestic hot-water setpoint domain is
wired into both engines; it does not establish scald safety, Legionella control, or
compliance with any plumbing code for a real installation.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Use
     - shower, dishwashing
     - the draw was not identified
   * - Inlet temperature
     - cold, normal
     - the incoming water temperature was not read

The Bayesian pack declares one categorical target, ``heat_level``, over the three
setpoint steps the rule engine can return.

Derived facts and conditions
----------------------------

No derived facts. The setpoint is a function of the level, so the level is the only thing
the decision produces; the page shows the number as well because a reader needs it.

Decision cascade (rule engine)
------------------------------

Three use values by three inlet values is 9 cases, and the conformance suite asserts the
declared product equals the declared case count. ``shower`` returns 49 °C unconditionally:
there is no thermostatic mixing valve at the outlet in this example, so the stored
temperature is the temperature that reaches a person. Every other use steps up — 55 °C for
a normal inlet, 60 °C for a cold one — to store enough hot water.

Either unknown value returns 49 °C. The conservative choice is not the coldest one: 49 °C
is at the scald ceiling and above the range where Legionella multiplies fastest, so it is
the only step that is defensible without knowing the use.

Inference topology (Bayesian engine)
------------------------------------

``WaterHeaterBayesPack`` declares one attribute with no conditioning dimensions and a
uniform prior, so every cell is empty and inference falls back to a uniform ``m0_alpha``;
``argmax`` returns the first index. ``safe49`` is listed first and
``support.conservative_index: 0`` records that the ordering is deliberate.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: water_heater_bayes


Output vocabulary
-----------------

The rule engine returns a level, a setpoint in degrees Celsius, and a certainty. The
Bayesian engine returns the level as JSON. No per-field ``origin`` is returned; unknown
input is reported as ``Fallback`` certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("water_heater_rule")                      = [3, 3]
   x.rule_decide("water_heater_rule", [0, 0])             = "safe49"
   x.rule_decide("water_heater_rule", [2, 2])             = "safe49"

   blob = x.bayes_uniform_model("water_heater_bayes")
   open("/tmp/water_heater_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/water_heater_rule.bin")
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
   * - 49 °C
     - Safety
     - the scald ceiling summarised from CPSC guidance; the shower path never exceeds it
   * - 60 °C storage
     - Engineering
     - the storage temperature the source recommends, and it presumes a mixing valve the example does not model
   * - 55 °C
     - Engineering
     - an example intermediate step, not a calibration
   * - 49 °C as the unknown fallback
     - Safety
     - never learnable: a preference cannot raise the fallback past the scald ceiling

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(use case x inlet temperature) with a uniform prior, so ``adapt()`` does move the cell the
last observation picked while the empty-cell fallback stays frozen -- and here the frozen
fallback is the whole point, because an unreadable draw has to keep landing on the safe
setting rather than on whatever the household has been picking lately.


Provenance and assumptions
--------------------------

The 25–45 °C growth band, the 60 °C storage recommendation and the 49 °C scald ceiling come
from two public health sources, linked in the manifest with an access date. The
dishwashing step, the inlet bands, and the fallback are assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish scald safety, Legionella control, energy performance, or
compliance with a plumbing code. No certification, no potable-water claim, and no measured
accuracy may be stated for it.
