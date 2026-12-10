Domain examples
===============

The domains shipped as worked examples: one problem, a rule pack per domain, a
uniform-prior Bayesian pack for nine of them, and the washing-machine C entry.

This group serves
-----------------

Read this page when you want a model to imitate rather than a theory, or when you
are wiring one of the delivered domains into a caller. The washing machine is
the frozen specification; the other nine are worked examples.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 28 18 22 32

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``DishwasherRulePack::manifest``
     - nothing
     - a ``PackManifest``
     - cannot fail; it fills a struct from constants and returns it (``dishwasher.hpp:173``)
   * - ``DishwasherBayesPack::make_uniform_model``
     - nothing
     - a ``bayes::Model``
     - cannot fail; it builds from declared dimensions and a fixed prior (``dishwasher.hpp:200``)
   * - ``DryerBayesPack::make_uniform_model``
     - nothing
     - a ``bayes::Model``
     - cannot fail; same construction as the other eight (``dryer.hpp:209``)
   * - ``TriageRulePack::manifest``
     - nothing
     - a ``PackManifest``
     - cannot fail; constants into a struct (``triage.hpp:165``)
   * - ``WashingRulePack::manifest``
     - nothing
     - a ``PackManifest``
     - cannot fail; the frozen manifest is a constant set (``rule_pack.hpp:788``)
   * - ``xpert_washing_evaluate``
     - a request struct and a result struct
     - a status code
     - ``XPERT_ERR_NULL`` for a missing argument, ``XPERT_ERR_RANGE`` for more items than the array holds (``washing_api.h:78``)

The table shows one representative call per shape rather than all of them. Each
of the nine examples pairs a rule pack with a Bayesian pack, so each answers
``manifest`` through both packs and ``make_uniform_model`` through the Bayesian
one; the washing pack exposes a manifest and a richer rule pipeline instead of a
Bayesian schema.

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 24 32 22 22

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - a domain ``Input``
     - the enumeration values that domain reads
     - a classification; any quantity it carries is named by the domain
     - zero-valued enumerators, which no domain treats as a real reading
   * - a domain ``Output``
     - the value the rule engine recommends
     - a classification or a setpoint in the domain's own unit
     - zero-valued enumerators, which map to the conservative choice
   * - ``WashRequest``
     - a garment array, a color strategy and a color group
     - masses in grams; the garment struct names each field's unit
     - no items, which the C entry refuses to evaluate
   * - ``WashResult``
     - a status, a program, and the recommended settings
     - temperature in degrees Celsius, spin in rpm, durations in minutes
     - unspecified fields carry a negative sentinel rather than zero
   * - the C request struct
     - a count, a fixed array of items, and two color fields
     - the same units as the C++ shapes, flattened
     - a zero count, which is refused
   * - the C result struct
     - the same fields as ``WashResult``, as plain integers and pointers
     - the same units
     - sentinels as in the C++ shape

The C array holds a fixed number of items (``washing_api.h:52``), and the C++
side derives its own bound from that same macro rather than declaring a second
one (``types.hpp:33``).

Every Bayesian pack here is a uniform prior over its support, not a trained
model (claim ``dryer-bayes-skeleton``). Nine domains carry one and the washing
machine does not: its Bayesian side is a runtime model file, which is why the rule
list and the Bayesian list differ in length (``domain_list.hpp:36``,
``domain_list.hpp:43``).

When it says no
---------------

.. list-table::
   :header-rows: 1
   :widths: 26 42 32

   * - Code
     - Condition
     - What to do
   * - ``XPERT_ERR_NULL``
     - ``xpert_washing_evaluate`` is given a null request or result pointer (``bridge.cpp:202``)
     - pass both pointers; the C entry owns neither
   * - ``XPERT_ERR_RANGE``
     - the request carries more items than the fixed array holds (``bridge.cpp:205``)
     - split the load, or raise the bound and rebuild both the C and C++ sides

The ``manifest`` builders and the nine uniform-model builders do not return
codes: a pack either compiles or it does not.

What this group does not do
---------------------------

- It does not claim that an example pack is effective. Nine domains are worked
  through, and their outputs are not validated for real-world behaviour.
- It does not make the ten domains symmetric. One domain is the frozen
  specification, the other nine are uncalibrated examples, and only nine have a
  Bayesian pack.
- It does not list internals: the per-domain rule tables are outside the
  contract and are read from the headers when needed.
- It does not promise cycle counts or accuracy.

Related
-------

- what every pack shares: :doc:`pack`
- the values a decision is made of: :doc:`core`
- the engine that drives a rule pack: :doc:`rule`
- the engine behind the Bayesian packs: :doc:`bayes`
- the most complete example written up end to end:
  :doc:`../examples/washing_machine`
- a smaller example written up end to end: :doc:`../examples/dryer`

Three claim ids cover part of this page. ``washing-frozen`` covers the
washing machine's status as the frozen specification. ``dryer-skeleton`` covers
the examples' character: runnable and explained, with no accuracy claimed.
``f2-bayes-observation-discriminates`` covers the conditional structure of the
nine Bayesian packs, which is what keeps them from being a single uniform
distribution. No claim in the ledger covers the individual domain enumerations;
those are read from each ``examples/*.hpp`` header.
