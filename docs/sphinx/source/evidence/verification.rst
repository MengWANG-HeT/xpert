What has run, and what has not
==============================

This page answers one question: for each tier this repository can reach, what did a
run actually show, and what does that leave unsaid? It does not restate the four gaps in
full — :doc:`../compliance/evidence` owns those — and it does not turn a green gate
into a statement about a target.

Three tiers, three different statements
---------------------------------------

.. list-table::
   :header-rows: 1
   :widths: 16 42 42

   * - Tier
     - What a green run shows
     - What it leaves unsaid
   * - **Host**
     - the package builds and the loaded suite passes. Tests run on two OS legs
       (``full-test-automation.yml:39``); the three-OS build leg switches the suite
       off (``ci-build-test.yml:77``)
     - nothing about a target compiler or a target runtime
   * - **Cross-compiled**
     - two targets produce archives of the expected architecture
       (``cross-compile.yml:29``, ``cross-compile.yml:31``)
     - that either archive runs. The checker asks only whether the toolchain turns the
       real sources into archives (``cross_compile_check.py:2``)
   * - **Simulated**
     - the frozen vector table is the table the host test also reads, and the emulator
       executes it
     - a chip. Execution is the software-in-the-loop run's answer and needs an emulator
       (``kat_gate.py:34``); a simulator cannot stand for silicon
       (``claim_gate.py:17``)
   * - **On silicon**
     - nothing
     - a pack has run on a board; no latency or memory figure exists anywhere in this
       repository (``release_evidence.py:192``)

The third tier is the one that is easy to overstate. A simulated pass and a host pass
are both green, and only one of them says the code executes on a different instruction
set. The vector table is shared by construction — the host test asserts the table it
compiles is the one the board compiles (``kat_gate.py:18``) — but "shared" and
"executed" are different sentences, and this page keeps them apart.

The cross-compile tier is deliberately narrower than the emulator tier. The online gate
builds two targets, one A-core Linux image and one M-core bare-metal image
(``cross-compile.yml:29``, ``cross-compile.yml:31``), because it exists to answer
whether the toolchain produces an archive of the right architecture, not to enumerate
every core this library might fit. The emulator sweep covers more cores, and it is
local-only by decision: wiring it into an ordinary push job is the shape the CI policy
gate refuses (``ci_policy_gate.py:32``).

Reproducing each tier
---------------------

Host
~~~~

Needs Conan 2, a C++17 compiler, and the ETL headers Conan fetches. The suite is behind
the same Conan switch the tests job passes (``full-test-automation.yml:94``).

.. code-block:: bash

   conan create . -s build_type=Debug --build=missing

QEMU
~~~~

Needs ``qemu-system-arm``, the ``arm-none-eabi`` toolchain and the ETL headers. Neither
script runs in CI: a heavy check may only run in the caller declared for it
(``ci_policy_gate.py:32``).

.. code-block:: bash

   ./test_package/qemu/build_kat.sh rule_kat m4
   python3 test_package/qemu/run_kat.py m4-an386 \
     /tmp/xpert-qemu/rule_kat_m4.bin --chain rule_k1

Renode
~~~~~~

Needs Renode, the same ``arm-none-eabi`` toolchain, and the xpack ``riscv-none-elf``
toolchain for the RISC-V image. The sweep is local-only by the same rule
(``ci_policy_gate.py:32``).

.. code-block:: bash

   test_package/renode/run_all.sh

Four gaps no gate closes
------------------------

The canonical statement of the four gaps is :doc:`../compliance/evidence`. What this
page records is narrower: none of them is a check that could be added to
``.github/project``, so no amount of green here moves them.

.. list-table::
   :header-rows: 1
   :widths: 30 38 32

   * - Not counted here
     - Why a gate cannot close it
     - What would close it
   * - Independence
     - one person plus automation reproduces a result; it does not produce a second
       opinion
     - a party who is not the author
   * - Tool qualification
     - the compiler, the analyser and the coverage tool are used, not qualified
     - a qualified toolchain with its own evidence
   * - Field evidence
     - no board and no user data are in this repository
     - a board run and field records
   * - Knowledge acquisition
     - the rules come from one source and no independent expert consensus was measured
     - an independent panel

Claims this page rests on
-------------------------

Two claim ids carry the sentences above: ``rule-parity-5000`` for the host parity chain,
and ``bayes-golden-kat`` for the simulated one. The level behind each id is stated once,
in :doc:`../compliance/evidence`; this page does not repeat it.

Every project gate is discovered from one directory and has to be named by an inventory
entry, so a gate that exists but is not wired is red rather than forgotten
(``p3_gate.py:6``, ``p3_gate.py:10``). The native quality gates are separate commands —
``format``, ``tidy`` and ``guard`` (``gates.py:497``, ``gates.py:499``) — and CI reaches
the project gates through one script (``ci-orchestrator.yml:230``). A gate that answers
"not checked" says so with a count; that distinction is what this page depends on.

What this page does not claim
-----------------------------

This page does not claim that a passing gate makes a result true on a target, that a
simulator is a measurement, or that this repository has performed independent
verification. It also does not claim that the tiers above are the only ways to run the
library — a consumer can run anything it links — only that they are the ways this
repository has evidence for.
