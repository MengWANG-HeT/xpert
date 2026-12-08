What must hold to run on an MCU
===============================

The rule engine is designed for a part with no heap and no exceptions, and the
project has never run it on one. This page answers what has to be true before
you cross-compile it into an image, and what the build can and cannot tell you
about that. It does not answer which board to pick — that is
:doc:`../framework/mcu-soc` — and it does not claim any number here was
measured on silicon, because none was.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer planning a firmware image around the rule engine
     - **Question**
     - what must hold, and what does the static inventory already rule out?
   * - **Before you start**
     - the ``include/`` tree, a ``arm-none-eabi`` toolchain, and the ETL headers
     - **After this page**
     - three constraints you can check before flashing, and one you cannot check
       at all
   * - **Evidence**
     - ``rule-engine-zero-heap``, ``interface-split-is-declared``
     - **Out of range**
     - timing, RAM and ROM measurements on a board; see
       :doc:`../framework/mcu-soc`

The task
--------

Three things have to hold, and they are not the same kind of thing. The engine
must not allocate — that is a property of its code, and the project measures
it. The translation unit must not need exceptions or RTTI — that is a property
of the flags, and the project's own build does *not* set them. And the image
must hold the engine's state in RAM — that is arithmetic, and the arithmetic
has to be done against the part you picked, not against the host that compiled
it.

The three fail differently. A hidden allocation fails at runtime on an error
path nobody exercised. A missing flag fails at link time with an ``.ARM.exidx``
error that names no source file. A RAM miscount fails in the field. You are
done with this page when you can say which of the three you have checked, and
which you have only assumed.

.. list-table:: Three constraints, three kinds of evidence
   :header-rows: 1
   :widths: 24 38 38

   * - Constraint
     - What establishes it
     - What it does not establish
   * - no allocation on the decision path
     - ``nm -u`` over the probe object, and no entry point from a fixed list
     - anything about the Bayesian half, which allocates once in ``load_model``
   * - no exceptions, no RTTI
     - ``-fno-exceptions -fno-rtti`` in the bare-metal Conan profile
     - that the flags are set in *your* build. Nothing in the CMake adds them
   * - the image fits
     - ``sizeof`` over the objects, plus a reserve for stack and vectors
     - that the reserve is right. It is a number this page names, not a
       measurement

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/engine/rule/rule.hpp``
     - ``RuleEngine``, which holds one ``std::array<FieldValue, kMaxOutputFields>``
       and nothing else. That member is the whole of the engine's RAM cost
   * - ``xpert/core/decision.hpp``
     - ``FieldValue``, which is a tagged struct with three payloads held at
       once rather than a union, so its size is the sum and not the largest
   * - ``xpert/examples/washing_machine/washing_api.h``
     - the C structs a firmware caller holds by value. The request carries the
       garment array inline, which makes it the largest object on this page
   * - ``xpert/examples/triage.hpp``
     - the pack the determinism half of the program evaluates. Header-only, so
       it costs nothing until it is instantiated

A minimal program
-----------------

The program prints what the compiler knows — the build flags of this
translation unit, and the size of every object a firmware caller would
allocate — then evaluates the whole triage table twice and checks that the two
runs agree.

.. literalinclude:: ../../examples/mcu_and_zero_heap.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/mcu_and_zero_heap.cxx — the static inventory, a determinism pass, and a budget table

It prints:

.. literalinclude:: ../../examples/mcu_and_zero_heap.expected
   :language: text
   :caption: docs/sphinx/examples/mcu_and_zero_heap.expected — flags, sizes, and which budgets hold

The first line is the one that decides how to read the rest:
``__EXCEPTIONS=1 __GXX_RTTI=1 __STDC_HOSTED__=1``. This program is not
freestanding, and neither is anything a default build produces. The
``__STDC_HOSTED__=1`` matters as much as the other two: a hosted translation
unit may reach the heap through the standard library without any ``new`` in the
source.

Where the numbers come from
---------------------------

