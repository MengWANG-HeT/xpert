Adding a domain
===============

A new domain is a header, two lines in one list, and eight files that already
have a slot for it. The header is the easy half: the gates will tell you
what you forgot, but only after you run them, and three items are invisible until
something compiles them. This page is the checklist in the order that fails
first. It does not answer how to write the decision table itself (that is
:doc:`write-a-rule-pack`), and it does not claim that a domain which passes every
gate decides correctly.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - a contributor with a policy table and two dimensions to declare
     - **Question**
     - which files must I touch, and which of them does a gate notice?
   * - **Before you start**
     - one delivered example header to copy, a C++17 compiler, the ETL headers and
       the repository's gates runnable locally
     - **After this page**
     - a declared domain that conforms, and a list of the six surfaces the
       registry turns on
   * - **Evidence**
     - ``domain-list-derived``, ``f2-rule-decidable-from-c``,
       ``interface-split-is-declared``
     - **Out of range**
     - calibration and thresholds; no accuracy claim; see
       :doc:`../framework/fidelity`

The task
--------

Thirteen edits, in five groups. Three of them are in the same file and one of
them is a JSON ledger that a contributor reliably forgets, because nothing about a
header suggests it exists.

.. list-table:: The complete list
   :header-rows: 1
   :widths: 6 46 48

   * - #
     - What you write
     - What notices it
   * - 1
     - ``include/xpert/examples/<domain>.hpp`` — enumerators, ``evaluate``, the
       seven decision-table members, ``manifest()``, ``make_uniform_model()``
     - your compiler, then ``check_rule_pack`` / ``check_bayes_pack``
   * - 2
     - ``include/xpert/pack/domain_list.hpp`` — the ``#include`` block
     - the build, at the first use of the type name
   * - 3
     - the same file — one line appended to ``RulePackList``
     - ``domain_gate.py``, the rule that counts a registered rule pack once, and
       ``xpert_rule_shape``
   * - 4
     - the same file — one line appended to ``BayesPackList``
     - ``domain_gate.py``, the rule that requires one mirror file per registered
       pack, and ``xpert_bayes_uniform_export``
   * - 5
     - ``test_package/test/unit/f2_batchN_test.cpp`` — the per-domain block
     - the tests job
   * - 6
     - ``test_package/test/unit/f2_abi_test.cpp`` — two hand-written id arrays
     - the tests job, and only there: these arrays are not derived
   * - 7
     - ``.github/project/claim-basis.json`` — three entries per pack: the
       ``safety_class`` subject, the ``fidelity`` subject, and one per
       ``claims[]`` value
     - ``claim_gate.py``, the rule that reds a manifest declaration with no
       ledger row
   * - 8–10
     - ``docs/sphinx/examples/<domain>.cxx`` and its ``.expected`` and ``.csv``
     - ``docsexamples_gate.py``, the rules that require a transcript per program
       and compile each program
   * - 11
     - ``docs/sphinx/source/examples/<domain>.rst`` — the ten canonical sections
     - ``domain_page_gate.py``, the rules that hold the page to its canonical
       sections, banner, table and figure
   * - 12
     - ``docs/sphinx/source/index.rst`` — one toctree line
     - Sphinx, as a warning rather than an error
   * - 13
     - ``README.md`` and ``docs/sphinx/source/compliance/packs.rst`` — the counts
       and the fidelity row
     - ``domain_gate.py``, the rule that substitutes the counts from the registry

Four more artefacts are generated, never hand-edited:
``docs/sphinx/source/_data/compliance/`` (from ``.github/project/docs/compliance.py``),
the figure plus ``figures.json`` (from ``docs/sphinx/examples/make_figures.py``),
and the ``.po`` catalog (from ``sphinx-intl update``).

Item 7 is the one to budget time for. Three entries per pack: the safety class,
the fidelity, and one per ``claims[]`` value. Omit them and the ledger rule reds with the
exact manifest string it found no row for — a good error message arriving at the worst
moment, after everything else is green.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/pack/domain_list.hpp``
     - the two registers. Appending a type here is what makes the domain exist for
       every by-id lookup in the library
   * - ``xpert/pack/manifest.hpp``
     - id, version, safety class, fidelity, validity, and four declaration spans.
       ``check_manifest_fields`` reads all of them
   * - ``xpert/pack/conformance.hpp``
     - exhaustiveness, label reachability, and the conservative-answer rule. It
       runs only for ``Fidelity::Skeleton``
   * - ``xpert/pack/uniform_model.hpp``
     - the builder behind ``make_uniform_model``. Every attribute it emits starts
       at ``1.0f`` per cell, frozen at ``m0``, conservative index 0
   * - ``xpert/examples/dryer.hpp``
     - the delivered pair this page measures beside the new one: a rule pack and a
       Bayesian pack in one header, three lines of registry away from addressable

A minimal program
-----------------

The pack below is complete and unregistered on purpose — a domain added to the
registry to teach would be counted as a delivered domain by
``domain-list-derived``. The six questions are asked of it, and of a delivered
pack, through library entry points only:

.. literalinclude:: ../../examples/add_domain.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/add_domain.cxx — six surfaces, two packs
   :start-after: // [surfaces]
   :end-before: // [/surfaces]

It prints:

