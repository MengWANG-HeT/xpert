Core abstractions: the observe → decide → feedback-adapt loop
=============================================================

xpert models a closed loop: observe, decide, and optionally adapt from
feedback. A deterministic rule engine can make a decision without learning;
the Bayesian implementation can update a model from feedback. These are
independent implementations. Observations and feedback may come from people
or sensors, subject to the concrete input format supported by the chosen API.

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

An ``Observation`` stores fields supplied by the caller; it does not
automatically populate an entire domain vocabulary. Fields map a name to a
``Modal<Value>``, with a fixed capacity of ``kMaxObservationFields = 64``.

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
* ``SensorReading`` — a sensor reading. The core type identifies the source;
  supported update formats depend on the concrete implementation.

``was_modified`` records whether a human changed a recommendation. It is
information for a caller or integration policy; it is not itself a guarantee
that every feedback API filters accepted defaults.

The single interface ``ExpertSystem``
-------------------------------------

The C++ detection trait describes the intended interface for compatible
implementations:

.. code-block:: cpp

   decide(obs)        -> Expected<Decision>
   adapt(feedback)    -> void          // no-op for the rule engine
   export_state()     -> StateBlob
   import_state(blob) -> void
   manifest()         -> PackManifest

C++17 has no concepts, so the detection idiom (``is_expert_system_v``) can be
used to check that shape. ``RuleEngine`` implements it; the current Bayesian
implementation exposes separate model and inference functions instead.

``decide`` returns ``Expected<Decision>`` because a decision can fail, and the
two kinds of "no answer" must stay distinguishable:

* **Transport failure** — the observation cannot be parsed, or the domain's
  output does not fit the engine buffer. Nothing was decided; the caller gets
  an ``xpert_err_t``. A pack that cannot fit its answer returns the error
  instead of truncating, because a short answer and a complete one look the
  same to a caller.
* **Domain answer** — ``SuggestSplit``, ``ReloadReweigh`` and the like are
  *results*, not errors. They travel inside ``Decision`` with their own
  ``origin`` and ``certainty``. An empty ``Decision`` is a legitimate success:
  it means this domain has nothing to say, which is not the same as failing.

Error channel and state snapshot
--------------------------------

* **No C++ exceptions.** Fallible core functions return
  ``etl::expected<T, xpert_err_t>``; infallible functions return a bare value
  and are ``noexcept``. The five error-code families are documented in
  :doc:`api-surfaces`.
* **``StateBlob``** — the serialisation artefact of ``export``/``import``; it
  stores data plus ``schema_version``, bumped only on breaking change.
