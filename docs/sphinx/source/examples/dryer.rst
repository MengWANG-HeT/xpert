Dryer: an F2 example
=====================

.. domain-banner:: dryer_rule
   :title: Fidelity

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a dryer domain is wired into both
engines; it does not establish drying efficacy or garment protection for any real
machine.

Input vocabulary
----------------

The rule pack takes two dimensions, each with an explicit unknown value:

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Fabric
     - cotton, synthetic, wool
     - the caller does not know the care label
   * - Load size
     - small, medium, large
     - the drum contents were not classified

The Bayesian pack declares one categorical target, ``temperature``, with the same
three values in the same order.

Derived facts and conditions
----------------------------

There are no derived facts: the decision depends only on the two declared
dimensions. A pack that derived a care fact would have to declare that fact as a
third dimension so the decision table stayed enumerable.

Decision cascade (rule engine)
------------------------------

The table is exhaustive: 4 fabrics by 4 loads is 16 cases, and the conformance
suite asserts that the declared product equals the declared case count. Wool and
synthetic stop at the low temperature; cotton goes to high unless the load is
large, where medium keeps the drum from over-drying. Either unknown value short
circuits to low, which is the conservative answer.

Inference topology (Bayesian engine)
------------------------------------

``DryerBayesPack`` declares one attribute with no conditioning dimensions and a
uniform prior. With no training data every cell is empty, so inference falls back
to ``m0_alpha``, which is uniform too: the distribution is flat and ``argmax``
takes the first index. The schema puts ``low`` first, and declares
``support.conservative_index: 0`` next to that order, so the fallback is the
conservative value rather than whichever value happened to be listed first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: dryer_bayes


Output vocabulary
-----------------

The rule engine returns a temperature, a duration in minutes, whether drying is
enabled, and a certainty. The Bayesian engine returns the same categorical value
as JSON. Neither returns per-field ``origin``: the pack reports ``Fallback``
certainty for unknown input instead, and the page states which case that covers.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("dryer_rule")                      = [4, 4]
   x.rule_decide("dryer_rule", [0, 0])             = "high"
   x.rule_decide("dryer_rule", [3, 3])             = "low"

   blob = x.bayes_uniform_model("dryer_bayes")
   open("/tmp/dryer_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/dryer_rule.bin")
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
   * - 50 / 60 / 70 °C
     - Engineering
     - the three temperature steps; published guides span roughly 45–80 °C and this
       ladder stays at the conservative end
   * - 40 / 50 / 60 / 80 min
     - Engineering
     - example durations, not validated limits
   * - low temperature as the unknown fallback
     - Safety
     - never learnable: the feedback channel cannot move it

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(fabric x load size) with a uniform prior, so ``adapt()`` does move the cell the
last observation picked while the empty-cell fallback stays frozen. Nothing here is
calibrated: the prior is uniform and no training data was used, so what learning shows is
that the loop is wired, not that a preference is worth following.


Provenance and assumptions
--------------------------

The fabric-to-temperature relation is taken from two public appliance guides
(linked in the manifest). The specific durations are assumptions and are marked
as such; ``manifest().sources`` carries all of them, including the
``model_knowledge`` entry that says the fallback is a design choice.

Disclaimer and "may not say"
----------------------------

This example does not establish drying efficacy, energy performance, garment
protection or compliance with a safety standard. No certification, no suitability claim for a specific garment, and no measured accuracy may
be stated for it.
