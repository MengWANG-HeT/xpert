Proving a pack is correct
=========================

"Correct" is four questions, not one, and this library answers them with four
different machines: the pack's own declaration, a reference corpus that predates
the C++, a frozen vector table that a board also compiles, and a set of gates
that red when any of the first three drift. This page asks each question of the
ten registered rule packs and of the nine registered Bayesian packs, prints what
the answer is, and says which claim id owns it. It does not answer how to write
a pack (that is :doc:`write-a-rule-pack`), and it does not answer whether a pack
is right about a real appliance.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer who has to sign off on a pack, or debug a red check
     - **Question**
     - which artefact proves which sentence, and what does each one leave out?
   * - **Before you start**
     - the ``include/`` tree, ``test_package/resources/``, a C++17 compiler and
       the ETL headers
     - **After this page**
     - you can name the check behind each sentence about a pack, and the
       sentence no check carries
   * - **Evidence**
     - ``rule-parity-5000``, ``bayes-golden-kat``, ``f2-rule-decidable-from-c``,
       ``domain-list-derived``
     - **Out of range**
     - statistical adequacy of the corpus, and any statement about a real
       machine; see :doc:`../evidence/verification`

The task
--------

Four questions get conflated into "the tests pass", and they have different
answers. *Does the pack conform?* — it enumerates its own declared input space
and its own declared labels, which are its own claims. *Does it agree with the
reference?* — 5,000 committed rows written by a separate Python implementation,
replayed on every run. *Will the same answer appear on the target?* — a
256-vector table that the QEMU and Renode drivers and the host unit test all
compile from one header. *Is the artefact I am reading the one that was
checked?* — sha256 pins over headers and figures, and a gate that recomputes
them.

None of the four is a measurement of the world, and they are not
interchangeable: a pack can pass all four and be wrong about every appliance.

You are done with this page when you can point at the check behind a sentence,
and say which sentence in this repository has no check behind it at all.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header or artefact
     - What it is responsible for
   * - ``xpert/pack/conformance.hpp``
     - the two report entry points. ``check_rule_pack`` reads the manifest, then —
       only for a ``Skeleton`` pack (``conformance.hpp:154``) — enumerates the
       decision table
   * - ``xpert/pack/pack.hpp``
     - the two traits. ``is_rule_pack_v`` is a ``void_t`` over five member type
       names, so it says what a pack *declares*, never what it can be called with
   * - ``xpert/api/xpert_api.h``
     - ``xpert_rule_shape`` and ``xpert_rule_decide``, the by-id dispatch. A
       ``XPERT_OK`` from these is a stronger statement than a true trait: the
       shipped call path reached the pack
   * - ``test_package/resources/parity_cases.sample.csv``
     - 5,000 rows produced by the separate Python implementation, 32 columns:
       22 inputs, 10 outputs
   * - ``test_package/resources/kat/rule_kat/rule_kat_check.hpp``
     - the comparison loop the board drivers compile. Including it is what makes
       "board equals host" a corollary instead of a second implementation
   * - ``.github/project/kat_gate.py``
     - the five rules that hold the vectors to the corpus: every frozen vector's
       input appears in the corpus, its expected outputs equal that row's outputs,
       and the host test really reads the table

A minimal program
-----------------

Ten rule packs and nine Bayesian packs, three questions each, asked through the
library rather than re-derived here:

.. literalinclude:: ../../examples/verify_pack.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/verify_pack.cxx — the three questions, asked of every registered pack
   :start-after: // [questions]
   :end-before: // [/questions]

It prints:

.. literalinclude:: ../../examples/verify_pack.expected
   :language: text
   :caption: docs/sphinx/examples/verify_pack.expected — ten rule packs, nine Bayesian packs, 256 vectors

The washing-machine row is the one to read twice. It is the only ``Frozen`` pack,
it reports zero failures and zero skipped, and its ``table=0`` column says the
decision-table section of that report never ran. The other nine rows report
``table=1 c-abi=1``: their tables were enumerated and their ids resolve through
the C dispatch. The summary line states the difference as two counts, because
"10 of 10 conform" and "9 of 10 had their table enumerated" are both true and
only the pair is honest.

Where the numbers come from
---------------------------

Ten and nine are ``RulePackList::size`` and ``BayesPackList::size``, read through
``xpert::TypeList`` rather than counted by hand: a pack added to
``include/xpert/pack/domain_list.hpp`` changes the transcript, and nothing in
this page has to be edited. The figure's x-axis is that same list.

