The mathematics of a counted posterior
======================================

This page states the method the Bayesian engine implements: what the model is as
a probability object, what one feedback adds to it, how a distribution is built
from it, how the distribution becomes one value, where the gate sits, and what
the whole thing costs. Every displayed equation names the file and line that
computes it, so a reader can check the claim instead of trusting it. The names
are defined in :doc:`../framework/glossary`; the artefact is described in
:doc:`the-model`; the consequences of a single call are in
:doc:`learning-from-feedback`.

The model, as a probability statement
-------------------------------------

One target attribute answers one question: given the values of its conditioning
dimensions, which of its output values is right? The engine treats the answer as
a categorical draw, and the thing it learns is the parameter vector of that
draw:

.. math::
   :label: eq-likelihood

   y \mid c \;\sim\; \mathrm{Categorical}(\theta_c),
   \qquad
   \theta_c \;\sim\; \mathrm{Dirichlet}\!\left(\alpha_{c,1}, \dots, \alpha_{c,K}\right),
   \qquad
   \alpha_{c,k} > 0 .

The likelihood is not written as a formula in the code; it is what the two
operations add up to. Normalisation turns the concentration row into a
categorical parameter vector (``infer.hpp:148``), and an update adds one
realised value to it (``update.hpp:216``), which is the count a categorical
observation contributes.

The choice of a Dirichlet prior over a categorical likelihood is what makes the
counts sufficient: the posterior is again Dirichlet, with the observation counts
added to the prior counts one at a time. That is the whole learning rule, and it
is why the entire learned state of a model is the array itself
(``model.hpp:13``). The prior is conjugate, not merely convenient. The uniform
builder starts every entry at one (``uniform_model.hpp:160``) and the update
only ever adds one, so positivity holds for anything this library builds; the
only runtime check on it is the total, which must be positive before it is
divided by (``infer.hpp:144``).

The entries of ``alpha`` are counts — concentrations, pseudo-counts — and not
probabilities. A row ``[1, 5, 1, 1]`` and a row ``[2, 10, 2, 2]`` describe the
same distribution; only the ratios matter, and the ratios are produced by
division at inference time (``infer.hpp:148``). The array is two-dimensional,
``[cells, K]``, exactly when conditioning dimensions exist: the update writes
``cell * k + bin`` (``update.hpp:216``), which is row-major indexing into such a
table, and falls back to a flat ``[K]`` row when there are none
(``update.hpp:218``).

One "cell" is one assignment of the conditioning dimensions, flattened into a
row index. The flattening is the usual row-major one:

.. math::
   :label: eq-cell

   c \;=\; \sum_{d=1}^{n} i_d \prod_{e>d} D_e ,

where :math:`i_d \in [0, D_d)` is the located index of dimension :math:`d` and
:math:`D_d` its size. ``ravel`` computes exactly this product-accumulate form
(``infer.hpp:36``).

The update
----------

``apply_feedback`` walks the selection set, maps each selected value to a support
index :math:`b` (``update.hpp:158``), and refuses the whole attribute when the
value is not in the support (``update.hpp:159``). A selection equal to the gate's
sentinel value is dropped before either write (``update.hpp:153``), so the
sentinel never accumulates count. For every selection that survives, two writes
may happen.

The first write moves the cell the observation locates:

.. math::
   :label: eq-update-alpha

   \alpha_{c,b} \;\leftarrow\; \alpha_{c,b} + 1 ,
   \qquad c = \mathrm{ravel}(i),

and it happens only when every observed and upstream dimension could be located
(``update.hpp:204``); the increment itself is a literal ``1.0f`` at
``update.hpp:216`` for the two-dimensional table and ``update.hpp:218`` for the
flat row.

The second write moves the fallback row:

.. math::
   :label: eq-update-m0

   m_b \;\leftarrow\; m_b + 1
   \qquad\text{unless } \mathtt{m0\_frozen} \text{ is declared.}

The guard is ``update.hpp:167`` and the write is ``update.hpp:170``. Two
properties of that write are easy to miss and both are load-bearing. It runs
before the cell is located, so a feedback whose observation is missing still
increments the fallback row; and it is guarded by a flag rather than by the
presence of a cell, so the two arrays are not updated together.

What ``m0_alpha`` is, and why freezing it matters
-------------------------------------------------

