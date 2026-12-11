Reproducing the numbers on this site
====================================

This page answers one question: which command regenerates or re-checks each number this
site prints, and what has to be installed first? It does not claim that a command which
passes on one operating system, compiler or Conan cache passes on another.

Before you run anything
-----------------------

The gates are Python scripts with no dependency beyond the standard library and git. The
package suite needs Conan 2, a C++17 compiler and the ETL headers Conan fetches. The
emulator sweeps need ``qemu-system-arm``, Renode and the cross toolchains. The
documentation build needs Doxygen, Graphviz and the pinned Sphinx stack the Docs job
installs (``docs-build.yml:30``). Redrawing a figure additionally needs matplotlib at the
version the pins record; nothing else does.

One command that runs every project gate
----------------------------------------

From the repository root:

.. code-block:: bash

   bash .github/project/ci.sh

The script discovers every ``*_gate.py`` rather than carrying a list, and the inventory
refuses a gate that exists but is named by no covered entry (``p3_gate.py:10``). It runs
every check first and every ``--selftest`` afterwards, because a gate that has never been
shown to fail is a gate nobody should trust (``p3_gate.py:19``). CI reaches the same file
through the project-gates job (``ci-orchestrator.yml:230``).

The script does not run the emulator sweeps, and that is a rule, not an omission: a heavy
check may only run in the caller declared for it (``ci_policy_gate.py:10``).

The package and its suite
-------------------------

The Tests job builds and runs the suite with the build type the controller injects:

.. code-block:: bash

   conan create . -s build_type=Debug --build=missing

Reproduce the shape rather than the number. Tests run on two OS legs
(``full-test-automation.yml:39``). The build job covers three OS legs
(``ci-build-test.yml:29``) but switches the suite off there (``ci-build-test.yml:77``),
so a green Windows build is a compile result, not a test result. The suite's transcript
is uploaded as an artifact (``full-test-automation.yml:110``), and the coverage summary
the job asserts is written under ``test_package/test/export/coverage/``
(``full-test-automation.yml:127``).

The document gates
------------------

.. list-table::
   :header-rows: 1
   :widths: 34 40 26

   * - Command
     - Number or property it re-checks
     - Owner
   * - ``python3 .github/project/claim_gate.py``
     - the claim count and the level spread; no claim above level three today
     - ``claim_gate.py:829``
   * - ``python3 .github/project/domain_gate.py``
     - registered packs, delivered domains, planned domains
     - ``domain_gate.py:393``
   * - ``python3 .github/project/kat_gate.py``
     - every vector appears in the corpus, and the model hash matches its pin
     - ``kat_gate.py:18``, ``kat_gate.py:28``
   * - ``python3 .github/project/docsexamples_gate.py``
     - both figure hashes, and every shown program compiles and matches its transcript
     - ``docsexamples_gate.py:43``, ``docsexamples_gate.py:51``
   * - ``python3 .github/project/citation_gate.py``
     - every ``path:line`` on the site, and in a comment under ``include/`` or ``src/``,
       resolves to a statement whose text is what ``citations.json`` pins
     - ``citation_gate.py:336``, ``citation_gate.py:290``
   * - ``python3 .github/project/docsurface_gate.py``
     - the compliance mirror, and how much of each catalog is translated
     - ``docsurface_gate.py:1925``, ``docsurface_gate.py:1934``
   * - ``python3 .github/project/version_gate.py``
     - the release number, on every surface that states it: ``doc_versions``, the string
       ``xpert_version_string`` returns, each ``@since`` stamp, the install command a reader
       is told to run, and the baseline tag
     - ``version_gate.py:251``
   * - ``python3 .github/misc/gates.py format``
     - the formatted file count
     - ``gates.py:173``

Figures and the frozen-vector pins
----------------------------------

Two different checks are easy to confuse. The figure pins live in
``docs/sphinx/examples/figures.json`` and are recomputed by the examples gate, which
compares both the CSV and the PNG hash and reports neither without a compiler or a
plotting library (``docsexamples_gate.py:43``). The tool that draws figures also accepts
``--check``, and that flag is not the pin check: it tests that each PNG exists and then
reports success, so it can pass on a figure whose bytes no longer match their pin.
Treat the gate as the check.

