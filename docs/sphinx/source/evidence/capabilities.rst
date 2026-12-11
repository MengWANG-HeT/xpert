What each capability owes
=========================

This page answers one question per capability: what it says when it fails, what
it refuses before it starts, what it does not cover, which invariant it must
keep, and what would go red if any of those changed. It does not ask whether a
capability is strong. A capability with no diagnostic channel is one whose
failure cannot be seen from outside, and that is a property this page can check
while "strong" is not.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer adding a capability, or a reviewer asking what one still owes
     - **Question**
     - what must a capability carry before it may be written down?
   * - **Before you start**
     - ``include/xpert/core/decision.hpp``, ``include/xpert/core/error.hpp``,
       and the gate docstrings under ``.github/project/``
     - **After this page**
     - you can name the cell a new capability has not filled, and say whether it
       is a gap or a non-applicability
   * - **Evidence**
     - ``rule-engine-zero-heap``, ``bounded-containers-refuse``,
       ``bayes-golden-kat``, ``interface-split-is-declared``,
       ``f2-rule-decidable-from-c``
     - **Out of range**
     - whether the answers are right; that is :doc:`/compliance/evidence` and
       :doc:`/evidence/verification`

Why a capability has to pay
---------------------------

Two defects are invisible to prose. A capability that cannot say "I did not
converge" returns the same value for zero and for unknown. A capability that
cannot refuse a contradictory configuration falls back to a default and looks
like it worked. Both compile, both pass a smoke test, and neither is visible in
a page that lists what the library can do.

A capability is described by what it will not accept, which is why the table
below has no column for outcomes.

The ledger
----------

.. list-table:: One row per capability; a cell is a pointer, never a rating
   :header-rows: 1
   :widths: 13 19 19 23 14 12

   * - Capability
     - Diagnostic channel
     - Admission
     - Boundary
     - Invariant
     - Pinned by
   * - **Rule evaluation**
     - ``Origin`` and ``Certainty`` on every ``FieldValue`` (``decision.hpp:87``);
       a transport failure is a code (``rule.hpp:70``)
     - a pack's own error is passed through unchanged (``rule.hpp:76``)
     - "retry" and "split" are domain fields, not error codes (``rule.hpp:53``)
     - a reported count past the buffer is refused, not capped (``rule.hpp:89``)
     - ``Bounds.RuleEnginePassesThroughAPacksOwnRefusal``
   * - **Zero-allocation rule path**
     - todo -- the object file either holds an allocator symbol or it does not,
       and no run-time channel reports one
     - na -- nothing is admitted or refused at run time
     - the probe covers the engine object, not the archive (``heap_gate.py:11``)
     - no allocator symbol, and identical bytes twice (``heap_gate.py:17``)
     - ``rule-engine-zero-heap``
   * - **Bayesian inference**
     - ``Certainty::Fallback`` and ``Abstain``, plus a refusal on abstention
       (``infer.hpp:506``)
     - a hard dimension that is absent or outside its vocabulary is refused
       (``infer.hpp:9``)
     - the same warning: a ``m0_fallback`` dimension is not checked at all
       (``infer.hpp:9``)
     - a frozen fallback does not learn while the cell does (``update.hpp:13``)
     - ``bayes-golden-kat``
   * - **Feedback update**
     - ``XPERT_ERR_FEEDBACK_INCONSISTENT`` for a contradictory selection
       (``update.hpp:139``)
     - a selection outside the vocabulary is refused (``update.hpp:160``)
     - a later error leaves earlier attributes already incremented
       (``update.hpp:11``)
     - one call increments each attribute exactly once (``update.hpp:13``)
     - ``BayesUpdate.JunkSelectionIsRejectedRatherThanSilentlyDropped``
   * - **Threshold roles**
     - ``XPERT_ERR_ROLE`` (``thresholds.hpp:35``)
     - ``Preference`` cannot instantiate the frozen template (``thresholds.hpp:47``)
     - todo -- the run-time guard has no caller (``thresholds.hpp:9``)
     - ``expected()`` equals ``fallback()`` until the first update
       (``thresholds.hpp:81``)
     - ``ThresholdRole.SafetyAndEngineeringRejectUpdate``
   * - **Fixed-capacity input**
     - ``XPERT_ERR_RANGE`` from the guard (``observation.hpp:64``)
     - the guard runs before the append, so the overflow never reaches the
       container (``observation.hpp:64``)
     - capacity is fixed at compile time; there is no grow path
       (``bounds_gate.py:29``)
     - the proving test names the capacity symbol (``bounds_gate.py:39``)
     - ``Bounds.ObservationRefusesTheFieldPastItsCapacity``
   * - **Pack conformance**
     - todo -- findings go to ``skipped`` and ``ok()`` ignores it
       (``conformance.hpp:9``)
     - a member a pack does not implement is reported, not failed
       (``conformance.hpp:210``)
     - a reference-aligned pack returns before the detailed checks record
       anything, so a checked report and an unchecked one differ only in ``failures``
       (``conformance.hpp:11``)
     - a declared dimension product that disagrees with the case count fails
       (``conformance.hpp:204``)
     - ``Conformance.IncompletePacksAreNamedNotSilent``
   * - **C ABI**
     - an ``xpert_err_t`` return, and ``xpert_err_str`` for its name
       (``xpert_api.h:40``)
     - a null argument is refused before any work (``bridge.cpp:389``)
     - an unregistered pack id falls through to ``XPERT_ERR_RANGE``
       (``bridge.cpp:152``)
     - a wrong dimension count is refused, not clamped (``bridge.cpp:104``)
     - ``F2Abi.WrongDimensionCountAndUnknownPackAreRefused``
   * - **Platform primitives**
     - todo -- neither call returns a status, so a port that never supplied them
       reads like one that did (``clock.hpp:9``)
     - na -- nothing is validated; both functions take their arguments and return
     - the pacing call returns a duration, so nothing is delayed unless the
       caller waits (``pacing.hpp:9``)
     - the object starts disabled, and a seed of zero becomes one so two
       like-seeded objects stay repeatable (``pacing.hpp:11``)
     - ``ResponsePacing.SeedReproducesSequence``
   * - **State export and import**
     - ``XPERT_ERR_STATE_CORRUPT`` for a malformed blob (``infer.hpp:145``)
     - todo -- the rule engine's import accepts any blob
     - the rule engine exports an empty range and compares no version
       (``rule.hpp:104``)
     - a state blob is a version and a byte view, and nothing else
       (``decision.hpp:117``)
     - ``AdaptiveRollback.BayesSerializeRoundTripPreservesAlpha``

