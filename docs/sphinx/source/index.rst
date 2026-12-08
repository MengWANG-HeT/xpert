xpert: decisions from rules and feedback
========================================

xpert is a C++ library for applications that need to turn observations into
recommendations. A domain supplies the meaning of its inputs and outputs;
an engine applies either explicit rules or a Bayesian model. The application
remains responsible for checking and acting on the recommendation.

For example, the washing-machine rule implementation accepts a load's fabric,
weight and other properties and returns a program and settings, or asks the
caller to split or re-enter the load. A separate Bayesian inference API can
load a compatible model and update it from explicit feedback. Neither engine
operates an appliance or guarantees a real-world outcome.

Start here
----------

* :doc:`getting-started` — build a C consumer and make a first decision.
* :doc:`install` — choose how the package reaches your build, and name the
  failure when it does not.
* :doc:`architecture` — see which call carries each stage of the loop.
* :doc:`framework/index` — understand the data model and engine trade-offs.
* :doc:`examples/washing_machine`, :doc:`examples/dryer`,
  :doc:`examples/dishwasher`, :doc:`examples/refrigerator`,
  :doc:`examples/hvac_mode`, :doc:`examples/water_heater`,
  :doc:`examples/ev_charging`, :doc:`examples/maintenance` and
  :doc:`examples/triage` — inspect the
  implemented domain examples and their limitations.
* :doc:`evidence/capabilities` and :doc:`evidence/boundaries` — what each
  capability refuses, and which limitations nothing pins.
* :doc:`evidence/verification` — distinguish reference comparisons,
  simulated runs and evidence that is not available.

What is available today
-----------------------

The washing example has a rule implementation exposed through C++, C and
the optional Python module. Bayesian inference and feedback are exposed
through C++ functions, the C API and Python, but require a compatible model
file. The dryer contains an experimental rule example and a Bayesian schema
placeholder, not a ready-to-use Bayesian model. More domains are planned; they
are not part of this documentation yet.

The examples use two project-specific fidelity labels:

* **F1 (reference-aligned)** means a domain's specification is frozen and its
  implementation is compared with a reference. It does not by itself prove a
  real appliance will achieve a particular outcome.
* **F2 (experimental skeleton)** means an uncalibrated example intended to
  demonstrate integration. Its assumptions and outputs are not validated for
  real-world effectiveness.

These are documentation maturity labels, not safety ratings. For details,
see :doc:`framework/fidelity`.

The library does not enforce hardware safety limits. Integrators must provide
their own independent controls and validation.

Contents
--------

.. toctree::
   :caption: Start here
   :maxdepth: 2
   :numbered: 2

   getting-started
   install
   architecture

.. toctree::
   :caption: Concepts
   :maxdepth: 2
   :numbered: 2

   framework/index

.. toctree::
   :caption: Domain examples
   :maxdepth: 2
   :numbered: 2

   examples/washing_machine
   examples/dryer
   examples/dishwasher
   examples/refrigerator
   examples/hvac_mode
   examples/water_heater
   examples/irrigation
   examples/ev_charging
   examples/maintenance
   examples/triage

.. toctree::
   :caption: Guides by task
   :maxdepth: 2
   :numbered: 2

   guides/index
   guides/choose-engine
   guides/write-a-rule-pack
   guides/load-a-bayes-model
   guides/apply-feedback
   guides/thresholds-and-safety
   guides/c-and-cpp-callers
   guides/python-and-sil
   guides/mcu-and-zero-heap
   guides/verify-a-pack
   guides/add-a-domain
   guides/walkthrough

.. toctree::
   :caption: Reference
   :maxdepth: 1

   reference/index
   reference/core
   reference/rule
   reference/bayes
   reference/pack
   reference/platform
   reference/api
   reference/examples

.. toctree::
   :caption: Evidence and dependencies
   :maxdepth: 2
   :numbered: 2

   evidence/capabilities
   evidence/boundaries
   evidence/usage
   evidence/verification
   compliance/index

.. toctree::
   :caption: Development and provenance
   :maxdepth: 2
   :numbered: 2

   development/reproducing
   development/ledger
   development/sop
