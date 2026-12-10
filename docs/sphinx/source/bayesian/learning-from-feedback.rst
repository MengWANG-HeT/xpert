Learning from feedback: what one call changes
=============================================

This page answers what ``apply_feedback`` writes, in which units, and what its
return code does not tell you. It does not answer how to choose a prior strength,
and it does not claim that feedback makes a model better: "better" is not a
quantity this engine stores. The entry points are :doc:`../reference/bayes`.

One call, in one paragraph
--------------------------

``apply_feedback`` takes the model by reference and a record of three fields:
the observation, the chosen values, and the values that were recommended
(``update.hpp:29``). It validates the observation against the model's own
condition schemas (``update.hpp:133``), refuses a selection set that contradicts
itself (``update.hpp:138``), then walks the selections. For each selection it
drops a gated sentinel (``update.hpp:155``), maps the value to an index in that
target's support (``update.hpp:158``), increments the fallback row unless the
attribute is frozen (``update.hpp:167``), and increments one cell of the count
table when every observed dimension can be located (``update.hpp:216``). It
returns a code and nothing else; the arrays are the only record that a call
happened (``update.hpp:132``, ``model.hpp:13``).

The arithmetic of one increment
-------------------------------

Two writes can happen per attribute, and they are not symmetric.

.. list-table:: Which counter moves
   :header-rows: 1
   :widths: 26 44 30

   * - Write
     - Condition
     - How much
   * - ``m0_alpha[bin]``
     - the attribute is not frozen
     - one, even when the cell cannot be located (``update.hpp:170``)
   * - ``alpha[cell, bin]``
     - every observed and upstream dimension was located
     - one, and skipped entirely otherwise (``update.hpp:216``)

The increment is a literal one. There is no weight, learning rate, decay or
per-call multiplier in the function (``update.hpp:13``). A feedback is one
imaginary observation, credited to the chosen value.

The result is a probability because inference divides the row by its sum before
it does anything else (``infer.hpp:148``). Only the ratios matter: a row of
``[1, 2, 1, 1]`` and a row of ``[2, 4, 2, 2]`` describe the same distribution,
and ``argmax`` is taken on the normalised vector (``infer.hpp:1120``). A count is
therefore not a score, a confidence or a margin. It is a concentration, and its
meaning is relative to the other entries in the same row.

The increment ignores the mask: a selection can add a count to a masked
value, and inference applies the mask during normalisation
(``infer.hpp:152``). Once the row is in use, that hidden count cancels out of the
visible distribution. It can still change which row is used: the empty-cell test
reads the raw row (``infer.hpp:97``), so a count on a hidden value can move the
attribute from its fallback row to this one, and that can change the visible
answer.

The prior-strength continuum
----------------------------

``prior_strength`` is not part of the update. It appears in one function,
``inject_direct_prior`` (``prior.hpp:26``), which writes a row from two numbers:
``base_prior`` in every entry, and ``base_prior + prior_strength`` in the entry
at ``k_star`` (``prior.hpp:30``). The result is a concentration vector, so the
strength is measured in the same unit as a count — a number of
pseudo-observations on one value, not a percentage or a per-domain weight.
The write is an assignment, not an accumulation (``prior.hpp:32``), so counts
already in that row are replaced rather than kept.

That is what makes it dimension-free: the same strength means the same number
of real counts before a rival takes the lead. With the preferred entry at
``base_prior + prior_strength``, a rival at a higher index needs
``prior_strength + 1`` increments to pass it, because the comparison is strict
(``infer.hpp:177``); a rival at a lower index needs only ``prior_strength``,
because at equal counts the tie already decides for the lower index. The
strength is a dial on how many corrections the expert's choice is worth.

Two caveats belong to the function. It never validates ``k_star``: an index
outside the row writes ``base_prior`` everywhere and encodes no preference, and
there is no return value in which to notice (``prior.hpp:9``). It also writes by
computed address without checking that the array is long enough
(``prior.hpp:11``). And because ``apply_feedback`` never reads the strength,
changing it after a call has no retroactive effect on counts already written.

Abstention and missing observations
-----------------------------------

One function locates a dimension, and it answers the same ``-1`` for four
different facts: the field is absent (``infer.hpp:299``), the wrapper says it is
unavailable (``infer.hpp:336``), a binned value falls below the first edge
(``infer.hpp:332``, which returns the ``-1`` of ``infer.hpp:54``), or a category
is not in the vocabulary (``infer.hpp:349``). Every caller folds the four
together. Inference adds the dimension name to one ``missing`` list
(``infer.hpp:678``); feedback sets ``skip_cell`` and stops locating
(``update.hpp:188``). "Was not sent" and "was sent but cannot be
placed" are one state, and neither the model nor the caller can tell which
happened from the answer alone.

