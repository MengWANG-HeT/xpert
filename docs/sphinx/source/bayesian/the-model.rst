What a Bayesian model is here
=============================

This page answers what the artefact contains, what the loader checks, what the
uniform builder leaves empty, and how the file is identified. It does not answer
what a feedback changes — that is :doc:`learning-from-feedback` — and it does not
repeat the loader's field-by-field instructions
(:doc:`../guides/load-a-bayes-model`).

The artefact in memory
----------------------

A ``Model`` is two version strings, a shared object, an order and a map of
attributes (``model.hpp:82``). The shared object holds the vocabularies, bin
edges and constraints (``model.hpp:85``); the order is target names
(``model.hpp:86``) and the map is keyed by them (``model.hpp:87``).

One ``Attribute`` is one target (``model.hpp:63``). Four members carry what
inference reads, one flag decides whether the fallback row learns, and one member
nothing reads:

.. list-table:: What an attribute carries
   :header-rows: 1
   :widths: 22 46 32

   * - Member
     - What it holds
     - Read by
   * - ``support``
     - the target's own output vocabulary: category names or bin edges
     - the returned value and the row width (``infer.hpp:67``)
   * - ``condition_schema``
     - the evidence dimensions, each with a name, a source and a value type
     - locating a row and sizing it (``infer.hpp:263``)
   * - ``arrays``
     - the arrays, keyed by name: counts and, optionally, a mask
     - every read and every increment (``infer.hpp:116``)
   * - ``gate``
     - whether the field applies at all, and the sentinel when it does not
     - the branch before inference (``infer.hpp:865``)
   * - ``m0_frozen``
     - whether feedback may move the fallback row
     - the update (``update.hpp:185``)
   * - ``constraints``
     - a list the loader copies
     - nothing here: no inference or update code reads it (``model.cpp:119``)

An array is a dtype tag, a shape and a payload (``model.hpp:32``). Its four
accessors check neither bound nor dtype (``model.hpp:9``), so a wrong accessor is
a crash rather than an error.

Target values are not in ``shared``
-----------------------------------

The two vocabularies are separate, and confusing them produces an index that
means nothing. An observed categorical dimension's values live in
``shared.vocabularies[domain]``, which sizes the dimension (``infer.hpp:274``); a
target's values live in its own ``support``, which inference returns
(``infer.hpp:67``). A name can appear in both at different positions, so compare
by text, not by index.

Two arrays and one flag
-----------------------

``alpha`` is the table that carries evidence. Its shape is one row per cell and
one entry per output value; the uniform builder writes ``{cells, k}`` and fills
every entry with one (``uniform_model.hpp:181``). ``m0_alpha`` is a single row
of ``k`` entries (``uniform_model.hpp:187``), used when a cell holds no
evidence.

"Empty" is computed, not stored: a row counts as empty when all its entries are
equal (``infer.hpp:97``). A row of ``[2, 2, 2]`` is therefore as empty as
``[1, 1, 1]``, and inference falls back to ``m0_alpha`` for both
(``infer.hpp:128``). Nothing in the file records that a row was once different.

``m0_frozen`` guards exactly one write. When it is true, feedback skips the
``m0_alpha`` increment (``update.hpp:185``) while ``alpha`` still learns
(``update.hpp:234``). The builder sets it true on every attribute it emits
(``uniform_model.hpp:195``), so a delivered uniform model keeps its fallback at
the declared distribution while a located cell can still move. The flag is a
boolean in the header, defaulting to false when absent (``model.hpp:74``).

What the loader accepts, and how it refuses
-------------------------------------------

``load_model`` reads a path and hands the bytes to ``load_model_bytes``
(``model.cpp:66``); both entry points run the same checks. The codes separate
format from shape: a file that is not a whole model is
``XPERT_ERR_MODEL_SCHEMA``, and a file that parses but cannot be addressed is
``XPERT_ERR_MODEL_SHAPE``.

.. list-table:: The checks, in the order the loader makes them
   :header-rows: 1
   :widths: 48 26 26

   * - Check
     - Code on failure
     - Line
   * - the file opens
     - ``MODEL_SCHEMA``
     - ``model.cpp:54``
   * - the file is at least four bytes, so a length exists
     - ``MODEL_SCHEMA``
     - ``model.cpp:60``
   * - the length prefix ends inside the file
     - ``MODEL_SCHEMA``
     - ``model.cpp:82``
   * - the header parses as JSON
     - ``MODEL_SCHEMA``
     - ``model.cpp:89``
   * - ``schema_version`` is present and not empty
     - ``MODEL_SCHEMA``
     - ``model.cpp:95``
   * - ``attributes`` is an array
     - ``MODEL_SHAPE``
     - ``model.cpp:98``
   * - each array's offset and length stay inside the body
     - ``MODEL_SHAPE``
     - ``model.cpp:137``
   * - each array's ``dtype`` is ``float32`` or ``int32``
     - ``MODEL_SHAPE``
     - ``model.cpp:148``

