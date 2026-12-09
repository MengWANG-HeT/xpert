How much an example proves
==========================

Two domain examples can both run and still have proved very different things.
This page names the two levels, says what separates them, and says what neither
one establishes.

The levels are about a **domain example**, not about an engine and not about
safety.

.. list-table::
   :header-rows: 1

   * - Level
     - What it means
     - What it does not establish
   * - reference-aligned
     - The domain's rule specification is frozen and the implementation is
       compared against that reference.
     - whether the reference is correct for every machine, or produces the
       desired result in the real world
   * - uncalibrated example
     - A runnable example that shows integration and extension, with its
       assumptions stated.
     - accuracy, effectiveness, or suitability for production use

The washing-machine rule example is reference-aligned: its rules are the frozen
specification and its implementation is compared against them. Its Bayesian
model is trained on synthetic data and is uncalibrated, so the two halves of
that one domain sit at different levels — which is why the label belongs to an
example and not to a library.

The dryer is uncalibrated: its rule example executes, while its Bayesian pack
declares placeholder types rather than providing a working model. A level does
not imply that both paths are available, so read the example before relying on
it.

Reference agreement answers "does this implementation match its reference?".
Real-world validation answers a different question: "does the reference work for
this application?". The first does not prove the second.

Both levels are stated in words wherever a page uses them, so nothing here has
to be decoded: a page that says "uncalibrated" has said what this page says, and
this page is where the two words are compared rather than a place to look up a
code.
