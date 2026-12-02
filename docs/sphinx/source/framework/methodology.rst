Methodology: from deterministic rules to Bayesian adaptation
============================================================

xpert explores two approaches to recommendations: deterministic rules and
Bayesian updates. They solve related problems but make different assumptions.

* **Deterministic rule engine** — explicit expert rules produce stable results
  for the same input; they do not update themselves from feedback.
* **Bayesian adaptive engine** — expert knowledge anchors the baseline as a
  prior, then feedback updates the posterior for adaptation.

Two injection paths for expert knowledge:

1. **Rules** — encoded directly as deterministic if-else (zero heap, MCU).
2. **Priors** — encoded as an informative prior, controlled by the single knob
   ``prior_strength`` ("trust the expert vs trust the data").

The ``prior_strength`` continuum
--------------------------------

* A larger extra prior weight makes feedback less influential.
* Zero extra weight leaves the base prior unchanged; it does not remove it.

An infinite prior is a conceptual limit, not a supported numeric setting.
A separately written rule engine and Bayesian model are not automatically
equivalent: they must encode compatible assumptions and output choices.

The washing machine is the **best-developed domain** and serves as the
canonical demonstration of this evolution, including the
deterministic-vs-adaptive behaviour comparison.

Software-in-the-loop verification
---------------------------------

The figures below illustrate particular simulation scenarios using the C++
deliverable through ``xpert_python``. They are examples, not evidence that
every model or feedback sequence converges or avoids confirmation bias.

.. figure:: ../../images/OUT_xpert_sim_convergence.png
   :alt: Bayesian adaptive convergence curve

   An example of regret and argmax agreement under feedback.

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

   An example comparing two ways to treat accepted defaults.
