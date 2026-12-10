What adaptation looks like over time
====================================

A table can state that the rule engine never changes and the model does; it cannot show it.
The difference between the two methods is a shape, and this page draws it: eight rounds of
the same correction, applied to one fixed input, in three domains. The rule lane is a
horizontal line because ``evaluate()`` is a pure function of its input — it is re-asked every
round and returns the same value every time (``dishwasher.hpp:101``, ``dryer.hpp:106``). The
Bayesian lane climbs because each round adds one count to the cell the observation locates
(``update.hpp:216``), and the mass on the value the human keeps asking for rises with it. One
lane is flat for a different reason, and it is the most important line on the first figure:
where the model declares ``m0_frozen`` and the observation is missing, the answer cannot move
(``update.hpp:167``), however many corrections arrive.

Three lanes in one domain
-------------------------

The first panel uses one cell of the dishwasher pack — ceramic ware, medium soil — and one
question: the human wants ``normal65`` every round. Three series share that input.

.. figure:: ../../images/OUT_dishwasher_lanes_trend.png
   :alt: three curves over eight feedback rounds — a rule that never moves, a posterior that climbs, and a frozen fallback that cannot move
   :width: 900
   :align: center

   The dashed line is the rule engine: it answers ``normal65`` at all nine points because the
   input does not change and nothing in the call path can remember anything. The solid line is
   the Bayesian posterior on ``normal65``: it starts at ``0.2500`` — one of four values under a
   uniform prior (``uniform_model.hpp:160``) — and reaches ``0.7500`` after eight corrections.
   The dotted line is the same engine with no observation, and it stays at ``0.2500`` while the
   corrections pile up behind it. The vertical dotted line marks round 1, where the argmax
   first equals the asked-for value. **What the figure proves is the shape, not the height**:
   a method with no memory draws a horizontal line, a method with a counted posterior draws a
   rising one, and a frozen fallback draws a horizontal line even though its table is being
   written beside it.

The middle curve is the posterior mass, read from ``infer``'s ``dists`` before that round's
feedback is applied, not from the answer the engine returned. That distinction is why the
dashed and solid lines are not on the same scale: a rule has no distribution, so its value is
a point mass — ``1.0000`` when its answer is the asked-for value and ``0.0000`` when it is not.

Three domains in one panel
--------------------------

The second panel repeats the comparison across the three packs at once, so the curves do not
all start at the same height. Each pack declares a different number of output values — four
for the dishwasher program, three for the dryer temperature, four for the charging plan — and
a uniform prior therefore puts ``1/4``, ``1/3`` and ``1/4`` on the asked-for value at round 0.

.. figure:: ../../images/OUT_domain_fan_trend.png
   :alt: six curves over eight feedback rounds, three rule lanes at one and three posteriors climbing from different starting heights
   :width: 900
   :align: center

   Three dashed rule lanes, all at ``1.0000``: each domain's rules already answer what the human
   asks, so their point mass is one and their line cannot leave it. Three solid posteriors,
   starting at ``0.2500``, ``0.3333`` and ``0.2500`` and converging upwards at different rates:
   with four values the eighth correction leaves ``9/12`` on the asked-for value, with three it
   leaves ``9/11``. That difference is arithmetic, not a property of the domain — it is the
   count divided by the count plus the prior's weight, and nothing else.

Which three domains, and why these inputs
-----------------------------------------

+----------------+----------------------+---------------------------+---------------------------------+
| Domain         | Input                | Rule engine, round 0      | Bayesian engine, round 0        |
+================+======================+===========================+=================================+
| Dishwasher     | ceramic, medium      | ``normal65``              | ``glass40``                     |
+----------------+----------------------+---------------------------+---------------------------------+
| Dryer          | cotton, small load   | ``high``                  | ``low``                         |
+----------------+----------------------+---------------------------+---------------------------------+
| EV charging    | low charge, short    | ``fast``                  | ``trickle``                     |
+----------------+----------------------+---------------------------+---------------------------------+

