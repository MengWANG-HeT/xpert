Dishwasher: an F2 example
==========================

.. domain-banner:: dishwasher_rule
   :title: Fidelity

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a dishwasher domain is wired into
both engines; it does not establish cleaning performance or compliance with any
standard.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Ware
     - ceramic, glass, plastic, steel
     - the load was not classified
   * - Soil
     - light, medium, heavy
     - the soil level was not read

The Bayesian pack declares one categorical target, ``program``, over the four
programmes the rule engine can return.

Derived facts and conditions
----------------------------

No derived facts: the programme depends only on the two declared dimensions. The
ceramic-versus-plastic distinction is modelled as a value of ``Ware`` rather than
as a derived predicate, so every declared combination has a defined answer.

Decision cascade (rule engine)
------------------------------

Five ware values by four soil values is 20 cases, and the conformance suite
asserts the declared product equals the declared case count. Plastic and glass
never exceed 50 °C, whatever the soil, because the temperature is what deforms
them. Ceramic and steel follow the soil level up to the intensive programme.
Either unknown value returns the glass programme at 40 °C with heat drying off:
the lowest temperature and the gentlest cycle.

Inference topology (Bayesian engine)
------------------------------------

``DishwasherBayesPack`` declares one attribute with no conditioning dimensions
and a uniform prior. Every cell is empty, so inference falls back to a uniform
``m0_alpha`` and ``argmax`` returns the first index; the schema lists ``glass40``
first and declares ``support.conservative_index: 0`` beside that order.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: dishwasher_bayes


Output vocabulary
-----------------

The rule engine returns a programme, its temperature, whether heat drying is on,
and a certainty. The Bayesian engine returns the programme as JSON. No per-field
``origin`` is returned; unknown input is reported as ``Fallback`` certainty.


How to run it, in this build's own numbers:

.. code-block:: python

   import xpert_python as x

   x.rule_shape("dishwasher_rule")                      = [5, 4]
   x.rule_decide("dishwasher_rule", [0, 0])             = "eco50"
   x.rule_decide("dishwasher_rule", [4, 3])             = "glass40"

   blob = x.bayes_uniform_model("dishwasher_bayes")
   open("/tmp/dishwasher_rule.bin", "wb").write(blob)
   model = x.BayesModel("/tmp/dishwasher_rule.bin")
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
   * - 40 / 50 / 65 / 70 °C
     - Engineering
     - the four programme temperatures taken from the cited programme guides
   * - glass and plastic capped at 50 °C
     - Safety
     - a material limit, not a preference
   * - heat drying off for the fallback
     - Safety
     - never learnable: a preference cannot turn it on

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional conditional model
(ware type x soil level) with a uniform prior, so ``adapt()`` does move the cell the last
observation picked while the empty-cell fallback stays frozen. Nothing here is calibrated:
the prior is uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.


Provenance and assumptions
--------------------------

Programme temperatures come from two public appliance guides, linked in the
manifest. The mapping from soil level to programme is an assumption and is
marked as one.

Disclaimer and "may not say"
----------------------------

This example does not establish cleaning performance, hygiene, water or energy
consumption, or compliance with a safety standard. No certification, no hygiene claim, and no measured accuracy may be stated for it.
