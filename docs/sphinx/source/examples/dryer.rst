Dryer
=====

.. domain-banner:: dryer_rule
   :title: Status of this example

A tumble dryer trades time against heat. Every fibre has a temperature it
tolerates, and the size of the load decides how long that temperature has to
be held.

The reader brings the care label and the drum contents. The decision is one
temperature step — 50, 60 or 70 °C — plus a duration that follows from it.
Drying longer is always allowed; drying hotter is the irreversible choice.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: the fallback here is not the mildest cycle but
the lowest heat, because heat is the part that cannot be undone.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a dryer domain is wired into both
engines; it does not establish drying efficacy or garment protection for any real
machine.

Input vocabulary
----------------

The rule pack takes two dimensions, each with an explicit unknown value:

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Fabric
     - cotton, synthetic, wool
     - the caller does not know the care label
   * - Load size
     - small, medium, large
     - the drum contents were not classified

The Bayesian pack declares one categorical target, ``temperature``, with the same
three values in the same order.

Two dimensions, four fabrics by four load sizes. The header a reader would
open is ``include/xpert/examples/dryer.hpp``; the ``Values`` column below is
the ``Fabric`` and ``LoadSize`` enumerators verbatim, and the same list is
drawn as the figure's axis labels.

Derived facts and conditions
----------------------------

There are no derived facts: the decision depends only on the two declared
dimensions. A pack that derived a care fact would have to declare that fact as a
third dimension so the decision table stayed enumerable.

Decision cascade (rule engine)
------------------------------

The table is exhaustive: 4 fabrics by 4 loads is 16 cases, and the conformance
suite asserts that the declared product equals the declared case count. Wool and
synthetic stop at the low temperature; cotton goes to high unless the load is
large, where medium keeps the drum from over-drying. Either unknown value short
circuits to low, which is the conservative answer.

Sixteen cases. The program walks ``input_case()`` from 0 to 15, counts the
temperatures and names cases 0 and 15; that enumeration is what writes
``dryer.csv``. Dimension 0 varies fastest, so case ``i`` is column ``i % 4``
and row ``i / 4``.

.. literalinclude:: ../../examples/dryer.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/dryer.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_dryer_decision.png
   :alt: the sixteen dryer cases, coloured by the temperature step the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Thirteen of the sixteen return
   ``low``, so the picture shows a skew rather than a boundary: cotton is the
   only fabric that leaves the bottom row, and only for three of its four
   loads. **It does not show a duration, an energy figure or a confidence**
   — the colour is a temperature step, and two ``low`` cells may run for
   different lengths of time.

.. literalinclude:: ../../examples/dryer.csv
   :language: text
   :caption: examples/dryer.csv — the sixteen rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``DryerBayesPack`` declares two conditioning dimensions — fabric and load size
— and one categorical target, so the model holds sixteen cells rather than
one. The prior is uniform because no data was used: every cell starts at
``1.0`` and ``argmax`` therefore returns index 0. The schema lists ``low``
first and declares ``support.conservative_index: 0`` beside that order, so the
fallback is the conservative value rather than whichever value happened to be
written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: dryer_bayes

The model is built in memory by ``make_uniform_model()``. The old listing's
``/tmp/dryer_rule.bin`` existed because the loader it used takes a path;
nothing in this domain needs one, and a temporary file made the example depend
on the machine rather than on the pack.

.. literalinclude:: ../../examples/dryer.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/dryer.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a temperature step, a duration in minutes, whether
drying is enabled, and a certainty. The Bayesian engine returns the
temperature as JSON: ``values`` for the argmax, ``dists`` for the three-way
distribution above. Neither returns a per-field ``origin``; the pack reports
``Fallback`` certainty for unknown input instead.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 50 / 60 / 70 °C
     - Engineering
     - the three temperature steps; published guides span roughly 45–80 °C and
       this
       ladder stays at the conservative end
   * - 40 / 50 / 60 / 80 min
     - Engineering
     - example durations, not validated limits
   * - low temperature as the unknown fallback
     - Safety
     - never learnable: the feedback channel cannot move it

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns ``low`` with 40 minutes and
       ``Fallback`` (``dryer.hpp:108``), which the branch assigns itself at
       ``:109``--``:111`` rather than leaving to the struct's default. Cases 12
       to 15 are that answer.
   * - Conflicting input
     - cotton at high heat would over-dry a large load, so the ``Cotton``
       branch reads ``in.load`` and takes ``medium`` for ``large``: case
       ``0,2`` is ``medium``. The load wins over the fabric's own step.
   * - Out-of-range input
     - ``input_case(16)`` wraps to case 0 and answers ``high``;
       ``xpert_rule_decide`` returns ``XPERT_ERR_RANGE`` for the same index
       rather than clamping it.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (fabric x load size) with a uniform prior, so ``adapt()``
does move the cell the last observation picked while the empty-cell fallback
stays frozen. Nothing here is calibrated: the prior is uniform and no training
data was used, so what learning shows is that the loop is wired, not that a
preference is worth following.

Three temperatures start at ``0.3333``. A feedback selecting ``medium`` for a
large cotton load lifts that cell to ``0.5000`` and leaves ``low`` and
``high`` at ``0.2500``. With no observation the three are ``0.3333`` again —
the frozen fallback, unchanged by the learning that just happened beside it.
That is the domain's protection stated as a number: a machine that has learned
what this household likes still answers ``low`` for a load it cannot classify.

.. literalinclude:: ../../examples/dryer.expected
   :language: text
   :caption: examples/dryer.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``cotton`` and ``large``. The rule
engine reads that cell of the decision table and returns ``medium`` — case 8
of ``dryer.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``cotton``/``large``
     - ``medium``
     - the cotton branch reads the load and steps down from ``high``
   * - Bayesian, prior
     - ``low``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``medium``
     - the feedback named ``medium``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``low``
     - the frozen fallback, unchanged by that feedback

The first line is a real disagreement: a uniform prior has no opinion about
cotton, and the argmax it reports is index 0. The third line agrees with the
rule engine only because the feedback was chosen to be the rule's own answer —
a test of the wiring, not evidence that two models agree. The fourth line is
the safety property: after that learning, a load it cannot read still gets
``low``.

Provenance and assumptions
--------------------------

The fabric-to-temperature relation is taken from two public appliance guides
(linked in the manifest). The specific durations are assumptions and are
marked as such; ``manifest().sources`` carries all of them, including the
``model_knowledge`` entry that says the fallback is a design choice.

Disclaimer and "may not say"
----------------------------

This example does not establish drying efficacy, energy performance, garment
protection or compliance with a safety standard. No certification, no
suitability claim for a specific garment, and no measured accuracy may be
stated for it.