``RuleEngine<WashingRulePack>`` is 4096 bytes, and the program proves why in the
same breath: ``kMaxOutputFields`` is 64 and ``FieldValue`` is 64 bytes, so the
engine is exactly one array and the ``engine == kMaxOutputFields x FieldValue``
line prints ``yes``. That check is not decoration — a second member added to
the class would leave every budget below correct against a struct that no
longer exists.

``xpert_washing_request_t`` is 1292 bytes and ``WashRequest`` is 1032, because
the C struct carries 32 garment slots where the typed one carries the same
count under a tighter element. Neither is allocated by the engine; both are the
caller's. That distinction is what the loadout axis of the table is for:
``engine`` alone, ``engine + request``, and ``engine + request + result``.

The budgets are 2, 4, 8, 16, 32 and 64 KiB, and 512 bytes are held back for
stack, the vector table and the caller's own frames. That reserve is a named
constant in the program, printed beside the table, and it is the number a
reviewer should argue with first — at 4096 bytes of engine plus a 1292-byte
request, the first budget that holds all three loadouts is 8 KiB, and a 4 KiB
part fails on the request alone.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - the image links on the host and fails on the target with an
       ``.ARM.exidx`` error
     - nothing in ``CMakeLists.txt`` passes ``-fno-exceptions``; only the
       bare-metal Conan profile does
     - print the flags, as the program's first line does. If ``__EXCEPTIONS``
       is 1, the build is hosted whatever the target says
   * - sizes computed here are wrong on the target
     - ``Name`` is ``std::string_view``, 16 bytes at x86-64 and 8 under
       ``arch=armv7``; every struct that embeds one shrinks with it
     - re-run the inventory cross-compiled, or budget from the target's own
       ``sizeof``. A host number is an upper bound at best
   * - linking the C ABI pulls in an allocator
     - ``bridge.cpp`` calls ``new xpert::bayes::Model`` and builds
       ``std::string`` values, so the archive is not freestanding even though
       the engine is
     - link the header-only engine, or accept the allocator. The zero-heap
       claim is about ``RuleEngine``, never about the library
   * - the table says ``fits`` and the part still faults
     - the reserve is 512 bytes and the request is 1292; the check counts the
       engine and the request, not the stack the caller actually uses
     - measure the stack on the target. This table is arithmetic, and the
       reserve is a guess written down, not a measurement

Evidence
--------

``rule-engine-zero-heap`` covers the engine's allocation behaviour and its
determinism: no allocator symbol in the probe object, identical output across
repeated evaluation. ``interface-split-is-declared`` covers why the rule path
can be linked without the Bayesian one at all.

This page does not claim the library has ever run on an MCU. It has not.
``docs/evidence-matrix.md`` says so in its own words — no board has run a pack,
and every row that would need that evidence says "not measured" instead of
borrowing a simulation. ``docs/sphinx/source/framework/mcu-soc.rst`` opens by
saying the project has no MCU or SoC hardware measurements. The cross-compile
job proves an archive of the right architecture comes out of the toolchain and
nothing more; the Renode and QEMU scripts under ``test_package/`` exist and no
workflow invokes either; the only path to a board is a transfer step gated on
a branch name and a repository variable, and no result from it is committed
here. The sizes above are host sizes, the budget is arithmetic, and the
determinism check is two runs in one process.

Figure
------

.. figure:: ../../images/OUT_mcu_and_zero_heap_decision.png
   :alt: three loadouts against six RAM budgets, coloured by whether the reserve is enough
   :width: 900
   :align: center

   One cell per loadout and budget, coloured by whether the engine, the request
   and a 512-byte reserve fit inside it. The boundary is the same in all three
   rows because the request and the result together are smaller than the
   difference between two adjacent budgets. **It does not show a linker map, a
   stack depth or a target measurement.** The inputs are three ``sizeof``
   results from a host compiler and one reserve constant this page chose, so a
   cell reading ``fits`` is a claim about arithmetic and nothing else.

.. literalinclude:: ../../examples/mcu_and_zero_heap.csv
   :language: text
   :caption: docs/sphinx/examples/mcu_and_zero_heap.csv — the eighteen rows behind the figure
