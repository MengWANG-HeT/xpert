Core abstractions: the observe → decide → feedback-adapt loop
=============================================================

xpert's first-class citizen is the **Bayesian adaptive closed loop** — observe,
decide, receive feedback, update the posterior. The rule engine is the
behaviourally equivalent degenerate case of this loop in which the prior
strength tends to infinity; it is structurally independent, not a special case
of the Bayesian engine. The form of observation and feedback is deliberately
open: human input and sensor readings are both valid, and the framework does
not prescribe the source.

The five pieces of the loop
---------------------------

.. list-table:: Stable core abstractions
   :header-rows: 1

   * - Abstraction
     - Header
     - Responsibility
   * - ``Modal<T>``
     - ``core/modality.hpp``
     - A three-state modal value: ``Observed`` / ``Unknown`` / ``NotApplicable``.
   * - ``Observation``
     - ``core/observation.hpp``
     - The domain input vocabulary (``etl::vector``, fixed capacity, zero heap).
   * - ``Decision``
     - ``core/decision.hpp``
     - A partial assignment over the output vocabulary, with ``origin`` + ``certainty``.
   * - ``Feedback``
     - ``core/feedback.hpp``
     - The evidence contract (``HumanSelection`` / ``SensorReading``).
   * - ``ExpertSystem``
     - ``core/system.hpp``
     - The single interface (decide/adapt/export/import/manifest).

Modal values ``Modal<T>``
-------------------------

Human input and sensor readings are both normalised into ``Modal<T>``:

* ``observed(v)`` — observed, carrying a value.
* ``unknown()`` — unknown; drives the conservative branch.
* ``not_applicable()`` — not applicable; distinct from ``Unknown``. A drying
  temperature, for example, does not apply to an air-wash cycle.

The three states are the root of conservative decision-making: ``Unknown``
falls back conservatively, while ``NotApplicable`` abstains from the field.

Observation
-----------

An ``Observation`` carries **every field** of the domain input vocabulary;
each engine declares the subset it consumes (required / optional / ignored).
Fields map a canonical name to a ``Modal<Value>``, with a fixed capacity of
``kMaxObservationFields = 64`` and no heap.

Decision and its two orthogonal dimensions
------------------------------------------

A ``Decision`` is a **partial assignment** over the output vocabulary — one
``FieldValue`` per field, with two orthogonal dimensions:

* **``origin``** — where the value came from: ``Supported`` (computed by this
  engine) / ``Prior`` (domain default) / ``Unsupported`` (outside this
  engine's semantic space).
* **``certainty``** — how trustworthy it is: ``Deterministic`` / ``Confident``
  / ``Fallback`` / ``Abstain``.

The two dimensions are orthogonal: a ``Supported`` value may still be
``Fallback`` when the evidence is thin.

Feedback
--------

Feedback is triggered **explicitly** by the host via ``adapt(feedback)``; the
engine never guesses. The evidence shape is open:

* ``HumanSelection`` — a user-chosen value (``user_value`` /
  ``recommended_value`` / ``was_modified``).
* ``SensorReading`` — a sensor reading with uncertainty, updated through the
  likelihood family.

``was_modified`` is the observable hook against confirmation bias: only an
active correction counts as evidence, never the acceptance of a default.

The single interface ``ExpertSystem``
-------------------------------------

Both engines implement the same interface, so callers never distinguish them
internally:

.. code-block:: cpp

   decide(obs)        -> Decision
   adapt(feedback)    -> void          // no-op for the rule engine
   export_state()     -> StateBlob
   import_state(blob) -> void
   manifest()         -> PackManifest

C++17 has no concepts, so the interface contract is expressed with the
detection idiom (``is_expert_system_v``); a missing member fails the build with
a ``static_assert``.

Error channel and state snapshot
--------------------------------

* **No C++ exceptions.** Fallible core functions return
  ``etl::expected<T, xpert_err_t>``; infallible functions return a bare value
  and are ``noexcept``. The five error-code families are documented in
  :doc:`api-surfaces`.
* **``StateBlob``** — the serialisation artefact of ``export``/``import``; it
  stores data plus ``schema_version``, bumped only on breaking change.
