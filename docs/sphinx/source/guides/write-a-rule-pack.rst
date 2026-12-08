Writing a rule pack
===================

A policy that a person can sign — "wool never goes above thirty degrees" — has
to become something the engine can drive, and the result has to convince the
repository's own checks. This page answers what to create and which surface
asks for what. It does not answer which threshold role a value belongs to
(that is :doc:`../reference/rule`), and it does not claim that a pack which
compiles, or which passes the conformance check, decides correctly for a real
machine.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer holding a decision table somebody else wrote
     - **Question**
     - what files do I create, and what will the engine actually call?
   * - **Before you start**
     - a decision table, a C++17 compiler and the ETL headers
     - **After this page**
     - a pack the engine drives, whose decision table the conformance check
       accepts
   * - **Evidence**
     - ``interface-split-is-declared``, ``bounded-containers-refuse``,
       ``rule-engine-zero-heap``
     - **Out of range**
     - proving the pack against a reference implementation; see
       :doc:`../reference/examples`

The task
--------

The engine does not read your policy. It reads a struct. Three separate
contracts decide whether that struct is usable, and they overlap without
containing one another — which is why a pack can satisfy one and still be
unusable.

.. list-table:: Three surfaces, three questions
   :header-rows: 1
   :widths: 22 30 48

   * - Surface
     - Who asks
     - What it accepts
   * - five member type names — ``Vocabulary``, ``Derivation``, ``Policy``,
       ``ThresholdRoles``, ``Messages``
     - ``is_rule_pack_v``, at compile time
     - any five names. A struct whose five members are all ``using Vocabulary
       = int;`` passes
   * - ``parse``, ``evaluate``, ``write_decision``, ``manifest``
     - ``rule::RuleEngine<Pack>``, when you call ``decide``
     - the hooks it calls. Miss one and the engine does not compile against
       your pack
   * - ``input_case_count``, ``input_case``, ``input_dim_sizes``,
       ``output_labels``, ``output_label``, ``input_is_unknown``,
       ``is_conservative``
     - ``check_rule_pack<Pack>()``, when something verifies the table
     - an exhaustive enumeration whose declared product matches its count

Only one pack in this repository implements the middle row —
``include/xpert/examples/washing_machine/rule_pack.hpp``. The nine example rule
packs implement the third row instead and are not drivable by ``RuleEngine``. That is
a real gap and not a page's mistake: it is why the split between the two
engines is declared in data rather than left to prose. If you want both, you
have to write both rows.

You are done with this page when ``engine.decide`` returns fields you expected
and ``check_rule_pack`` reports zero failures, on a pack you wrote.

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header
     - What it is responsible for
   * - ``xpert/engine/rule/rule.hpp``
     - the pipeline and the 64-slot output buffer. It calls your three hooks
       and refuses a field count larger than the buffer it gave you
   * - ``xpert/core/observation.hpp``
     - the input map. ``get`` answers "no value" in two shapes, and telling
       them apart is your ``parse``'s job
   * - ``xpert/core/decision.hpp``
     - ``FieldValue``, ``Origin`` and ``Certainty`` — what a decision is made
       of, and the only place a domain says "this is a fallback"
   * - ``xpert/pack/pack.hpp``
     - the two traits. The rule one looks for five member type names and
       nothing else
   * - ``xpert/pack/manifest.hpp``
     - what the pack says about itself: identity, safety class, fidelity, and
       four declaration lists
   * - ``xpert/pack/conformance.hpp``
     - the decision-table contract: exhaustiveness, named outputs, reachable
       outputs, and the conservative-answer rule for unknown input

A minimal program
-----------------

The pack is small on purpose: two dimensions of three values each, nine cells,
three programmes. Every member the engine or the check reads is present, and
nothing else is.

.. literalinclude:: ../../examples/rule_pack.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/rule_pack.cxx — the pack, and the one list its labels come from
   :start-after: // [pack]
   :end-before: // [/pack]

.. literalinclude:: ../../examples/rule_pack.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/rule_pack.cxx — the four hooks the engine calls
   :start-after: // [hooks]
   :end-before: // [/hooks]

Driven once, and checked:

.. literalinclude:: ../../examples/rule_pack.expected
   :language: text
   :caption: docs/sphinx/examples/rule_pack.expected — nine cases, one decision, one conformance report

