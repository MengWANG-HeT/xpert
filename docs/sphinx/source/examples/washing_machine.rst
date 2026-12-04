Washing machine (flagship domain)
=================================

The washing machine is xpert's **flagship domain** and its most complete
demonstration: the rule engine is **F1 reference-aligned**, the
Bayesian engine is **F2 walk-through** (verified correct, not verified
accurate). These labels are defined in :doc:`/framework/fidelity`. Reference
agreement does not prove a real washing outcome.

.. domain-banner:: washing_machine
   :title: Fidelity

The banner above is rendered from this pack's manifest, and it describes the
**rule half only** — that is the pack the manifest registers. The Bayesian half
is a separate model, and its own posture is the one stated at the top of this
page: correctness verified against the contract, accuracy unverified.

Dual-engine coexistence
-----------------------

This domain does **not** use the shared ``domain-coexistence`` table, and the
reason matters. That table says the Bayesian side holds a uniform prior with no
training data, which is true of the nine F2 skeletons and false here: the
flagship's Bayesian engine is trained on synthetic data and does move when it
receives feedback. Printing the shared table on this page would have made ten
pages look isomorphic by saying something untrue about one of them.

So the two engines relate like this instead:

.. list-table::
   :header-rows: 1
   :widths: 16 30 54

   * - Aspect
     - Rule engine
     - Bayesian engine
   * - Decision
     - a deterministic cascade over garment care facts
     - a per-attribute posterior; the highest is chosen
   * - Certainty
     - ``Deterministic``, or ``Fallback`` on an unknown input
     - ``Deterministic`` / ``Confident`` / ``Fallback`` / ``Abstain``
   * - Learning
     - none: ``adapt`` is a no-op and the output never drifts
     - explicit feedback updates the concentrations, bounded by the mask
   * - Evidence
     - zero divergence from the Python reference over the committed cases
     - differential equivalence plus golden samples; no accuracy against the real world is measured

The rule engine is the frozen spec and the Bayesian engine is the adaptive one;
neither is derived from the other, and this page shows both rather than
collapsing them into one answer.

Input vocabulary
----------------

The rule C API accepts an array of garments and load-level colour settings.
The Bayesian API accepts JSON observations described by its model contract.
The following is a conceptual comparison, not a list of interchangeable API
field names: see the C header and the model schema for the exact names.

.. list-table:: Input fields (canonical)
   :header-rows: 1

   * - Field
     - Rule engine
     - Bayesian engine
     - Note
   * - ``material``
     - required
     - required
     - 18 materials, as a bitset
   * - ``garment_type``
     - required
     - required
     - 19 garment categories
   * - ``weight``
     - required (grams)
     - required (kg)
     - unit-normalised; each engine converts
   * - ``stain`` / ``soil_level``
     - required
     - required
     - stain category / soil level
   * - ``lint_giver`` / ``lint_taker``
     - required
     - ignored
     - rule-only (lint-give/take conflict)
   * - ``constructions`` / ``bulk_or_fill`` / ``special_finish`` / ``stain_type`` / ``color_strategy`` / ``color_group``
     - required
     - ignored
     - rule-only

Derived facts and conditions
----------------------------

The rule engine derives a care fact per garment before deciding:

* **Wash risk** — ``risk_detected`` / ``indeterminate`` (e.g. the care
  temperature ceiling of wool, leather, or cashmere).
* **Mechanical action** — ``gentle_action`` (lace / velvet / decoration /
  compression → gentle).
* **Visible contamination** — ``visible_contamination`` (vomit / excrement →
  must be a separate load).
* **Restrictive fill** — ``is_restrictive_fill`` (bulky / down / feather /
  polyester fill → protective wash).

Decision cascade (rule engine)
------------------------------

``WashingRulePack::evaluate`` routes in a fixed priority:

1. Empty load → ``RetryInput`` (no recommendation).
2. Total dry weight > ``kDryWeightLimitG = 9000 g`` → ``ReloadReweigh``.
3. Visible contamination → ``SuggestSplit`` (reason ``visible_contamination``).
4. Mixed light/heavy soil → ``SuggestSplit`` (reason ``soil_conflict``).
5. Lint-give/take conflict → ``SuggestSplit`` (reason ``lint_conflict``).
6. Incompatible temperatures → ``SuggestSplit`` (reason ``temperature_conflict``).
7. Otherwise route by material/category/stain/load to one of 8 programs →
   ``Recommendable``.

Inference topology (Bayesian engine)
------------------------------------

