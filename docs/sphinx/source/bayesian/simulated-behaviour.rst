What the simulations show, and what they do not
================================================

Four plots illustrate how this engine behaves when feedback arrives. They are
scenarios, not measurements: each one was drawn from a recorded simulation run
of the C++ deliverable through the Python module, and none of them was produced
by a program in this repository.

That last sentence is the important one. The generator lives outside the tree,
together with the run data it reads, so a clean clone cannot redraw these
images. The site declares them as unpinned rather than presenting them as
evidence, and the declaration says what would make each one checkable again.

.. figure:: ../../images/OUT_xpert_sim_convergence.png
   :alt: Regret and agreement between the recommended value and the best value over a feedback sequence

   **Convergence.** Regret and ``argmax`` agreement over a sequence of feedback
   events. The curve is one run with one seed; it shows the shape of the update,
   not a rate.

.. figure:: ../../images/OUT_xpert_sim_drift_coexistence.png
   :alt: The rule engine holds its baseline while the Bayesian engine drifts toward a preference

   **Drift, and the engine that does not drift.** The rule engine returns the
   same answer for the same input no matter how much feedback arrives; the
   Bayesian engine moves away from its prior as counts accumulate. Both are
   working as designed, which is why choosing between them is a decision about
   the domain rather than about accuracy.

.. figure:: ../../images/OUT_xpert_sim_distribution_prior.png
   :alt: A prior distribution over water temperature and spin speed with the recommended point marked

   **A prior, and the point it recommends.** The distribution over two
   attributes for one load, with the recommended value marked. The prior here is
   uniform, so the recommendation is the same for every load the model cannot
   distinguish.

.. figure:: ../../images/OUT_xpert_sim_confirmation_bias.png
   :alt: Two ways of counting accepted defaults, with different results

   **Confirmation bias.** Two ways of treating a default the user accepted
   without comment: count it as agreement, or count only explicit corrections.
   The two produce visibly different posteriors from the same number of
   interactions, which is why feedback semantics belong in the contract and not
   in the caller's discretion.

Reading the four together
-------------------------

The first two answer "does the update move, and does the rule engine stay put".
The last two answer "what does the model believe before it has learned
anything, and what changes that belief". None of the four answers "is the
recommendation right" — that question needs an outcome measured on a real
machine, and no plot here has one.

This page does not claim that any model converges, that any feedback sequence is
representative, or that a well-shaped curve means a useful recommendation. It
claims only that these are the behaviours the implementation is designed to
produce, and that the images come from runs whose inputs are not in this
repository.
