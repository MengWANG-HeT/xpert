Installing and consuming xpert
==============================

This page answers how a built package reaches a compiler, and what each failure
looks like when it is nearly right. It does not answer what to do once the
library links; that is :doc:`getting-started`.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an integrator who has to put this library into somebody else's build
     - **Question**
     - how is the package consumed, and which failure is this one?
   * - **Before you start**
     - Conan, CMake, a C++ compiler, and a C compiler only if you call the C ABI
     - **After this page**
     - you can choose a route, predict the link line, and name the cause of
       five failures
   * - **Evidence**
     - none — the claim ledger carries no packaging or install claim
     - **Out of range**
     - the first decision: :doc:`getting-started`; the call contract:
       :doc:`reference/api`

The task
--------

"Installed" has one test here: a consumer target of yours compiles, links, and
runs. A package that a recipe built and a consumer cannot link is not installed,
whatever the recipe reported.

What you need
-------------

Three of the files below — ``metadata.json``, ``conanfile.py`` and
``CMakeLists.txt`` — are outside the citation gate's file set
(``citation_gate.py:74``): a pointer to one of them is a path, not a checked
line.

.. list-table::
   :header-rows: 1
   :widths: 20 50 30

   * - Tool
     - What it must give you
     - Where that is declared
   * - Conan
     - resolves the recipe and writes the toolchain and dependency config a
       consumer reads
     - ``conanfile.py``
   * - CMake
     - finds the exported config and turns it into a target
     - ``CMakeLists.txt``
   * - C++ compiler
     - compiles the headers; the language level is read at configure time
     - ``metadata.json``
   * - C compiler
     - compiles a C consumer; the C surface is declared as a C11 ABI
     - ``washing_api.h:7``
   * - C++ runtime
     - the declarations are C, the implementation is C++, so a C program still
       links the C++ runtime
     - ``xpert_api.h:13``

The C11 row is the only language level repeated here, because a C caller needs
it before writing a line; the C++ level is declared once and read at configure
time.

Three ways to consume it
------------------------

.. list-table::
   :header-rows: 1
   :widths: 22 40 38

   * - You have
     - Do
     - Then
   * - Conan
     - add the package to your ``requires()``
     - ``find_package(xpert CONFIG REQUIRED)``, then
       ``target_link_libraries(app PRIVATE xpert::xpert)``
   * - a generator folder, or an installed prefix
     - put it on ``CMAKE_PREFIX_PATH``
     - the same two calls and the same target
   * - the repository itself
     - ``add_subdirectory``
     - the in-tree target names, **without** the ``xpert::`` prefix

The prefix is added by the exported package config, not by the build tree. That
is why the third route does not use it: a subdirectory build never runs the
export step. ``CMakeLists.txt`` is where both facts are written, and the
citation gate does not read it.

Link the target the export names, not a library file path. The export carries
both components and an interface target over them, and they are not
interchangeable: the C ABI lives in the C++ component, so a C program linking
only the C component fails at its entry point. The recorded packaging proof goes
the other way on purpose — it links only ``xpert::xpert_cpp`` and adds no include
path of its own, because what it has to prove is that a consumer compiles and
links, not that the library does (``packaging_gate.py:31``).

A subdirectory build must also satisfy the public dependency itself: the headers
include ``etl``, that include path arrives through the recipe when you consume
the package, and in a subdirectory build nothing hands it to you
(``packaging_gate.py:4``).

A minimal program
-----------------

The program below is a C consumer. It is compiled as C and linked with the C++
driver, which is the pair of steps the documentation build itself performs on
this same file (``docsexamples_gate.py:57``), so what is shown is the file that
was compiled.

.. literalinclude:: ../examples/getting_started.c
   :language: c
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/getting_started.c — a C consumer, built as C and linked as C++

Where the version numbers come from
-----------------------------------

Two numbers travel with the package, and neither can carry a check.

``xpert_version_string`` returns a literal (``version.c:16``). It is not derived
from the release metadata, and no gate compares the two, so a release that bumps
one and not the other ships a library reporting a version it is not
(``xpert_api.h:11``).

``XPERT_ABI_VERSION`` is a protocol counter, not a version: the header calls it
a compatibility marker that increments on a breaking change
(``xpert_types.h:25``), and its value is 100 (``xpert_types.h:29``). It is
compared only against the function that returns the same macro, so the
comparison cannot fail (``xpert_types.h:11``). Treat it as a value to record,
not a test to run.

The package version is declared once, in ``metadata.json``; this page does not
repeat it, because a second copy is the copy that goes stale.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 38 36

   * - Symptom
     - Cause
     - Check
   * - a C program fails to link on ``__cxa_*`` or ``std::__`` symbols
     - the target is being linked with the C driver. The declarations are C,
       the library is C++ (``xpert_api.h:13``)
     - set the target's linker language to C++, or add one empty C++ file
   * - ``undefined reference`` to a ``xpert_rule_*`` or ``xpert_washing_*``
       entry point
     - the C ABI's translation unit lives in the C++ component
       (``bridge.cpp:403``, ``bridge.cpp:214``), so the C component alone does
       not carry it
     - link the whole exported target, not one component
   * - ``fatal error: etl/span.h: no such file or directory``
     - the public dependency's include directory did not reach you
       (``packaging_gate.py:4``)
     - rebuild the package so the requirement is declared with
       ``transitive_headers`` (``packaging_gate.py:19``); do not paper over it
       with an include path of your own
   * - undefined ``gcov`` symbols from a Release consumer
     - an instrumented library in a build type where nobody asked for
       instrumentation (``packaging_gate.py:25``)
     - consume a build produced in the type ``metadata.json`` declares, where
       the measurement floors live (``packaging_gate.py:26``)
   * - ``find_package`` reports the package was not found
     - the generator folder is not on the prefix path, or the CMake files were
       never generated
     - run the install step with ``CMakeDeps`` and ``CMakeToolchain`` before
       configuring, and check that the folder they wrote is the one CMake reads

Evidence
--------

No claim id in the ledger covers packaging, the three routes, or the failures
above. The load-bearing sentences are read from ``xpert_api.h``,
``xpert_types.h``, ``version.c``, ``bridge.cpp`` and ``packaging_gate.py``. Two
claims do touch what the linked library then does — ``f2-rule-decidable-from-c``
and ``interface-split-is-declared`` — and neither is about installation.

This page does not claim that any route is exercised end to end in continuous
integration. The behavioural proof is a consumer that compiles and links, and
``packaging.json`` records it as a local step, not a CI one
(``packaging_gate.py:33``). What this page claims is narrower: which target to
link, why a C program needs the C++ driver, and where each version number is
declared.
