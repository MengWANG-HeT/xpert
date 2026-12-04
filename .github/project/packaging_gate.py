#!/usr/bin/env python3
"""xpert packaging gate — a dependency whose headers are public has to reach the consumer.

A C++ consumer could not compile against this package. `#include <etl/span.h>` was not
found, because the dependency never reached it:

  * `package_info()` writes the component edge as `etl::etl`. Conan splits that into package
    `etl` + component `etl` and checks only the package half -- its own comment says "It
    doesn't check that external components do exist" -- so a header-only dependency that
    declares no components contributes nothing, and the edge disappears in silence;
  * `requirements()` did not pass `transitive_headers`, so the dependency's include
    directories were not propagated either.

Neither failure is visible from inside this repository: the test package re-declares the
same dependency in `conandata.yml`, and the cross-compile job builds the library rather than
a consumer. The first party to notice is whoever tries to use the library, which is the worst
possible audience for the discovery.

  P1  every `self.requires(...)` call in `requirements()` passes `transitive_headers`
      explicitly. An omitted value is the defect: the default depends on the dependency's
      `package_type`, so it reads as a decision nobody made
  P2  the exemption list the recipe derives its rule from -- `metadata.dependencies.infra` --
      names only packages the project actually requires, so the rule cannot quietly exempt
      a package that is not there (or stop exempting one that is)
  P3  coverage instrumentation is conditional on the build type. The floors are measured in
      the build type `metadata.json` declares; a consumer builds another one, and an
      instrumented library fails to link there on undefined `gcov` symbols

P1 and P3 read the recipe's source. They prove the guard exists, not that it is correct: the
behavioural proof is that a C++ consumer compiles and links, which needs a built package and
a compiler and is therefore not in this job. `benchmark/host/bench_config_host_x86_64.json`
is that consumer -- it links only `xpert::xpert_cpp` and adds no include path of its own --
and running it is recorded as a local step, not a CI one. A gate that claimed the end-to-end
result from a source scan would be the same class of mistake this gate exists to catch.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "packaging.json"

# `self.requires(...)` is read by scanning for the matching paren rather than by regex: the
# argument list carries an expression (`transitive_headers=_pkg.lower() not in _infra`) with
# parens of its own, and a pattern that stops at the first `)` reports "no call at all" -- a
# rule that then passes on a recipe it never read.
REQUIRES = "self.requires("
COVERAGE = re.compile(r"def _coverage_enabled\(self\):(?P<body>.*?)(?=\n    def )", re.S)


def _requires_calls(text: str) -> list[str]:
    """The argument body of every `self.requires(...)` call, parens balanced."""
    out = []
    start = 0
    while True:
        index = text.find(REQUIRES, start)
        if index < 0:
            return out
        depth, cursor = 0, index + len(REQUIRES) - 1
        while cursor < len(text):
            if text[cursor] == "(":
                depth += 1
            elif text[cursor] == ")":
                depth -= 1
                if depth == 0:
                    out.append(text[index + len(REQUIRES):cursor])
                    break
            cursor += 1
        start = cursor + 1


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except (OSError, json.JSONDecodeError) as exc:
        return None, f"{PROJECT / CONFIG} cannot be read: {exc}"


def _requirement_names(root: pathlib.Path) -> set[str] | None:
    """Package names in `conandata.yml`, lowercased; None when the file is absent.

    Parsed by hand rather than with a YAML loader so the gate has no import the runner may
    not have -- and the shape it reads is one key with a list of `name/version` strings.
    """
    path = root / "conandata.yml"
    try:
        text = path.read_text(encoding="utf-8")
    except OSError:
        return None
    names = set()
    for line in text.splitlines():
        stripped = line.strip()
        if not stripped.startswith("- "):
            continue
        value = stripped[2:].strip().strip('"').strip("'")
        if "/" in value and not value.startswith("#"):
            names.add(value.split("/")[0].lower())
    return names


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [f"P0 {err}"]
    failures: list[str] = []

    recipe_path = root / str(doc.get("recipe") or "conanfile.py")
    try:
        recipe = recipe_path.read_text(encoding="utf-8")
    except OSError as exc:
        return [f"P1 {recipe_path.name} cannot be read: {exc}"]

    calls = _requires_calls(recipe)
    if not calls:
        failures.append(
            f"P1 {recipe_path.name} contains no `self.requires(...)` call; the rule would pass on "
            "a recipe it never looked at"
        )
    for body in calls:
        if "transitive_headers" not in body:
            calls_seen = re.sub(r"\s+", " ", body).strip()
            failures.append(
                f"P1 `self.requires({calls_seen})` does not pass `transitive_headers`. The default "
                "follows the dependency's package_type, so a header-only dependency that declares "
                "no components reaches the consumer through nothing at all: the component edge is "
                "dropped by Conan (it does not check that the component exists) and the include "
                "directories are not propagated either"
            )

    metadata_path = root / "metadata.json"
    try:
        metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
    except OSError as exc:
        return failures + [f"P2 metadata.json cannot be read: {exc}"]
    except json.JSONDecodeError as exc:
        return failures + [f"P2 metadata.json does not parse: {exc}"]

    infra = {str(name).lower() for name in ((metadata.get("dependencies") or {}).get("infra") or {})}
    required = _requirement_names(root)
    if required is None:
        failures.append("P2 conandata.yml is missing, so the exemption list cannot be checked")
    else:
        unknown = sorted(infra - required)
        if unknown:
            failures.append(
                f"P2 metadata.dependencies.infra names {unknown}, which conandata.yml does not "
                "require. The recipe derives `transitive_headers` from this bucket, so an entry "
                "here is a claim that a dependency is private -- on a package nothing depends on"
            )

    match = COVERAGE.search(recipe)
    if not match:
        failures.append(
            f"P3 {recipe_path.name} no longer defines `_coverage_enabled`; the rule cannot confirm "
            "that instrumentation is confined to the measured configuration"
        )
    elif "build_type" not in match.group("body"):
        failures.append(
            "P3 `_coverage_enabled` does not consult the build type, so a consumer that builds the "
            "package from source in another configuration gets an instrumented library and its "
            "link fails on undefined `gcov` symbols"
        )

    return failures


def _fixture(root: pathlib.Path, *, files=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(DATA, ensure_ascii=False), encoding="utf-8")
    for rel, text in (FILES if files is None else files).items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="packaging-"))
    try:
        builder(tmp)
        failures = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


RECIPE = '''\
class Pkg(ConanFile):
    def _coverage_enabled(self):
        if not self.conf.get('user.het:run_tests', default=True, check_type=bool):
            return False
        if str(self.settings.build_type) != 'Debug':
            return False
        return bool(self.meta.get("activate_code_coverage"))

    def requirements(self):
        _infra = {str(_name).lower() for _name in (self.meta.get('dependencies', {}).get('infra') or {})}
        for req in self.conandata.get('requirements'):
            _pkg = req.split('/')[0]
            if _pkg == 'gtest':
                continue
            self.requires(req, transitive_headers=_pkg.lower() not in _infra)
'''

DATA = {"schema": 1, "recipe": "conanfile.py", "rules": ["P1", "P2", "P3"]}

FILES = {
    "conandata.yml": 'requirements:\n  - "etl/20.47.1"\n  - "gtest/1.16.0"\n',
    "metadata.json": json.dumps({"dependencies": {"infra": {"GTest": ["gtest::gtest"]}}}),
    "conanfile.py": RECIPE,
}


def selftest() -> int:
    print("packaging_gate selftest")

    def replace(key: str, old: str, new: str):
        return lambda t: _fixture(t, files={**FILES, key: FILES[key].replace(old, new)})

    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "P1 a requirement without transitive_headers fails",
            "does not pass `transitive_headers`",
            replace("conanfile.py", "self.requires(req, transitive_headers=_pkg.lower() not in _infra)",
                    "self.requires(req)"),
        ),
        (
            "P1 a recipe with no requires call fails rather than passing on nothing",
            "contains no `self.requires",
            replace("conanfile.py", "            self.requires(req, transitive_headers=_pkg.lower() not in _infra)\n", ""),
        ),
        (
            "P1 a nested expression in the call is still read whole",
            "",
            replace("conanfile.py",
                    "self.requires(req, transitive_headers=_pkg.lower() not in _infra)",
                    "self.requires(req, transitive_headers=(_pkg.lower() not in _infra))"),
        ),
        (
            "P2 an exemption naming a package nobody requires fails",
            "which conandata.yml does not",
            lambda t: _fixture(t, files={
                **FILES,
                "metadata.json": json.dumps({"dependencies": {"infra": {"Ghost": ["ghost::ghost"]}}}),
            }),
        ),
        (
            "P2 the same name in a different case is still the same package",
            "",
            lambda t: _fixture(t, files={
                **FILES,
                "metadata.json": json.dumps({"dependencies": {"infra": {"GTest": ["gtest::gtest"]}}}),
                "conandata.yml": 'requirements:\n  - "ETL/20.47.1"\n  - "gtest/1.16.0"\n',
            }),
        ),
        (
            "P2 a missing conandata fails rather than skipping the check",
            "conandata.yml is missing",
            lambda t: _fixture(t, files={k: v for k, v in FILES.items() if k != "conandata.yml"}),
        ),
        (
            "P3 instrumentation that ignores the build type fails",
            "does not consult the build type",
            replace("conanfile.py", "        if str(self.settings.build_type) != 'Debug':\n            return False\n", ""),
        ),
        (
            "P3 a recipe without the switch fails rather than passing on nothing",
            "no longer defines",
            replace("conanfile.py", "def _coverage_enabled(self):", "def _something_else(self):"),
        ),
        (
            "P0 a declaration that is not there fails",
            "is missing",
            lambda t: _fixture(t) and (t / PROJECT / CONFIG).unlink(),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()
    root = pathlib.Path(".").resolve()
    failures = check(root)
    if failures:
        print(f"[packaging] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    doc, _ = _load(root)
    print(
        f"[packaging] ok {len(_requires_calls((root / str(doc.get('recipe'))).read_text(encoding='utf-8')))} "
        f"requirement call(s) propagate their headers, exemption list matches conandata.yml, "
        f"instrumentation is confined to the measured build type"
    )
    print(
        "[packaging] this reads the recipe; that a C++ consumer really compiles is proven by "
        "benchmark/host, which is a local step and says so"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
