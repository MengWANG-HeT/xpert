Third-party dependencies
========================

This page is derived from ``metadata.json`` + ``conandata.yml``.

.. list-table:: Runtime / build dependencies
   :header-rows: 1

   * - Dependency
     - Version
     - License
     - Purpose
   * - etl
     - 20.47.1
     - MIT
     - the sole foundation library (fixed-capacity containers / expected / span)
   * - gtest
     - 1.16.0
     - BSD-3-Clause
     - unit testing (infra, test-only)
   * - pybind11
     - 3.0.1
     - BSD-3-Clause
     - Python bindings (infra, optional)

The Bayesian engine's model.bin JSON-header parsing uses a self-contained,
minimal JSON parser (no third-party dependency), to respect the scaffold's
clang-tidy gate (WarningsAsErrors) on third-party headers under
``include``/``src``.
