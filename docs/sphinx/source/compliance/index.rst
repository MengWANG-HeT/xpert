Compliance
==========

This section answers one question: **which sentence about compliance may this
project put in front of which reader today?** It does not answer "what would we
have to buy to say more" — that is :doc:`evidence`, and it does not answer
"what does my industry ask first" — that is :doc:`industries`.

xpert is an **expert-system framework** (deterministic rule engine + optional
Bayesian preference engine), not a control library. The compliance position is
therefore anchored in the four evidence levels of :doc:`evidence` and the
per-domain fidelity of :doc:`packs`, not in a safety-integrity ladder.

Four readers, four pages
------------------------

.. toctree::
   :maxdepth: 1
   :hidden:

   industries
   evidence
   packs
   third-party

.. list-table::
   :header-rows: 1
   :widths: 24 26 50

   * - Who is asking
     - Go to
     - What that page gives
   * - A safety engineer in one industry
     - :doc:`industries`
     - eight cards, one per industry: what they ask, what they actually read,
       what can be given today, and what is missing
   * - A verification or evidence reviewer
     - :doc:`evidence`
     - the E1–E4 evidence levels and the four gaps that no amount of tooling
       can close
   * - A domain integrator deciding reuse
     - :doc:`packs`
     - how far each delivered domain has been verified, and the manifest claims that must hold
   * - A customer's licence reviewer
     - :doc:`third-party`
     - every dependency with its licence and purpose

The four sentences this project never says
------------------------------------------

These are fixed. They are not softened by a modifier, and no page on this site
may contradict them.

* xpert does **not** claim any washing, sterilising, shrinkage, deformation, or
  no-damage outcome.
* xpert does **not** claim that temperature or weight limits are enforced
  anywhere except a control layer outside this library.
* xpert does **not** claim Class B, SIL, ASIL, PL, or any medical-device
  classification.
* xpert does **not** claim "AI-driven" behaviour or automatic learning of user
  habits.

Any sentence of the form "conforms to …", "certified …", or "supports Class …"
that appears on this site is a **demonstration of what may not be said**, never
a claim this project makes.
