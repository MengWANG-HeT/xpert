The Bayesian engine
===================

This chapter answers what the Bayesian engine computes, what a model file must
contain before it can answer, and what one feedback call changes. It does not
answer which engine suits a decision — that is :doc:`../guides/choose-engine` —
and it does not claim that any model delivered with this library has been
trained.

Why a second engine exists
--------------------------

A rule pack is a table somebody wrote down: the same observation follows the same
branch, and the rule engine's adaptation step is an empty body (``rule.hpp:96``),
so feedback changes nothing and reports nothing. That is right for a policy that
can be stated; "glass and thin plastic never go above fifty degrees" is a
sentence, and a table can hold it.

Some decisions are not sentences. Which programme a household picks, and at
which temperature, is a preference: nobody can declare the number, but the
corrections can be counted. A table cannot hold a preference nobody has expressed
yet. The Bayesian engine keeps a table of counts per target attribute and adds
one to the count for the chosen value when somebody corrects an answer
(``update.hpp:188``). It does not reason; it counts, and the counts are the whole
learned state (``model.hpp:13``).

The method in this library's vocabulary
---------------------------------------

For one target attribute the model holds a distribution over that attribute's own
output values, conditional on the dimensions its schema names. These are the
names the code uses; :doc:`../framework/glossary` defines each in one sentence.

.. list-table:: The method, in the code's terms
   :header-rows: 1
   :widths: 20 48 32

   * - Term
     - What it is here
     - Where it is written
   * - target attribute
     - one predicted field, with its own output vocabulary
     - ``model.hpp:63``, ``model.hpp:67``
   * - dimension
     - one conditioning field: a name, a source, a value type and a domain
     - ``model.hpp:66``
   * - cell
     - one combination of dimension values, flattened into a row index
     - ``infer.hpp:33``
   * - ``alpha``
     - the dense table: one row per cell, one entry per output value
     - ``infer.hpp:116``
   * - ``m0_alpha``
     - the row used when a cell is empty or a dimension may fall back
     - ``infer.hpp:128``
   * - ``mask``
     - a 0/1 legality table, multiplied into the row and renormalised
     - ``infer.hpp:152``
   * - feedback
     - one increment per selected attribute, in one row
     - ``update.hpp:234``

The row is a prior in the technical sense: a vector of positive concentrations,
one per output value (``model.hpp:67``, ``infer.hpp:116``). In a freshly built
model every entry is one (``uniform_model.hpp:182``). Inference normalises the
row — or the fallback row, when the row is empty — multiplies by the legality
mask, and normalises again (``infer.hpp:152``). A feedback adds one to one entry
when the cell can be located (``update.hpp:234``): the conjugate update for a
categorical likelihood, where the concentration vector is the parameter. The
decision is the largest entry (``infer.hpp:174``), compared strictly, so a tie
keeps the lower index (``infer.hpp:177``).

One decision, step by step
--------------------------

The pipeline is the same for every target. :doc:`../reference/bayes` lists the
entry points and their failure codes; this is the order of the work.

#. The request is validated against each attribute's schema, not a domain name
   (``infer.hpp:1011``); only sources beginning ``observed`` are checked
   (``infer.hpp:1022``), and a ``m0_fallback`` dimension may be absent or out of
   vocabulary (``infer.hpp:1030``).
#. Targets run in ``topology_order``, so one may condition on an earlier one
   (``infer.hpp:1100``).
#. The gate is evaluated **before** any distribution is built
   (``infer.hpp:865``). A closed deterministic gate returns only its sentinel
   value, with probability one, and a gate whose observation is missing marks
   the field invalid — both without modelling the attribute at all
   (``infer.hpp:871``). A probabilistic gate reads the upstream attribute's
   distribution instead, and an upstream that abstained makes this one abstain
   (``infer.hpp:825``).
#. Only a field that applies is modelled. Each observed dimension is located
   (``infer.hpp:675``); one that cannot be located either continues on its
   stored fallback prior or aborts, per its declared rule (``infer.hpp:701``).
#. With no upstream dimension the single row is read (``infer.hpp:733``); with
   upstream dimensions the answer is mixed over their distributions
   (``infer.hpp:735``).
#. The distribution is normalised and the mask removes the values the physics
   forbids (``infer.hpp:148``, ``infer.hpp:152``).
#. The value is the largest entry of the final distribution (``infer.hpp:1120``);
   an abstaining attribute is returned as null, not as an error
   (``infer.hpp:1114``).

When this engine is the right choice
------------------------------------

Choose it when the decision is a preference you can observe and correct, and an
empty model is an acceptable start; :doc:`../guides/choose-engine` counts where
the two engines disagree.

The sentence to keep is this: a uniform prior is not a trained model. Every cell
of a freshly built model holds the same count (``uniform_model.hpp:182``), so
every prediction comes from the fallback row (``infer.hpp:128``) and the mode
cannot leave the first declared value (``infer.hpp:177``). The model is valid,
loadable and answerable; it has learned nothing.
:doc:`../guides/load-a-bayes-model` shows how to load one, and
:doc:`../guides/apply-feedback` the first call that changes it.

What the next two pages cover
-----------------------------

.. list-table:: The chapter
   :header-rows: 1
   :widths: 30 70

   * - Page
     - Question it answers
   * - :doc:`the-model`
     - what the artefact is: the schema, the two count arrays, what the loader
       checks, the uniform builder, and the identity of the pinned file
   * - :doc:`learning-from-feedback`
     - what one feedback changes, how the increment is computed, where the call
       fails without saying so, and what a single call does not prove
   * - :doc:`../reference/bayes`
     - the entry points, their inputs and their error codes
   * - :doc:`../evidence/boundaries`
     - every limit this method carries, with the assertion or the absence that
       pins it

What this page does not claim
-----------------------------

It does not claim that the Bayesian engine is more accurate than the rule engine,
or that answers improve as counts accumulate: no page of this site reports an
accuracy for either. It does not claim an answer is stable across feedback — the
arrays are rewritten in place (``model.hpp:13``). It does not claim the inference
path is allocation-free: every function in that header is inline and builds its
distributions and candidate lists in ``std::vector`` and ``std::map``
(``infer.hpp:13``), and no allocation reading exists for that path. It does not
repeat the limits that :doc:`../evidence/boundaries` lists with their pins.
