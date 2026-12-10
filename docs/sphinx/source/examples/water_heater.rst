Water heater
============

.. domain-banner:: water_heater_rule
   :title: Status of this example

A domestic water heater stores energy in a tank and is asked for two
temperatures that must not be the same: hot enough to be useful, cool enough
at the tap not to scald.

The reader brings the draw and the incoming water temperature. The decision is
one of three setpoints: 49, 55 or 60 °C.

This page is the washing-machine loop with a different vocabulary and a
different conservative answer: the scald-safe setpoint. A shower draw returns
49 °C unconditionally because this example has no thermostatic mixing valve,
so the stored temperature is the temperature that reaches a person.

Dual-engine coexistence
-----------------------

.. domain-coexistence::

This example is **uncalibrated**. It shows how a domestic hot-water setpoint domain is
wired into both engines; it does not establish scald safety, Legionella control, or
compliance with any plumbing code for a real installation.

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Use
     - shower, dishwashing
     - the draw was not identified
   * - Inlet temperature
     - cold, normal
     - the incoming water temperature was not read

The Bayesian pack declares one categorical target, ``heat_level``, over the three
setpoint steps the rule engine can return.

Two dimensions, three draws by three inlet temperatures. The header a reader
would open is ``include/xpert/examples/water_heater.hpp``; the ``Values``
column below is the ``Use`` and ``Inlet`` enumerators verbatim, and the same
list becomes the figure's axis labels.

Derived facts and conditions
----------------------------

No derived facts. The setpoint is a function of the level, so the level is the only thing
the decision produces; the page shows the number as well because a reader needs it.

Decision cascade (rule engine)
------------------------------

Three use values by three inlet values is 9 cases, and the conformance suite asserts the
declared product equals the declared case count. ``shower`` returns 49 °C unconditionally:
there is no thermostatic mixing valve at the outlet in this example, so the stored
temperature is the temperature that reaches a person. Every other use steps up — 55 °C for
a normal inlet, 60 °C for a cold one — to store enough hot water.

Either unknown value returns 49 °C. The conservative choice is not the coldest one: 49 °C
is at the scald ceiling and above the range where Legionella multiplies fastest, so it is
the only step that is defensible without knowing the use.

Nine cases, the smallest table in this set. The program walks ``input_case()``
from 0 to 8, counts the setpoints and names cases 0 and 8; the enumeration
writes ``water_heater.csv``. Dimension 0 varies fastest, so case ``i`` is
column ``i % 3`` and row ``i / 3``.

.. literalinclude:: ../../examples/water_heater.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/water_heater.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_water_heater_decision.png
   :alt: the nine water-heater cases, coloured by the setpoint step the rule engine returns
   :width: 900
   :align: center

   Every cell is one call to ``evaluate()``. Seven of the nine return
   ``safe49``: the whole shower column, the whole ``unknown`` use column, and
   the one cell where a known draw meets an unread inlet. **It does not show a
   stored volume, a recovery time or a confidence; the colours are steps, and
   this figure makes no claim about Legionella control at any of them.**

.. literalinclude:: ../../examples/water_heater.csv
   :language: text
   :caption: examples/water_heater.csv — the nine rows behind the figure

Inference topology (Bayesian engine)
------------------------------------

``Water_heaterBayesPack`` declares two conditioning dimensions — use and inlet
temperature — and one categorical target, so the model holds nine cells rather
than one. The prior is uniform because no data was used: every cell starts at
``1.0`` and ``argmax`` therefore returns index 0. The schema lists ``safe49``
first and declares ``support.conservative_index: 0`` beside that order, so the
fallback is the conservative value rather than whichever value happened to be
written down first.

The bars below are that distribution, not an illustration of one:

.. domain-prior:: water_heater_bayes

``make_uniform_model()`` returns that model in memory, so the transcript below
runs against the pack rather than against a loaded copy.

.. literalinclude:: ../../examples/water_heater.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/water_heater.cxx — the inference loop
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The rule engine returns a heating level, a setpoint in degrees Celsius and a
certainty. The Bayesian engine returns the level as JSON, with ``values`` for
the argmax and ``dists`` for the three-way distribution. No per-field
``origin`` is returned; unknown input is reported as ``Fallback`` certainty.

