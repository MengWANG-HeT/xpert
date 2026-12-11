Domain packs
============

What a pack declares, and what a caller may ask about a registered pack. One
problem is one domain; a domain may carry a rule pack, a Bayesian pack, or both.

This group serves
-----------------

Read this page when you are adding a domain, when you need to know what a
delivered pack claims about itself, or when a caller hands you a pack id and you
have to resolve it.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 24 22 22 32

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``is_rule_pack_v<Pack>``
     - a pack type
     - a ``bool`` constant
     - cannot fail; a missing member yields ``false``
   * - ``is_bayes_pack_v<Pack>``
     - a pack type
     - a ``bool`` constant
     - cannot fail; a missing member yields ``false``
   * - ``find_rule_manifest``
     - a pack id
     - ``std::optional<PackManifest>``
     - cannot fail; an unregistered id yields no value
   * - ``find_bayes_manifest``
     - a pack id
     - ``std::optional<PackManifest>``
     - cannot fail; an unregistered id yields no value
   * - ``manifest_to_json``
     - a ``PackManifest``
     - JSON text
     - cannot fail; it appends into a string
   * - ``Vocabulary::add_input``
     - a ``FieldSpec``
     - ``Expected<void>``
     - ``XPERT_ERR_RANGE`` when the vocabulary is full and the canonical name is new
   * - ``check_rule_pack<Pack>``
     - nothing
     - a ``ConformanceReport``
     - no error channel; findings arrive in the report's ``failures`` and ``skipped`` lists
   * - ``check_bayes_pack<Pack>``
     - nothing
     - a ``ConformanceReport``
     - no error channel; findings arrive in the report's two lists

The table shows eight of the group's public calls. ``Vocabulary`` also offers
``add_output``, ``find_input``, ``find_output`` and ``resolve_output``, and
``UniformModelBuilder`` offers a condition arm plus categorical and binned
target arms. The two registries are type lists, so their lookup is a template
instantiation rather than a call.

What a pack must declare
------------------------

The trait an engine checks is five calls: ``decide``, ``adapt``,
``export_state``, ``import_state`` and ``manifest``. The conformance checks ask
for more than that, and every member below is detected with a ``void_t`` probe
rather than a concept, because the library is C++17.

A rule pack, beyond the five:

- ``using Input`` and ``using Output``, the two types exchanged below
- ``static Output evaluate(const Input&)`` — the answer for one input
- ``static std::size_t input_case_count()`` — how many inputs it claims to have
- ``static Input input_case(std::size_t)`` — input *i* of that count
- ``static etl::span<const std::size_t> input_dim_sizes()`` — the factor sizes
  whose product must equal the count
- ``static etl::span<const Name> output_labels()`` — one name per output value
- ``static Name output_label(const Output&)`` — the name of one output
- ``static bool input_is_unknown(const Input&)`` — is this a missing observation
- ``static bool is_conservative(const Output&)`` — is this the safe answer
- ``static PackManifest manifest()``

A Bayesian pack, beyond the same five:

- ``static bayes::Model make_uniform_model()`` — the untrained model
- ``static PackManifest manifest()``

A missing member is neither a pass nor a failure. The report puts a sentence in
``ConformanceReport::skipped`` and counts it, so a pack still being written
reads as unfinished instead of red. That leaves a way to pass by omission, so
one test asserts the exact set of packs that skip anything: a pack that quietly
loses a member changes the set and turns the test red. Today that set is empty —
both delivered rule packs satisfy every member, and a domain added without them
fails the test rather than disappearing from the report.

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 20 34 24 22

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - ``PackManifest``
     - id, version, safety class, fidelity, model validity, and four spans of declarations
     - versions are pack strings; the safety class is a declared role, not a certification
     - empty id and version, ``NotApplicable``, ``Skeleton``, ``Unverified``, no declarations
   * - ``Fidelity``
     - ``Frozen`` or ``Skeleton``
     - a maturity label
     - no default; the manifest names one
   * - ``ModelValidity``
     - ``Reference`` or ``Unverified``
     - states whether a reference exists, not whether the output is correct
     - no default; the manifest names one
   * - ``ThresholdDecl``
     - a name, a role, and whether it may learn
     - no unit
     - empty name, no role, not learnable
   * - ``ClaimDecl``
     - a claim id, an artifact path, a falsifier path
     - paths, not quantities
     - all empty — a declaration nobody can check
   * - ``SourceRef``
     - id, type, title, url, access date, licence note, use, confidence
     - the confidence is the author's word, not a measurement
     - all empty
   * - ``FieldSpec``
     - canonical name, two engine aliases, authoritative unit
     - the unit is the one the library reports, such as a mass or a temperature
     - empty names and unit
   * - ``Vocabulary``
     - two fixed-capacity field lists, one for input and one for output
     - capacity 64 fields per list (``vocabulary.hpp:29``)
     - both lists empty
   * - ``ConformanceReport``
     - the pack id and two string lists: failures and skipped
     - no unit
     - empty report, which means nothing was run
   * - ``UniformModelBuilder``
     - a model under construction, plus its declared dimensions
     - the counts start equal at the base prior
     - no attributes, so ``finish`` has nothing to hand over

