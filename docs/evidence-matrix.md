# Evidence matrix — every published capability against E1–E4

Plan section 3.13 replaces the reference project's L1–L4 with E1–E4, because xpert is a
*port*: its specification is a verified Python implementation, so "is it right?" means
"does it agree with that reference, line by line?" and not "does the physics model agree
with reality?".

| Level | Question | What answers it |
|---|---|---|
| **E1 constructive** | can it be written wrong? | types, `static_assert`, negative compile probes, no-heap / no-exception gates |
| **E2 spec agreement** | does it agree with the specification, line by line? | parity against the Python reference, decision-table completeness, mutation, differential equivalence, golden vectors |
| **E3 uncertain and boundary** | do unknown / contradictory / over-limit inputs converge to defined behaviour? | modality matrix, boundary values, over-limit rejection, fuzz, posterior convergence / clamp / rollback, confirmation bias observable |
| **E4 runtime and human** | is it usable in the field? | adoption and override rates, explanation quality, latency, RAM/ROM |

E4 is the level this repository **cannot** answer: no board has run a pack. Every row below
that would need E4 says so instead of borrowing E2 as a substitute.

Artifacts are named as paths because `.github/project/audit_gate.py` A7 refuses a matrix row that points at
a file somebody deleted — a matrix that outlives its evidence is the same defect as the
stale audit report, one step earlier.

## Capabilities

