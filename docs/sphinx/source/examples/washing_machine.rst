Washing machine
===============

.. domain-banner:: washing_machine
   :title: Status of this example

The washing machine is the domain this library was built around: one rule pack,
a frozen eight-program catalogue, and a Python reference the port is compared
against case by case. The banner above describes the **rule half**, the half
the manifest registers. Reference agreement is not a washing outcome: the
engine reproduces a specification, and nothing here knows whether a garment
survives the cycle it prescribes.

Dual-engine coexistence
-----------------------

This page does not print the shared dual-engine table: that table states a
uniform prior over one enumerable product, true of the nine domains that
register a ``BayesPack`` and false here, because this domain registers none.
``xpert_washing_evaluate`` is its only C entry point, and the program below
prints ``registry: rule=present bayes=absent``.

The adaptive half ships as a frozen known-answer asset —
``test_package/resources/kat/bayes_kat/model.bin``, schema ``washing-model-v1``
— not as a pack:

.. list-table::
   :header-rows: 1
   :widths: 16 34 50

   * - Aspect
     - Rule engine
     - Adaptive half
   * - Decision
     - a deterministic cascade over garment care facts
     - twelve execution-plan attributes from the reference's deployment model
   * - Certainty
     - a status, not a certainty
     - out of reach: no pack runs it
   * - Learning
     - none: ``adapt`` is an empty body
     - the engine has a feedback path; no registered pack receives one
   * - Evidence
     - zero divergence over the committed cases
     - 78 frozen answer vectors; no accuracy against a real load

Input vocabulary
----------------

The rule C API takes garments and colour settings; the model takes four
observed fields. The vocabularies differ in size:

.. list-table::
   :header-rows: 1
   :widths: 24 22 18 36

   * - Field
     - Rule engine
     - Model
     - Note
   * - ``materials`` / ``material``
     - 18-bit mask
     - one of 9
     - coarser than the header's bitset
   * - ``category`` / ``garment_type``
     - 19 categories
     - one of 9
     - same name, different depth
   * - ``dry_weight_g`` / ``weight_kg``
     - grams, NaN = missing
     - kilograms
     - a non-finite weight is a retry
   * - ``soil_level`` / ``stain``
     - 4 soil levels
     - one of 7 stains
     - two axes, not one under two names
   * - ``lint_giver`` / ``lint_taker``
     - yes / no / unknown
     - not observed
     - rule-only; a conflict is a split
   * - constructions, fill, finish, stain type, colour
     - masks and enums
     - not observed
     - rule-only

The 9 and the 7 are the model's own vocabulary sizes, not a summary of the
header's enums; every field is validated first, so an out-of-range mask is a
retry rather than a clamp.

Derived facts and conditions
----------------------------

The rule engine derives a care fact per garment before deciding; the
derivation, not the catalogue, makes two similar loads differ:

* **Wash risk** — a 20 °C ceiling for leather, fur or viscose;
  ``indeterminate`` for cashmere, silk, an unmasked "other", or unknown.
* **Mechanical action** — ``gentle_action`` is cleared only by an ordinary
  candidate, so lace, velvet, decoration and compression keep it.
* **Visible contamination** — a bio-stained garment cannot share a load.
* **Restrictive fill** — bulky, down, feather or polyester fill asks for the
  protective wash.

A risky or indeterminate garment routes the whole load to ``protect20``, which
is why the material slice below is dominated by that program.

Decision cascade (rule engine)
------------------------------

``WashingRulePack::evaluate`` runs in a fixed order:

1. More than 32 garments → ``RetryInput``; the bound is checked, not truncated.
2. No garments → ``RetryInput`` with the empty-load prompt.
3. Any invalid field → ``RetryInput``.
4. Dry weight above ``kDryWeightLimitG = 9000 g`` → ``ReloadReweigh``.
5. Any split reason → ``SuggestSplit``. The four reasons are a bitset computed
   in one pass, not a cascade; the transcript prints ``0x9`` for a load that is
   soil- and temperature-conflicted.
6. Otherwise one of eight programs: ``protect20`` for any risky, indeterminate
   or restrictive garment, then wool, denim, gentle, general, ``protect30``,
   ``protect40``.

Every transcript line carries ``rc=0``; the recommendation is ``out->status``,
not the return value, because the two share the 0–3 range.

.. literalinclude:: ../../examples/washing_machine.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/washing_machine.cxx — the decision table
   :start-after: // [rule]
   :end-before: // [/rule]

.. literalinclude:: ../../examples/washing_machine.expected
   :language: text
   :caption: examples/washing_machine.expected — this page's numbers

.. literalinclude:: ../../examples/washing_machine.csv
   :language: text
   :caption: examples/washing_machine.csv — the 72 rows counted above

Ten fields per garment over 32 garments leave no enumerable product, so the
table fixes every field but material and soil. ``washing_machine.csv`` holds the
72 rows; ``gentle`` and ``denim`` count zero because no plain top reaches them.

.. figure:: ../../images/OUT_washing_machine_decision.png
   :alt: The decision table: programme and settings for one plain top across every soil level

   One plain top at 1000 g, material by soil level, every other field flat —
   drawn from ``washing_machine.csv`` and pinned in ``figures.json``.

Inference topology (Bayesian engine)
------------------------------------

The shipped model declares twelve attributes and a ``topology_order`` of
twelve, so inference walks a dependency chain. Drying is gated by the drying
switch: where ``execution_plan.dry_enabled`` is 0 the frozen vectors record
``dry_temperature_c`` and ``dry_minutes`` as ``not_applicable``. Each attribute
runs locate-cell → build and mask → gate → take the mode (``infer.hpp:116``,
``infer.hpp:866``, ``infer.hpp:1120``).

