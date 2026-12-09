The claim ledger
================

This page answers where a claim about xpert lives, what level it was recorded at,
and which gate would notice it changing. It does not argue that any claim is
true: every cell below is a field of ``.github/project/claim-basis.json``, the
only place a level is written.

The five levels
---------------

The scale is ordered by what has actually executed. A level describes the run
behind a claim, not whether the answer is right.

.. list-table:: The scale, as the file defines it
   :header-rows: 1
   :widths: 8 44 48

   * - Level
     - What it means
     - What has to exist
   * - 1
     - designed: stated intent, nothing has executed
     - a sentence and a gate that would red if the intent changed
       (``claim_gate.py:20``)
   * - 2
     - host reproducible: runs on a development host under an automated step
     - an automated host step that fails when the claim drifts
       (``claim_gate.py:27``)
   * - 3
     - simulator or target build: QEMU or Renode, or cross-compiled for the
       target
     - a named board and a heavy check already registered in ``toolchains.json``
       (``claim_gate.py:15``)
   * - 4
     - runs on silicon: flashed and executed on a board
     - the same, with an instrument of kind ``hardware`` (``claim_gate.py:15``)
   * - 5
     - measured on silicon: instrumented quantities recorded on a board
     - the same, and the claim's own text may carry performance vocabulary
       (``claim_gate.py:18``)

Where every field comes from
----------------------------

The columns map to the file's fields: ``id``, ``text`` copied verbatim,
``level``, ``gate`` shortened to file plus rule ids, and ``test`` or
``artifacts``. The page prints the level rather than paraphrasing it, but nothing
compares this copy with the file, which is the weakest link here.

A test pin is a name rather than a line: test files sit outside the set of files
a citation may point into, so the name is the pointer, and one rule proves that a named test
still exists and still contains its anchor (``claim_gate.py:27``).

Two fields are not rows. ``commit`` is the revision a claim was established at,
which the gate requires to be an ancestor of HEAD (``claim_gate.py:22``); ``why``
explains that level and no higher, nothing checks it, and it is what a reviewer
should read first.

Two rules select the rows: every claim whose ``subject`` names no pack, and, from
the per-domain claims, those that state a mechanism, a fidelity label or a
domain's role rather than the value one of its inputs must produce. The
per-domain ceilings, orderings and conservative-fallback values are not listed
one by one; the family table describes their mechanism and each domain page
cites its own.

The claims the whole site leans on
----------------------------------