Where the numbers come from
---------------------------

The case count is the product of the two declared dimensions, not a literal.
``input_dim_sizes()`` returns the same two factors the count multiplies, and
``check_rule_pack`` compares them: write ``9`` by hand and the check reports
the product beside it.

The programme names live in one array, ``kWashNames``, and both
``output_label`` and the CSV's ``# labels=`` line are read from it. The array's
order is the enum's order, and nothing enforces that. What does enforce
something is the count: ``kFabricCount`` and ``kLoadCount`` have to match the
enumerators the table enumerates, or the last case reads a value that was never
declared. This is the coupling the domain examples guard with a
``check_unknown_last()`` probe.

The ``Unknown`` enumerator is last in both dimensions for the same reason: the
program's ``read_enum`` uses it as the exclusive upper bound on the raw integer,
so it is the value that says "the caller did not classify this", and moving it
would make every observation out of range instead of unknown.

Thresholds belong in named constants, as ``namespace limits`` does in the
washing pack — ``kDryWeightLimitG`` rather than ``9000``. A number repeated
inside ``evaluate`` and again inside a ``ThresholdDecl`` is two sources of
truth, and the manifest's declaration is not compared with the code: nothing
reads ``ThresholdDecl::learnable`` and nothing checks the role against
``ThresholdRole``. Writing the value once is the only thing keeping them equal.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - ``static_assert(is_rule_pack_v<Pack>)`` passes and
       ``RuleEngine<Pack>`` does not compile
     - the trait is a ``std::void_t`` over five member type names. It answers
       what your pack declares, and nothing about what it can be called with
     - instantiate the engine, not the trait. The first row of this page's
       probe output prints exactly that: a shell of five ``int`` aliases is
       true for ``is_rule_pack_v``
   * - a field set to Unknown is decided as if it had a value
     - ``Observation::get`` returns ``nullptr`` only for a name that was never
       set; a field that *was* set to ``Unknown`` returns a non-null modal in
       state ``Unknown``
     - test ``!m->is_observed()``, not ``m == nullptr``. The probe prints both
       shapes: unset is null, set-unknown is not null and not observed. Neither
       carries a value
   * - the decision holds fewer fields than the domain, with no error
     - ``write_decision`` wrote fewer fields than it needed, or reported a
       count it did not write. The engine refuses only a *reported* count past
       the buffer; it cannot see what you actually wrote
     - check ``out.size()`` against the number you need, and fail with
       ``XPERT_ERR_RANGE`` before writing anything. Refusal is visible to the
       caller; a short answer is not
   * - the conformance report says the table is not exhaustive
     - ``input_case_count()`` is a literal that disagrees with the product of
       ``input_dim_sizes()``, or a declared output label is never produced by
       any case
     - read the report. The broken siblings on this page print both messages
       verbatim: the count product, and the label no case reaches

Evidence
--------

Three claim ids cover part of this page. ``interface-split-is-declared`` covers
the trait's role: the engine implements the expert-system interface on a pack's
behalf, and the Bayesian side does not share that implementation.
``bounded-containers-refuse`` covers the refusal instead of truncation that
``write_decision`` relies on. ``rule-engine-zero-heap`` covers the engine's
allocation behaviour and its determinism.

No claim in the ledger covers the conformance thresholds or
``input_dim_sizes``; those are read from ``conformance.hpp``. This page does
not claim that a pack which passes every check decides correctly, and it does
not claim that the minimal pack here is registered: it is not in
``domain_list.hpp`` and appears in no manifest, so it is also not covered by
the domain-count claim.

Figure
------

.. figure:: ../../images/OUT_rule_pack_decision.png
   :alt: the nine cases of the minimal pack, coloured by the programme returned
   :width: 900
   :align: center

   Nine cells, one call each, coloured by label only. Six return ``quick30``
   — the whole ``unknown`` column, the whole ``unknown`` row, and
   ``cotton + light`` — which is what a conservative fallback looks like when
   the gentlest programme is also the answer to one determinate cell. **It
   does not show a confidence or a temperature: two cells of one colour are
   the same instruction, not the same certainty, and this pack is not a
   delivered domain.**

.. literalinclude:: ../../examples/rule_pack.csv
   :language: text
   :caption: docs/sphinx/examples/rule_pack.csv — the nine rows behind the figure
