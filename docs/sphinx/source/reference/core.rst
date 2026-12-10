Core types
==========

The values the two engines exchange, and the check a pack has to pass. Nothing
here computes: the group is value types and two fixed-capacity containers.

This group serves
-----------------

Read this page when you are writing a pack and need to know what the engine
hands back, when you are filling an observation before a decision, or when you
are reading a decision and have to act on it.

Entry points
------------

Eight calls cover the group. The Failure column is never blank: where an
operation is total, the cell says so.

.. list-table::
   :header-rows: 1
   :widths: 22 22 24 32

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``Observation::set``
     - a name and a ``Modal<Value>``
     - ``Expected<void>``
     - ``XPERT_ERR_RANGE`` when the container is full and the name is new
   * - ``Observation::get``
     - a name
     - ``const Modal<Value>*``
     - cannot fail; ``nullptr`` when the name is absent
   * - ``FieldRegistry::add``
     - a ``FieldDecl``
     - ``Expected<void>``
     - ``XPERT_ERR_RANGE`` when full and the canonical name is new
   * - ``FieldRegistry::find``
     - a canonical name
     - ``const FieldDecl*``
     - cannot fail; ``nullptr`` when absent
   * - ``FieldRegistry::find_by_alias``
     - an alias
     - ``const FieldDecl*``
     - cannot fail; ``nullptr`` when no entry matches
   * - ``FieldDecl::resolve``
     - an alias
     - ``Name``
     - cannot fail; ``kNoName`` when nothing matches
   * - ``Value::integer``
     - a ``std::int64_t``
     - a ``Value`` tagged ``Kind::Int``
     - cannot fail; sets a field and returns
   * - ``is_expert_system_v<Pack>``
     - a pack type
     - a ``bool`` constant
     - cannot fail; a missing member yields ``false``

"Cannot fail" above means the body has no error path: no allocation and no
refusal branch. The two accessors answer with ``nullptr`` instead of an error
(``observation.hpp:62``, ``core/registry.hpp:68``, ``core/registry.hpp:78``), and
``FieldDecl::resolve`` answers with ``kNoName`` (``core/registry.hpp:41``). The two
calls that can refuse are ``Observation::set`` (``observation.hpp:54``) and
``FieldRegistry::add`` (``core/registry.hpp:60``).

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 20 32 24 24

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - ``Value``
     - a kind tag plus one of int, float, string
     - no unit; the domain field defines the quantity
     - ``Kind::None`` and an empty name — no value
   * - ``FieldValue``
     - a canonical name, a ``Value``, an ``Origin``, a ``Certainty``
     - no unit
     - ``Unsupported`` origin, ``Abstain`` certainty — outside the engine's vocabulary
   * - ``Decision``
     - a non-owning span of ``FieldValue``
     - no unit; the span must outlive the decision
     - an empty span — a decision with no fields
   * - ``DecisionRecord``
     - a cell id, two 64-bit digests, a constraint bitmask
     - the digests summarise a posterior; they are not measurements
     - zero id, zero digests, no constraints — an empty record
   * - ``StateBlob``
     - a schema version and a byte span
     - the version is the state format, not the library version
     - version 0, empty span — no state
   * - ``Feedback``
     - kind, field, user value, recommended value, modified flag
     - no unit
     - ``HumanSelection``, empty field, ``None`` values, ``false`` flag
   * - ``ObservedField``
     - a name and a ``Modal<Value>``
     - no unit
     - empty name, ``Unknown`` modal
   * - ``Observation``
     - a fixed-capacity vector of ``ObservedField``
     - capacity 64 fields (``observation.hpp:30``)
     - empty
   * - ``FieldDecl``
     - a canonical name and two engine aliases
     - no unit
     - all three empty, so ``resolve`` returns ``kNoName``
   * - ``FieldRegistry``
     - a fixed-capacity vector of ``FieldDecl``
     - capacity 128 entries (``core/registry.hpp:28``)
     - empty
   * - ``Modal<T>``
     - a state and a value of type ``T``
     - depends on ``T``; the wrapper carries no unit of its own
     - there is no public default constructor; ``unknown()`` is the unset value

``Modal<T>`` is the unset value's home: ``ObservedField`` default-initialises
to ``unknown()``, and the three states keep "not supplied" and "does not apply
here" apart, so a conservative branch and an abstention are not confused.

When it says no
---------------

``XPERT_ERR_RANGE`` is the only error code this group returns.

.. list-table::
   :header-rows: 1
   :widths: 18 46 36

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_RANGE``
     - ``Observation::set`` on a full container with a name that is not already present, or ``FieldRegistry::add`` on a full registry with a new canonical name (``observation.hpp:54``, ``core/registry.hpp:60``)
     - reuse a name that is already present, which overwrites in place; otherwise raise the capacity constant and rebuild

The rest of the group returns a value, a pointer or a compile-time constant, and
has no refusal path. ``fail()`` in ``error.hpp`` constructs a refusal for the
groups that need one; it is not a call that can refuse.

What this group does not do
---------------------------

- It does not list internals: the ``detail`` namespace, helper headers and file
  layout are outside the contract.
- It does not promise execution cost. Nothing on this page is a measurement, and
  the group has no measured cost claim.
- It does not promise accuracy. The types carry a value and say where it came
  from; they do not assert that the value is correct.
- It does not replace the task page, which gives the order of calls and the way
  a first attempt goes wrong.

Related
-------

- first build and first decision: :doc:`../getting-started`
- the loop these values belong to: :doc:`../framework/core-abstractions`
- the terms used above: :doc:`../framework/glossary`

Two claim ids cover part of this page. ``bounded-containers-refuse`` covers the
refusal path of the two containers: an overflow is refused instead of
overwriting. ``interface-split-is-declared`` covers the trait's role: the two
engines do not share one implementation of it. No claim in the ledger covers the
meaning of ``Value``, ``Decision``, ``DecisionRecord``, ``StateBlob`` or
``Feedback`` — those shapes are read from the headers, and nothing in
``claim-basis.json`` vouches for them.