Thresholds and constraint roles
-------------------------------

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Threshold
     - Role
     - Note
   * - 49 °C
     - Safety
     - the scald ceiling summarised from CPSC guidance; the shower path never
       exceeds it
   * - 60 °C storage
     - Engineering
     - the storage temperature the source recommends, and it presumes a mixing
       valve the example does not model
   * - 55 °C
     - Engineering
     - an example intermediate step, not a calibration
   * - 49 °C as the unknown fallback
     - Safety
     - never learnable: a preference cannot raise the fallback past the scald
       ceiling

Failure modes
~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 78

   * - Mode
     - What happens here
   * - Unknown input
     - either dimension at its last value returns the default ``HeatOut``:
       ``safe49``, ``Fallback`` (``water_heater.hpp:114``). Cases 6 to 8 are
       that answer.
   * - Conflicting input
     - a cold inlet argues for 60 °C of storage while a shower draw caps at 49
       °C. ``Use::Shower`` returns before the inlet is read at all, so case
       ``0,0`` is ``safe49`` and never ``store60``: the draw wins over the
       inlet.
   * - Out-of-range input
     - ``input_case(9)`` wraps to case 0 and answers ``safe49``;
       ``xpert_rule_decide`` refuses the index with ``XPERT_ERR_RANGE``.

Learning demonstration
----------------------

The rule pack does not learn. The Bayesian pack is a two-dimensional
conditional model (use case x inlet temperature) with a uniform prior, so
``adapt()`` does move the cell the last observation picked while the
empty-cell fallback stays frozen -- and here the frozen fallback is the whole
point, because an unreadable draw has to keep landing on the safe setting
rather than on whatever the household has been picking lately.

``safe49``, ``warm55`` and ``store60`` start at ``0.3333``. A feedback
selecting ``safe49`` for a shower from a cold inlet lifts that cell to
``0.5000`` and leaves the other two at ``0.2500``. The argmax was already
``safe49``, so the learning shows as a sharper distribution rather than a
different answer. With no observation the three are ``0.3333`` again: the
unheated answer stays available no matter how often somebody has asked for 60
°C.

.. literalinclude:: ../../examples/water_heater.expected
   :language: text
   :caption: examples/water_heater.expected — this page's numbers

Behaviour comparison
--------------------

Both engines were asked the same question: ``shower`` and ``cold``. The rule
engine reads that cell of the decision table and returns ``safe49`` — case 0
of ``water_heater.csv``. The Bayesian engine is handed the same two values as
observations:

.. list-table::
   :header-rows: 1
   :widths: 30 20 50

   * - Call
     - Answer
     - What produced it
   * - Rule engine, ``shower``/``cold``
     - ``safe49``
     - the shower branch returns before the inlet is read at all
   * - Bayesian, prior
     - ``safe49``
     - uniform, so the argmax is index 0 and says nothing yet about this input
   * - Bayesian, after one feedback
     - ``safe49``
     - the feedback named ``safe49``, which is the rule engine's own answer
   * - Bayesian, no observation
     - ``safe49``
     - the frozen fallback, unchanged by that feedback

Four agreeing lines here are four statements of one constant. The shower
branch returns before the inlet is read, so the rule engine cannot answer
anything but ``safe49`` for this input; ``safe49`` is also the prior's argmax
and the frozen fallback. Learning shows as a sharper distribution, not a
different answer, and nothing on this page can make the two engines disagree —
worth saying plainly rather than presenting as corroboration.

Provenance and assumptions
--------------------------

The 25–45 °C growth band, the 60 °C storage recommendation and the 49 °C scald
ceiling come from two public health sources, linked in the manifest with an
access date. The dishwashing step, the inlet bands, and the fallback are
assumptions and are marked as such.

Disclaimer and "may not say"
----------------------------

This example does not establish scald safety, Legionella control, energy
performance, or compliance with a plumbing code. No certification, no
potable-water claim, and no measured accuracy may be stated for it.