The Bayesian engine infers attribute by attribute in ``topology_order``; the
12 attributes follow their upstream dependencies (a drying temperature is
gated by the drying switch). Each attribute runs locate-cell → normalise →
argmax → gate → mask.

Output vocabulary
-----------------

The rule C API returns a status, program, settings, split reasons and prompts
in ``xpert_washing_result_t``. It does not expose per-field ``origin`` or
``certainty``. The generic C++ rule adapter currently writes one
``recommendation_status`` field with that metadata. The washing Bayesian
reference model produces 12 attributes; its C API returns JSON values.

.. list-table:: Rule C API output
   :header-rows: 1

   * - Field
     - Type
   * - ``status``
     - 4 states
   * - ``program`` / ``program_name``
     - 8 programs
   * - ``temperature_c`` / ``spin_rpm`` / ``wash_duration_min`` / ``rinse_count``
     - numeric
   * - ``split_reasons``
     - bitset
   * - ``retry_prompt`` / ``reload_prompt``
     - optional messages

.. list-table:: Bayesian-engine output (12 attributes)
   :header-rows: 1

   * - Attribute
     - Note
   * - ``execution_plan.prewash`` / ``soak_minutes`` / ``water_temperature_c`` / ``spin_rpm``
     - prewash / soak / water temperature / spin speed
   * - ``execution_plan.dry_enabled`` / ``dry_temperature_c`` / ``dry_minutes``
     - drying switch / drying temperature / drying duration (gated: not drying → ``not_applicable``)
   * - ``execution_plan.spin_minutes`` / ``wash_minutes`` / ``detergent_ml`` / ``softener_ml``
     - spin / wash duration / detergent / softener dose
   * - ``cleaning.cleaning_event``
     - self-clean event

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
     - total dry-weight gate (load safety, never learns)
   * - ``kLoadTierLowG`` / ``kLoadTierHighG``
     - 3000 / 6000 g
     - Engineering
     - load-tier boundaries (program selection)
   * - per-program temperature/spin/duration
     - see program catalogue
     - Engineering
     - frozen parameters (F1)

Learning demonstration
----------------------

* **Rule engine** — no learning (``adapt`` is a no-op); deterministic output
  never drifts.
* **Bayesian engine** — explicit feedback can update model concentrations.
  The caller must enforce which selections are permitted; the current
  Bayesian feedback interface does not expose threshold-role enforcement.

Deterministic vs adaptive (behaviour comparison)
------------------------------------------------

For unchanged input the rule engine returns the same result. In the illustrated
simulation the Bayesian distribution changes with feedback. This example does
not prove that independently defined rule and Bayesian models are equivalent.

.. figure:: ../../images/OUT_xpert_sim_drift_coexistence.png
   :alt: Both engines coexist: the rule engine anchors the baseline while the Bayesian engine adapts

   The rule engine does not drift; the Bayesian engine drifts from the prior
   toward the user's preference.

Stage-duration breakdown (F1 extra)
-----------------------------------

The following are catalogue defaults. For daily and heavy loads, the actual
spin speed and duration can be adjusted based on the input load.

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

Parity and evidence summary (F1 extra)
--------------------------------------

The rule engine matches the Python reference ``washing_machine_expert`` with
zero divergence over the **5,000 committed sample cases**
(``test_package/resources/parity_cases.sample.csv``). Those cases are a
stratified selection rather than a prefix, so they reach **every program the
engine can produce** — all eight, plus the non-recommendation statuses and all
four status codes — including the denim branch, which a prefix never reached.
The larger exhaustive sweep (61,172 / 91,745) was run locally against the
reference implementation; its logs live under ``workspace/`` and are not
shipped with this repository, so it is not claimed here. The Bayesian engine verifies "implementation = contract" via
differential equivalence plus golden samples (12 attributes match value for
value), but "contract = real world" is unproven (synthetic-data training).

Provenance and assumptions
--------------------------

* **Rule engine** — a deterministic 1:1 port of ``washing_machine_expert``
  (F1 frozen; core logic unchanged).
* **Bayesian engine** — trained on synthetic data generated by
  ``washing_machine_expert_bayesian`` ("washing_rec v1"), aligned field by
  field with its model contract.

Disclaimer and "may not say"
----------------------------

This library promises no real washing, sterilising, shrinkage, deformation, or
no-damage outcome; temperature/weight limits are suggestions and must be
enforced in a control layer.

**May say** — the rule engine has zero divergence from its reference; the
recommender is a Class A software item.
**May not say** — "supports Class B", "meets IEC 60730", "AI-driven",
"automatically learns user habits".
