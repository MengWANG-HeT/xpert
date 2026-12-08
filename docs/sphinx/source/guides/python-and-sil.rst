What Python can do, and what it cannot
======================================

There is a pybind11 module in this repository, it is built by default, and it
binds the C ABI rather than the C++ headers. This page answers what is on that
surface, what one tick of a software-in-the-loop loop returns through it, and
where the loop stops. It does not answer how to install the module — that is
:doc:`../getting-started` — and it does not claim the module is exercised by
anything you can run from a clone.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer driving a device model from a Python test harness
     - **Question**
     - which calls are on the module, and which field means what when it is
       negative?
   * - **Before you start**
     - a built package that ships ``xpert_python``, and the garment vocabulary
       from :doc:`../examples/washing_machine`
     - **After this page**
     - you can read a ``washing_evaluate`` result without mistaking a sentinel
       for an answer
   * - **Evidence**
     - ``rule-engine-zero-heap``, ``f2-bayes-observation-discriminates``
     - **Out of range**
     - running the module in CI; see the Evidence section for what that costs

The task
--------

A harness wants the device under test to answer like the device. The module
gives it two things: ``washing_evaluate``, which is the deterministic rule
pipeline taking a dict of garments and handing back a dict of fields, and
``BayesModel``, which is a handle over a ``model.bin`` file with ``infer``,
``adapt`` and export/import for power-loss recovery. Around them sit
``abi_version``, ``version_string``, ``err_str``, ``rule_shape``,
``rule_decide`` and ``bayes_uniform_model``.

The loop is a tick: build a request, call, read the status, act, feed the
observation back. The failure mode that matters is not an exception — it is a
negative number that looks like data. Four of the result's five numeric fields
use a sentinel when nothing was recommended, and two of them use *different*
sentinels. You are done with this page when you can tell, from the printed
output, which ticks recommended something and which simply refused.

.. list-table:: The module, entry by entry
   :header-rows: 1
   :widths: 30 34 36

   * - Name
     - Signature
     - What it is over
   * - ``washing_evaluate``
     - ``dict → dict``
     - ``xpert_washing_evaluate``, which wraps ``WashingRulePack::evaluate``.
       Keys are hand-copied in both directions
   * - ``BayesModel``
     - ``path`` then ``infer`` / ``distribution`` / ``adapt`` /
       ``export_state`` / ``import_state``
     - ``xpert_bayes_*``. The model is loaded once and mutated in place
   * - ``rule_shape`` / ``rule_decide``
     - ``(pack, indices) → list / str``
     - the generic by-id door. ``washing_machine`` is not reachable through it
   * - ``bayes_uniform_model``
     - ``pack → bytes``
     - the uniform prior of an example domain, as ``model.bin`` bytes. Without it
       a Python caller could not build a model for those domains

What you need
-------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Header or file
     - What it is responsible for
   * - ``xpert/examples/washing_machine/washing_api.h``
     - the flat request and result structs, and the comment that names every
       sentinel. This is the vocabulary the dict is a translation of
   * - ``xpert/examples/washing_machine/types.hpp``
     - the enumerations the dict's integer fields index: materials is a
       bitset, everything else is a position in one of these
   * - ``xpert/api/xpert_api.h``
     - the by-id entry points, and ``xpert_err_str``, which is the only error
       text a Python caller sees
   * - ``api/python_bindings.cpp``
     - the binding itself. Not includable: it defines the module's init
       function, so it is a translation unit like any other

A minimal program
-----------------

The program is C++, not Python, and that is the honest part of this page. No
tracked program in this repository imports ``xpert_python``; the module is
built when a package is created and its consumer test is registered only if the
built package happens to ship it
(``test_package/CMakeLists.txt``). So what follows is the C++ call the binding
makes, with the same copying on the way out — every number a Python caller can
read, in the order it reads them.

.. literalinclude:: ../../examples/python_and_sil.cxx
   :language: cpp
   :linenos:
   :dedent: 0
   :caption: docs/sphinx/examples/python_and_sil.cxx — six ticks through the call the binding wraps

Six ticks, and two of them recommend something:

.. literalinclude:: ../../examples/python_and_sil.expected
   :language: text
   :caption: docs/sphinx/examples/python_and_sil.expected — four refusals, two recommendations, and 16 sentinel fields

