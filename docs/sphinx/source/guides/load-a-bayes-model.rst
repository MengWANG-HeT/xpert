Loading a Bayes model
=====================

A ``model.bin`` is a JSON header followed by a block of numbers the header
points into. This page answers what the loader requires, what it copies, and
which malformed files it accepts. It does not answer how a model is produced:
this library trains nothing.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer who has been handed a ``model.bin`` and has to decide whether
       to trust it
     - **Question**
     - what must the file contain, and what will the loader accept without
       telling me?
   * - **Before you start**
     - a model file or the builder that writes one, a C++17 compiler and the
       ETL headers
     - **After this page**
     - you can say which header fields the loader validates, which it copies
       unchecked, and what each refusal code means
   * - **Evidence**
     - ``bayes-golden-kat``, ``f2-bayes-observation-discriminates``
     - **Out of range**
     - fitting a model from data; there is no trainer here, and
       :doc:`../reference/bayes` lists the entry points without a format

The task
--------

You are going to load a file, ask it a question and act on the answer. Three
things can go wrong first: the file is not what it claims, it is what it claims
but missing a member, or it is well formed and says something you did not
expect. Only the first two are errors. The format matters line by line because
the loader is where every promise about the model is kept or inherited:

.. list-table:: Three layers, one file
   :header-rows: 1
   :widths: 24 38 38

   * - Layer
     - What it is
     - What the loader does with it
   * - length prefix
     - four bytes, little-endian ``uint32``, the header's size
     - reads it first (``model.cpp:75``), refuses a header that would run past
       the end (``model.cpp:81``)
   * - header
     - JSON: a schema version, shared vocabularies, one entry per attribute
     - parses it, then copies the members it knows; the rest is preserved
   * - body
     - raw ``float32`` or ``int32``, no padding, addressed by byte offset
     - copies each array out by the named offset, one bounds check each
       (``model.cpp:136``)

There is no checksum, no compression and no alignment requirement, which is why
a file can load successfully and still be wrong: the loader validates
addresses, not meaning. Every header field is read; the third column below is
the part that surprises people.

.. list-table:: Header fields and what the loader does
   :header-rows: 1
   :widths: 22 46 32

   * - Field
     - What the loader does with it
     - Refuses when
   * - ``schema_version``
     - copied to the model
     - absent or empty (``model.cpp:94``)
   * - ``model_version``
     - copied; empty when absent
     - never (``model.cpp:103``)
   * - ``shared``
     - copied whole; inference reads its vocabularies here
     - never (``model.cpp:104``)
   * - ``topology_order``
     - concatenated; ``infer`` walks it in order
     - never (``model.cpp:105``)
   * - ``attributes``
     - one ``Attribute`` per element
     - not an array (``model.cpp:97``)
   * - ``target_attribute``
     - read unconditionally, used as the map key
     - never: a missing one becomes ``""`` (``model.cpp:113``)
   * - ``model_kind``
     - stored, never interpreted
     - never (``model.cpp:114``)
   * - ``condition_schema``, ``support``, ``gate``, ``constraints``
     - copied if present, ``null`` otherwise
     - never (``model.cpp:115``)
   * - ``m0_frozen``
     - ``true`` only for a present boolean
     - never: absent means ``false`` (``model.cpp:119``)
   * - ``arrays``
     - iterated; each name becomes a key inference looks up
     - never: absent means no arrays (``model.cpp:121``)
   * - ``dtype``
     - selects the float or int payload
     - anything but ``float32`` / ``int32`` (``model.cpp:147``)
   * - ``shape``
     - multiplied for the byte count; row-major
     - never; disagreement surfaces as the offset check
   * - ``offset_bytes``
     - where this array starts in the body
     - negative, or past the body's end (``model.cpp:136``)

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 36 64

   * - Header
     - What it is responsible for
   * - ``xpert/engine/bayes/model.hpp``
     - ``Model``, ``Attribute``, ``Array`` and the three entry points:
       ``load_model``, ``load_model_bytes``, ``serialize_model``
   * - ``xpert/engine/bayes/json.hpp``
     - the header's JSON, and the accessors whose silent coercion is half of
       what this page is about
   * - ``xpert/pack/uniform_model.hpp``
     - ``UniformModelBuilder``, a valid file without a trainer
   * - ``xpert/engine/bayes/infer.hpp``
     - ``infer``, so the round trip can be shown answering rather than loading
   * - ``xpert/api/xpert_api.h``
     - ``xpert_bayes_load_model``, the C entry point that wraps the same parser

Two rows deserve a sentence. ``model_kind`` is stored and never consulted, so a
file claiming a kind this engine lacks loads and answers. And ``offset_bytes``
is bounds-checked but not overlap-checked: two arrays may point at the same
bytes and you get both.

A minimal program
-----------------

The program builds a three-by-three model, writes four unequal rows into it,
serialises it, loads the bytes back, and asks the *loaded* model every cell.
Nothing is re-implemented to make the table true: ``serialize_model`` and
``load_model_bytes`` are the shipped functions, and the gate links them.

