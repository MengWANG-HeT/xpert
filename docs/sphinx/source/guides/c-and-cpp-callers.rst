Calling the same kernel from C and from C++
===========================================

One rule pack, two doors. The C ABI reaches it by id and index, the C++ header
reaches it by enumerator, and both end in the same
``TriageRulePack::evaluate``.
This page answers how to make each call and how to tell whether they agreed. It
does not answer which door your project should use — that is
:doc:`../framework/api-surfaces` — and it does not claim that agreement on a
label means the two callers learned the same thing.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer with a C firmware build and a C++ host build of the same
       product
     - **Question**
     - what do I call from each side, and what comes back differently?
   * - **Before you start**
     - the ``include/`` tree, the five translation units under ``src/``, and a
       C++17 compiler
     - **After this page**
     - both calls in one program, and a list of what only one of them can tell
       you
   * - **Evidence**
     - ``f2-rule-decidable-from-c``, ``interface-split-is-declared``
     - **Out of range**
     - binding the washing pack from C; it takes a garment array, not indices
       (see :doc:`../reference/api`)

The task
--------

A C caller gets four functions that take a pack id: ``xpert_rule_shape``,
``xpert_rule_decide``, ``xpert_bayes_uniform_export`` and
``xpert_pack_manifest_json``. A C++ caller gets the pack itself, as a type.
Neither is a wrapper over the other — ``xpert_rule_decide`` walks the
registered type list by id, and the typed call skips that walk entirely — but
both land on one ``evaluate``, so a project that ships both builds has two
callers of one kernel and needs to know when they stop agreeing.

They cannot disagree about the label without one of them being wrong: the C
string is produced by the pack's own ``output_label``. They can and do
disagree about what the answer *means*, because ``xpert_rule_decide`` returns
a label and an error code and nothing else. You are done with this page when
you have run the comparison and can say which of the sixteen cells the C door
cannot describe.

.. list-table:: Two doors, one evaluate
   :header-rows: 1
   :widths: 24 38 38

   * - What you call
     - Where it is
     - What it hands back
   * - ``xpert_rule_shape("triage_rule", …)``
     - declared in ``xpert/api/xpert_api.h``, defined in ``src/api/bridge.cpp``
     - a ``uint32_t`` per dimension, and the dimension count. Nothing about
       what the dimensions mean
   * - ``xpert_rule_decide("triage_rule", indices, 2, buf, cap)``
     - same header, same file
     - one NUL-terminated label and an ``xpert_err_t``. No certainty, no
       priority value, no per-field detail
   * - ``TriageRulePack::evaluate(TriageRulePack::Input{…})``
     - ``xpert/examples/triage.hpp``, header-only
     - a ``TriageOut``: the priority and the ``Certainty`` that says whether
       the table decided the answer or the fallback branch did

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/api/xpert_api.h``
     - the four by-id entry points and ``xpert_err_t``. C declarations; the
       library behind them is C++, so a C caller still links the C++ runtime
   * - ``xpert/examples/triage.hpp``
     - the pack: the two input enums, ``evaluate``, ``input_case``,
       ``input_dim_sizes``, ``output_label``, and ``manifest()`` whose ``id``
       is what the by-id door matches
   * - ``xpert/pack/domain_list.hpp``
     - ``RulePackList``, the compile-time list ``xpert_rule_decide`` walks.
       ``washing_machine`` is deliberately not in it
   * - ``src/api/bridge.cpp``
     - the six-line bodies behind both entry points. It is a translation unit,
       not a header: link it, never ``#include`` it

A minimal program
-----------------

One program, both doors, sixteen cells. The C half reads the shape and then
hands over indices — the C side has no enum to read it from — and the C++ half
calls ``evaluate`` with the enumerators.

.. literalinclude:: ../../examples/c_and_cpp_callers.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/c_and_cpp_callers.cxx — the C door, called for real
   :start-after: // [call] the C door
   :end-before: // [/call]

It prints one line per cell plus a summary:

.. literalinclude:: ../../examples/c_and_cpp_callers.expected
   :language: text
   :caption: docs/sphinx/examples/c_and_cpp_callers.expected — sixteen cells through both doors

Sixteen labels agree. Seven of the sixteen are the fallback branch, and the C
door reports all seven as ``immediate`` — the same string it reports for the
one cell the policy table actually decides (``widespread`` + ``blocked``). The
figure below is that asymmetry drawn: seven cells are ``fallback``, nine are
``deterministic``, and the C caller sees no difference at all.