The ``xpert_washing_evaluate -> 0 (ok)`` line is the trap written out: the
return code is ``ok`` for all six ticks, because a refusal is not an error.
``status`` is where the answer is, and it is the only field that is
unambiguous.

Where the numbers come from
---------------------------

The five numeric fields come from ``program_entry()`` in
``include/xpert/examples/washing_machine/rule_pack.hpp`` — the frozen program
catalogue — and from ``resolve_program()``, which overwrites the duration and
the spin for the daily and heavy programmes by load tier. ``temperature_c=30``
for the cotton tick is ``kTemp30`` in that catalogue, and the ``51`` minutes is
``resolve_program``'s ``kMin25 + 10 + 5 + 11`` for a low-tier daily wash, not
the catalogue's 58.

The sentinels are chosen in ``src/api/bridge.cpp`` when the typed result is
copied into the C struct: ``has_temperature`` false becomes ``-2``, while the
other three use ``-1``; and an ambient-water programme reports ``-1`` for
temperature. Two absences and one real value share the sign bit, which is why
the figure has three classes rather than two.

``program_name`` is never null. The bridge substitutes ``未推荐`` when the typed
name is empty, so a caller cannot test for "no programme" by testing the
string; ``program == 0`` is the only signal, and ``ProgramId::None`` is 0 by
declaration position.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1
   :widths: 26 36 38

   * - Symptom
     - Cause
     - Check
   * - ``-1`` is read as a low temperature
     - ``temperature_c`` is ``-1`` for ambient water and ``-2`` for "no
       recommendation", while spin, duration and rinse use ``-1`` for "no
       recommendation"
     - branch on ``status`` first and on ``temperature_c == -1`` only inside the
       recommendable case. The figure's ``ambient`` column is one cell, the
       denim tick
   * - ``if not out["program_name"]`` never fires
     - an empty name is replaced with a placeholder, so the key is always a
       non-empty string
     - test ``out["program"] == 0``. The placeholder is a message, not a
       signal
   * - adding a field to the result does not reach Python
     - the dict is built key by key in ``api/python_bindings.cpp``, so a new
       member of ``xpert_washing_result_t`` is invisible until someone edits
       the binding
     - count the keys the binding sets against the struct's members. Nothing
       compares them
   * - a missing request key raises ``KeyError`` instead of returning a refusal
     - the binding reads ``it["materials"]`` and friends directly, so an
       omitted key is an exception on the Python side and never reaches the
       engine
     - send a complete dict. ``status`` covers malformed values; the binding
       covers missing keys, and only by throwing

Evidence
--------

``rule-engine-zero-heap`` covers the engine that ``washing_evaluate`` reaches:
one fixed buffer, no allocation on any path. ``f2-bayes-observation-discriminates``
covers the Bayesian half's conditioning dimensions, which is what makes
``bayes_uniform_model`` worth shipping.

This page does not claim that ``xpert_python`` is tested by CI. It is built
only when a package is created with ``enable_python_bindings`` and a host
toolchain, the consumer test is added only if the built package ships the
module, and no workflow asserts that it did — a skipped consumer prints a
status line and the run stays green. It does not claim the dict keys are
generated from the structs, and it does not claim any Python code in this
repository was executed to produce the transcript above: the program is C++,
and it is compiled and diffed by the same gate as every other example.

Figure
------

.. figure:: ../../images/OUT_python_and_sil_decision.png
   :alt: four result fields across six ticks, coloured by whether the field carries a value, an ambient marker or a sentinel
   :width: 900
   :align: center

   One column per tick, one row per result field, coloured by which kind of
   number the field holds. Two columns carry values and four are entirely
   sentinel; the denim column is the only one where temperature is ``ambient``
   rather than a degree count. **It does not show a probability or a
   confidence, and a cell carrying a value is not a good outcome.** The cotton
   tick's 51 minutes and the denim tick's ambient wash are both real answers,
   and the four columns beside them are refusals that a test against zero would
   read as data.

.. literalinclude:: ../../examples/python_and_sil.csv
   :language: text
   :caption: docs/sphinx/examples/python_and_sil.csv — the twenty-four rows behind the figure
