Bayesian engine
===============

The adaptive engine: a model and an observation go in, a distribution comes out.
Explicit feedback updates the posterior, or is refused with an error.

This group serves
-----------------

Read this page when you load a model file, ask it for a recommendation, or apply
feedback to it. The nine skeletons shipped with the library are declared in this
shape; the model they produce is a uniform prior, not a trained one.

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
failing attribute produced (``infer.hpp:1025``).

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
     - float32 or int32, little-endian, row-major (``model.hpp:23``)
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
     - three empty objects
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
Bayesian list carries nine (``domain_list.hpp:33``, ``domain_list.hpp:40``).

When it says no
---------------

.. list-table::
   :header-rows: 1
   :widths: 28 42 30

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_MODEL_SCHEMA``
     - the model file cannot be opened or is too short (``model.cpp:45``), or the header JSON does not parse
     - check the path and that the file is a whole model.bin, not a truncated copy
   * - ``XPERT_ERR_MODEL_SHAPE``
     - the header parsed but lacks a required member such as the attribute list (``model.cpp:89``)
     - regenerate the model with the tool that wrote it; do not hand-edit the header
   * - ``XPERT_ERR_FEEDBACK_RANGE``
     - a required observation is absent or outside its vocabulary (``infer.hpp:977``), or a feedback value is not in the target's support
     - supply a value the vocabulary contains, or mark the dimension as one that may fall back
   * - ``XPERT_ERR_FEEDBACK_INCONSISTENT``
     - the selections contradict each other structurally (``update.hpp:138``)
     - drop or correct one selection; a whole feedback is refused, not repaired
   * - ``XPERT_ERR_STATE_CORRUPT``
     - a stored distribution sums to zero or otherwise cannot be normalised (``infer.hpp:127``)
     - reload the model, or rebuild the prior; the stored state, not the request, is the problem

The enum declares more codes than this engine returns today.
``XPERT_ERR_MODEL_VERSION``, ``XPERT_ERR_STATE_VERSION`` and ``XPERT_ERR_STATE``
have no producer in this library, so a caller branching on one of them branches
on a case that does not arise yet.

What this group does not do
---------------------------

- It does not train. Feedback moves counts in a model that was already
  delivered; nothing here fits a model from a corpus.
- It does not promise that a skeleton is calibrated. The nine shipped packs are
  uniform priors, and their outputs are not validated for effectiveness.
- It does not list internals: the parsing and normalisation helpers are outside
  the contract.
- It does not promise cycle counts or accuracy.

Related
-------

- the values a recommendation is built from: :doc:`core`
- why the two engines are separate: :doc:`../framework/engines`
- the model format at a glance: :doc:`../framework/api-surfaces`

Three claim ids cover part of this page. ``bayes-golden-kat`` covers agreement
with the recorded reference values. ``f2-bayes-frozen-fallback`` covers the
split between a learned cell and the fixed missing-observation fallback.
``dryer-bayes-skeleton`` covers the fact that a delivered pack is a
uniform-prior schema rather than a trained model. No claim in the ledger covers
``Array``, ``Attribute`` or ``Json`` as shapes; those are read from
``model.hpp`` and ``json.hpp``.