No prior figure appears here: ``domain-prior`` reads a mirrored pack and no
washing-machine Bayesian pack is registered. The model's first anchor, a clean
cotton top at 3.5 kg, resolves to 20 °C, 800 rpm and 50 minutes.

Output vocabulary
-----------------

The C ABI returns one flat struct: a four-state ``status``, a ``program`` and
its borrowed ``program_name``, temperature, spin, duration and rinse count, the
``split_reasons`` bitset, and optional borrowed prompts. ``temperature_c`` is
``-2`` when nothing was recommended and ``-1`` for ambient water, so neither
sentinel is a temperature and only ``program`` separates "no recommendation"
from "cold wash".

The struct carries no ``origin`` and no ``certainty``; the C++ adapter writes
one ``recommendation_status`` field, marked ``Deterministic``. The model's
twelve attributes cover the execution plan (prewash, soak, water temperature,
spin speed), the drying switch and its two gated values, spin and wash minutes,
detergent and softener dose, and one cleaning event.

Thresholds and constraint roles
-------------------------------

.. list-table:: Rule-engine thresholds / constraints (role)
   :header-rows: 1

   * - Constant
     - Value
     - Role
     - Note
   * - ``kDryWeightLimitG``
     - 9000 g
     - Safety
     - total dry weight; never learns
   * - ``kLoadTierLowG`` / ``kLoadTierHighG``
     - 3000 / 6000 g
     - Engineering
     - load tiers for program selection
   * - ``soil_index_boundary``
     - 30 / 70
     - Preference
     - the manifest marks it learnable; the rule pack cannot act on that
   * - per-program temperature/spin/duration
     - catalogue
     - Engineering
     - frozen parameters

Learning demonstration
----------------------

The rule pack cannot learn: ``RuleEngine::adapt`` is an empty body and the
engine holds no state, so a repeated call returns the same program, minutes and
spin whatever feedback it is handed. The transcript's last two decision lines
are that statement as an experiment — ``same_input_1`` and ``same_input_2``
differ in nothing.

The adaptive half has a feedback path in the engine, but nothing here feeds this
domain's model through it: the model is a frozen asset, and the vectors exercise
inference, not learning. No program here can produce a prior/posterior pair.

Behaviour comparison
--------------------

Every other page here puts two answers on one input side by side, because both
engines are registered. Only one is here, so the comparison is a call against
a second call, plus the registry line that explains the missing column:

.. literalinclude:: ../../examples/washing_machine.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: examples/washing_machine.cxx — one input, two calls, and the registry
   :start-after: // [compare]
   :end-before: // [/compare]

The two lines are identical because the cascade has no state: nothing lets this
engine disagree with itself, and ``bayes=absent`` is printed, not assumed.

Provenance and assumptions
--------------------------

* **Rule engine** — a line-for-line port of ``washing_machine_expert``, the
  frozen reference specification.
* **Adaptive model** — the reference implementation's deployment artefact,
  schema ``washing-model-v1``, twelve attributes, reproduced as a test vector
  whose sha256 the vector gate pins.

Disclaimer and "may not say"
----------------------------

This library promises no real washing, sterilising, shrinkage, deformation or
no-damage outcome; its limits are suggestions that a control layer must
enforce.

**May say** — the rule engine has zero divergence from its reference over the
committed cases; the recommender is a Class A software item.
**May not say** — "supports Class B", "meets IEC 60730", "AI-driven",
"automatically learns user habits".

Stage timing
------------

Main wash and spin are recomputed for daily and heavy loads: a 1 kg heavy
cotton load prints 90 minutes where the catalogue lists 97.

.. list-table:: 8-program catalogue defaults (temperature/spin/total + five stage minutes)
   :header-rows: 1

   * - Program
     - Temp
     - Spin
     - Total
     - Steam soak
     - Main wash
     - One rinse
     - Softener rinse
     - Final spin
   * - Daily wash
     - 30°C
     - 800
     - 58
     - —
     - 32
     - 10
     - 5
     - 11
   * - Heavy soil
     - 40°C
     - 800
     - 97
     - 30
     - 37
     - 12
     - 7
     - 11
   * - Wool
     - 30°C
     - 600
     - 52
     - —
     - 32
     - 9
     - 5
     - 6
   * - Dark denim
     - cold
     - 800
     - 50
     - —
     - 29
     - 9
     - 5
     - 7
   * - Gentle
     - 30°C
     - 800
     - 75
     - 30
     - 24
     - 9
     - 5
     - 7
   * - Protective 20°C
     - 20°C
     - 400
     - 53
     - —
     - 31
     - 9
     - 5
     - 8
   * - Protective 30°C
     - 30°C
     - 600
     - 75
     - 30
     - 24
     - 9
     - 5
     - 7
   * - Protective 40°C
     - 40°C
     - 600
     - 85
     - 30
     - 34
     - 9
     - 5
     - 7

Parity evidence
---------------

The rule engine matches the Python reference ``washing_machine_expert`` with
zero divergence over the **5,000 committed sample cases**
(``test_package/resources/parity_cases.sample.csv``). All eight programs and all
four status codes appear, and the denim branch alone supplies 640 rows, so the
sample is not a short prefix. It exercises soil, lint and soil-plus-temperature
as split reasons; a case whose only reason is visible contamination does not
occur here.

A larger sweep run outside this repository is not evidence here: its logs are
not shipped. On the adaptive half the evidence is the 78 frozen vectors, which pin
implementation against contract attribute by attribute and say nothing about
"contract = real world".
