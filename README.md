# xpert — a general expert-system framework

![CI](https://github.com/MengWANG-HeT/xpert/actions/workflows/ci-orchestrator.yml/badge.svg)
![License](https://img.shields.io/github/license/MengWANG-HeT/xpert?color=blue&label=license)
![C++](https://img.shields.io/badge/C%2B%2B-17-blue?logo=c%2B%2B&logoColor=white)
![C](https://img.shields.io/badge/C-11-blue?logo=c&logoColor=white)
![Conan](https://img.shields.io/badge/conan-2.x-6699cb?logo=conan&logoColor=white)
![CMake](https://img.shields.io/badge/cmake-3.28%2B-orange?logo=cmake)
![Docs](https://img.shields.io/badge/docs-Sphinx%20%2B%20Doxygen-green)

xpert turns *observe → advise → update from feedback* into a library. A domain declares its inputs,
outputs and rules; the engine turns that declaration into a decision; the application judges and acts.
The library never reads a sensor, never drives an actuator, and never claims that the advice was right.

## Project Overview

- **Language**: C++17 core with a C11-callable surface; the embedded leg compiles with
  `-fno-exceptions -fno-rtti`
- **Two independent engines**: a deterministic rule engine that compiles expert knowledge into
  if/else at compile time (no allocation on the rule path), and a Bayesian adaptation engine that
  represents the same knowledge as conditional counts, updated from explicit feedback, on a bounded
  heap. Either engine is usable on its own
- **Ten domain packs**: one domain exercised end to end, nine carried as declarations — every one of
  the ten builds and runs a program
- **Metadata-driven**: `metadata.json` is the single source of truth for build, dependencies, docs
  and CI; a command line is not the place to change a target
- **Two documentation systems, both bilingual**: a task-oriented Sphinx site and a header-level
  Doxygen reference, generated from the same English sources
- **Self-auditing**: the scripts under `.github/project/` re-check the sentences in this file, the
  counts it states and the numbers it does not state; the manifest is `p3-gates.json`

## Features

- Compile-time rule evaluation: a rule pack is a type, so a decision is a pure function of the input
- Feedback-driven adaptation: `bayes::infer` / `bayes::update` are free functions over a
  header-only schema, so a pack carries neither engine state nor an engine dependency
- One interface, satisfied by the engine rather than by the pack: `decide` / `adapt` /
  `export_state` / `import_state` / `manifest`
- State export and import, so a decision can be replayed and a model can outlive a process
- Deterministic ordering everywhere: the same input yields the same decision, and the same
  serialized state yields the same model
- Allocation policy enforced by a gate rather than by a comment: the rule path allocates nothing,
  the Bayesian path stays inside a declared bound
- A C11 header carrying the same contract for callers that cannot use templates
- Cross-compilation to Cortex-A Linux and Cortex-M baremetal from the same Conan recipe

## The two engines

| | Rule engine | Bayesian engine |
|---|---|---|
| Knowledge is | a type: ordered rules and thresholds | counts: a schema with conditional tables |
| A decision is | a pure function of the input | a posterior over the declared outcomes |
| Learns from | a code change | explicit feedback passed to `bayes::update` |
| Allocation | none on the rule path | bounded, declared in `metadata.json` |
| Reviewed against | a reference implementation, for one domain | nothing external; uncalibrated by construction |
| Fails by | falling through to its declared default | widening the intervals when the evidence is thin |

Neither engine wraps the other. A domain may ship both, and the documentation site compares the two
side by side on the domain pages.

## Domain packs

<!-- contract: the sentences below are pinned by domain_gate U3 and interface_gate V5, because
     each of them was once wrong on this page and no other file said so. Edit the prose around
     them freely; edit these blocks only when the code they describe changed, or the gate is
     right to go red. -->

`RuleEngine<RulePack>` implements the whole `ExpertSystem` interface (`decide` / `adapt` /
`export_state` / `import_state` / `manifest`). A domain pack is not an `ExpertSystem`: a rule pack
supplies five pieces of data and four static hooks, and the engine satisfies the interface on its
behalf; a Bayesian pack is a header-only schema consumed by the `bayes::infer` / `bayes::update`
free functions. **The two interfaces are split, not one.**

- **Methods**: a deterministic rule engine (compile-time templates, no allocation on the rule path)
  and a Bayesian adaptation engine (runtime data, bounded heap)
- **Domain packs**: **10 domain packs are delivered** — washing machine (rule side aligned against
  a reference implementation, Bayesian side uncalibrated, the most complete of the ten), then
  dryer, dishwasher, refrigerator, air conditioner, water heater, irrigation, EV charging,
  maintenance and work-item triage (rule and Bayesian sides, all uncalibrated);
  **0 uncalibrated domains beyond these are planned**, so this is a fact rather than a plan

<!-- /contract -->

## Quick start

Requirements: Python 3.10+, Conan 2, CMake 3.28+, one C++17 compiler and one C11 compiler.

```bash
conan profile detect --force
conan create . -s build_type=Release --build=missing
```

That single command configures, builds, installs the package and runs the `test_package` suite
against the installed artifact. Dependencies, the compiler matrix, the cross-compilation targets and
the CI triggers live in `metadata.json`; changing a target means changing that file, not the command.

`test_package/` runs host-side GTest, `benchmark/` measures on a target board. Neither replaces the
other, and the documentation states which of the two backs each published number.

## Documentation map

| You want to | Read |
|---|---|
| compile a C consumer and get a first decision | [Getting started](docs/sphinx/source/getting-started.rst) |
| pick an engine, write a rule pack, verify a pack | [Guides](docs/sphinx/source/guides/index.rst) |
| understand the data model and how the engines divide the work | [Concepts](docs/sphinx/source/framework/index.rst) |
| check a signature and how that entry point fails | [Reference](docs/sphinx/source/reference/index.rst) |
| walk a complete domain, program included | [Domain examples](docs/sphinx/source/examples/washing_machine.rst) |
| see how a number is reproduced and how this repository is audited | [Development](docs/sphinx/source/development/index.rst) |

The material is published twice: the Sphinx site above is organized by task, the Doxygen reference
under `docs/doxygen/` is organized by header and symbol. Both are built from English sources and
translated in the same run.

## What it does not do

- **It is not your safety interlock.** The library reads no sensor and drives no actuator, so an
  integrator needs independent protection.
- **It does not prove the advice correct.** Agreement with a reference implementation shows that the
  implementation meets its specification, not that the real world agrees.
- **It does not vouch for an uncalibrated domain.** Thresholds in an uncalibrated pack are
  placeholder assumptions, not the result of independent domain research.
- **It does not promise a public package registry.** Build from this repository's sources.
- **It does not dress a cross-build up as a measurement.** A cross-compilation leg proves that the
  library builds for a target architecture; it is not a result from silicon.

## Evidence and claim grades

| You want to verify | File |
|---|---|
| the grade of every claim, and what would refute it | `.github/project/claim-basis.json` |
| the documentation site (bilingual, task-oriented) | `docs/sphinx/` |
| header-level API documentation (bilingual) | `docs/doxygen/` |
| who checks the sentences above | `.github/project/*_gate.py`, manifest in `p3-gates.json` |

The full version of these limits, including the evidence grade behind each claim, is in
[claim-basis.json](.github/project/claim-basis.json) and the
[compliance notes](docs/sphinx/source/compliance/index.rst).

## Platform support

This table states what CI **actually builds and runs**, not what the language permits:

| Target | Builds the package | GTest suite | Coverage |
|---|---|---|---|
| Linux (`ubuntu-latest`) | ✓ | ✓ | ✓ |
| macOS (`macos-latest`) | ✓ | ✓ | ✓ |
| Windows (`windows-latest`) | ✓ | — | — |
| `arm-linux-a53` (Cortex-A, aarch64 Linux) | ✓ | — | — |
| `mcu-m4` (Cortex-M baremetal, `arm-none-eabi`) | ✓ | — | — |

A green Windows build is a compile result, not a test result. Both cross-compilation legs verify
that a library for the target architecture compiles and links; **no result comes from real
silicon**. C++ modules are experimental and no leg compiles a module interface. Any other target
builds through a generated Conan profile, but stays unsupported until a CI leg covers it.

## Toolchain downstream contract

The HeT DevTools extension also builds this repository in a *managed lane*: its own private
virtualenv, its own `CONAN_HOME`, and a generated Conan profile instead of a probed one. The
interfaces below are backward compatible — by default the behaviour is the byte-for-byte CI one.

| Interface | Value | Meaning |
|---|---|---|
| `HET_CMAKE_MIN` | version string | overrides the `cmake_minimum_required` floor (CI baseline is 3.28) |
| `HET_CMAKE_BUILD_REQUIRE` | `none` or a version | skips or replaces ConanCenter's `cmake/<cmake_version>` |
| `metadata.graphviz_bin` | directory path | absent means `dot` from `PATH`; machine-specific, normally not committed |
| `conancenter` remote name | keep the standard name | a downstream private `CONAN_HOME` may point it at a corporate mirror — never assume its URL |
| `user.het:run_tests` | `True` / `False` | narrows `metadata.trigger_tests` for one invocation and builds the library without instrumentation |

The implementations live in `CMakeLists.txt`, `conanfile.py`, `test_package/conanfile.py` and
`docs/build.py`.

## Commit and release

Commits follow a superset of Conventional Commits with the emoji inside the parentheses:
`<type>(<emoji>): <description>`, for example `feat(:fire:): cross-compile support`. The emoji is
what selects the CI pipelines, so a commit message is also a build request.

Versions are decided by **semantic-release** from the prefix (`feat` → minor, `fix` / `perf` →
patch, `!` or `BREAKING CHANGE` → major); the same run writes `CHANGELOG.md` and rewrites
`metadata.json`'s `version`.

## License

[Apache-2.0](LICENSE).