.. list-table:: Statements about the library, and the per-domain role and scope statements
   :header-rows: 1
   :widths: 22 30 6 20 22

   * - Claim id
     - What it says
     - Level
     - Gate
     - Evidence
   * - ``rule-parity-5000``
     - rule pack parity holds over 5000 committed cases with 0 mismatches
     - 2
     - ``docsurface_gate.py:11``, the rule that holds the mirrored copy to the
       sentence it repeats
     - ``WashingRuleParity.SampleCsvMatchesPythonOracle`` over the committed
       corpus
   * - ``bayes-golden-kat``
     - the Bayesian engine reproduces the golden answer vectors
     - 3
     - ``ci_policy_gate.py:7``, the two rules that keep a heavy check inside the
       caller declared for it
     - the artifact directory ``test_package/resources/kat/bayes_kat/``
   * - ``bounded-containers-refuse``
     - every fixed-capacity container refuses an overflow instead of overwriting
     - 2
     - ``bounds_gate.py:29``, the seven rules that exercise each fixed-capacity
       container past its limit
     - ``Bounds.ObservationRefusesTheFieldPastItsCapacity``
   * - ``rule-engine-zero-heap``
     - the rule engine allocates nothing and decides identically for identical
       input
     - 2
     - ``heap_gate.py:9``, the five rules that compile a probe, read its
       undefined symbols and compare repeated runs
     - the artifact ``.github/project/probes/rule_zero_heap.cpp``
   * - ``bench-failure-is-red``
     - a failed benchmark case fails the run and publishes no measurement
     - 2
     - ``bench_gate.py:10``, the four rules that hold the benchmark report to its
       own exit code
     - the gate, which compiles and runs the core
   * - ``interface-split-is-declared``
     - the two engines do not share one ExpertSystem implementation, and the
       split is declared
     - 2
     - ``interface_gate.py:12``, the five rules that read the split out of
       ``pack.hpp``
     - the gate, which reads the trait out of ``pack.hpp`` and refuses a test
       that applies it to a registered pack
   * - ``domain-list-derived``
     - the delivered domain count is derived from the registered packs, not
       written by hand
     - 2
     - ``domain_gate.py:13``, the three rules that count packs and reconcile
       every surface with that count
     - the gate, which reconciles every surface with one source
   * - ``washing-frozen``
     - the washing-machine pack is the frozen reference specification; its rules are
       the spec
     - 2
     - ``domain_gate.py:13``, the counting rules
     - the gate, which reads the declaration
   * - ``safety-class-a``
     - the washing-machine pack is intended for a Class A appliance safety
       context
     - 1
     - ``claim_gate.py:31``, the ledger rule and the rendering rule
     - the rendering rule prints it ``Declared`` until a level 4 claim exists
   * - ``f2-bayes-frozen-fallback``
     - in a nine-domain Bayesian pack the observed cell learns while the
       missing-observation fallback does not
     - 2
     - ``claim_gate.py:27``, the rules that check a named test and its ledger row
     - ``BayesUpdate.FrozenM0AbsorbsNothingWhileTheCellLearns``
   * - ``f2-bayes-observation-discriminates``
     - a nine-domain Bayesian pack is a real conditional model, not a
       dimensionless uniform prior
     - 2
     - ``claim_gate.py:27``, the rules that check a named test and its ledger row
     - ``F2Abi.EveryBayesPackExportsALoadableUniformModel``
   * - ``f2-rule-decidable-from-c``
     - each nine-domain rule pack is decidable from C by index, without a
       hand-written wrapper per domain
     - 2
     - ``claim_gate.py:27``, the rules that check a named test and its ledger row
     - ``F2Abi.TriageRuleDecidesTheDocumentedFallback``
   * - ``triage-not-a-medical-device``
     - the triage domain is not a medical device and does not triage patients
     - 1
     - ``claim_gate.py:29``, the ledger rule and the rendering rule
     - the gate, which reads the declaration

The per-domain families
-----------------------

Most of the file is one family per domain: the same sentence with the name
changed, and sometimes the separator too. The suffixes below cover most of it;
the rest are the rows above plus the ceilings each domain page cites.

.. list-table:: One row per family suffix
   :header-rows: 1
   :widths: 26 42 6 26

   * - Suffix
     - What the family says
     - Level
     - Pinned by
   * - ``-skeleton``
     - the pack exists and satisfies the members its trait tests
     - 2
     - ``Conformance.EveryRulePackConforms`` and its Bayes twin
   * - ``-class-a-intent``
     - the pack is intended for a Class A role
     - 1
     - nothing asserts the intent; the rendering rule is what stops it printing
       as more than ``Declared`` (``claim_gate.py:31``)
   * - ``-conservative-fallback``
     - an unknown input yields the conservative answer
     - 2
     - the batch tests, one per domain, for example
       ``F2Batch1Dryer.UnknownFabricIsLow``
   * - ``-uniform-prior-fallback``
     - the uniform prior falls back to its first, conservative category; the
       ids spell the separator both ways, so the suffix matches either form
     - 2
     - the batch tests, one per domain, for example
       ``F2Batch1Bayes.EveryUniformPriorFallsBackToItsFirstCategory``

Citing a claim
--------------

- Write the id, not the level: ``claim:rule-engine-zero-heap``.
- A level-1 claim is intent. Repeat it as intent — "intended for" — never as a
  result.
- With no ``test`` and no ``artifact``, the gate holds a declaration rather than
  the behaviour: a file is not a run. Say so when you lean on it.
- A sentence that is not in the file is a new claim. Do not borrow a level from a
  neighbour: get it recorded, or drop it.

Targets are not claims
----------------------

The per-decision time limit, the static-RAM limit and the zero-heap byte budget
are deliberately absent: a claim below level 5 may not carry performance
vocabulary (``claim_gate.py:18``), and nobody has measured one. They live in
``budget.json`` with an empty measurement and a written reason;
:doc:`/framework/cost-model` prints them as limits.

What this page does not claim
-----------------------------

This page does not claim that a level is a result: it repeats the level each
claim was recorded at, and a level says what ran, not whether the answer is
right.