How to read a cell
------------------

Four forms appear, with four meanings:

- **A test id.** An assertion exists under that name and a reviewer can open it.
  A claim id in the last column is the same idea with one extra hop: the claim
  names the gate that re-reads the code.
- ``none -- reason``. **Nothing is known to be missing on that axis**, and the
  reason has to stand alone. It needs a claim at level 3 or above
  (``claim_gate.py:15``), and no row in the table earns it today.
- ``na -- reason``. **The axis does not apply**; a structural property has no
  run-time refusal to show.
- ``todo -- reason``. **A known hole, written down.** It is a defect with a
  name, and the cells below are the page's findings.

The cells that read todo
------------------------

Each of these is a capability whose failure a caller cannot observe, and each
one costs something specific:

- **A rule-path allocation has no run-time channel** (``heap_gate.py:11``). The
  answer exists at build time and nowhere else; on a running part an allocation
  is silent.
- **The conformance report can be green and empty** (``conformance.hpp:9``).
  ``ok()`` ignores ``skipped``, so a pack implementing none of the optional
  members reports as fine while the checks that never ran count for nothing.
- **The run-time threshold guard has no caller** (``thresholds.hpp:9``). A code
  path that expects ``XPERT_ERR_ROLE`` at run time will not get one.
- **A platform port can be missing and look present** (``clock.hpp:9``). A
  fallback that returns zero reads exactly like a clock that works.
- **A rule-engine import reads nothing** (``rule.hpp:104``). ``void`` leaves no
  channel for a refusal even if the check were added.

The E1–E4 view of these same capabilities is a separate artifact,
``docs/evidence-matrix.md``; this page asks what each one owes, not how hard its
evidence is. The four gaps that no tooling can close are not repeated here —
they are on :doc:`/compliance/evidence`.

Related
-------

- the entry points themselves: :doc:`/reference/core`, :doc:`/reference/rule`,
  :doc:`/reference/bayes`, :doc:`/reference/api`
- the limits with their pins: :doc:`/evidence/boundaries`
- where a claim's level comes from: :doc:`/evidence/usage`

What this page does not claim
-----------------------------

This page does not claim that any capability is sufficient, complete or safe: it
records what each one emits when it fails, what it refuses, what it does not
cover, and what would go red — and a ``todo`` cell is a capability whose failure
nobody can observe.
