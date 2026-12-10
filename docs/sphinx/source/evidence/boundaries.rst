What the library does not do
============================

This page answers two questions about every limit the library carries: what it
means for the person integrating it, and what would go red if the sentence
stopped being true. It does not answer what the library can do — that is
:doc:`/evidence/capabilities` — and it does not grade the evidence behind a
claim, which is :doc:`/evidence/usage`.

Why this page exists
--------------------

The site scatters its limits: a domain page says what its pack will not decide,
the compliance pages say which sentences may not be written, the verification
page says what has not run, and the task pages say what to check before
flashing. A reader who wants the whole list has to assemble it, and an assembled
list carries no pins.

A limit without a pin is not a limit — it is a memory. The row below is the unit:
one sentence, what it costs you, and the assertion or gate rule that would notice
a change. Where the third column reads ``none``, that is the finding rather than
a gap in the table.

The limits
----------

.. list-table:: Every limit, what it costs, and what pins it
   :header-rows: 1
   :widths: 24 40 36

   * - Limitation
     - What it means for you
     - Pinned by
   * - **It does not enforce a limit.**
     - The library reads no sensor and drives no actuator. A temperature, weight
       or time limit in your product is enforced by your control layer, or it is
       not enforced at all.
     - none -- no assertion can prove the absence of an enforcement path; the
       nearest gate blocks four compliance phrases in prose
       (``.github/project/docs/compliance.py:77``), which is wording, not code
   * - **No reading has been taken on silicon.**
     - Every timing and RAM number on this site is either a target or a host
       figure. Neither tells you what your part does.
     - the budget gate, which refuses a target presented as a reading and a
       reading with no witness (``budget_gate.py:31``, ``budget_gate.py:25``)
   * - **Zero heap is the engine's property, not the archive's.**
     - Linking the C ABI brings an allocator with it. A firmware that must not
       allocate links the header-only engine, or accepts one.
     - the allocation rule of ``heap_gate.py`` over the probe object
       (``heap_gate.py:11``), which pins the positive half; the archive is the
       counter-example
       (``bridge.cpp:267``)
   * - **The Bayesian path allocates on every call.**
     - Parsing, distributions and candidate lists are built per call, and the
       budget file has no heap entry for that path.
     - none -- ``infer.hpp:13`` states it and nothing counts it; the project's
       evidence matrix now says the same sentence, and a sentence repeated in two
       places is still not an assertion
   * - **Capacity is fixed at compile time.**
     - A field past the declared capacity is an error, not a reallocation. Size
       the observation around the capacity rather than the other way round.
     - ``bounded-containers-refuse``, the first rule of ``bounds_gate.py``
       (``bounds_gate.py:29``), and
       ``Bounds.ObservationRefusesTheFieldPastItsCapacity``
   * - **A decision is invalidated by the next decision.**
     - Copy the fields if you need them later; the span points into the engine.
     - none -- the overwrite is documented (``rule.hpp:11``) and no assertion
       reads a stale span afterwards
   * - **The rule path discards feedback.**
     - Handing it a feedback changes nothing and reports nothing.
     - none -- ``adapt`` is an empty body (``rule.hpp:96``); nothing asserts that
       feedback arrived, and nothing asserts that it did not
   * - **Rule-engine state export carries nothing.**
     - You cannot checkpoint a rule engine, and importing a blob checks neither
       version nor length.
     - none -- ``export_state`` returns an empty range (``rule.hpp:100``) and
       ``import_state`` ignores its argument (``rule.hpp:104``); the ``void``
       return leaves no channel for a refusal
   * - **Three error codes are never produced.**
     - A branch on ``XPERT_ERR_STATE``, ``XPERT_ERR_MODEL_VERSION`` or
       ``XPERT_ERR_STATE_VERSION`` cannot fire.
     - none -- the absence is recorded (``error.hpp:13``);
       ``ErrorCodes.FiveCategoriesDistinct`` pins that their strings differ,
       which is a different property
   * - **The run-time threshold guard is not wired in.**
     - The only refusal that runs is the compile-time one; a path expecting a
       run-time role violation will not get one from the library.
     - none -- the guard is defined (``thresholds.hpp:35``) and has no caller in
       the library (``thresholds.hpp:9``)
   * - **A failed feedback may already have changed the posterior.**
     - A call that returns an error can leave earlier attributes incremented. Do
       not retry blind.
     - none -- the missing rollback is documented (``update.hpp:11``); the one
       reset in the rule path restores a threshold object
       (``thresholds.hpp:93``), not a posterior
   * - **A soft dimension is accepted without validation.**
     - An out-of-vocabulary value on a dimension declared as falling back is let
       through on purpose; the refusal, if any, happens later.
     - ``BayesUpdate.ValidateRequestAllowsOutOfVocabularySoftDimension``,
       whose skip the header states (``infer.hpp:9``)
   * - **The JSON parser has no depth limit.**
     - Deeply nested input exhausts the stack instead of returning a code, and
       the input need not come from a model file.
     - none -- ``json.cpp:7`` states it, and a test cannot express it: the failure
       kills the runner before an assertion can run
   * - **Structural conflict detection is written for one domain's keys.**
     - The same contradiction expressed in another domain's vocabulary produces
       an empty conflict list and no refusal.
     - none -- ``update.hpp:9`` states the scope; no assertion exercises a second
       domain's conflict set

A pin is the whole difference
-----------------------------

A pin is something that would go red if the sentence above it stopped being
true. Three forms appear in the table: a named test, a claim id whose gate
re-reads the code, and a numbered rule inside a gate. A comment that restates
the limitation is not a pin — it is the thing this column exists to replace.

A named test carries no line number, and that is not an oversight: the test
files sit outside the set of files a citation may point into, so the name is the
pointer. Where a claim names the same test, its gate re-checks that the name
still exists and still contains its anchor (``claim_gate.py:27``).

The rows that read ``none`` are the page's finding. Each one names the reason it
has none, and none of them was softened into a vaguer sentence to make the column
look better. Read them as a work list: each is a sentence this repository
publishes while nothing would notice it changing.

Method properties are not evidence gaps
---------------------------------------

Two kinds of "cannot" are in the table, and they are not the same thing.

A **method property** is something the design does not do. A fixed-capacity
container does not grow, an explicit-rule engine does not learn, a non-owning
view does not keep its storage alive. You can plan around those, and a pin is
needed only to keep the sentence from drifting.

An **evidence gap** is something the project cannot show because nobody measured
it: no board, no allocation probe for the Bayesian path, no stack reading. Those
do not change your design; they change what the project may say.

The four gaps that no amount of tooling can close are a third category; they
belong to the compliance line, and this page does not repeat them:
:doc:`/compliance/evidence`.

Related
-------

- what each capability owes, cell by cell: :doc:`/evidence/capabilities`
- which claim is behind which sentence: :doc:`/evidence/usage`
- what has actually run, and how to reproduce it:
  :doc:`/evidence/verification`
- what an allocation check can and cannot see: :doc:`/framework/cost-model`

What this page does not claim
-----------------------------

This page does not claim that the library is safe, nor that it is unsafe: it
claims only that each limitation above is pinned where the table says it is, and
that a row whose pin reads ``none`` is a sentence the repository cannot yet
defend.