| Capability | E1 | E2 | E3 | E4 |
|---|---|---|---|---|
| Single `ExpertSystem` interface (decide / adapt / export / import / manifest) | one interface, five verbs, compile-time checked by every pack that instantiates it — `include/xpert/core/system.hpp` | every pack's `manifest()` is the same shape — `include/xpert/pack/conformance.hpp` | export→import round trip preserves state — `test_package/test/unit/adaptive_test.cpp` | not measured: no field deployment |
| Rule engine (compile-time templates, zero heap) | no heap, no exceptions, no virtual dispatch — `.github/project/heap_gate.py`, `.github/project/bounds_gate.py` | 5,000 committed parity cases, zero divergence — `test_package/resources/parity_cases.sample.csv`, `test_package/test/unit/parity_test.cpp` | unknown input falls back; over-limit load is rejected — `test_package/test/unit/rule_test.cpp`, `test_package/test/unit/bounds_test.cpp` | latency and RAM: cross-build only, no board — `benchmark/README.md` |
| Bayesian engine (runtime data-driven, bounded heap) | one allocation in `load_model`, then `std::vector` and `std::map` on **every** inference call — `include/xpert/engine/bayes/model.hpp`, `include/xpert/engine/bayes/infer.hpp` | differential equivalence plus golden samples, 12 attributes value for value — `test_package/test/unit/infer_alignment_test.cpp`, `test_package/resources/kat/bayes_kat/bayes_kat_cases.h` | empty cell → `m0_alpha`; `argmax` ties to the first index; gate + mask + marginalise — `test_package/test/unit/bayes_test.cpp`, `test_package/test/unit/infer_boundary_test.cpp` | not measured: no field deployment |
| Adaptive update (posterior, prior strength, rollback) | concentrations stay positive; Safety role refused at compile time and at runtime — `include/xpert/engine/rule/thresholds.hpp`, `test_package/test/unit/adaptive_test.cpp` | `prior_strength` formula and `DirectPrior` match the contract — `test_package/test/unit/bayes_update_test.cpp` | no-feedback equivalence, bounded, convergent, rollback, confirmation bias observable — `test_package/test/unit/adaptive_test.cpp` | adoption / override rates: requires users, not measured |
| C11 ABI (`xpert_*`) | hand-written header, `XPERT_ABI_VERSION`, no C++ types crossing — `include/xpert/api/xpert_api.h`, `test_package/test/unit/interface_contract_test.cpp`; a generic rule entry (`xpert_rule_shape` / `xpert_rule_decide`) so a C consumer can decide with every F2 pack, not only the flagship — `test_package/test/unit/f2_abi_test.cpp` | C++ `<->` C round trip on every exported call — `src/api/bridge.cpp`, `test_package/test/unit/bridge_bayes_test.cpp` | version mismatch and contradictory feedback are refused — `test_package/test/unit/error_test.cpp` | consumer integration: not exercised outside this repository |
| Bayesian C ABI (`xpert_bayes_*`) | separate prefix, no rule-engine symbol — `include/xpert/api/xpert_api.h` | load / infer / adapt / export / import / free all covered — `test_package/test/unit/bayes_model_test.cpp` | malformed JSON and out-of-range feedback are refused — `test_package/test/unit/json_negative_test.cpp`, `test_package/test/unit/update_error_test.cpp` | not measured |
| Python bindings (pybind11 over the C ABI, not over C++) | binds the C ABI only, so the binding cannot outrun the ABI — `api/python_bindings.cpp` | `import xpert_python` and every ABI verb callable — `test_package/test/python/test_python_bindings.py` | error codes surface as exceptions with the same code — `test_package/test/python/test_python_bindings.py` | not measured |
| Washing-machine rule pack (F1) | enumerated thresholds, no magic numbers — `include/xpert/examples/washing_machine/rule_pack.hpp` | parity plus rule-base V&V (dead / conflicting / subsumed / unreachable rules) — `workspace/tests/rule_vv.py` | seven invariants, boundary loads, unknown modality — `test_package/test/unit/rule_test.cpp` | not measured |
| Nine F2 domains (rule engine + conditional Bayesian schema) | one header per domain, each declaring its conditioning dimensions, vocabularies and labels — `include/xpert/pack/domain_list.hpp` | exhaustive decision table and vocabulary reachability — `test_package/test/unit/conformance_test.cpp`; every pack decidable from C by indices — `test_package/test/unit/f2_abi_test.cpp` | unknown input returns the conservative category per domain, and the *empty-cell* fallback is frozen so learning cannot move it — `test_package/test/unit/f2_batch1_test.cpp`, `test_package/test/unit/f2_batch2_test.cpp`, `test_package/test/unit/f2_batch3_test.cpp`, `test_package/test/unit/bayes_update_test.cpp` (the frozen and unfrozen cases share one input, so the frozen assertion cannot pass by the feedback never arriving), `test_package/test/python/test_python_bindings.py` | not measured: every pack is `Unverified` by declaration |
| Packaging reachability (a consumer can use the package) | the component edge names a package, not a component that does not exist, and public-header dependencies are declared transitive — `.github/project/packaging_gate.py`, `conanfile.py` (declared fork) | a real C++ consumer links only `xpert::xpert_cpp` and compiles; a Release build from source links too — `benchmark/host/bench_config_host_x86_64.json`, `python3 benchmark/script/run_bench.py --config host/bench_config_host_x86_64.json` | the gate reds when `transitive_headers` is dropped or instrumentation ignores the build type, both proved on the real recipe — `.github/project/packaging_gate.py --selftest` | end-to-end consumer build is a **local** step, not CI: it needs a built package and a compiler. Before the fix it failed with `fatal error: etl/span.h: no such file or directory` |
| Response pacing (default off, never in the safety path) | off unless explicitly constructed; CI builds the `none` policy — `include/xpert/platform/pacing.hpp` | jitter distribution and hard cap — `test_package/test/unit/pacing_test.cpp` | decision output identical with pacing on and off — `test_package/test/unit/pacing_test.cpp` | real scheduling on an SoC/MCU timer: not measured |
| Error model (`xpert_err_t`, five classes) | five classes, one enum, no exceptions in core — `include/xpert/core/error.hpp` | every failing path returns a code, none throws — `test_package/test/unit/error_test.cpp` | version mismatch, role violation, contradictory feedback, out-of-range — `test_package/test/unit/error_test.cpp`, `test_package/test/unit/update_error_test.cpp` | not measured |
| Split independence (rule-only / bayes-only compile, no cross symbols) | two translation units that include only `core/` — `test_package/test/unit/split_probe_rule.cpp`, `test_package/test/unit/split_probe_bayes.cpp` | neither probe references the other engine — `.github/project/interface_gate.py` | not applicable: this is a structural property, not a behaviour under uncertainty | not applicable |
| SiL / KAT on target architecture | bare-metal link with etl at C++17 — `test_package/qemu/link_probe` | 256 rule vectors sampled from the PC corpus plus 78 Bayesian vectors × 12 attributes, and the host test includes the same comparison header the target compiles — `test_package/resources/kat/rule_kat/rule_kat_cases.h`, `test_package/resources/kat/bayes_kat/bayes_kat_cases.h` | 100-round long-stability, export/import power-loss recovery, and a red proof that a tampered vector fails on target — `test_package/qemu/README.md` | **not** performance: QEMU and Renode are not cycle-accurate, so this row answers behaviour only |
| Toolchain provenance for every SiL number | compilers resolve only from `workspace/toolchains/dist` or an explicit variable, and an absent one is a hard failure rather than a quiet PATH fallback — `test_package/toolchain.sh` | the artifact is pinned by the sha256 in its own recipe, not restated anywhere — `workspace/toolchains/rv-toolchain/conandata.yml`, `workspace/toolchains/arm-toolchain/conandata.yml` | a manifest is rewritten only after a sha256 check, and `--verify` re-reads `--version` so a swapped binary is visible — `workspace/toolchains/provision.py` | the numbers are reproducible from the same pinned artifact; measured on this host 2026-12-07 with Arm 14.3.Rel1 and xPack 15.2.0 |