``m0_alpha`` is the distribution the attribute falls back to when the
observation cannot be located: the answer for "I do not know the conditions".
The safety argument of the whole engine is that this row is the declared
conservative distribution, so unknown input yields the safest output. If that
row learned from feedback, the argument would quietly invert: after enough
corrections the "unknown input" answer would be whatever the corrections
preferred, and the invariant would hold only until the first user disagreed with
it. Declaring ``m0_frozen`` is what separates the two: the observed cell
continues to learn (``alpha`` is untouched by the flag), while the
missing-observation answer stops moving. The claim ids
``f2-bayes-frozen-fallback`` and ``dishwasher_bayes-uniform-prior-fallback``
cover the two halves of that statement, and
``docs/sphinx/examples/apply_feedback.expected`` shows both: the frozen lane
answers ``glass40`` at every step, the unfrozen lane answers ``intensive70``
after a single call.

From a cell to a distribution
-----------------------------

``cell_dist`` turns a row of counts into a probability vector. First it
normalises:

.. math::
   :label: eq-posterior

   q_k \;=\; \frac{\alpha_{c,k}}{\sum_{j=1}^{K} \alpha_{c,j}} .

The denominator is accumulated at ``infer.hpp:141`` and the division is
``infer.hpp:148``; a non-positive total is refused as
``XPERT_ERR_STATE_CORRUPT`` (``infer.hpp:144``), because the normalisation
that must follow would divide by zero.

A cell may hold no evidence, in which case the fallback row is used instead:

.. math::
   :label: eq-cell-dist

   q^{(0)}_k \;=\;
   \begin{cases}
     \dfrac{m_k}{\sum_{j} m_j}, & \text{if } \mathrm{empty}(c) \text{ and } m \text{ exists},\\[2ex]
     \dfrac{\alpha_{c,k}}{\sum_{j} \alpha_{c,j}}, & \text{otherwise}.
   \end{cases}

The branch is taken at ``infer.hpp:132``, the fallback copy is
``infer.hpp:135``, and the ordinary branch is ``infer.hpp:140``.

"Empty" has a precise meaning here that is not "all counts are zero": a cell is
empty when all of its entries are equal (``infer.hpp:97``, comparison at
``infer.hpp:105``). A row of ``[3, 3, 3]`` is as empty as a row of ``[1, 1, 1]``,
because in both the evidence is uniform. A single feedback to any bin makes the
row non-uniform, and from that call onward the cell stops falling back.

Finally the legality mask is applied and the result renormalised:

.. math::
   :label: eq-mask

   r_k \;=\; \frac{q^{(0)}_k \, M_{c,k}}{\sum_{j} q^{(0)}_j \, M_{c,j}},
   \qquad M_{c,k} \in \{0, 1\},

with the multiplication at ``infer.hpp:157``, the zero-total refusal
``XPERT_ERR_STATE_CORRUPT`` at ``infer.hpp:160``, and the second division at
``infer.hpp:164``. The mask is applied after the posterior, not folded into it:
a count can be added to a masked bin and the mask still removes it here.

The decision
------------

Inference returns the largest entry of the masked, normalised vector:

.. math::
   :label: eq-decision

   \hat{y} \;=\; \mathrm{support}\!\left[\,\min\left\{k : r_k = \max_{j} r_j\right\}\,\right] .

The call is ``infer.hpp:1120``; the comparison lives in ``argmax_index`` and is
strict, so the scan keeps the first index of a tie (``infer.hpp:177``). The
order of the values is therefore part of the decision, and
``support.conservative_index`` is the declaration that says so: the uniform
builder writes it as zero (``uniform_model.hpp:146``), and the pack conformance
check refuses a model that declares any other index, because the uniform
fallback's argmax is ``support[0]`` and that value must be the conservative one
(``conformance.hpp:298``). Inference never reads the field — the tie rule
decides — but the declaration is what stops the ordering from being an accident
that a reordered category list could quietly reverse.

The gate is not part of the posterior
-------------------------------------

A gated attribute answers a different question, and the gate runs before any
distribution exists. ``eval_deterministic_gate`` is called at ``infer.hpp:865``;
``conditional_dist`` is called at ``infer.hpp:876``, after it. The composition
is piecewise, not a probability:

