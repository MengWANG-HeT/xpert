Dryer: an experimental example
==============================

This :doc:`F2 example </framework/fidelity>` illustrates a small rule pack.
It is uncalibrated and is not suitable for controlling a real dryer without
independent domain research and validation.

Input vocabulary
----------------

The current C++ example accepts one Boolean argument: ``fabric_known``.
It does not identify a fabric type or expose a dryer C or Python API.

Derived facts and conditions
----------------------------

The only condition is whether the caller says the fabric is known.

Decision cascade
----------------

``DryerRulePack::evaluate(false)`` returns the low temperature setting and
``Fallback`` certainty. Passing ``true`` returns the medium setting and
``Deterministic`` certainty. Both results retain the default duration of
60 minutes and ``dry_enabled = true``.

Bayesian topology
-----------------

``DryerBayesPack`` currently contains placeholder schema types. It does not
provide a dryer model file or an executable dryer-specific inference flow.

Output vocabulary
-----------------

The returned ``DryResult`` contains ``temperature`` (50, 60 or 70 as enum
values), ``dry_minutes``, ``dry_enabled`` and ``certainty``. The current rule
selects only the low or medium setting. It does not return per-field
``origin`` metadata.

Thresholds and constraints
--------------------------

The temperature values are example constants, not validated safety limits.
The low setting is used as the example's fallback; this does not establish
that it is safe for any particular fabric.

Learning demonstration
----------------------

The rule example does not learn. The Bayesian placeholder does not implement
a dryer-specific training or adaptation demonstration.

Provenance and assumptions
--------------------------

The manifest marks the example as ``Skeleton`` and ``Unverified``. The values
are placeholder assumptions, not conclusions from independent dryer research.

Disclaimer
----------

This example does not establish drying efficacy, energy performance, garment
protection or compliance with a safety standard.