## Reachability, which this matrix used to overstate by omission

Until the generic rule entry existed, the nine F2 packs were *code you could only call from C++*:
the ABI had `xpert_washing_evaluate` and nothing else domain-shaped, and `xpert_bayes_load_model`
takes a file path with no way to produce one for a uniform pack. The rows above were not lies, but
they described wiring rather than usability, and a reader would have been right to ask what the nine
domains were for. Two entries closed it: `xpert_rule_shape` / `xpert_rule_decide` (index-based, so
one entry covers every pack that declares its dimensions) and `xpert_bayes_uniform_export` (so a
model can be produced, saved and loaded through the ordinary path). Both are asserted end-to-end in
`test_package/test/unit/f2_abi_test.cpp` and again from Python in
`test_package/test/python/test_python_bindings.py`.

## What this matrix deliberately does not claim

- **No E4 anywhere.** Latency, RAM, ROM, adoption and override rates need a board and users.
  `benchmark/results/` is empty; the cross-build proves the target compiles, not that it runs
  fast enough.
- **The full parity corpus is not in the repository.** 61,172 / 91,745 are numbers from a
  local sweep against the Python reference whose logs live under `workspace/` (gitignored),
  so a clean clone can prove 5,000 cases and nothing more. The washing page says exactly
  that rather than quoting the larger number. What the committed 5,000 do cover is stated
  and checkable: they are a stratified selection, so all eight programs (`program` 1-8),
  the non-recommendation status and all four status codes appear in the file — the fixture
  used to be a prefix of the enumeration and reached five programs, which hid the denim
  branch completely while the KAT expected `program=4` from the same engine.
- **F2 means uncalibrated.** Every F2 domain is `Fidelity: Skeleton` / `Validity: Unverified`,
  and `.github/project/claim_gate.py` renders a safety class as `Declared` because no board has measured one.

## Where the local-only harness lives

The differential sweeps are driven by three scripts and one property layer:
`workspace/tests/run_all.py` (the entry point, eight checks with a falsifier each),
`workspace/tests/rule_vv.py`, `workspace/tests/denim_sweep.py`, and `workspace/tests/pbt/`.

They are **not** in the repository, by decision: their oracle is the Python reference
implementation, and plan section 6 keeps that out of the delivered library so the runtime stays
pure C/C++ with zero Python dependency. Two consequences are worth stating rather than
implying:

- A clean clone cannot run them, so nothing in CI depends on them. What CI does run is their
  compiled equivalent: the parity sample, the conformance sweep, the adaptive suite and the KAT.
- The paths above are therefore in a **declared out-of-tree category**. `.github/project/audit_gate.py`
  A7 checks every artifact this file names and permits a `workspace/` path while counting it, so
  the omission is printed on every run instead of being silent — the same contract `gaps_gate`
  uses for its ledger. A path anywhere else must still exist, or A7 reds.

## How this file stays true

`.github/project/audit_gate.py` A7 parses every backticked path in this file and refuses one that does not
exist. The gate cannot judge whether a row is *correct*, and does not pretend to: it only
guarantees the evidence it points at is still there to be read, and the audit report says how
many rows were checked.