The cost is paid at the answer, not at the call. When a dimension is missing and
its declared rule permits a fallback, the attribute answers from ``m0_alpha``
(``infer.hpp:709``), intersected with a conservative mask taken over every value
the missing dimension could have had (``infer.hpp:460``). That distribution does
not depend on the value that was sent. If the attribute is frozen, feedback
cannot move that fallback either (``update.hpp:167``), so an input the engine
cannot read stays at the declared answer however often it is corrected.

A binned value above the last edge is clamped into the last bin
(``infer.hpp:51``), while one below the first edge is unplaceable
(``infer.hpp:54``). And a dimension declared ``m0_fallback`` skips
the vocabulary check in the request validator entirely (``infer.hpp:1044``), so a
soft value the model cannot place is accepted rather than refused. The validator
is strict for a dimension that declares neither a fallback nor a binarisation
rule, and only for a source that begins with ``observed`` (``infer.hpp:1022``).

Structural conflicts, and the domain they were written for
----------------------------------------------------------

Before any count moves, the selections are checked for a contradiction
(``update.hpp:138``). The check knows five keys: ``execution_plan.prewash``
against ``execution_plan.soak_minutes`` (``update.hpp:106``), and
``execution_plan.dry_enabled`` against ``execution_plan.dry_temperature_c`` and
``execution_plan.dry_minutes`` (``update.hpp:117``).

Those are one domain's field names, hard-coded in the engine (``update.hpp:9``).
A selection set that uses other keys produces an empty list, so the same
contradiction expressed in different keys is accepted and counted. The
attribute header has a ``constraints`` member for exactly this kind of statement
(``model.hpp:69``); the loader copies it (``model.cpp:118``) and no update or
inference code reads it. The check is also typed optimistically: it calls
``get_int`` on the selections (``update.hpp:107``), and that accessor answers
zero for a string (``json.hpp:11``), so a selection of the wrong type can
satisfy or violate the rule as the integer zero.

There is no rollback
--------------------

The function edits the model as it iterates (``update.hpp:142``) and has no
staging, snapshot or undo (``update.hpp:11``). A later selection that fails — an
unknown target (``update.hpp:148``), a value outside the support
(``update.hpp:160``), a missing ``alpha`` array (``update.hpp:176``) — returns
immediately, and the increments already made for earlier selections stay.

"Earlier" means earlier in the map's key order, not earlier in
``topology_order``: the selections are a ``std::map`` (``json.hpp:37``) and the
loop walks it in lexicographic order (``update.hpp:142``). So which attributes
survive a failed call is decided by how their names sort. The return code does
not say whether anything moved; to know, compare the arrays before and after.

What one feedback proves, and what it does not
----------------------------------------------

A successful call proves the loop ran: the observation passed validation
(``update.hpp:133``), the selections were walked in key order
(``update.hpp:142``), and each selection that was not a gate sentinel was mapped
against its target's support (``update.hpp:158``). It returns success only after
the loop reaches its end (``update.hpp:221``), and the next inference reads
whatever the loop wrote (``infer.hpp:116``).

It does not prove that any count moved. A selection equal to the gate's sentinel
value is dropped before counting (``update.hpp:155``); a frozen attribute skips
the fallback write (``update.hpp:167``); an observation that cannot be located
skips the cell write (``update.hpp:188``). When the last two coincide, the call
succeeds with no array changed.

Nor does it prove the preference worth following. One count is one count
(``update.hpp:13``); the record carries no identity, no timestamp and no weight
(``update.hpp:29``), and the recommended value it carries is never read by the
update — the loop iterates the selections (``update.hpp:142``). Nothing
checks that the person who corrected the answer was right, and nothing compares
the new count against an outcome. The engine's only notion of evidence is that a
value was chosen.

That is the honest reading of the word "learning" here: a counted preference,
not a validated one.

What this page does not claim
-----------------------------

It does not claim that feedback converges, corrects a model or improves an
answer; no such property is measured on this path. It does not claim that a
refusal left the posterior untouched — the opposite is possible
(``update.hpp:11``). It does not claim the conflict check generalises
beyond its keys (``update.hpp:9``), or that ``prior_strength`` is calibrated for
any domain. And it does not repeat the limits that
:doc:`../evidence/boundaries` already lists with their pins.
