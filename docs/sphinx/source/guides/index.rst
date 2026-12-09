Guides by task
==============

This chapter answers one question: I already know what I am trying to do, so
which page do I open? It does not explain what the library is — that is
:doc:`../framework/index` — and it does not list what a single call returns;
that is :doc:`../reference/index`. You have finished a page here when you have
run the program it shows and seen the output it quotes.

Which page to open
------------------

.. list-table::
   :header-rows: 1
   :widths: 22 22 56

   * - Task
     - Page
     - Because
   * - Decide whether my decision belongs in a rule table or in a model
     - :doc:`choose-engine`
     - the two engines answer different questions, and a model with no
       evidence names its first declared value in every cell rather than
       saying it does not know
   * - Turn a policy somebody can write down into something the engine runs
     - :doc:`write-a-rule-pack`
     - three separate surfaces decide whether a pack is usable, and the
       compile-time one accepts a pack with no behaviour at all
   * - Look up a signature, a field or a failure code
     - :doc:`../reference/index`
     - a reference page is a contract — what a call returns and when it
       refuses — not an order in which to do things
   * - Understand why the two engines are not one engine
     - :doc:`../framework/engines`
     - the comparison table and the declared split live there; this chapter
       only points at them
   * - Load a model file and act on what it says
     - :doc:`load-a-bayes-model`
     - the loader trusts four header fields it never checks, so a file that
       loads is not the same as a file that is right
   * - Make the engine's answer change when somebody disagrees with it
     - :doc:`apply-feedback`
     - a call is not transactional and there is no rollback, so a refused
       update can leave the posterior moved
   * - Decide which threshold may learn and which may not
     - :doc:`thresholds-and-safety`
     - the compile-time refusal runs and the runtime one does not, and a
       manifest can mark a safety limit learnable with every check green
   * - Call the same kernel from C and from C++
     - :doc:`c-and-cpp-callers`
     - both paths reach the same table, but the C one returns a label and
       nothing else, so a fallback and a decision are the same nine bytes
   * - Drive a software-in-the-loop harness from Python
     - :doc:`python-and-sil`
     - the module is real and no program in this repository exercises it, so
       the page shows the call it makes rather than a transcript nobody runs
   * - Decide whether this library can run on a microcontroller
     - :doc:`mcu-and-zero-heap`
     - the engine allocates nothing and the C ABI allocates, and nothing here
       has run on silicon
   * - Prove that a pack is correct
     - :doc:`verify-a-pack`
     - four questions hide inside "the tests pass", and a green conformance
       report can mean the table was never looked at
   * - Add a domain of my own
     - :doc:`add-a-domain`
     - thirteen edits in five groups, and the ledger entry that reds is the
       one nothing reminds you about
   * - Follow one load from observation to label
     - :doc:`walkthrough`
     - seven steps, one number each, ending with the measured reason no
       domain walks both engines today

The seven parts of a task page
------------------------------

Every task page in this chapter carries the same seven parts, in this order.
A page missing one is unfinished, not shorter.

1. **The task** — the question in your own words, and what finishing the page
   means.
2. **What you need** — each header or module, and what it is responsible for,
   not only where it lives.
3. **A minimal program** — an include of a tracked source file, never code
   typed into the page.
4. **Where the numbers come from** — for every constant, the nameplate, helper
   or registry it was read from.
5. **How it goes wrong** — at least three failures that compile cleanly, each
   with its symptom, its cause and the check that catches it.
6. **Evidence** — the claim ids that cover the page, and what the page does not
   claim.
7. **Figure** — drawn by the same program, with a caption that says what it
   does not show.

Running a page's program
------------------------

Each program compiles on its own, from the repository root. The ETL headers
come from the Conan cache, which is where the library's own builds look for
them, and the five source files under ``src/`` are compiled alongside — a page
that calls ``xpert_rule_decide`` does not link against a prebuilt archive, and
saying "link ``xpert::xpert``" would hide the five files that actually make it
work.

.. code-block:: sh

   ETL=$(find ~/.conan2 -type d -path '*/include/etl' | head -1 | sed 's|/etl$||')
   g++ -std=c++17 -Wall -Wextra -I include -isystem "$ETL" \
     docs/sphinx/examples/c_and_cpp_callers.cxx \
     src/api/bridge.cpp src/engine/bayes/json.cpp src/engine/bayes/model.cpp \
     src/platform/clock.cpp src/version.c -o c_and_cpp_callers
   ./c_and_cpp_callers

A page whose program uses only headers compiles without the ``src/`` list.
Which one you are looking at is decided by the program, not by the page: if the
linker names an ``xpert_*`` symbol it cannot find, the page's program calls an
entry point and needs the five files.

The program prints the transcript its page quotes, and ``--csv`` writes the
table its figure is drawn from. Both are checked whenever the repository's own
gates run, so a page cannot quote output its program no longer produces.

Claim ids, not evidence levels
------------------------------

A page cites a claim by its id — ``interface-split-is-declared``,
``rule-parity-5000`` — and never restates the level behind that id, nor the
number inside it. The level is recorded once, in ``claim-basis.json``, and it
differs per claim; a copy is wrong the day the level moves, even when the copy
was right when it was written. If you need the level itself, read
:doc:`../evidence/usage`.
