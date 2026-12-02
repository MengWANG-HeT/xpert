Two engines: rule vs Bayesian
=============================

Every domain ships two engines behind the same ``ExpertSystem`` interface.
They are structurally independent and can be split apart (``engine/rule/`` and
``engine/bayes/`` never include each other; they include only ``core/``).

.. list-table:: Engine comparison
   :header-rows: 1

   * - Dimension
     - Rule engine
     - Bayesian engine
   * - Header
     - ``engine/rule/rule.hpp``
     - ``engine/bayes/{infer,model,prior,update}.hpp``
   * - Method
     - deterministic if-else
     - conditioned conjugate counts + posterior update
   * - Allocation
     - compile-time templates, **zero heap** (MCU)
     - runtime data-driven, **bounded heap** (one allocation at ``load_model``; the inference path allocates nothing)
   * - Learning
     - none (``adapt`` is a no-op)
     - yes (``adapt`` updates the ``alpha`` concentrations)
   * - Knowledge injection
     - encoded directly as if-else
     - DirectPrior (informative prior)
   * - Output certainty
     - ``Deterministic``
     - ``Confident`` / ``Fallback`` / ``Abstain``

The rule engine: compile-time five-piece pack
---------------------------------------------

``RuleEngine<RulePack>`` orchestrates a domain pack's five pieces as
``parse → evaluate → write_decision``:

.. code-block:: cpp

   RulePack::parse(obs)          -> Expected<Request>
   RulePack::evaluate(request)   -> Result
   RulePack::write_decision(..)  -> write the FieldValue array

Thresholds are partitioned by role (``ThresholdRole``): ``Safety``,
``Engineering``, and ``Preference`` (the only learnable role). **Safety never
learns**: a compile-time ``static_assert`` and a runtime ``XPERT_ERR_ROLE``
both reject a Safety threshold from entering the updatable channel.

The Bayesian engine: runtime data-driven
----------------------------------------

Inference is five steps (``infer.hpp``): locate the cell → normalise → argmax
→ gate → mask.

* **Locate the cell** — index the ``alpha`` dense table by the observed
  dimensions; an unlocatable or empty cell falls back to ``m0_alpha``.
* **Normalise + argmax** — normalise ``alpha ⊙ mask`` and take the mode; the
  tie-break contract is the lowest index under a uniform prior.
* **Gate + mask** — the ``mask`` materialises physical constraints as a 0/1
  legality table; the gate decides whether a field applies at all (a drying
  temperature is ``not_applicable`` when drying is off).
* **Posterior update** (``update.hpp``) — ``alpha[cell, bin] += 1`` (level-1).

The ``prior_strength`` continuum
--------------------------------

One knob, ``prior_strength``, decides "trust the expert vs trust the data" and
connects the two engines into a single continuum:

.. code-block:: text

   prior_strength = ∞        → posterior pinned to the expert recommendation;
                               behaviourally equivalent to the rule engine
   prior_strength large (50) → trust the expert; needs much feedback to move
   prior_strength = 0        → uniform prior; trust the data entirely

Two injection paths for expert knowledge
----------------------------------------

1. **Rules** — encoded directly as deterministic if-else (zero heap, MCU).
2. **Priors** — encoded as an informative prior, controlled by
   ``prior_strength``.

Zero coupling, by construction
------------------------------

``engine/rule/`` and ``engine/bayes/`` do not include each other; each includes
only ``core/``. The C ABI prefixes are separate (``xpert_*`` / ``xpert_bayes_*``).
This is the precondition for a future split and is not to be broken.
