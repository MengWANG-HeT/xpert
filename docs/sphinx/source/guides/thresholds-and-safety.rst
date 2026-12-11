Thresholds and safety roles
===========================

A threshold is a number with a consequence, and its role says who may change
it. This page answers what the roles mean, which of four gatekeepers actually
answers, and where a safety limit can still be overwritten. It does not claim
any pack holds a safety approval, nor that the roles are enforced at run time.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer deciding which numbers in a pack may be tuned by feedback and
       which may not
     - **Question**
     - what does each role guarantee, and which check enforces it?
   * - **Before you start**
     - a pack with thresholds, a C++17 compiler and the ETL headers
     - **After this page**
     - you can place a value in the right role and say which gate would catch a
       mistake — and which would not
   * - **Evidence**
     - ``safety-class-a``, ``washing-frozen``
     - **Out of range**
     - certifying a pack for IEC 60730; see :doc:`../framework/engines` for the
       engine split this chapter assumes

The task
--------

One question per role: is getting this wrong a hazard, a constraint the
appliance must respect, or taste? The answer picks the type that holds the
number, and the type decides which operations exist.

.. list-table:: The three roles
   :header-rows: 1
   :widths: 16 36 48

   * - Role
     - What it is for
     - What the library gives you
   * - ``Safety``
     - a value whose violation is a hazard: a dry-weight ceiling, a scald limit
     - ``SafetyThreshold<T>``, an alias of ``FrozenThreshold<Safety, T>``
       (``thresholds.hpp:64``); it has a value, a role and no update member
   * - ``Engineering``
     - a boundary the appliance must respect that is not itself a hazard:
       load tiers, cycle boundaries
     - ``EngineeringThreshold<T>``, the same type at another role
       (``thresholds.hpp:70``)
   * - ``Preference``
     - taste, or a default a user may overrule
     - ``ExternalThreshold<T>`` (``thresholds.hpp:79``): fallback, current,
       ``update``, ``reset``
   * - *any of them*
     - the role as a manifest string
     - ``ThresholdDecl``, three free fields (``manifest.hpp:46``)

The two frozen types and the updatable one are different shapes, not different
permissions on one shape. That is the compile-time half, and it is real. The
run-time half is where the word "Safety" stops meaning anything.

.. list-table:: Four gates, and which of them answers
   :header-rows: 1
   :widths: 20 40 40

   * - Gate
     - What it is
     - Does it answer?
   * - the type
     - ``FrozenThreshold`` refuses ``Preference`` at instantiation
       (``thresholds.hpp:47``)
     - yes, at compile time: the illegal form will not build
   * - the missing member
     - the frozen types have no ``update``, so the call cannot be written
     - yes, at compile time: neither will that
   * - ``guard_learnable``
     - returns ``XPERT_ERR_ROLE`` for Safety and Engineering
       (``thresholds.hpp:35``)
     - only if you call it; nothing in the library does
   * - the manifest
     - the role string and the ``learnable`` flag per declaration
     - no: the conformance pass never reads the list
       (``conformance.hpp:104``)

The header says so about itself at ``thresholds.hpp:9``: nothing in the library
calls the guard. And a pack can declare a Safety threshold ``learnable = true``
while every check stays green, because the manifest is a declaration and not
the subject of any check.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 36 64

   * - Header
     - What it is responsible for
   * - ``xpert/engine/rule/thresholds.hpp``
     - ``ThresholdRole``, the two frozen aliases, ``ExternalThreshold`` and
       ``guard_learnable`` — every gate on this page except the manifest
   * - ``xpert/pack/manifest.hpp``
     - ``ThresholdDecl`` and ``SafetyClass``: the declaration that no check
       reads
   * - ``xpert/pack/conformance.hpp``
     - ``check_rule_pack``, so the probe can be asked whether it noticed
   * - ``xpert/examples/washing_machine/rule_pack.hpp``
     - the only manifest in the tree that declares threshold roles

A minimal program
-----------------

The program builds the table above and prints it, then tries the three ways a
value can be held and updated. The declaration of a pack with the flags
deliberately wrong is what asks the conformance check whether it noticed.

.. literalinclude:: ../../examples/thresholds_and_safety.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/thresholds_and_safety.cxx — three roles, four gates, computed
   :start-after: // [gates]
   :end-before: // [/gates]