The other half of the program is the C++ side doing what the C side cannot:
reading ``certainty``, and probing the four refusals.

.. literalinclude:: ../../examples/c_and_cpp_callers.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/c_and_cpp_callers.cxx — the typed call, and four refusals from the C door
   :start-after: // [typed] the C++ door
   :end-before: // [/typed]

Where the numbers come from
---------------------------

Sixteen is not typed anywhere. It is ``input_case_count()``, which is
``kImpactCount * kBlockingCount`` in
``include/xpert/examples/triage.hpp``, and the program iterates that count. The
``4 x 4`` in the first line is what ``xpert_rule_shape`` answered, not what the
program assumed: the loop's two indices come from ``input_dim_sizes()`` and the
call is made with the ``dims`` the C door reported, so a pack whose shape moved
would fail the decode rather than mislabel a cell.

The four value names — ``widespread``, ``department``, ``single``, ``unknown``
— are read twice, from two different places. The program prints them from its
own ``kImpactNames`` array, and ``check_order()`` compares that array with both
``input_case()``'s enumerators and the ``vocabularies`` block of
``TriageBayesPack::make_uniform_model()``. Three files spell the same four
values and nothing in the type system ties them together; the printed
``order-check: 8/8`` is the only check that they still line up.

``fallback cells: 7/16`` is the whole ``unknown`` row and the whole ``unknown``
column, counted. The single overlap is ``unknown`` + ``unknown``, which is why
seven and not eight. ``one C label covers 8 cells: 7 fallback + 1 decided`` is
the sentence the page exists for: ``immediate`` is not a decision in seven of
its eight appearances.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - ``xpert_rule_decide("washing_machine", …)`` answers ``out of range``
     - ``WashingRulePack`` declares none of the ``HasRuleSurface`` members, so
       the generic door refuses it — with the same code it uses for a typo'd id
     - call ``xpert_rule_shape`` first. ``f2_abi_test.cpp`` pins this
       deliberately: the washing machine has its own richer entry point and is not
       reachable by index
   * - a fallback is treated as a decision
     - ``xpert_rule_decide`` returns a label and a code. ``certainty`` lives in
       ``TriageOut`` and never crosses the C boundary
     - compare ``certainty`` on the typed half. A C consumer has no way to ask;
       if the distinction matters to it, it needs the typed call or a new
       out-parameter
   * - three different mistakes arrive as one code
     - an unregistered pack id, an index past the shape, and a ``label_cap``
       too small all return ``XPERT_ERR_RANGE``; the label buffer is left
       untouched
     - the probe lines print all three. Check the id against
       ``xpert_pack_manifest_json``, and size the label buffer from the
       vocabulary rather than from a guess
   * - a C caller built with ``-fshort-enums`` corrupts its own stack
     - ``xpert_err_t`` is 4 bytes by default and 1 under that flag, and
       ``xpert_bayes_load_model`` writes through a caller-owned pointer
     - never pass ``-fshort-enums`` to a build that calls the C ABI. Nothing in
       the headers detects the mismatch

Evidence
--------

``f2-rule-decidable-from-c`` covers the claim that each example rule pack is
decidable from C by index without a per-domain wrapper; its test is
``test_package/test/unit/f2_abi_test.cpp``, and this page calls the same two
functions that test calls. ``interface-split-is-declared`` covers why the two
doors are two entry points rather than one shared implementation.

This page does not claim the C ABI can express everything the typed call can:
it cannot express ``certainty``, and nothing here adds that. It does not claim
the two doors agree on any domain other than ``triage_rule`` — that is the one
pack the program runs. And it does not claim the sixteen rows are a validation
of the triage policy; they are the same policy table read twice, and the seven
fallbacks are a property of the table, not of either door.

Figure
------

.. figure:: ../../images/OUT_c_and_cpp_callers_decision.png
   :alt: the sixteen triage cells, coloured by whether the policy table decided the answer or the fallback branch did
   :width: 900
   :align: center

   Each cell is one pair of calls — the C door and the typed door — and the
   colour is the ``Certainty`` only the typed door returns. The ``unknown`` row
   and column are the fallback branch, and they are the cells whose C label is
   ``immediate`` for the same reason the one determined cell is. **It does not
   show a probability, a confidence level or a priority value.** It shows which
   branch produced the label, and the word ``immediate`` in seven of these cells
   means "the input was incomplete", not "escalate now".

.. literalinclude:: ../../examples/c_and_cpp_callers.csv
   :language: text
   :caption: docs/sphinx/examples/c_and_cpp_callers.csv — the sixteen rows behind the figure
