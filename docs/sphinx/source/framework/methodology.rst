Methodology: from deterministic rules to Bayesian adaptation
============================================================

xpert keeps both methods on purpose, because they are the two ends of a single
evolution: **hard logic → intelligent method**.

* **Deterministic rule engine** — expert knowledge as if-else. The judgement is
  stable, but "dead logic" cannot adapt to an individual.
* **Bayesian adaptive engine** — expert knowledge anchors the baseline as a
  prior, then feedback updates the posterior for adaptation.

Two injection paths for expert knowledge:

1. **Rules** — encoded directly as deterministic if-else (zero heap, MCU).
2. **Priors** — encoded as an informative prior, controlled by the single knob
   ``prior_strength`` ("trust the expert vs trust the data").

The ``prior_strength`` continuum
--------------------------------

* ``∞`` → posterior pinned to the expert recommendation; behaviourally
  equivalent to the rule engine.
* Large (e.g. 50) → trust the expert first; needs substantial feedback to move.
* ``0`` → uniform prior; trust the data entirely.

The washing machine is the **best-developed domain** and serves as the
canonical demonstration of this evolution, including the
deterministic-vs-adaptive behaviour comparison.

Software-in-the-loop verification
---------------------------------

The SiL subject is the C++ deliverable (invoked through ``xpert_python`` over
the C ABI); the Python reference implementation is only the correctness
oracle. Four figures verify, respectively: convergence, the coexistence of
both engines, the prior distribution, and confirmation bias.

.. figure:: ../../images/OUT_xpert_sim_convergence.png
   :alt: Bayesian adaptive convergence curve

   Under feedback, the Bayesian engine's regret falls monotonically and the
   argmax agreement rises (convergence).

.. figure:: ../../images/OUT_xpert_sim_drift_coexistence.png
   :alt: Both engines coexist: the rule engine anchors the baseline while the Bayesian engine adapts

   The rule engine does not drift; the Bayesian engine drifts from the prior
   toward the user's preference under feedback.

.. figure:: ../../images/OUT_xpert_sim_distribution_prior.png
   :alt: Prior probability distribution and the recommended point

   For a cotton top load, the prior distribution over water temperature and
   spin speed, with the argmax recommendation.

.. figure:: ../../images/OUT_xpert_sim_confirmation_bias.png
   :alt: Confirmation bias: counting only active corrections vs also counting accepted defaults

   Counting accepted defaults reinforces a wrong prior and slows convergence
   (confirmation bias).
