Dishwasher
==========

.. domain-banner:: dishwasher_rule
   :title: Status of this example

Glass and thin plastic deform at a water temperature a ceramic plate shrugs
off, while the detergent still needs heat to work. A dishwasher's only real
variable, temperature, is therefore bought at two prices at once.

A reader brings two facts the machine cannot measure for itself: what the load
is made of and how soiled it is. The decision is one programme, and the
programme fixes both the temperature and whether heat drying runs. Neither
input is a preference, which is why a wrong guess is not a matter of taste.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: where the washing machine falls back to the
gentlest cycle it can still call a wash, this domain falls back to the one
programme that exists to protect what is being washed.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a dishwasher domain is wired into
both engines; it does not establish cleaning performance or compliance with any
standard.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Ware
     - ceramic, glass, plastic, steel
     - the load was not classified
   * - Soil
     - light, medium, heavy
     - the soil level was not read

The Bayesian pack declares one categorical target, ``program``, over the four
programmes the rule engine can return.

Two dimensions, five ware values by four soil values. The header a reader
would open is ``include/xpert/examples/dishwasher.hpp``, and the ``Values``
column below is the ``Ware`` and ``Soil`` enumerators verbatim — the same list
becomes the figure's axis labels, so the table copies the vocabulary rather
than summarising it.

Derived facts and conditions
----------------------------

No derived facts: the programme depends only on the two declared dimensions. The
ceramic-versus-plastic distinction is modelled as a value of ``Ware`` rather than
as a derived predicate, so every declared combination has a defined answer.

Decision cascade (rule engine)
------------------------------

Five ware values by four soil values is 20 cases, and the conformance suite
asserts the declared product equals the declared case count. Plastic and glass
never exceed 50 °C, whatever the soil, because the temperature is what deforms
them. Ceramic and steel follow the soil level up to the intensive programme.
Either unknown value returns the glass programme at 40 °C with heat drying off:
the lowest temperature and the gentlest cycle.

Twenty cases is small enough to print. The program below walks
``input_case()`` from 0 to 19, counts the programmes it gets back and names
two of them; the same enumeration writes ``dishwasher.csv`` and is what the
figure draws. Dimension 0 varies fastest, so case ``i`` sits at column
``i % 5`` and row ``i / 5`` — the convention ``xpert_rule_decide`` also takes,
and the reason the CSV can carry ``d0`` and ``d1`` instead of a case number
alone.

.. literalinclude:: ../../examples/dishwasher.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/dishwasher.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_dishwasher_decision.png
   :alt: the twenty dishwasher cases, coloured by the programme the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``; the colours are labels, not a
   scale. Twelve of the twenty cases return ``glass40``: the whole ``unknown``
   column, the whole ``unknown`` row, and the four cells where glass or
   plastic meets a light or medium soil. The picture is of that skew, not of a
   decision boundary. **It does not show a confidence, a temperature or a
   probability: two cells of one colour are the same instruction, not the same
   certainty.**

.. literalinclude:: ../../examples/dishwasher.csv
   :language: text
   :caption: examples/dishwasher.csv — the twenty rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``DishwasherBayesPack`` declares two conditioning dimensions — ware and soil —
and one categorical target, so the model holds twenty cells rather than one.
The prior is uniform because no data was used: every cell starts at ``1.0``
and ``argmax`` therefore returns index 0. The schema lists ``glass40`` first
and declares ``support.conservative_index: 0`` beside that order, so the
fallback is the conservative value rather than whichever value happened to be
written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: dishwasher_bayes

The transcript below is that model in memory: ``make_uniform_model()`` returns
it by value, which is why this page needs no ``/tmp`` blob — a file was never
part of the loop, only of the loader the old listing happened to use.

.. literalinclude:: ../../examples/dishwasher.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/dishwasher.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a programme, its temperature, whether heat drying is
on, and a certainty. The Bayesian engine returns the same target as JSON in
three parts: ``values`` (the argmax per attribute), ``options`` (what else was
available) and ``dists`` (the full distribution the figure above is a picture
of). No per-field ``origin`` comes back; unknown input is reported as
``Fallback`` certainty, and the figure's colour is a label rather than a level
of confidence.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 40 / 50 / 65 / 70 °C
     - Engineering
     - the four programme temperatures taken from the cited programme guides
   * - glass and plastic capped at 50 °C
     - Safety
     - a material limit, not a preference
   * - heat drying off for the fallback
     - Safety
     - never learnable: a preference cannot turn it on

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``WashOut`` —
       ``glass40``, 40 °C, no heat drying, ``Fallback`` (``evaluate()``,
       ``dishwasher.hpp:103``). Cases 4, 9 and 14 to 19 are that answer.
   * - Conflicting input
     - glass caps at 50 °C while heavy soil asks for 70 °C. The ``Plastic ||
       Glass`` branch runs before the soil switch, so case ``1,2`` is ``eco50``
       and never ``intensive70``: the material wins.
   * - Out-of-range input
     - ``input_case(i)`` takes ``i`` modulo the dimension sizes, so
       ``input_case(20)`` is case 0 and answers ``eco50``.
       ``xpert_rule_decide`` refuses the same index with ``XPERT_ERR_RANGE``
       instead of wrapping it (``src/api/bridge.cpp:114``).

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (ware type x soil level) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen. Nothing here is calibrated: the prior is
uniform and no training data was used, so what learning shows is that the loop
is wired, not that a preference is worth following.

The four programmes start at ``0.2500`` apiece because nothing has been
measured. A feedback selecting ``intensive70`` for ceramic ware on heavy soil
lifts that cell to ``0.4000`` and leaves the other three at ``0.2000``. A
request carrying no observation at all still returns the original four
``0.2500`` values, and that third line is the one worth stopping on:
``UniformModelBuilder`` sets ``m0_frozen = true`` on every attribute, so
``apply_feedback`` skips the ``m0_alpha`` increment while ``alpha`` keeps
learning. The model can learn a preferred programme for a load it can read and
still answer ``glass40`` for a load it cannot.

.. literalinclude:: ../../examples/dishwasher.expected
   :language: text
   :caption: examples/dishwasher.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``ceramic`` and ``heavy``. The rule
engine reads that cell of the decision table and returns ``intensive70`` —
case 10 of ``dishwasher.csv``. The Bayesian engine is handed the same two
values as observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``ceramic``/``heavy``
     - ``intensive70``
     - the soil switch reaches the hottest programme for ceramic on heavy soil
   * - Bayesian, prior
     - ``glass40``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``intensive70``
     - the feedback named ``intensive70``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``glass40``
     - the frozen fallback, unchanged by that feedback

On this input the two engines disagree until the feedback arrives: uniform
probabilities make ``glass40`` the argmax, while the cascade reads heavy soil
and goes to ``intensive70``. The third line matches only because that selection
was fed in. The fourth is the one worth quoting: twelve of the twenty cells
return ``glass40``, and after learning the model still answers it for a load it
cannot read.

Provenance and assumptions
--------------------------

Programme temperatures come from two public appliance guides, linked in the
manifest. The mapping from soil level to programme is an assumption and is
marked as one.

Disclaimer and "may not say"
----------------------------

This example does not establish cleaning performance, hygiene, water or energy
consumption, or compliance with a safety standard. No certification, no
hygiene claim, and no measured accuracy may be stated for it.
