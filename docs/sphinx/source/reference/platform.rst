Platform primitives
===================

The clock and the sleep are what a port supplies; the pacing shaper beside them
is a library-side utility the presentation layer uses, off by default. The
library never reaches the platform directly.

This group serves
-----------------

Read this page when you are porting the library to a host or a board. The clock
and the sleep are supplied by the port, not by the decision engines; the pacing
object is defined entirely in the header and is called only from the
presentation layer. A decision never waits and never reads the clock.

Entry points
------------

.. list-table::
   :header-rows: 1
   :widths: 24 20 22 34

   * - Entry
     - Input
     - Returns
     - Failure
   * - ``now_ms``
     - nothing
     - the monotonic count, as ``std::uint64_t``
     - no error channel; it returns a number, and a port that cannot read a clock is a build-time matter
   * - ``sleep_for_ms``
     - a delay
     - nothing
     - no error channel; the ``nanosleep`` branch retries on ``EINTR`` until the whole delay has passed (``clock.cpp:60``), while the macOS branch is a single ``usleep`` that can return early (``clock.cpp:49``)
   * - ``ResponsePacing::enable``
     - nothing
     - nothing
     - cannot fail; it sets a mode field
   * - ``ResponsePacing::disable``
     - nothing
     - nothing
     - cannot fail; it sets a mode field
   * - ``ResponsePacing::next_delay_ms``
     - nothing
     - the next delay
     - cannot fail; returns zero while disabled and otherwise clamps to the declared ceiling (``pacing.hpp:46``)
   * - ``ResponsePacing::seed``
     - a seed
     - nothing
     - cannot fail; a zero seed is replaced with a non-zero one

The table shows six of the group's entry points. The group has two free
functions and twelve public members on ``ResponsePacing``; the table takes both
functions and four members, and the remaining eight members are ``mode``,
``last_delay_ms``, ``sample_count``, ``sum_ms``, ``min_ms``, ``max_ms``,
``mean_ms`` and ``reset_stats``, each a read or a reset with no error path.

Data shapes
-----------

.. list-table::
   :header-rows: 1
   :widths: 22 32 24 22

   * - Shape
     - What it holds
     - Units and frame
     - Default meaning
   * - the clock value
     - a count from a monotonic source
     - the unit is the port's choice; the reference frame is "some fixed origin", never wall-clock time
     - not applicable; every call returns a count
   * - ``ResponsePacing``
     - a mode, a generator state, a last value and five running statistics
     - delays are counted in the unit the three constants are declared in
     - disabled, with an internal non-zero seed and empty statistics
   * - ``ResponsePacing::Mode``
     - ``None`` or ``Enabled``
     - a switch, not a quantity
     - ``None``
   * - the three constants
     - a base, a spread and a ceiling for the delay
     - same unit as the delay
     - compile-time values; the port does not set them

The pacing object is a presentation-layer shaper. It does not change a decision
or its bytes, and CI and tests leave it disabled.

When it says no
---------------

This group has no error channel. Neither free function returns a code, and every
member of ``ResponsePacing`` is a field write or a statistics read. A port that
cannot satisfy the two free functions fails to link or fails to build, which is
a compile-time answer rather than a runtime one.

What this group does not do
---------------------------

- It does not decide, and it is not on the decision path. A decision is computed
  without reading the clock or sleeping.
- It does not guarantee that a delay is exact; the ``nanosleep`` branch
  re-issues the sleep after an interruption, but the macOS ``usleep`` branch
  does not, so an interrupted sleep there can return early.
- It does not list internals: the generator and the clamp are outside the
  contract.
- It does not promise cycle counts or accuracy.

Related
-------

- the values a decision is made of: :doc:`core`
- where a port sits relative to the engines: :doc:`../framework/mcu-soc`
- the call surface a port underpins: the C and Python API group in this section

No claim in the ledger covers this page. The clock, the sleep and the pacing
object are read from ``clock.hpp`` and ``pacing.hpp``; nothing in
``claim-basis.json`` states a property about them, and nothing here rests on a
number it did not read from a header.
