Per-domain fidelity
===================

Every domain pack declares its fidelity in code (``PackManifest``), and that
declaration is the single source of truth for the compliance pages. The table
below is rendered from ``docs/sphinx/source/_data/compliance/packs/*.yml``, a mirror
that ``.github/project/docs/compliance.py`` generates from ``PackManifest`` and that is
committed. The mirror is tracked, so a missing entry fails the docs build instead of
degrading to a notice, and ``.github/project/docsurface_gate.py`` refuses a mirror that
has drifted from its sources.

Fidelity levels
---------------

.. list-table::
   :header-rows: 1
   :widths: 12 26 62

   * - Level
     - Applies to
     - Meaning and documentation posture
   * - **Reference-aligned**
     - washing machine (rule engine)
     - a complete prior study exists and the rules *are* the spec; verified by
       Python parity; may give a parameter table and its basis
   * - **Uncalibrated example**
     - dishwasher, dryer, ev charging, hvac mode, irrigation, maintenance, refrigerator, triage, water heater (rule + Bayesian schema)
     - runnable, explainable, extensible starting point; **no accuracy claimed**,
       marked "unverified"

The washing-machine Bayesian pack is marked ``validity=Unverified``: it has
verified that *implementation equals contract* (differential equivalence +
golden samples), but not that *contract equals the real world* (it was trained
on synthetic data). The wording is "correctness verified, accuracy unverified".

Current packs
-------------

.. compliance-packs::

The eight-industry registry rendered from the same mirror is on
:doc:`industries`.
