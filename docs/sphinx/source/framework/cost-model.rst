What the zero-heap design costs
===============================

This page answers what "zero heap, bounded heap" commits a caller to: which
engine holds how much, which call spends memory, and which of those costs has
ever been measured. It does not answer whether the library fits your part; that
arithmetic is yours, against your linker, and :doc:`/guides/mcu-and-zero-heap`
shows one way.

.. list-table:: Page card
   :header-rows: 0
   :widths: 16 34 16 34
   :class: page-card

   * - **Audience**
     - an engineer sizing a firmware image, or auditing an allocation claim
     - **Question**
     - what does one call cost, and which of those costs is a measurement?
   * - **Before you start**
     - ``include/xpert/engine/rule/rule.hpp`` and ``.github/project/budget.json``
     - **After this page**
     - you can separate the structural costs from the ones still a target
   * - **Evidence**
     - ``rule-engine-zero-heap``, ``bounded-containers-refuse``
     - **Out of range**
     - sizes on your part, and stack depth

What "zero heap" names here
---------------------------

The phrase is about one class, not the library. ``RuleEngine<RulePack>``
allocates nothing on any path (``rule.hpp:15``), and a probe holds that sentence
rather than a reading of the code: its object file carries no allocation entry
point (``heap_gate.py:11``), and two runs on identical input produce identical
bytes, within one process and across two (``heap_gate.py:17``). The static half
catches an allocation on an error path nobody runs.

Downstream of that sentence is a different claim. The C ABI is not the engine:
loading a model allocates (``bridge.cpp:267``), and inference parses its request
text on every call (``bridge.cpp:276``).

What the engine holds
---------------------

The rule engine's whole state is one member: a fixed array of output slots
(``rule.hpp:106``), sized by one constant (``rule.hpp:34``). A ``Decision`` is a
view over it, not a copy (``decision.hpp:83``), and that is the design's real
cost: the next ``decide`` overwrites what the previous one still points at
(``rule.hpp:11``). Where the array lives is decided by where you declare the
engine.

Capacity is a contract: a pack that reports more fields than the buffer holds is
refused (``rule.hpp:87``), and the containers that feed it refuse their own
overflow before writing (``observation.hpp:54``, ``vocabulary.hpp:81``,
``registry.hpp:60``).

The budget ledger
-----------------

One row per entry in ``budget.json``. Every row is a limit from the plan and none
is a reading: the file records no measured value and no enforcing assertion, and
requires a written reason for each empty measurement (``budget_gate.py:25``). The
gate prints how many entries nothing enforces (``budget_gate.py:34``) and refuses
a page that states such a number as though it had been read
(``budget_gate.py:31``).

.. list-table:: The budget ledger — every row is a limit, no row is a reading
   :header-rows: 1
   :widths: 9 29 14 12 22 14

   * - Kind
     - What is being budgeted
     - Target (a limit)
     - Measured
     - Enforced by
     - Evidence
   * - time
       (``rule-decide-latency``)
     - one ``decide()`` call on the target part
     - 100 µs per call
     - none recorded
     - none -- no board has produced a per-call figure
     - ``none``
   * - ram
       (``rule-static-ram``)
     - static RAM (``.data`` and ``.bss``) of a rule-engine image
     - 16 KiB
     - none recorded
     - none -- no target link has captured a section report
     - ``none``
   * - heap
       (``rule-path-heap``)
     - bytes allocated by the rule path in one ``decide()``
     - 0 bytes
     - none recorded
     - none -- zero is asserted at the symbol level on the host, not observed
       on a part
     - ``none``

``framework/mcu-soc.rst`` owns those limits as a plan; this page repeats them
only beside the column that file cannot hold, which is whether a reading exists.

Where a call spends memory
--------------------------

.. list-table:: Every entry point, and what bounds it
   :header-rows: 1
   :widths: 24 26 26 24

   * - Call
     - Allocates
     - Bounded by
     - Measured by
   * - ``RuleEngine<RulePack>::decide``
     - nothing
     - the engine's own slot array (``rule.hpp:106``)
     - ``nm -uC`` over the probe object (``heap_gate.py:11``)
   * - ``xpert_rule_decide`` (C entry)
     - a label string per call (``bridge.cpp:120``)
     - the label buffer the caller passes
     - nothing — the probe covers the class, not the entry
   * - ``xpert_bayes_load_model``
     - one model object (``bridge.cpp:267``)
     - the matching ``xpert_bayes_free`` call
     - nothing
   * - ``xpert_bayes_infer``
     - the parsed request, then its distributions (``bridge.cpp:276``)
     - the output buffer and its capacity
     - nothing
   * - ``bayes::infer`` on a parsed request
     - distributions and candidate lists (``infer.hpp:13``)
     - the model's declared dimensions
     - nothing
   * - ``xpert_bayes_export``
     - the serialised text (``model.hpp:111``)
     - the caller's output buffer
     - nothing
   * - ``BayesModel.infer`` (Python)
     - a fixed buffer the binding owns, then a Python string
       (``api/python_bindings.cpp``)
     - the binding's own constant
     - nothing

The C entry's label string is where "the engine allocates nothing" and "the
entry point allocates nothing" part ways; small-buffer form is your standard
library's property. The Python row is the one cell without a line number:
``api/python_bindings.cpp`` is outside the files a citation may name.

What nothing here measures
--------------------------

Some costs are missing because nothing in the repository reads them:

* **stack depth.** The parser has no depth limit, so the stack one ``infer``
  call needs is bounded by the bytes handed to it rather than by the model
  (``json.cpp:7``).
* **flash.** ``rom`` is a legal kind in the budget file (``budget_gate.py:21``)
  and no entry uses it.
* **the Bayesian path's total allocation.** The probe is written for the rule
  engine; nothing counts allocations across one inference call.
* **anything on a part.** No figure here was taken on hardware.

Related
-------

- the task page that turns these limits into a decision:
  :doc:`/guides/mcu-and-zero-heap`
- the page that owns them as a plan: :doc:`/framework/mcu-soc`
- which containers refuse, and at what capacity: :doc:`/evidence/boundaries`

What this page does not claim
-----------------------------

This page does not claim that any budget has been met, nor that the library fits
a part: every ``Measured`` cell above is empty, and the only arithmetic that
could fill one lives on the task page, where it is a host compiler's.
