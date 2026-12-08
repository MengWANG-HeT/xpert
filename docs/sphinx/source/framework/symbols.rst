Symbols, units and frames
=========================

This page answers where a quantity's unit, frame and sign are written down, and
what each name in the prose is allowed to mean. It does not answer which role a
threshold carries — that is :doc:`../guides/thresholds-and-safety` — and it does
not redefine a term, which is :doc:`glossary`.

Where a unit is written down
----------------------------

The vocabulary has a field for it. ``FieldSpec`` carries a ``unit`` beside the
canonical name and the two engine aliases, and its comment names the spellings
in use (``vocabulary.hpp:33``). The field is never filled: every rule pack
declares ``Vocabulary`` as an empty marker type — the washing pack at
``rule_pack.hpp:183``, and the other nine rule packs the same way — so no symbol
in the tree arrives with a declared unit attached. The Bayesian packs do not
declare one at all; their schema is a different shape.

That leaves two places a unit can live, and both are weaker than a field:

* inside the identifier, when the author put it there — ``dry_weight_g``
  (``types.hpp:245``), ``spin_rpm`` (``types.hpp:231``),
  ``wash_duration_min`` (``types.hpp:232``);
* in a trailing comment, when the author did not — ``ambient_water`` means
  "cold or ambient water", scoped to denim (``types.hpp:230``), which is a
  temperature class and a fabric hint rather than a unit: the boolean name can
  say none of it.

The named constants give the unit up entirely. ``kTemp20``, ``kSpin400`` and
``kMin52`` are temperature, drum speed and minutes respectively
(``rule_pack.hpp:39``, ``rule_pack.hpp:43``, ``rule_pack.hpp:71``), and nothing
in the name survives to tell you which is which. The table below is what the
suffixes would have been.

The symbol table
----------------

.. list-table::
   :header-rows: 1
   :widths: 20 30 12 20 18

   * - Symbol
     - What it names
     - Unit
     - Frame
     - Defined at
   * - ``dry_weight_g``
     - mass of one garment
     - gram
     - one item; the pack sums the load
     - ``types.hpp:245``
   * - ``kDryWeightLimitG``
     - ceiling on that sum
     - gram
     - the whole load
     - ``rule_pack.hpp:35``
   * - ``kLoadTierLowG``
     - first tier boundary on the same sum
     - gram
     - the whole load
     - ``rule_pack.hpp:36``
   * - ``temperature_c``
     - the setpoint a program runs at
     - °C
     - the program
     - ``types.hpp:229``
   * - ``care_wash_max_c``
     - the maximum wash temperature the garment tolerates
     - °C
     - the garment
     - ``types.hpp:269``
   * - ``ambient_water``
     - "do not heat", as a boolean
     - none
     - the program
     - ``types.hpp:230``
   * - ``spin_rpm``
     - drum speed
     - rpm
     - the program
     - ``types.hpp:231``
   * - ``wash_duration_min``, stage ``_min``
     - elapsed time, per stage and per program
     - minute
     - program and stage
     - ``types.hpp:232``, ``types.hpp:214``
   * - ``rinse_count``
     - how many rinses the answer asks for
     - count
     - the recommendation
     - ``types.hpp:286``
   * - ``temperature_c`` (C ABI)
     - the same setpoint through the C surface, widened to 32 bits
     - °C
     - the C result
     - ``washing_api.h:54``
   * - ``kTemp20`` … ``kMin97``
     - the same quantities with the unit dropped from the name
     - none in the name
     - the pack
     - ``rule_pack.hpp:39``, ``rule_pack.hpp:76``
   * - ``item_count``, ``kMaxLoadItems``
     - how many garments a request carries
     - count
     - the load
     - ``types.hpp:257``, ``types.hpp:33``
   * - ``kMaxObservationFields``
     - how many fields one observation holds
     - count
     - the container
     - ``observation.hpp:30``
   * - ``kMaxVocabularyFields``
     - the same bound, counted per list
     - count
     - the container
     - ``vocabulary.hpp:26``, ``vocabulary.hpp:11``
   * - ``prior_strength``
     - extra prior weight for one expert answer
     - a pseudo-count, no unit
     - the prior table
     - ``prior.hpp:27``
   * - ``alpha``, ``m0_alpha``
     - the stored counts a distribution is formed from
     - pseudo-counts, no unit
     - posterior, and missing-observation fallback
     - ``update.hpp:132``
   * - ``-2`` / ``-1`` in the C result
     - "nothing recommended" / "ambient water"
     - none; packed into the value
     - the C ABI result
     - ``washing_api.h:54``

Three frames that change the meaning
------------------------------------

**Per item and per load.** ``dry_weight_g`` is one garment. The pack sums the
finite ones into a total (``rule_pack.hpp:683``) and compares that total with the
load ceiling (``rule_pack.hpp:686``). The two are both grams and both named
``_g``; using one where the other belongs is off by the number of garments.

**Setpoint, label ceiling, and "no heating".** A program runs at a temperature
(``types.hpp:229``), a garment carries a maximum it will tolerate
(``types.hpp:269``), and ambient water is a boolean that says the question does
not apply (``types.hpp:230``). Three declarations, one physical quantity, three
different frames.

**Sentinel and flag.** The C++ result says "there is no temperature" with a
separate field, ``has_temperature`` (``types.hpp:281``). The C ABI says it in the
value: ``-2`` when nothing was recommended and ``-1`` when the answer is ambient
water (``washing_api.h:54``), which the header notes means a single test for
"less than zero" cannot tell the two apart (``washing_api.h:11``). Same
quantity, two encodings, and a caller moving between the surfaces has to know
which one it is reading. The width moves with it: the C++ member is a 16-bit
integer (``types.hpp:229``) and the C field is 32 bits (``washing_api.h:54``), so
a value copied across needs the range checked at the narrow end, not the wide
one.

Roles and value families
------------------------

The remaining names carry no unit at all, and the point of listing them is that
nobody should attach one.

.. list-table::
   :header-rows: 1
   :widths: 26 44 30

   * - Name
     - What it encodes
     - Where
   * - ``ThresholdRole``
     - who may change a value: Safety, Engineering, Preference
     - ``thresholds.hpp:25``
   * - ``role`` on a declaration
     - the same three words as free text, checked by nothing
     - ``manifest.hpp:36``, ``manifest.hpp:9``
   * - ``Origin``
     - where a value came from: computed here, a domain default, or outside
       this engine's vocabulary
     - ``decision.hpp:27``
   * - ``Certainty``
     - how much the engine trusts it
     - ``decision.hpp:34``
   * - ``SafetyClass``
     - the context a pack is intended for
     - ``manifest.hpp:25``
   * - ``XPERT_ABI_VERSION``
     - a protocol counter, not a version
     - ``xpert_types.h:26``

``Origin`` and ``Certainty`` are independent: a value the engine computed can
still be the fallback one, because the two fields have separate defaults and
were never combined into one scale (``decision.hpp:78``, ``decision.hpp:79``).

What this page does not claim
-----------------------------

There is no symbol registry behind this page and no gate over it. The table is
maintained by hand from the declarations it points at, and a symbol that appears
in the documentation without a row here turns nothing red.

No claim in the ledger covers units, frames or signs.

This page does not claim that any unit is checked: the vocabulary declares a
``unit`` field that no pack fills, nothing in the tree converts between units,
and no gate reads this table.