The three were chosen because their output vocabularies differ in length and because each pair
genuinely disagrees at round 0. A uniform prior's argmax is the first declared value — the
conservative one (``infer.hpp:177``, compared with ``>`` so a tie keeps the lower index) — and
no rule here returns that value for this input. That is not a defect in either method: the rule
was written by somebody who knows the domain, and the model has counted nothing yet.

The measurement itself
----------------------

The program is a page-sized version of the loop every domain page describes. It builds each
model with the pack's own ``make_uniform_model()`` (``dishwasher.hpp:200``, ``dryer.hpp:209``,
``ev_charging.hpp:201``), re-asks the rule pack's ``evaluate()`` once per round, and between
rounds calls ``apply_feedback`` with the same observation and the same selection.

.. literalinclude:: ../../examples/adaptation.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: examples/adaptation.cxx — eight rounds, three domains, one frozen lane
   :start-after: // [curves]
   :end-before: // [/curves]

The loop is the whole measurement, and it is deliberately dull: read the distribution, record
the point, correct the model. Nothing caches the rule's answer — it is computed again each
round, which is how the flat line is *shown* rather than asserted. The ``.expected`` file below
is that loop's transcript, and the ``.csv`` is the same numbers in the shape the figure is
drawn from.

.. literalinclude:: ../../examples/adaptation.expected
   :language: text
   :caption: examples/adaptation.expected — the transcript, one row per round per lane

.. literalinclude:: ../../examples/adaptation.csv
   :language: text
   :caption: examples/adaptation.csv — the rows behind both figures

The safety case: where adaptation is not allowed
------------------------------------------------

The third lane of the first panel sends no observation at all and asks for ``intensive70``
eight times. The answer never becomes ``intensive70``: it stays ``glass40`` at every round, and
the mass stays at ``0.2500``.

The mechanism is one branch. ``apply_feedback`` increments the fallback row ``m0_alpha`` only
when the attribute does not declare ``m0_frozen`` (``update.hpp:167``), and the uniform builder
sets that flag on every attribute it emits (``uniform_model.hpp:171``). With no observation the
cell cannot be located, so the located-cell increment is skipped too (``update.hpp:188``). Both
writes are therefore suppressed, the stored distribution is untouched, and ``infer`` returns
the same value it returned before the first correction. The freeze is not an accident of this
program: it is the design that keeps "unknown input → safest output" true after learning, and
it is why the rule "a machine that has learned what this household likes still answers the
safest value for a load it cannot classify" holds.

**A flat line here is the feature, not a failure.** It says the feedback channel cannot reach
that row. If this lane climbed, the model would be learning to answer an unsafe value for an
input it cannot see.

What the figures do not show
----------------------------

These are uncalibrated packs. The prior is uniform because no data was used: every cell starts
at the same count (``uniform_model.hpp:160``), so the starting heights are ``1/k`` and not a
frequency measured from anything. A rising curve is a posterior mass under that prior, not
evidence of accuracy — it says the model has been told the same answer more times, and nothing
about whether that answer is right. The three "rule engine" curves are at ``1.0000`` because
they agree with the ask, not because a rule is correct: another input would put them at zero.

Nor does a curve say when the answer became *good*. The argmax flip is arithmetic: with four
values at ``1.0`` each, one correction makes the asked-for value ``2/5`` and the argmax moves at
once; with an expert prior of weight four on a rival (``prior.hpp:26``) that rival holds until
the fifth correction. The vertical line marks that round, not a moment of understanding.

Finally, the flat rule lane is a property of a pure function and nothing more. ``evaluate()``
reads its ``Input`` and returns a value (``dryer.hpp:106``); it has no state and no parameter. A
method that cannot be corrected is not thereby safe, and one that can be is not thereby right —
which is why the safety lane is drawn separately from the rule lane.
