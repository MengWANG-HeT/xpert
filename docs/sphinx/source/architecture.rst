Architecture: observation, decision, feedback
=============================================

This page answers where each stage of the loop lands in code, and which surface
can reach it. It does not answer what a pack must declare — that is
:doc:`reference/pack` — and it does not restate the headers or the error
families, which belong to :doc:`../framework/api-surfaces`.

The loop in one table
---------------------

.. list-table::
   :header-rows: 1
   :widths: 14 30 30 26

   * - Stage
     - What moves
     - The call that carries it
     - Defined at
   * - Observe
     - the host supplies named fields with a modally attached value; the
       container refuses a new name past its capacity
     - ``Observation::set``
     - ``observation.hpp:54``
   * - Parse
     - the rule path turns an observation into the domain's own request; a
       refusal is returned, never repaired
     - ``RulePack::parse``
     - ``rule.hpp:73``
   * - Decide
     - the rule path writes a partial assignment over the output vocabulary,
       into the engine's own buffer
     - ``RulePack::write_decision``
     - ``rule.hpp:78``
   * - Decide
     - the Bayesian path produces one distribution per target, in the model's
       declared order, and takes each mode
     - ``bayes::infer``
     - ``infer.hpp:1025``
   * - Act
     - the caller reads the fields, or one label string through the C ABI, and
       decides what to do; nothing here acts
     - ``Decision``; ``xpert_rule_decide``
     - ``decision.hpp:83``, ``bridge.cpp:387``
   * - Feedback
     - what happened goes back as evidence and edits the model in place; the
       next decide sees it
     - ``bayes::apply_feedback``
     - ``update.hpp:132``

The last row is the edge back to the fourth: feedback changes the model that
the next inference reads, and that is the whole of the closure. On the rule path
the edge does not exist — ``adapt`` is an empty body, so feedback handed to that
engine is discarded while the class still satisfies the interface
(``rule.hpp:94``, and the header says so at ``rule.hpp:9``).

There is no diagram on this page: every cell above is a pointer the citation
gate re-checks on every run, and a drawing of the same six boxes would be a
second copy of the table that nothing re-checks.

Three surfaces into the same loop
---------------------------------

.. list-table::
   :header-rows: 1
   :widths: 20 52 28

   * - Surface
     - Reaches
     - Does not reach
   * - C++ templates
     - every stage on one rule pack: decide, the no-op adapt, state out and in,
       manifest (``rule.hpp:72``, ``rule.hpp:97``, ``rule.hpp:103``)
     - the Bayesian model through this class; inference is a free function
       (``infer.hpp:1025``)
   * - C ABI
     - decide by index for any pack that declares a shape
       (``bridge.cpp:387``); one domain entry for the washing machine
       (``bridge.cpp:201``); infer, adapt and state on a loaded handle
       (``bridge.cpp:272``, ``bridge.cpp:315``, ``bridge.cpp:330``,
       ``bridge.cpp:343``); the manifest (``bridge.cpp:358``)
     - the typed ``Feedback`` channel: the C edge takes text and parses it
       (``bridge.cpp:315``)
   * - Python
     - what the C ABI reaches; the indexed entry exists so that callers other
       than C++ can decide packs other than the washing machine
       (``xpert_api.h:66``)
     - anything the C ABI cannot reach

The three surfaces are not three implementations. The C ABI's entry points
dispatch into the same templates and free functions a C++ caller uses
(``bridge.cpp:387``, ``bridge.cpp:272``), which is why the codes and the shapes
are the same on all three and the only differences are the ones in the table.

The rule path
-------------

The rule engine is one template over a pack, and its decide is three calls
(``rule.hpp:72``). Three things about the result are worth knowing before you
build on it.

The decision borrows the engine's own buffer, so a second ``decide`` on the same
engine overwrites the fields the earlier decision still refers to
(``rule.hpp:11``). Copy what you need to keep.

An overflow is refused rather than trimmed: a pack that reports more fields than
the buffer holds gets ``XPERT_ERR_RANGE`` instead of a short answer that looks
complete (``rule.hpp:88``).

State is nominal on this path. ``export_state`` reports schema version 1 with an
empty byte range, and ``import_state`` ignores what it is given
(``rule.hpp:97``, ``rule.hpp:100``).

The Bayesian path
-----------------

Inference validates the request once, then walks the model's declared target
order and asks for one conditional distribution per target
(``infer.hpp:1026``, ``infer.hpp:1032``). An empty cell falls back to the stored
missing-observation prior (``infer.hpp:115``); a target whose distribution cannot
be formed becomes null in the output instead of failing the whole call
(``infer.hpp:1047``), which is the shape of an abstention on this path.

Of these six stages, the feedback edge is the only one that writes to the
model. ``apply_feedback`` edits it as it iterates and has no rollback, so a call
that returns an error can still have changed the earlier attributes
(``update.hpp:11``). A model is loaded once and rewritten in place; nothing
copies it before editing (``model.hpp:13``).

What the loop does not do
-------------------------

- It does not act. The library returns a recommendation, and the control layer
  outside it decides whether the appliance moves.
- It does not enforce a safety limit. A role is a type plus a manifest string,
  and the manifest's copy is not read by any check (``thresholds.hpp:25``,
  ``manifest.hpp:9``).
- It does not make the rule path learn. The edge is a no-op there
  (``rule.hpp:94``).
- It does not make feedback transactional, and it does not give a decision a
  lifetime longer than the next call (``update.hpp:11``, ``rule.hpp:11``).
- It does not run itself. The one component that looks like timing only returns
  a duration; nothing is delayed unless the caller waits (``pacing.hpp:9``), and
  when to observe, decide and feed back is the host's policy.

What this page does not claim
-----------------------------

Two claim ids cover part of this page. ``interface-split-is-declared`` covers the
split: the rule engine implements the interface on its pack's behalf and the
Bayesian side does not implement it at all. ``f2-rule-decidable-from-c`` covers
the indexed C entry: a delivered rule pack can be decided from C without a
wrapper per domain. No claim in the ledger covers the composition of the loop,
the borrow in ``rule.hpp``, the null abstention, or the absence of rollback —
those are read from the headers.

This page does not claim that the loop runs by itself, that the rule engine
learns from feedback, or that any stage enforces a safety limit. It claims only
which call carries each stage, and where that call is defined.
