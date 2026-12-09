Development and provenance
==========================

This chapter answers one question a reader asks before trusting anything else on
this site: how is this repository built, checked and published, and what can you
repeat yourself? It is organised by what you are trying to do, not by the order
the work happens in.

Every number on this site is produced by a command, and every rule that judges a
change is a script in this repository rather than a service you cannot inspect.
That is the whole claim: not that the project is right, but that a reader with a
clean clone can arrive at the same statements and can see what would go red if one
of them stopped being true.

Where to start
--------------

.. list-table::
   :header-rows: 1
   :widths: 22 26 52

   * - If you are…
     - Read
     - Because
   * - Checking a number you just read
     - :doc:`reproducing`
     - one table maps each published figure, count and transcript to the command
       that regenerates or re-checks it, and says what has to be installed first
   * - Changing a page
     - :doc:`sop`
     - the order matters: a page that moves before its catalog builds, and a
       citation that moves before its code does not
   * - Wondering what a green run settles
     - this page, below
     - a passing gate is a statement about what was checked, and the honest
       limits are listed rather than implied

What the pipeline is
--------------------

A push reaches a reader through four stages, and each one exists because an
earlier version of this site published something no stage had looked at.

.. list-table::
   :header-rows: 1
   :widths: 8 30 62

   * - #
     - Stage
     - What it decides
   * - 1
     - ``scaffold_gate``
     - whether this repository still agrees with the template it was generated
       from, apart from the nine forks it declares with a reason each
   * - 2
     - ``ci.sh`` — 28 project gates
     - whether every rule this project wrote for itself still holds: the claims,
       the citations, the translations, the compiled examples, the navigation,
       the dependency switches
   * - 3
     - the build jobs
     - whether the package compiles on the three consumer faces and the target
       toolchains, and whether the documentation renders with no warning
   * - 4
     - the publish step
     - whether the rendered site is the one the gates judged, and whether the
       version and changelog follow from the commits

Stages 1 and 2 run on every push. Stage 3 runs when the commit says it changed
something that can be compiled or published, which is why a documentation commit
carries ``:book:`` — the marker is a declaration about what the change touches,
not decoration. Stage 4 runs only on the branch that publishes.

Each gate is a script under ``.github/project/`` and each one carries its own
fixtures: a rule that cannot be made to fail on a small example is a rule that
passes by refusing to look.

.. list-table:: The parts of the tree that produce this site
   :header-rows: 1
   :widths: 30 70

   * - Path
     - What it holds
   * - ``include/``, ``src/``
     - the library: paired headers and sources, no third-party dependency beyond
       the ETL headers
   * - ``test_package/``
     - the Conan test package: unit, stress, pure-C and Python consumers, and the
       known-answer assets the documented numbers come from
   * - ``.github/project/``
     - every gate, and the JSON that records an exception with its reason
   * - ``docs/sphinx/examples/``
     - the programs a page shows, with the transcript and CSV each one must
       produce
   * - ``docs/sphinx/source/``
     - the pages, in English, and their translations under ``docs/sphinx/locales/``

What this chapter does not claim
--------------------------------

A green run is a statement about the checks that ran, and the ones that did not
run are the interesting part.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Item
     - Why a green run does not settle it
   * - That the answers are correct
     - the gates check that a claim matches its artifact, not that the artifact
       is right about the world; no domain pack is calibrated against measured
       data
   * - That the target behaves like the host
     - a cross-compiled build proves the code compiles for the target; only a run
       on silicon moves a claim past level 3, and none does today
   * - That the translations are faithful
     - a gate can require an entry to be translated and can refuse a sentence
       that drifted from its source; it cannot tell whether the Chinese says the
       same thing
   * - That the rules are complete
     - each gate was written after a specific failure, and the failure it was
       written for is named in its own docstring; a rule written after one
       accident is blind to the next one
   * - That a local run equals CI
     - the toolchains are pinned to exact versions *because* they differed; where
       the two still differ, the reason is recorded in the data rather than
       assumed away

Two of these have a known open item rather than a closed one, and they are listed
here instead of being left out: the four ``xpert_sim_*`` plots cannot be
regenerated from this repository alone (declared in
``.github/project/figures-unpinned.json``), and no claim reaches level four.
