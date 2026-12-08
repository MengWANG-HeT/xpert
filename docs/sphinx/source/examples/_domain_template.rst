:orphan:

<Title>
=======

.. domain-banner:: <domain>
   :title: Fidelity

<One paragraph naming the tension this domain actually has: what two of its states
pull in opposite directions, in the vocabulary of the people who work with it. A
sentence that would still be true of the washing machine is boilerplate and belongs
in no domain page.>

<One paragraph on what the reader brings — the two declared dimensions as a person
would observe them — and what the single decision returns. Say which of the two is a
property of the thing and which is a reading, because that distinction decides which
one wins when they conflict.>

<One paragraph tying this page to the method: it is the washing-machine loop with a
different vocabulary and a different conservative answer, and here that answer is
<the fallback label>.>

This example is runnable, explainable and extensible. It is **uncalibrated** and
is not suitable for controlling a real device without independent domain
research and validation.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

Input vocabulary
----------------

<!-- TODO: each enum value has a name and defined behaviour (DoD 2). -->

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - <Dimension>
     - <v1, v2, v3>
     - <what an unavailable reading means here>
   * - <Dimension>
     - <v1, v2, v3>
     - <what an unavailable reading means here>

<One sentence naming the header a reader would open, and one saying the Values
column is the pack's enumerators verbatim: the same list becomes the figure's axis
labels, so the table copies the vocabulary rather than summarising it.>

Derived facts and conditions
----------------------------

<!-- TODO: derived/conditional facts. -->

Decision cascade (rule engine)
------------------------------

<!-- TODO: decision cascade / decision table; every declared input combination
returns a defined state (DoD 3); Unknown -> most conservative output (DoD 4). -->

<One paragraph on the case count, the enumeration, and the index convention:
dimension 0 varies fastest, so case i is column i % dim0 and row i / dim0 — the
convention xpert_rule_decide also takes.>

.. literalinclude:: ../../examples/<domain>.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/<domain>.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_<domain>_decision.png
   :alt: <the N cases, coloured by the label the rule engine returns>
   :width: 900
   :align: center

   <How many of the N cases return which label, so the caption states the skew
   the picture shows. **It does not show a confidence, a probability or a
   measurement: two cells of one colour are the same instruction.**>

.. literalinclude:: ../../examples/<domain>.csv
   :language: text
   :caption: examples/<domain>.csv — the rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

<!-- TODO: schema (target attribute + conditions + support + gate + shared
vocabulary) + uniform prior over cells, frozen empty-cell fallback (DoD 4). -->

<One paragraph naming the two conditioning dimensions, the cell count, and the
target value the schema lists first with support.conservative_index: 0 beside it.>

.. domain-prior:: <domain>_bayes

<One paragraph on the transcript below: make_uniform_model() returns the model by
value, so the loop needs no file on disk.>

.. literalinclude:: ../../examples/<domain>.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/<domain>.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

<!-- TODO: per-field origin (Supported / Prior / Unsupported) and certainty
(Deterministic / Confident / Fallback / Abstain). -->

<One paragraph on the three parts of a Recommendation — values, options, dists —
and on Fallback certainty for unknown input.>

Thresholds and constraint roles
-------------------------------

<!-- TODO: threshold/constraint role table (Safety / Engineering / Preference;
Safety never learnable, D-09). -->

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - <the label the default output carries, with the evaluate() line that
       returns
       it, and which case numbers produce it>
   * - Conflicting input
     - <two values pulling opposite ways, which one the cascade lets win,
       quoting the
       case index and the label the table produces for it>
   * - Out-of-range input
     - <what input_case() does with an index past the end (it wraps) against
       what
       xpert_rule_decide does (it refuses with XPERT_ERR_RANGE)>

Learning demonstration
----------------------

<!-- TODO: feedback channel is disabled for the rule engine; Bayesian side
holds a uniform prior with no training data. -->

<One paragraph quoting this domain's three distributions: the prior, the
posterior after one feedback selecting <label>, and a request with no
observation. The third is the point — m0_frozen keeps it where it started, so
the model can learn what a readable input deserves and still answer <fallback>
for an input it cannot read.>

.. literalinclude:: ../../examples/<domain>.expected
   :language: text
   :caption: examples/<domain>.expected — this page's numbers

Behaviour comparison
--------------------

<!-- TODO: run both engines on one input and show the two answers side by
side. -->

Both engines were asked the same question: <value 0> and <value 1>. The rule
engine returns ``<label>`` — case <n> of ``<domain>.csv`` — and the Bayesian
engine is handed the same two values as observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, <value 0>/<value 1>
     - ``<label>``
     - <the branch that decides this cell>
   * - Bayesian, prior
     - ``<first label>``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``<label>``
     - the feedback named ``<label>``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``<first label>``
     - the frozen fallback, unchanged by that feedback

<One paragraph on which of the four lines actually agree, and on why agreement
after the feedback is a wiring check rather than evidence that two models
agree.>

Provenance and assumptions
--------------------------

<!-- TODO: every rule/threshold carries a src or assumption (G16). -->

Disclaimer and "may not say"
----------------------------

<!-- TODO: no accuracy / efficacy / certification claim (DoD 7). -->