``PackManifest`` is the single source for what a pack says about itself, and the
count of delivered domains is derived from the two lists rather than written by
hand (claim ``domain-list-derived``; ``domain_list.hpp:39`` and
``domain_list.hpp:49`` are the lists).

The uniform prior and its three invariants
------------------------------------------

``UniformModelBuilder`` turns a domain's own declarations into a
``bayes::Model``. Three properties of the result are frozen contracts of the
inference code rather than preferences of one domain, which is why they are
written here instead of in a comment on one pack.

- ``support[0]`` is the value a missing observation falls back to, so the most
  conservative value has to come first. The builder records that as
  ``conservative_index: 0`` inside the same support data the engine reads, so
  the order and the claim cannot drift apart.
- An equal ``alpha`` is an empty cell. Every cell starts at ``base_prior``, so a
  cell nobody observed equals the ``m0_alpha`` fallback and the distribution is
  uniform. A domain with no training data has no other honest prior.
- ``m0_alpha`` is frozen. The builder sets ``m0_frozen`` on every attribute it
  emits, because ``m0_alpha`` is the distribution an unreadable input falls to:
  if it learned, "unknown input, safest output" would stop holding after a few
  adaptations. ``alpha`` for a cell that was observed still learns, which is
  what keeps the feedback loop visible.

Condition dimensions are what make the Bayesian half a model rather than a
counter. Without ``condition_schema`` an attribute has one cell and ``infer``
returns the same distribution for every observation. ``add_condition`` registers
the domain's own input dimensions and sets the cell count to their product.

Two checks that are easy to satisfy falsely
-------------------------------------------

Both were once green without proving anything, so each reads its answer out of
data rather than out of a claim.

- **Exhaustiveness.** ``input_case_count()`` is a pack's own assertion that it
  enumerated every input, and nothing can falsify it. Declaring
  ``input_dim_sizes()`` supplies a denominator: the product of the factors must
  equal the count, and a mismatch fails the check.
- **A conservative fallback.** A tie in the argmax takes the smallest index, so
  the value a missing observation falls back to is always ``support[0]``. That
  makes "the fallback is safe" a property of the order of ``support``, which a
  later reordering would silently break. The pack therefore has to declare
  ``support.conservative_index``, and the check fails unless it is 0.

When it says no
---------------

``XPERT_ERR_RANGE`` is the only error code this group returns.

.. list-table::
   :header-rows: 1
   :widths: 24 42 34

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_RANGE``
     - ``Vocabulary::add_input`` or ``add_output`` on a full list with a new canonical name (``vocabulary.hpp:59``)
     - reuse a name already in the list, which overwrites in place; otherwise raise the capacity constant and rebuild

The conformance checks do not return codes. A finding is a sentence in
``ConformanceReport::failures``, and an item that could not be checked is a
sentence in ``skipped`` — missing contract is neither a pass nor a failure.

What this group does not do
---------------------------

- It does not decide. A pack declares; an engine evaluates. Neither trait turns
  a pack into a callable decision on its own.
- It does not certify. ``SafetyClass`` records an intended role, and no claim in
  the ledger raises it beyond that.
- It does not list internals: the traits' detection idiom and the registries'
  expansion are outside the contract.
- It does not promise cycle counts or accuracy.

Related
-------

- the values a pack exchanges: :doc:`core`
- the domain vocabulary in prose: :doc:`../framework/vocabulary`
- why one pack can serve one engine and not the other: :doc:`../framework/engines`

Three claim ids cover part of this page. ``domain-list-derived`` covers the fact
that the delivered count comes from the registry. ``bounded-containers-refuse``
covers the vocabulary's refusal instead of overwrite. ``interface-split-is-declared``
covers which trait each engine satisfies. No claim in the ledger covers
``PackManifest``'s individual declaration lists or ``ConformanceReport``; those
are read from ``manifest.hpp`` and ``conformance.hpp``.

The contract in *What a pack must declare* and the two checks below it are also
uncovered: they describe what the check demands, which is a property of
``conformance.hpp`` rather than a measurement. One claim touches the uniform
prior: ``f2-bayes-frozen-fallback`` shows the ``m0_alpha`` fallback does not
learn, measured on one delivered pack. The builder-wide statement above is
broader than that gate: it comes from ``uniform_model.hpp``, which sets
``m0_frozen`` on every attribute it emits.
