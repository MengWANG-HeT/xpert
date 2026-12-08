Rule engine
===========

The deterministic engine: a pack and its thresholds go in, a decision and its
audit record come out. The same input decides the same way.

This group serves
-----------------

Read this page when a rule pack is already written and you are calling it, or
when you are deciding which threshold role a value belongs to. If you are
writing the pack itself, start from the domain examples instead.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 26 20 22 32

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``RuleEngine<RulePack>::decide``
     - an ``Observation``
     - ``Expected<Decision>``
     - ``XPERT_ERR_RANGE`` when the pack reports more fields than the engine buffer holds; the pack's own ``parse`` error is passed through unchanged
   * - ``RuleEngine<RulePack>::adapt``
     - a ``Feedback``
     - nothing
     - cannot fail; the body is empty and ``noexcept``
   * - ``RuleEngine<RulePack>::export_state``
     - nothing
     - a ``StateBlob``
     - cannot fail; returns a constant header and no body
   * - ``RuleEngine<RulePack>::import_state``
     - a ``StateBlob``
     - nothing
     - cannot fail; the argument is ignored
   * - ``RuleEngine<RulePack>::manifest``
     - nothing
     - a ``PackManifest``
     - cannot fail; forwards the pack's own manifest
   * - ``guard_learnable``
     - a ``ThresholdRole``
     - ``xpert_err_t``
     - ``XPERT_ERR_ROLE`` for anything other than ``Preference``
   * - ``FrozenThreshold::value``
     - nothing
     - the stored ``T``
     - cannot fail; a ``constexpr`` field read
   * - ``ExternalThreshold::update``
     - a ``T``
     - nothing
     - cannot fail; one assignment

The table shows eight of the group's public calls. ``ExternalThreshold`` also
offers ``fallback``, ``expected`` and ``reset``, and every one of them is a field
read or a single assignment.

``decide`` runs three pack hooks in order: ``parse``, ``evaluate`` and
``write_decision``. A failure in ``parse`` or ``write_decision`` comes back as an
error; a domain conclusion such as "split this load" arrives in the decision's
fields, not as an error, because the two channels answer different questions
(``rule.hpp:72``).

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 22 30 24 24

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - ``Decision``
     - a non-owning span of ``FieldValue``
     - no unit of its own; each field's domain defines its quantity
     - an empty span — a decision with no fields
   * - ``DecisionRecord``
     - a cell id, two 64-bit digests, a constraint bitmask
     - the digests summarise a posterior and are not measurements
     - zero id and digests, no constraints — an empty audit record
   * - ``FieldValue``
     - name, value, origin, certainty
     - no unit
     - ``Unsupported`` origin and ``Abstain`` certainty
   * - ``StateBlob``
     - a schema version and a byte span
     - version 1 for this engine (``rule.hpp:37``)
     - version 0 and an empty span
   * - ``ThresholdRole``
     - one of ``Safety``, ``Engineering``, ``Preference``
     - a classification, not a quantity
     - no default; the caller names one
   * - ``FrozenThreshold<Role, T>``
     - one immutable ``T``
     - ``T``'s unit, set by the domain
     - none — the constructor requires a value
   * - ``ExternalThreshold<T>``
     - a fallback and a current value
     - ``T``'s unit
     - the current value equals the fallback

``RuleEngine<RulePack>`` writes into a fixed buffer of 64 ``FieldValue`` slots
(``rule.hpp:34``). The decision views that buffer, so it lives as long as the
engine and no longer.

When it says no
---------------

.. list-table::
   :header-rows: 1
   :widths: 26 40 34

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_RANGE``
     - the pack's ``write_decision`` reports more fields than the buffer holds (``rule.hpp:88``)
     - reduce the output vocabulary, or split the pack so one decision carries fewer fields
   * - ``XPERT_ERR_ROLE``
     - ``guard_learnable`` is handed a role other than ``Preference`` (``thresholds.hpp:28``)
     - keep the value in a frozen threshold; only preference rows enter the learning channel

A third failure reaches the caller without belonging to this group: whatever
``RulePack::parse`` returns is passed through unchanged, so a pack can answer
with any code the API declares.

What this group does not do
---------------------------

- It does not learn. ``adapt`` has an empty body and state export carries no
  body, so the engine is stateless by construction.
- It does not list internals: the pack's own helpers and the buffer are outside
  the contract.
- It does not promise cycle counts or accuracy.
- It does not replace the task page, which gives the order of calls and the way
  a first attempt goes wrong.

Related
-------

- the values this engine produces: :doc:`core`
- how the two engines differ: :doc:`../framework/engines`
- the loop these calls belong to: :doc:`../framework/core-abstractions`
- a pack already wired up: :doc:`../examples/washing_machine`

Three claim ids cover part of this page. ``rule-engine-zero-heap`` covers the
engine's allocation behaviour and its determinism. ``rule-parity-5000`` covers
agreement with the committed reference cases. ``interface-split-is-declared``
covers the trait's role: this engine implements the expert-system interface on a
pack's behalf, and the Bayesian side does not share that implementation. No
claim in the ledger covers ``ThresholdRole`` or the two threshold classes; those
are read from ``thresholds.hpp``.