.. literalinclude:: ../../examples/load_a_bayes_model.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/load_a_bayes_model.cxx — the model, its bytes, and the same model read back
   :start-after: // [build]
   :end-before: // [/build]

The refusals frame a header by hand, which is what a broken writer produces.

.. literalinclude:: ../../examples/load_a_bayes_model.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: docs/sphinx/examples/load_a_bayes_model.cxx — eight shapes the loader refuses
   :start-after: // [refuse]
   :end-before: // [/refuse]

It prints:

.. literalinclude:: ../../examples/load_a_bayes_model.expected
   :language: text
   :caption: docs/sphinx/examples/load_a_bayes_model.expected — one round trip, nine cells, eight refusals

The first line is the file's own arithmetic: 994 bytes is four of length, 870
of header and 120 of body — thirty floats. Here the header outgrows the data,
so a big file does not imply a big model.

Where the numbers come from
---------------------------

Nine is not typed anywhere: it is the product of the two dimensions declared
with ``add_condition``, and inference addresses the array with the same
row-major product, so a shape that disagrees shows up as an offset refusal
rather than as a wrong answer.

The counts are the program's; the probabilities are those counts normalised: ``[6 1 1]`` is 6/8 = 0.750, and the five untouched rows are
``[1 1 1]``, which is 1/3 = 0.333. The builder's starting value is one float
per label (``uniform_model.hpp:160``), and ``m0_alpha`` is the same value in a
one-dimensional array (``uniform_model.hpp:166``).

The split into four populated and five empty cells is not a stored flag.
``is_empty_cell`` answers "are all the counts equal" (``infer.hpp:102``), so a
row of ``[2 2 2]`` is as empty as ``[1 1 1]``; both fall back to ``m0_alpha``.
Counts that grow in step are evidence of nothing, and nothing in the file
records that a discarded row was ever there.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 38 36

   * - Symptom
     - Cause
     - Check
   * - a header with no ``target_attribute`` loads, and the model holds one
       attribute whose name is the empty string
     - the key is read with no ``contains`` guard (``model.cpp:113``), and the
       accessors answer absence with a null that stringifies to ``""``
       (``json.hpp:70``)
     - print the attribute names after loading: the transcript shows the quoted
       empty name, and a map keyed by ``""`` breaks every named lookup
   * - a file that declares another schema version loads with code 0
     - only non-empty is checked (``model.cpp:94``). There is no
       expected-version argument anywhere in the loader, and
       ``XPERT_ERR_MODEL_VERSION`` has no producer in this library
       (``xpert_types.h:45``)
     - compare ``model.schema_version`` yourself. The program loads
       ``load-demo-v9`` and prints 0, which is the whole finding
   * - ``infer`` returns success and a ``null`` value
     - an attribute with no ``arrays`` loads fine (``model.cpp:121``), the
       distribution lookup then fails (``infer.hpp:119``), and the failure is
       recorded as "this attribute abstains" rather than returned
       (``infer.hpp:1115``)
     - check the value, not the code. The transcript prints ``load 0, infer 0,
       value is null: 1``, and a caller branching on the code reads that as an
       answer
   * - a hostile file allocates its whole claimed length before a byte is
       validated
     - ``load_model`` sizes the buffer from ``tellg`` (``model.cpp:64``) and
       only then bounds the header (``model.cpp:81``)
     - bound the file yourself and hand ``load_model_bytes`` what you read;
       this is the file entry point's behaviour, not the parser's

Evidence
--------

Two claim ids cover part of this page. ``bayes-golden-kat`` covers the
inference arithmetic that turns the loaded arrays into a distribution.
``f2-bayes-observation-discriminates`` covers the fact that a delivered pack is
a conditional model rather than a dimensionless prior.

No claim in the ledger covers the container: there is no id for "the loader
refuses a truncated file", for "``serialize_model`` round-trips", or for the
field list. Those are read from ``model.cpp`` and ``model.hpp``. This page does
not claim the format is stable, versioned in a way that protects you, or
checked for meaning — a file that loads is a file whose addresses are in range.
It does not claim ``serialize_model`` is byte-exact, because the header goes
through a JSON writer that keeps six decimals (``model.hpp:11``), and it does
not claim any model here is calibrated: nothing in this example was trained.

Figure
------

.. figure:: ../../images/OUT_load_a_bayes_model_decision.png
   :alt: the nine source-by-demand cells, coloured by the mode the loaded model returns
   :width: 900
   :align: center

   Each cell is one ``infer`` call on the *loaded* model, coloured by the value
   it returned. Four cells answer from their own row; five are empty and answer
   from ``m0_alpha``, which is why they all return the first declared value. The
   picture is a map of where the file has evidence, not of what the right answer
   is. **It does not show a probability of being correct, an accuracy or a
   trained model: the counts were typed by this page's program, and four
   hand-written rows cannot support a claim about a real water supply.**

.. literalinclude:: ../../examples/load_a_bayes_model.csv
   :language: text
   :caption: docs/sphinx/examples/load_a_bayes_model.csv — the nine rows behind the figure