To redraw, install matplotlib at the pinned version and run the tool without ``--check``;
it rewrites the pins as it draws. Commit the CSV, the PNG and the pins together, or the
gate is red for a reason you already know.

The frozen-vector pins work the same way from the other side. The vectors are derived from the
corpus, and the gate re-derives the containment from the two committed files, so the
generator is not trusted (``kat_gate.py:18``). The Bayesian model's identity is a hash and
a length, not a byte count alone (``kat_gate.py:28``).

The documentation build
-----------------------

.. code-block:: bash

   python3 docs/build.py

This runs ``make gettext`` and ``sphinx-intl update`` and then renders HTML
(``docs/build.py:537``, ``docs/build.py:538``, ``docs/build.py:548``). It does not compile
``.mo``; the tracked helper that does is ``.github/project/docs/po2mo.py``
(``po2mo.py:2``). A translated page with a stale catalog therefore still renders the old
sentence until somebody compiles it.

What only a local machine can check
-----------------------------------

Two checks in the pipeline need something a hosted runner does not have, so a green
cloud run says nothing about them and a red local one may be the machine rather than the
tree.

**MegaLinter.** The SAST layer runs inside the pinned container image, so it needs a
container engine. The native gates in the same workflow — format, tidy, the include guard,
the secret scan — do not, and they are the ones a contributor can run without one.

**The cross-compile check.** Two environment traps, both of which report as a wrong
architecture rather than as a wrong machine. The check asks Conan for a package and takes
the first one it lists (``cross_compile_check.py:127``), so two targets sharing one cache
can inspect the archive the *other* target built; give each target a cache of its own.
And ``readelf`` prints in the machine's locale (``cross_compile_check.py:206``) while the
parse expects the English field names, so a localised machine needs ``LC_ALL=C``.

The example programs used to be a third entry in this list, on the argument that the
project-gates job should keep installing nothing. It installs the ETL headers now, because
that argument priced the wrong thing: the headers are 7.8 MB and one ``conan install`` that
compiles nothing, while the checks it enables — 23 programs on the Sphinx side, 6 on the
Doxygen side — add about two minutes to a job that finishes ahead of the slowest one anyway.
Both gates still abstain per file with the paths they looked at, so a machine without Conan
reports what it did not check instead of failing (``docsexamples_gate.py:51``,
``doxexamples_gate.py:281``); the difference is that a cloud run no longer lands in that
state.

One machine's full run, 2026-12-09
----------------------------------

A snapshot, not a pin: one laptop, one Conan cache, one locale. It is here so that a later
reader can see what a complete run produces rather than what it is supposed to produce, and
a stale snapshot is not a defect — the numbers above own themselves, and this table owns
nothing.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Step
     - What it showed
   * - ``bash .github/project/ci.sh``
     - 29 gates and 30 ``--selftest`` suites, nothing skipped
   * - the examples gate, with the cache populated
     - 23 of 23 programs compiled, and stdout and CSV matched byte for byte
   * - ``conan create`` with the suite
     - 234 cases passed, line coverage 93.6% of 3140 lines
   * - ``docs/build.py``
     - both languages of the site and all four Doxygen trees, no ``ERROR:`` line
   * - format, tidy, the include guard
     - clean
   * - both cross targets, each against its own cache
     - ``ELF32`` ARM for the M-core leg, ``ELF64`` AArch64 for the A-core one

Numbers with no re-check command
--------------------------------

Three numbers on this site have an owner but no command of their own:

- the host test count. It exists only in the transcript the Tests job uploads
  (``full-test-automation.yml:110``); counting assertions in the source is not the same
  number and drifts the moment a parameterised case is added.
- the page count of the site. No registry enumerates pages. The only page counts with an
  owner are the guide count (``docsexamples_gate.py:488``) and the domain count
  (``domain_gate.py:393``).
- the figure "drift" report the drawing tool advertises. It reports presence, not drift;
  the pin check is the gate (``docsexamples_gate.py:43``).

Where a number has no command, this page names the file that owns it instead of inventing
one.

What this page does not claim
-----------------------------

This page does not claim that these commands reproduce CI byte for byte, that a passing
gate is evidence for a claim the gate does not name, or that a number without a command is
wrong. It means that the number has an owner and no re-check, which is a smaller and
different statement.
