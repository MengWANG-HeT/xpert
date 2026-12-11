Bayesian engine
===============

The adaptive engine: a model and an observation go in, a distribution comes out.
Explicit feedback updates the posterior, or is refused with an error.

This group serves
-----------------

Read this page when you load a model file, ask it for a recommendation, or apply
feedback to it. The nine Bayesian packs shipped with the library are declared in
this shape; the model they produce is a uniform prior, not a trained one.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 24 22 22 32

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``load_model``
     - a file path
     - ``Expected<Model>``
     - ``XPERT_ERR_MODEL_SCHEMA`` when the file cannot be read or its header is malformed; ``XPERT_ERR_MODEL_SHAPE`` when the parsed header lacks a field the loader requires
   * - ``load_model_bytes``
     - the same bytes in memory
     - ``Expected<Model>``
     - the same two codes, for the same reasons
   * - ``serialize_model``
     - a ``Model``
     - the model bytes
     - cannot fail; it walks the parsed structure and writes it out
   * - ``infer``
     - a ``Model`` and an ``InferenceRequest``
     - ``Expected<Recommendation>``
     - ``XPERT_ERR_FEEDBACK_RANGE`` when a required observation is missing or outside its vocabulary; the per-attribute error otherwise
   * - ``infer_attribute``
     - a ``Model``, the observation, and one target name
     - ``Expected<AttrDist>``
     - ``XPERT_ERR_STATE_CORRUPT`` when the stored distribution cannot be normalised
   * - ``apply_feedback``
     - a mutable ``Model`` and a ``BayesFeedback``
     - ``xpert_err_t``
     - ``XPERT_ERR_FEEDBACK_INCONSISTENT`` for a contradictory selection, ``XPERT_ERR_FEEDBACK_RANGE`` for a value outside the support, ``XPERT_ERR_MODEL_SHAPE`` for an unknown target
   * - ``inject_direct_prior``
     - an ``Array``, a cell, a preferred index and two weights
     - nothing
     - cannot fail; a loop of writes into an array the caller owns
   * - ``parse_json``
     - JSON text
     - ``Expected<Json>``
     - ``XPERT_ERR_MODEL_SCHEMA`` on any syntax the parser rejects

``infer`` validates the request first and then walks ``topology_order``; a
failure at either stage is returned as-is, so the code you see is the one the
failing attribute produced (``infer.hpp:1102``).

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 20 32 26 22

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - ``Array``
     - a dtype tag, a shape, and float or int32 payload
     - float32 or int32, little-endian, row-major (``model.hpp:29``)
     - an empty shape with empty payload
   * - ``Model``
     - schema and model versions, shared vocabularies, an order, the attributes
     - versions are format strings, not the library version
     - empty strings, empty order, no attributes
   * - ``Attribute``
     - one target's model kind, condition schema, support, gate, constraints and arrays
     - the arrays carry the prior counts
     - all fields empty, so the attribute cannot be evaluated
   * - ``Recommendation``
     - recommended values, per-target option lists, full distributions
     - no unit; the domain's output vocabulary defines each value
     - three nulls until ``infer`` fills them
   * - ``BayesFeedback``
     - the observed conditions, the chosen values, the values that were recommended
     - no unit
     - empty observation, no selections
   * - ``Json``
     - a ``Kind`` tag plus the matching payload
     - no unit; numbers keep integer and float apart
     - ``Kind::Null``

Every Bayesian pack delivered with the library builds a uniform prior over its
support: the counts start equal, so an unseen cell falls back to that same
distribution (claim ``dryer-bayes-skeleton``). Nine domains have such a pack and
the tenth, washing machine, does not, because its Bayesian side is a runtime
model file rather than a compiled schema — the rule list carries all ten and the
Bayesian list carries nine (``domain_list.hpp:39``, ``domain_list.hpp:49``).

Missing observations
--------------------

A dimension of `condition_schema` says what to do when its field does not
arrive, in a `missing_rule` member. The library recognises **one** value that
changes the answer:

.. list-table::
   :header-rows: 1
   :widths: 24 28 28 20

   * - `missing_rule`
     - the field is absent
     - the field is sent but cannot be placed
     - vocabulary check
   * - ``"m0_fallback"``
     - accepted; the attribute falls back to its `m0_alpha` array
     - accepted; the locator answers ``-1`` and it is the same fallback
     - skipped
   * - anything else, including nothing
     - ``XPERT_ERR_FEEDBACK_RANGE``
     - ``XPERT_ERR_FEEDBACK_RANGE``
     - enforced