.. math::
   :label: eq-gate

   \hat{y} \;=\;
   \begin{cases}
     \text{abstain}, & \text{the gate's field is missing or unavailable},\\
     \mathtt{else\_value}, & \text{the predicate is false},\\
     \arg\max_k r_k, & \text{the predicate is true},
   \end{cases}

where :math:`\arg\max_k r_k` is the rule of :eq:`eq-decision`, the predicate is
the ``positive_when`` triple evaluated by ``infer.hpp:742``, a missing field and
an unavailable wrapper both refuse at ``infer.hpp:752`` and ``infer.hpp:756``,
and a closed gate returns the sentinel with probability one at ``infer.hpp:872``
without consulting ``alpha`` at all. An open gate prepends the same sentinel
with probability zero (``infer.hpp:885``), so it cannot win. The uniform
fallback cannot leak into a closed gate, and the predicate is schema rather than
a count, so learning cannot open one.

Missing observations
--------------------

``conditional_dist`` decides three cases, and the third is not a distribution at
all:

.. math::
   :label: eq-missing

   D(\mathrm{obs}) \;=\;
   \begin{cases}
     \mathrm{cell\_dist}\!\left(\mathrm{ravel}(i)\right),
       & \text{no dimension missing},\\[1ex]
     \mathrm{m0\_fallback}(\mathrm{obs}),
       & \text{missing} \neq \emptyset \text{ and every rule is } \mathtt{m0\_fallback},\\[1ex]
     \text{abstain } (\mathtt{XPERT\_ERR\_FEEDBACK\_RANGE}),
       & \text{some rule is } \mathtt{safe\_abstain} \text{ or empty}.
   \end{cases}

The single-cell branch is ``infer.hpp:733``, taken when there is no upstream
dimension (``infer.hpp:721``); the fallback branch is ``infer.hpp:709``; the two
refusals are ``infer.hpp:701`` and ``infer.hpp:704``. The fallback branch does
not merely copy ``m0_alpha``: it takes the minimum of the mask over every value
of the missing dimensions, so only bins legal under all of them survive
(``infer.hpp:417``). A dimension declared without a rule is
not "probably fine"; it is an abstention, and the caller sees a null answer.

Two qualifications keep the case analysis honest. A gated or conditioned
attribute may hold an upstream dimension, in which case the present-observation
branch is not one cell but an average of cells weighted by the upstream
distribution (``infer.hpp:735``). And the request validator refuses a missing
hard dimension before ``conditional_dist`` is reached at all
(``infer.hpp:1042``), so the three cases above are the cases that survive
validation.

How many observations move the argmax
-------------------------------------

The update and the decision together give a crossover that can be computed
exactly. Take a cell whose row is uniform at one, inject an expert prior of
strength :math:`s` on bin :math:`k^\star` — ``inject_direct_prior`` writes
``base_prior + prior_strength`` at the preferred index and ``base_prior``
everywhere else (``prior.hpp:30``) — and then feed the rival bin :math:`b`
repeatedly. After :math:`n` calls the rival holds :math:`1 + n` and the
preferred bin holds :math:`1 + s`. Because the comparison of :eq:`eq-decision`
is strict, the rival wins only when

.. math::
   :label: eq-crossover

   1 + n \;>\; 1 + s
   \quad\Longleftrightarrow\quad
   n \;>\; s
   \quad\Longrightarrow\quad
   n_{\min} \;=\; \lfloor s \rfloor + 1 .

The inequality is the increment of :eq:`eq-update-alpha` (``update.hpp:216``)
read against the strict comparison of :eq:`eq-decision` (``infer.hpp:177``).
Equality is a tie, and a tie goes to the lower index, so :math:`n = s` still
answers the preferred value. The fixture in
``docs/sphinx/examples/apply_feedback.expected`` is the check: with
``prior_strength = 4`` the row starts at ``[1 5 1 1]``, and the rival
``intensive70`` at index 3 needs :math:`4 + 1 = 5` calls. At ``n = 4`` the row is
``[1 5 1 5]``, a tie between index 1 and index 3, and the answer is still
``eco50``; at ``n = 5`` the row is ``[1 5 1 6]`` and the answer is
``intensive70``. Five calls, not one, and not six.

The same inequality explains the other lanes of the fixture: with no expert
prior, :math:`s = 0`, so one call suffices; and with ``m0_frozen`` false the
fallback row starts uniform, so a single call moves it as well.

What one call costs
-------------------

The counts live in the model and are loaded once; a feedback rewrites them in
place and copies nothing (``model.hpp:13``). Inference is where allocation
happens: ``infer`` declares a ``std::map<std::string, AttrDist>`` for the
per-attribute results (``infer.hpp:1099``), and each ``cell_dist`` call builds a
``std::vector<float>`` for the distribution (``infer.hpp:145``). The header's
own note says the same thing: no fixed-size array appears in it
(``infer.hpp:13``). The Bayesian path is therefore not allocation-free, and this
page does not claim it is; :doc:`../framework/cost-model` states which
entry point allocates what, and nothing in the repository measures the total for
one inference call.

What this page does not claim
-----------------------------

It does not claim that the posterior converges, that the counts are independent
observations, or that the argmax is correct — a count records a correction, not
a truth, and the fixture shows the arithmetic of the update rather than the
quality of the answer. It does not claim the equations above are the only
computation in the path: the gate, the mask, the upstream marginalisation and
the request validator each add a branch, and each is cited where it appears. It
does not restate the limits that :doc:`../evidence/boundaries` lists with their
pins.