.. literalinclude:: ../../examples/add_domain.expected
   :language: text
   :caption: docs/sphinx/examples/add_domain.expected — the same six questions, two packs

Read the ``declared`` row against the ``registered`` one. Two surfaces are true
before any registry edit; four are false, for one reason — the id is in no list.
That is the difference between a header that compiles and a domain the library can
address.

Where the numbers come from
---------------------------

Six is the number of surfaces because there are two dispatch paths and two
lookups over two registers. ``conform`` and ``infer`` are the compile-time side;
``registry`` and ``rule-abi`` both mean "the id resolves", once as a
``std::optional<PackManifest>`` and once as a ``uint32_t`` shape; and the last two
do the same for the ``<domain>_bayes`` id. Splitting them is not padding: item 4
of the checklist turns on the last two and nothing else, and a contributor who
appends to ``RulePackList`` alone sees exactly half a green row.

The ``_bayes`` suffix is load-bearing. ``domain_gate.py`` derives a domain by
stripping ``_rule`` or ``_bayes``, the ledger rule in ``claim_gate.py`` groups
claims by the pack id, and ``docs/compliance.py`` writes one mirror file per id — so an id
without the suffix becomes a domain of its own in the count, and the README's
number of delivered domains moves by one with no pack added.

Three values are not numbers and are read from the manifest rather than
restated: the safety class, the fidelity and the validity. All nine uncalibrated
domains declare ``ClassA`` / ``Skeleton`` / ``Unverified``, and the rendering
rule in ``claim_gate.py``
renders the class as ``Declared`` because no board has measured one — so a new
pack's ledger entry is level 1, not a copy of a neighbour's level 2.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - the header compiles, the tests pass, and ``domain_gate.py`` reds on a
       count
     - the compliance mirror is generated from ``PackManifest`` and was not
       re-run, so ``_data/compliance/packs/`` describes fewer packs than
       ``domain_list.hpp`` registers. The mirror rule checks that direction
       precisely because
       ``domain_list.hpp`` is not a pinned source, so the mirror rule cannot see
       it
     - run ``python3 .github/project/docs/compliance.py``, then
       ``domain_gate.py``. That rule names the pack type with no mirror file
   * - every gate is green and the new page's build raises
     - the page carries ``.. domain-prior::`` for a Bayesian pack whose entry is
       absent from ``priors.json``; the extension raises rather than degrading
     - ``grep <domain>_bayes docs/sphinx/source/_data/compliance/priors.json``.
       The entry is written by the same generator, so a missing one means the
       generator ran before the pack existed
   * - the tests pass in your branch and ``claim_gate.py`` reds in CI
     - a manifest ``claims[]`` value, or the ``safety_class`` / ``fidelity``
       field, with no row in ``claim-basis.json``. It is the only rule that reads
       the two files together
     - run ``claim_gate.py --check``. It prints the pack id and the exact
       declaration string it could not find a subject for
   * - ``xpert_rule_decide("<domain>_rule", …)`` answers ``XPERT_ERR_RANGE``
     - the pack declares ``evaluate`` but not the four members the dispatch
       probes — ``input_dim_sizes``, ``input_case``, ``output_label``,
       ``input_case_count``. Note that ``is_rule_pack_v`` is true either way: it
       asks about five member *type names* and nothing about behaviour
     - call ``xpert_rule_shape`` first. If it refuses, the probe did not find the
       four members, and no index you pass will be interpreted

Evidence
--------

Three claim ids cover part of this page. ``domain-list-derived`` covers the
statement that the counts come from the registry and that every prose surface is
reconciled with it — that is what the three counting rules do, and it is why
items 3, 4 and 13 are one mechanical chain rather than three manual edits. ``f2-rule-decidable-from-c``
covers the by-id dispatch this program calls for the delivered pack.
``interface-split-is-declared`` covers the split the page relies on: a rule pack
is driven by an engine and a Bayesian pack is a schema read by free functions, so
"both halves" is two artefacts in one header, not one object with two modes.

No claim id covers the checklist itself, the six-surface count, or the requirement
that each pack carry a ledger row — that last one is a rule in
``claim_gate.py`` and a paragraph here, and the rule is the enforceable half.
This page does not claim that a domain which passes all thirteen items decides
correctly: every generated artefact proves agreement with a declaration, and the
declaration is what a human signed. It also does not claim that the unregistered
pack above is a domain — it appears in no list, no manifest mirror and no count.

Figure
------

.. figure:: ../../images/OUT_add_domain_decision.png
   :alt: six surfaces against two packs, coloured by whether the surface is satisfied
   :width: 900
   :align: center

   The same twelve cells the program prints. The bottom row is the pack this page
   declares and never registers; the top row is a delivered one. The four yellow
   cells are exactly items 3, 4 and the two ``.hpp``-adjacent ones — appending two
   lines to ``domain_list.hpp`` turns all four, and nothing else does. It does not
   show a decision, a probability or a test result. A ``yes`` in the ``conform``
   column means the declaration is self-consistent, which is what
   ``check_rule_pack`` measures and all that it measures.

.. literalinclude:: ../../examples/add_domain.csv
   :language: text
   :caption: docs/sphinx/examples/add_domain.csv — six surfaces, two packs, one answer each