And the part that is easy to miss: the learnable type is not parameterised by
role, so it will happily hold a safety limit.

.. literalinclude:: ../../examples/thresholds_and_safety.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/thresholds_and_safety.cxx — a safety limit in the learnable type
   :start-after: // [borrowed]
   :end-before: // [/borrowed]

It prints:

.. literalinclude:: ../../examples/thresholds_and_safety.expected
   :language: text
   :caption: docs/sphinx/examples/thresholds_and_safety.expected — the matrix, the borrowed limit and a green conformance report

Where the numbers come from
---------------------------

The numbers in the guard column are error codes: 0 for ``XPERT_OK``, 40 for
``XPERT_ERR_ROLE`` (``xpert_types.h:57``). The page never types 40; it is the
enum's value.

``is_learnable`` is a constant each type declares about itself
(``thresholds.hpp:54``, ``thresholds.hpp:96``), so the "update" column is not a
policy the engine consults but a probe for whether a member exists. That is why
the column says "refused" while the borrowed-limit lines update a 9000-gram
safety ceiling to 9500: the frozen type refuses, the learnable one refuses
nothing.

The washing machine's are the only threshold roles declared in the tree. They
come from that pack's own manifest (``rule_pack.hpp:774``): one Safety at
9000 g, an Engineering pair at 3000 and 6000 g, one Preference — and the last
is the only ``learnable = true`` in the repository.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 38 36

   * - Symptom
     - Cause
     - Check
   * - a safety limit changes value at run time and nothing objects
     - ``ExternalThreshold::update`` assigns whatever it is given and never
       consults ``role`` (``thresholds.hpp:89``); ``role`` is a constant the
       type states about itself (``thresholds.hpp:95``)
     - keep the value in ``SafetyThreshold``. The program prints
       ``expected=9000``, then ``9500`` after one ``update``, from the type that
       was supposed to be the safe one
   * - ``guard_learnable`` returns 40 and the value still changed
     - it is the only producer of ``XPERT_ERR_ROLE`` (``thresholds.hpp:35``)
       and no code in the library calls it (``thresholds.hpp:9``)
     - call it yourself before every update, as a check and not as a
       guarantee. The program prints 40 for both frozen roles
   * - a manifest marks a Safety threshold learnable and every check is green
     - ``ThresholdDecl`` restates the role and the flag as free data
       (``manifest.hpp:46``), and the conformance pass never reads the list
       (``conformance.hpp:104``)
     - read ``manifest().thresholds`` yourself. The program's probe declares
       two wrong flags and prints ``failures=0``
   * - ``FrozenThreshold<ThresholdRole::Preference, T>`` will not compile
     - the ``static_assert`` at ``thresholds.hpp:47``; this is the refusal
       working, not a defect
     - use ``ExternalThreshold`` for Preference. The program does not
       instantiate the illegal form, which is why the page says so instead of
       showing a build error

Evidence
--------

Two claim ids cover part of this page. ``safety-class-a`` records that the
washing-machine pack is *intended* for a Class A appliance context, and
``washing-frozen`` records that its rules are the frozen specification. Neither
says anything about the threshold types: no claim in the ledger covers role
enforcement, the compile-time constraint, or the fact that the manifest is
unchecked.

This page does not claim that any pack holds a safety approval, that a Safety
threshold is immutable at run time, or that the conformance report validates a
role. What it claims is narrower and checkable: the frozen types have no update
member, the guard returns the code, and the manifest is not read.

Figure
------

.. figure:: ../../images/OUT_thresholds_and_safety_decision.png
   :alt: three roles against four gates, coloured by whether the gate refuses, allows or says nothing
   :width: 900
   :align: center

   The type column refuses Preference and the update column is its mirror; the
   guard column refuses the two frozen roles; the manifest column is uniformly
   ``unchecked``, which is the finding and not a gap in the drawing. **It
   does not show a certification, a standard's approval, or a run-time
   guarantee: it shows which checks exist, and the fourth column shows where
   none does.**

.. literalinclude:: ../../examples/thresholds_and_safety.csv
   :language: text
   :caption: docs/sphinx/examples/thresholds_and_safety.csv — the twelve rows behind the figure