Version is presence, not compatibility. The loader compares ``schema_version``
with nothing (``model.cpp:95``); neither loader signature takes an expected
version (``model.hpp:115``), and the code named for a version mismatch has no
producer here (``error.hpp:13``). A file that declares any non-empty version
loads the same way; comparing it is the caller's job.

The same asymmetry runs through the rest of the header. A missing
``target_attribute`` is read as the empty string, because the key is read
without a presence check and the string accessor answers empty for a missing
value (``model.cpp:114``, ``json.hpp:70``). A missing ``arrays`` member leaves
the attribute with no arrays (``model.cpp:122``), which inference later reports
as a shape failure (``infer.hpp:119``). The loader validates addresses, not
meaning.

The uniform builder: a valid model, nothing learned
---------------------------------------------------

``UniformModelBuilder`` declares conditioning dimensions and then one target per
attribute (``uniform_model.hpp:7``). For each target it writes a row per cell
filled with one (``uniform_model.hpp:182``), a fallback row of one
(``uniform_model.hpp:188``), a conservative index of zero
(``uniform_model.hpp:168``), and the frozen flag (``uniform_model.hpp:195``).
Each dimension is marked ``m0_fallback``, so a missing observation falls back
rather than being refused (``uniform_model.hpp:100``). ``finish()`` returns the
model by value (``uniform_model.hpp:139``); nothing validates it on the way out.

What it leaves unlearned is deliberate. Every cell is equal, so every cell is
empty by the equality test (``infer.hpp:97``) and every answer comes from
``m0_alpha`` (``infer.hpp:128``). With equal entries the mode is the lowest
index (``infer.hpp:177``), which is why an untrained model answers the first
declared value in every row — and why the builder's comment requires that first
value to be the conservative one (``uniform_model.hpp:108``). The builder also
cannot report a failure: each declaration returns the builder itself, and the
cell count multiplies the dimension sizes into an ``std::int64_t`` with no
overflow check (``uniform_model.hpp:9``).

The conformance check for a Bayesian pack reads the model the builder produces:
each attribute must have an ``alpha`` array (``conformance.hpp:301``), carry a
uniform alpha (``conformance.hpp:305``), declare ``support``
(``conformance.hpp:314``) with ``conservative_index`` zero (``conformance.hpp:320``),
and answer index zero (``conformance.hpp:352``) with equal probabilities on an
empty observation (``conformance.hpp:362``).

A report is only as wide as its checks. ``ok()`` is ``failures.empty()`` and
ignores the ``skipped`` list (``conformance.hpp:92``), so a pack that does not
provide a uniform model reports ok while none of those checks ran
(``conformance.hpp:379``). Read the two lists, not the boolean.

The file on disk
----------------

The format is a four-byte little-endian header length, the header as JSON text,
and a body of raw numbers that the header addresses by byte offset
(``model.cpp:76``, ``model.cpp:86``). No padding, checksum or compression; each
array is copied by its named offset with one bounds check (``model.cpp:137``).

The writer is not byte-exact. The header goes through ``serialize_json``, which
prints a double with ``std::to_string`` (``json.cpp:327``), so a value keeps six
decimals and no more (``model.hpp:11``); an export followed by an import changes
a float that needed a seventh. Offsets are recomputed from zero on write
(``model.cpp:171``), so an export's byte layout need not match the file it was
loaded from.

The reader is recursive: ``parse_value`` recurses once for each object and each
array it meets (``json.cpp:43``, ``json.cpp:49``, ``json.cpp:52``), and the only
bound is the input length (``json.cpp:7``). Deeply nested text exhausts the
stack instead of returning a code. That text need not come from a file: the C
inference entry point hands caller bytes to the same parser (``json.cpp:7``).
The JSON boundary is therefore not only a load-time boundary, and it has no
depth limit at either entry.

The file whose size is pinned
-----------------------------

The recorded-vector test runs against one frozen model: 68566 bytes, with a
full sha256 digest beginning ``e201d1a3`` (``kat.json:22``, ``kat.json:23``). The
provenance document records the same length and digest, names its schema and
twelve attributes, and explains why this file rather than the reference
implementation's training model (``PROVENANCE.md:10``, ``PROVENANCE.md:11``,
``PROVENANCE.md:13``, ``PROVENANCE.md:26``).

The pin proves identity, not quality. The model the vectors were generated
against is the model in the tree: the check hashes the file and compares it with
the pin (``kat_gate.py:261``, ``kat_gate.py:263``), and compares the length too
(``kat_gate.py:270``). A sibling model in the reference implementation has the
same byte count and different content (``PROVENANCE.md:19``), so a length
assertion alone would not notice a swap; that is why the digest is pinned too
(``PROVENANCE.md:28``).

What this page does not claim
-----------------------------

It does not claim that a file which loads means something: the loader checks
addresses and a dtype, not intent (``model.cpp:137``). It does not claim the
format is versioned protectively — the version is copied and never compared
(``model.cpp:104``). It does not claim byte-exact export (``model.hpp:11``), or
that a delivered uniform model has been trained or calibrated: every cell starts
equal (``uniform_model.hpp:182``). The entry points and their error codes are
:doc:`../reference/bayes`.
