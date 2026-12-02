Dryer (F2 walk-through domain)
==============================

The dryer is an **F2 walk-through domain**: runnable, explainable, extensible,
but claiming no accuracy (``validity=Unverified``, marked uncalibrated).

.. list-table:: Fidelity layering
   :header-rows: 1

   * - Engine
     - Fidelity
     - Validity
     - Note
   * - Rule engine
     - F2 skeleton
     - Unverified (uncalibrated)
     - conservative fallback: unknown → safest output
   * - Bayesian engine
     - F2 skeleton
     - Unverified (uncalibrated)
     - schema + uniform prior; argmax takes the first index, marked Fallback

Input vocabulary
----------------

.. list-table:: Input fields
   :header-rows: 1

   * - Field
     - Rule engine
     - Bayesian engine
     - Note
   * - ``fabric``
     - required
     - required
     - the material, deciding the temperature tier

Derived facts and conditions
----------------------------

The rule engine derives one conditional fact — whether the fabric is known:
known → deterministic tier, unknown → conservative fallback.

Decision cascade (rule engine)
------------------------------

1. Fabric unknown → ``DryTemperature::Low`` (50°C), ``certainty = Fallback``.
2. Fabric known → ``DryTemperature::Medium`` (60°C), ``certainty =
   Deterministic``.

Inference topology (Bayesian engine)
------------------------------------

The Bayesian side mounts only the schema plus a uniform prior (no training, no
calibration); an empty cell falls back to the uniform prior, argmax takes the
first index, marked ``Fallback``.

Output vocabulary
-----------------

.. list-table:: Rule-engine output (origin + certainty)
   :header-rows: 1

   * - Field
     - Type
     - origin
     - certainty
   * - ``temperature``
     - 3 tiers (Low 50°C / Medium 60°C / High 70°C)
     - Supported
     - Deterministic / Fallback
   * - ``dry_minutes``
     - minutes (default 60)
     - Supported
     - Deterministic / Fallback
   * - ``dry_enabled``
     - boolean (default true)
     - Supported
     - Deterministic

Thresholds and constraint roles
-------------------------------

.. list-table:: Thresholds / constraints
   :header-rows: 1

   * - Constant
     - Value
     - Role
     - Note
   * - ``DryTemperature::Low``
     - 50°C
     - Safety
     - conservative fallback temperature (safest tier for unknown fabric)
   * - ``DryTemperature::Medium`` / ``High``
     - 60 / 70°C
     - Engineering
     - deterministic tiers

Learning demonstration
----------------------

A walk-through skeleton: the rule engine has no learning, the Bayesian engine
mounts a uniform prior (no training); neither claims accuracy.

Provenance and assumptions
--------------------------

F2 walk-through skeleton; thresholds/tiers are **placeholder assumptions**
(no independent domain research). ``PackManifest`` sets
``fidelity=Skeleton``, ``validity=Unverified``, ``safety_class=ClassA``.

Disclaimer
----------

A walk-through skeleton claiming no drying efficacy, energy performance, or
garment protection.

**May say** — a runnable, explainable, extensible F2 skeleton; unknown fabric
falls back to low temperature + short duration.
**May not say** — "verified drying efficacy", "meets an energy standard",
"automatically learns user habits".
