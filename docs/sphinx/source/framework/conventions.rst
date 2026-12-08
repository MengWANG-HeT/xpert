Conventions: names, error codes, and what is enforced
=====================================================

This page answers what this library expects of a name and an error code, and
which of those expectations a check actually holds. It does not answer what a
role means — that is :doc:`../guides/thresholds-and-safety`.

Align first, then compare
-------------------------

Nothing in this library can be compared against an outside implementation until
the two agree on names, on the direction of "no answer", and on units. A
comparison run before that measure the conventions, not the behaviour; the
units half of the problem is on :doc:`symbols`.

The conventions below are not a preference: they are what the tree already does.
The code is the specification, and where a header and this page disagree, the
header is correct and the page is the defect.

Names this library fixes
------------------------

.. list-table::
   :header-rows: 1
   :widths: 22 40 38

   * - Item
     - Convention
     - Enforced by
   * - type names
     - UpperCamel, and the name states the role rather than the storage:
       ``ThresholdDecl``, ``PackManifest``, ``FieldSpec`` (``manifest.hpp:34``,
       ``manifest.hpp:66``, ``vocabulary.hpp:29``)
     - none -- ``.github/misc/.clang-tidy`` enables no identifier check
   * - functions and free calls
     - lower_snake: ``guard_learnable`` (``thresholds.hpp:28``),
       ``apply_feedback`` (``update.hpp:132``)
     - none -- same reason
   * - constants
     - ``k`` then UpperCamel: ``kMaxObservationFields``
       (``observation.hpp:30``), ``kDryWeightLimitG``
     - none -- same reason
   * - data members
     - lower_snake; a private member adds a trailing underscore: ``buffer_``
       (``rule.hpp:106``)
     - none -- same reason
   * - macros
     - ``XPERT_`` then upper snake: ``XPERT_ABI_VERSION``,
       ``XPERT_ERR_ROLE`` (``xpert_types.h:26``)
     - none -- same reason
   * - exported C functions
     - ``xpert_`` then the family: ``xpert_rule_decide`` for the rule side,
       ``xpert_bayes_adapt`` for the Bayesian side (``bridge.cpp:387``,
       ``bridge.cpp:315``)
     - none -- the prefix is a convention, not a rule
   * - internal helpers
     - the prefix is dropped inside the anonymous namespace: ``rule_decide``
       beside the exported ``xpert_rule_decide`` (``bridge.cpp:101``)
     - none -- and this is the row where dropping it is correct
   * - header guard
     - ``#pragma once``, never a named guard macro (``rule.hpp:1``)
     - none -- every public header follows it and nothing checks the next one
   * - file suffix
     - ``.h`` and ``.c`` for C, ``.hpp`` and ``.cpp`` for C++
     - the build's file patterns, which is why a file with another suffix is
       silently not built

The last row has a mechanical consequence rather than a stylistic one: a header
with the wrong suffix is not compiled, not reported, and not in the package.
``CMakeLists.txt`` holds the four patterns and sits outside the citation gate's
file set (``citation_gate.py:71``).

The error-code family
---------------------

One enum, five families, and the family is the decade.

.. list-table::
   :header-rows: 1
   :widths: 16 42 42

   * - Family
     - Values and what they mean
     - Enforced by
   * - general
     - 0 OK, 1 null argument, 2 out of range, 3 wrong state
       (``xpert_types.h:32``)
     - the indexed rule entry checks its pointers and returns 1 before
       dispatching (``bridge.cpp:389``)
   * - model
     - 10 schema, 11 version, 12 shape (``xpert_types.h:38``)
     - the loader, through its out-parameter (``bridge.cpp:250``)
   * - state
     - 20 version, 21 corrupt (``xpert_types.h:43``)
     - inference, when a stored distribution will not form
       (``infer.hpp:127``)
   * - feedback
     - 30 inconsistent, 31 out of range (``xpert_types.h:47``)
     - the adapt edge, on text it cannot parse (``bridge.cpp:321``)
   * - role
     - 40, a frozen role reached the updatable channel
       (``xpert_types.h:51``)
     - ``guard_learnable`` produces it, and nothing in the library calls it
       (``thresholds.hpp:9``)

Each code has exactly one message, and an unrecognised number gets a fallback
string instead of silence (``version.c:45``). That much is mechanical.

The numbering is not. Three of the twelve values are produced by nothing in the
library — the state code, the model-version code and the state-version code — so
a branch on one of them can never fire (``error.hpp:13``). Of the twelve, exactly
one value is pinned by a test; the others can be renumbered with every check
green (``xpert_types.h:13``). Two consequences follow for a consumer: branch on
the enumerator, never on the number, and do not treat a missing code as evidence
that the condition cannot occur.

The width is also not yours to assume. It is chosen by the compiler — four bytes
by default, one under short enums — and a loader writes through a caller-owned
pointer to it, so a caller built the other way hands over an object the library
will overrun (``xpert_types.h:9``).

Comparing against an external reference
---------------------------------------

Three alignments turn a comparison into a measurement.

**The error table.** A vendor's code set is usually flat and theirs; ours is
five decades. Map each external condition to a family first, and record the ones
that have none: a condition this library cannot express is a finding, not a gap
to smooth over.

**The direction of "no answer".** Our rule path refuses rather than truncates
(``rule.hpp:88``), and our C++ result distinguishes "no value" with a separate
flag (``types.hpp:281``) while our C surface encodes it in the value
(``washing_api.h:54``). A reference that returns a default in either position
will disagree with us on every missing input, and the disagreement is about the
encoding, not the decision.

**The units.** Two numbers in different frames compare the frames;
:doc:`symbols` is where each is written down.

What this page does not claim
-----------------------------

One claim id covers part of this page: ``bounded-containers-refuse``, for the
refusal rule cited above. No claim in the ledger covers naming, the decade
layout, the width of the error type, or the ``xpert_`` / ``xpert_bayes_`` prefix
split — those are read from the headers.

This page does not claim to be a coding standard. It records what the tree
already does and names the check that holds each row; where the last column says
``none``, a new file can break the row and nothing turns red. A ``none`` row is an
absence, and no citation can prove an absence — which is why those cells name the
check that would have to exist instead of pointing at a line.