256 is ``kRuleKatCount``, which is ``sizeof(kRuleKatCases) / sizeof(kRuleKatCases[0])``
in the vector header — a count of the table, not a literal beside it. The host
test asserts the number before it asserts the matches, because ``check_cases()``
over an emptied table returns 0 and an empty loop is always correct.

5,000 and not 61,172. The larger corpus was never committed, so a clean clone
cannot replay it; what CI runs is the 5,000-row sample, stratified so that all
eight programme ids, all four status codes and the non-recommendation status
appear. The Python implementation that produced the rows is out of tree by decision: it
is the reference, and the delivered library does not include Python.
:doc:`../evidence/verification` states that boundary; the row in
``docs/evidence-matrix.md`` names the paths.

Three is the number of questions because ``HasRuleDecisionTable`` and
``HasRuleConservative`` are two independent capability probes. A pack that
declares one and not the other skips the whole section, and the report does not
say so.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - the report is green and the decision table was never looked at
     - ``check_rule_pack`` returns at the fidelity gate before it records
       anything, so an ``Frozen`` pack's report has an empty ``failures`` *and*
       an empty ``skipped`` — indistinguishable from a fully checked one
     - print the fidelity beside the counts, as this program does. ``ok()`` is
       ``failures.empty()`` and cannot answer this question
   * - ``static_assert(is_rule_pack_v<Pack>)`` passes and the C entry point
       refuses the pack
     - the trait asks about five member *type names* (``pack.hpp:27``).
       ``DishwasherRulePack`` declares all five and has no ``parse``, which is
       why an engine cannot drive it
     - call ``xpert_rule_shape`` and read the code. Its probe is four members
       (``bridge.cpp:80``), and ``XPERT_ERR_RANGE`` for a pack the trait accepts
       is the ordinary state of nine of the ten packs
   * - the vector test passes and the board is testing nothing
     - ``check_cases()`` is a loop over ``kRuleKatCount``; an empty table returns
       0 immediately and the loop body never runs
     - assert the count first. The vector gate also refuses two vectors with the
       same input, because a duplicate inflates the count and hides a branch
   * - the vectors pass, the corpus passes, and the two disagree
     - a vector table generated from its own implementation instead of from the
       corpus row. Both sides can be individually correct while ``board == PC``
       is false, and that is the defect the first two rules of the vector gate
       exist for
     - re-derive containment: every vector's input must appear in the CSV and its
       expected outputs must equal that row's. The gate does this without a
       compiler, which is why it runs where the Python reference cannot

Evidence
--------

Four claim ids cover part of this page. ``rule-parity-5000`` covers the parity
sentence and the 5,000-row artefact, and the mirror rule inside
``docsurface_gate.py`` covers the copy that repeats it. ``bayes-golden-kat`` covers the Bayesian vectors at the
level QEMU gives them — a simulator, not a chip. ``f2-rule-decidable-from-c``
covers the by-id dispatch this program calls. ``domain-list-derived`` covers the
two counts, because both are read from the registry rather than typed.

Three things this page shows and no claim id covers: ``check_rule_pack`` itself,
the number 256, and the sha256 of ``model.bin``. The first is a header the
conformance tests exercise; the second is asserted in the host test and nowhere
in the ledger; the third was a genuine hole until recently. ``PROVENANCE.md``
named a rule of ``kat_gate.py`` that pinned the model's hash, and no such rule
existed — the list ended one short, and the only thing holding the file was a
byte count that the other candidate model also satisfies. Writing this page is
what found that; the rule now exists, reads the pin from ``kat.json``, and checks
the hash, the length and the provenance document against each other.

So this page does not claim that a green report means a pack decides correctly,
and it does not claim that the 256 vectors sample the input space — ``kat.json``
says in its own ``not_proven_here`` that they are stratified over status and
programme, which bounds branch coverage and nothing else. It also does not claim
that a target executed the vectors: that is the software-in-the-loop run's
answer, and it needs a cross toolchain and an emulator.

Figure
------

.. figure:: ../../images/OUT_verify_pack_decision.png
   :alt: ten rule packs against three questions, coloured by whether the answer is yes
   :width: 900
   :align: center

   One row per question, one column per registered rule pack, read from the same
   dispatch the program calls. The ``conform`` row is uniform because every pack
   passes; the two yellow cells in the ``washing_machine`` column are the whole
   point of the page. It does not show a probability, a confidence or a
   measurement. A ``no`` in the ``table`` row means the check did not run, which
   is not the same as a check that failed, and the figure cannot tell those two
   apart.

.. literalinclude:: ../../examples/verify_pack.csv
   :language: text
   :caption: docs/sphinx/examples/verify_pack.csv — thirty cells, one per question and pack
