:orphan:

<Title>: an F2 example
======================

.. domain-banner:: <domain>
   :title: Fidelity

This F2 example is a runnable, explainable, extensible skeleton. It is
**uncalibrated** and is not suitable for controlling a real device without
independent domain research and validation.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

.. domain-prior:: <domain>_bayes

Input vocabulary
----------------

<!-- TODO: each enum value has a name and defined behaviour (DoD 2). -->

Derived facts and conditions
----------------------------

<!-- TODO: derived/conditional facts. -->

Decision cascade (rule engine)
------------------------------

<!-- TODO: decision cascade / decision table; every declared input combination
returns a defined state (DoD 3); Unknown -> most conservative output (DoD 4). -->

Inference topology (Bayesian engine)
------------------------------------

<!-- TODO: schema (target attribute + conditions + support + gate + shared
vocabulary) + uniform prior over cells, frozen empty-cell fallback (DoD 4). -->

Output vocabulary
-----------------

<!-- TODO: per-field origin (Supported / Prior / Unsupported) and certainty
(Deterministic / Confident / Fallback / Abstain). -->

Thresholds and constraint roles
-------------------------------

<!-- TODO: threshold/constraint role table (Safety / Engineering / Preference;
Safety never learnable, D-09). -->

Learning demonstration
----------------------

<!-- TODO: feedback channel is disabled for the rule engine; Bayesian side holds
a uniform prior with no training data. -->

Provenance and assumptions
--------------------------

<!-- TODO: every rule/threshold carries a src or assumption (G16). -->

Disclaimer and "may not say"
----------------------------

<!-- TODO: no accuracy / efficacy / certification claim (DoD 7). -->