`validate_request` reads the rule at ``infer.hpp:1029`` and turns exactly one
string into permission — ``soft`` is ``rule == "m0_fallback"``
(``infer.hpp:1030``). An absent field on a dimension that is not soft is refused
there (``infer.hpp:1042``), and a dimension carrying `binarize_members` skips the
same check for a different reason (``infer.hpp:1044``). Where a check does run, a
categorical has to be a member of ``shared.vocabularies[domain]``
(``infer.hpp:1070``, ``infer.hpp:1081``), and a binned value has to satisfy
``lo < v <= hi`` against the first and last edge: the lower edge itself is not a
usable value, the upper one is (``infer.hpp:1064``). Only a dimension whose
`source` begins with `observed` is checked at all; an `upstream` dimension is
not (``infer.hpp:1022``).

Two cases the schema's own comment describes as three
-----------------------------------------------------

The comment above `validate_request` names three cases — `m0_fallback`,
`safe_abstain`, and a default it calls `weight_missing`. Two of them are the
same case:

- **`safe_abstain` and an absent `missing_rule` are refused identically.** The
  fallback compares against the literal ``"safe_abstain"`` (``infer.hpp:701``)
  and against the empty string (``infer.hpp:704``), and both return
  ``XPERT_ERR_FEEDBACK_RANGE`` — as `validate_request` does for both. A model
  that writes `safe_abstain` and one that writes nothing cannot be told apart
  by their behaviour.
- **The value** ``"weight_missing"`` **is not a literal this library compares.** It is the
  name the fallback gives its own empty-string branch, so writing it as a
  *value* reaches neither named branch: `validate_request` treats it as strict,
  because it is not `m0_fallback`, while `conditional_dist` treats it as soft,
  because it is not `safe_abstain` and not empty. `infer` and `apply_feedback`
  validate first (``infer.hpp:1094``, ``update.hpp:149``) and refuse;
  `infer_attribute` does not validate (``infer.hpp:796``) and falls back. The
  same model file answers differently depending on which entry point you call.

Both statements were measured rather than read off the comment. With a
one-attribute categorical model and the observation absent: `m0_fallback`
passes `validate_request` and `conditional_dist` returns the `m0_alpha`
distribution; absent, `safe_abstain` and `weight_missing` all return
`XPERT_ERR_FEEDBACK_RANGE` from `validate_request`; and `conditional_dist`
refuses the first two while returning the fallback for `weight_missing`.

When it says no
---------------

.. list-table::
   :header-rows: 1
   :widths: 28 42 30

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_MODEL_SCHEMA``
     - the file cannot be opened (``model.cpp:54``), or is shorter than the four-byte length prefix (``:61``), or the prefix ends past the file (``:81``), or the header is not JSON (``:89``)
     - check the path and that the file is a whole model.bin, not a truncated copy
   * - ``XPERT_ERR_MODEL_SHAPE``
     - the header parsed but a required member is missing or the wrong type, such as the attribute list (``model.cpp:99``)
     - regenerate the model with the tool that wrote it; do not hand-edit the header
   * - ``XPERT_ERR_FEEDBACK_RANGE``
     - a required observation is absent or outside its vocabulary (``infer.hpp:1042``), or a feedback value is not in the target's support
     - supply a value the vocabulary contains, or mark the dimension as one that may fall back
   * - ``XPERT_ERR_FEEDBACK_INCONSISTENT``
     - the selections contradict each other structurally (``update.hpp:155``)
     - drop or correct one selection; a whole feedback is refused, not repaired
   * - ``XPERT_ERR_STATE_CORRUPT``
     - a stored distribution sums to zero or otherwise cannot be normalised (``infer.hpp:145``)
     - reload the model, or rebuild the prior; the stored state, not the request, is the problem

The enum declares more codes than this engine returns today.
``XPERT_ERR_MODEL_VERSION``, ``XPERT_ERR_STATE_VERSION`` and ``XPERT_ERR_STATE``
have no producer in this library, so a caller branching on one of them branches
on a case that does not arise yet.

What this group does not do
---------------------------

- It does not train. Feedback moves counts in a model that was already
  delivered; nothing here fits a model from a corpus.
- It does not promise that an example pack is calibrated. The nine shipped packs
  are uniform priors, and their outputs are not validated for effectiveness.
- It does not list internals: the parsing and normalisation helpers are outside
  the contract.
- It does not promise cycle counts or accuracy.

Related
-------

- the values a recommendation is built from: :doc:`core`
- why the two engines are separate: :doc:`../framework/engines`
- the model format at a glance: :doc:`../reference/api`

Three claim ids cover part of this page. ``bayes-golden-kat`` covers agreement
with the recorded reference values. ``f2-bayes-frozen-fallback`` covers the
split between a learned cell and the fixed missing-observation fallback.
``dryer-bayes-skeleton`` covers the fact that a delivered pack is a
uniform-prior schema rather than a trained model. No claim in the ledger covers
``Array``, ``Attribute`` or ``Json`` as shapes; those are read from
``model.hpp`` and ``json.hpp``.
