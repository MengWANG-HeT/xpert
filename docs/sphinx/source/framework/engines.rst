Two engines: rule vs Bayesian
=============================

The rule and Bayesian implementations are separate. The intended domain
architecture supports both methods, but availability varies by domain:
the dryer Bayesian pack, for example, is currently a schema placeholder.
The rule engine has a template interface; Bayesian inference is exposed
through functions and a model handle rather than the same C++ class.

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
     - runtime data-driven; model loading and inference use dynamic containers
   * - Learning
     - none (``adapt`` is a no-op)
     - explicit feedback can update model ``alpha`` concentrations
   * - Knowledge injection
     - encoded directly as if-else
     - DirectPrior (informative prior)
   * - Output certainty
     - ``Deterministic``
     - depends on the API and model; inspect the returned distribution

The rule engine: compile-time domain pack
---------------------------------------------

``RuleEngine<RulePack>`` orchestrates a domain pack's five pieces as
``parse → evaluate → write_decision``:

.. code-block:: cpp

   RulePack::parse(obs)          -> Expected<Request>
   RulePack::evaluate(request)   -> Result
   RulePack::write_decision(..)  -> number of fields written

Thresholds are partitioned by role (``ThresholdRole``): ``Safety``,
``Engineering``, and ``Preference`` (the only learnable role). **Safety never
learns**, and what enforces that is a compile-time constraint plus a convention.
``FrozenThreshold<Role, T>`` carries the role in its type and ``static_assert``s
that the role is not ``Preference``, with ``SafetyThreshold`` and
``EngineeringThreshold`` as its two aliases. ``ExternalThreshold<T>`` is the
learnable one, and it is not parameterised by role at all: it reports
``role = Preference`` by construction. So there is no type that knows it holds a
learnable Safety value — but there is also nothing stopping a caller from putting
a safety limit into an ``ExternalThreshold``, because the type never asks.

The runtime half is written but not wired. ``guard_learnable`` returns
``XPERT_ERR_ROLE`` for Safety and Engineering, and no code in the library calls
it; a caller who skips it gets no refusal. ``thresholds.hpp`` says so in its own
file-level warning. Treat the role split as a design rule the types help you keep,
not as a runtime gate.

The Bayesian engine: runtime data-driven
----------------------------------------

Inference runs four stages, and the order matters (``infer.hpp``): locate the
cell → build and mask the distribution → gate → take the mode.

* **Locate the cell** — index the ``alpha`` table by the observed dimensions.
  What happens to a dimension that cannot be placed is decided by the model, not
  by the caller: a dimension declared ``m0_fallback`` continues with its stored
  prior, while one declared ``safe_abstain`` — or with no rule at all — makes the
  whole call abstain with ``XPERT_ERR_FEEDBACK_RANGE`` (``infer.hpp:645``). The
  fallback is not a universal safety net.
* **Build and mask** — the distribution is normalised over the cell and the
  ``mask`` zeroes the physically impossible values (``infer.hpp:98``).
* **Gate** — a separate deterministic check that decides whether a field applies
  at all: a drying temperature is ``not_applicable`` when drying is off. A gate
  whose observation is missing sets the field invalid and the target is skipped
  before any distribution is built for it (``infer.hpp:800``).
* **Take the mode** — ``argmax`` over the gated distribution, tie-broken by the
  lowest index (``infer.hpp:1052``).
* **Posterior update** (``update.hpp``) — ``alpha[cell, bin] += 1`` for the
  observed cell, plus ``m0_alpha`` for the fallback row when it is learnable
  (``update.hpp:170``).

The ``prior_strength`` continuum
--------------------------------

``prior_strength`` controls the additional prior weight assigned to an expert
recommendation. The following is an intuition for a compatible model, not a
claim that a separately implemented rule pack and an arbitrary Bayesian model
have identical outputs:

.. code-block:: text

   very strong prior         → feedback has less influence on the distribution
   prior_strength large (50) → trust the expert; needs much feedback to move
   prior_strength = 0        → no additional expert weight

Two injection paths for expert knowledge
----------------------------------------

1. **Rules** — encoded directly as deterministic if-else (zero heap, MCU).
2. **Priors** — encoded as an informative prior, controlled by
   ``prior_strength``.

Zero coupling, by construction
------------------------------

``engine/rule/`` and ``engine/bayes/`` do not include each other. Their
interfaces and memory behaviour differ; choose the path appropriate for the
target rather than assuming that a rule-engine example runs unchanged with a
Bayesian model.

Where to read next
------------------

This page compares the two engines. It does not explain the Bayesian one in
depth, because that deserves more than a section:

- :doc:`../bayesian/index` — why a second engine exists, and when to choose it;
- :doc:`../bayesian/the-model` — what a model file contains, and how loading
  refuses a bad one;
- :doc:`../bayesian/learning-from-feedback` — what feedback moves, and what it
  does not prove;
- :doc:`../bayesian/simulated-behaviour` — the published simulation plots, and
  what they are not;
- :doc:`../guides/choose-engine` — the task-shaped version of the same decision.
