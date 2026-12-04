#!/usr/bin/env python3
"""xpert platform gate — a conditional branch belongs to somebody.

Q7's second half: every `#if defined(...)` branch must belong to a declared platform.

The failure this exists to catch is not an undocumented branch. It is an *inherited* one.
`src/platform/clock.cpp` ends with

    #else // baremetal (Cortex-M): host timer injected by the product
        std::uint64_t now_ms() { return 0u; }
        void sleep_for_ms(std::uint32_t) {}

and that `#else` catches every platform nobody named -- including `windows-latest`, which the
build matrix builds. On Windows the clock is a stub; the test that would notice
(`PlatformClock.SleepForMsAdvancesClock`, asserting 15 ms of progress) never runs, because
the test matrix is ubuntu + macos only. A branch that is nobody's job looks exactly like a
branch that works.

  P1  every platform macro in a scanned conditional has a declared owner, keyed by
      file + macro + ordinal so that adding a neighbouring comment is not a finding while
      adding a second branch of the same macro is
  P2  every declared branch still exists: the file still holds that ordinal, and the owner is
      a declared platform. A stale ownership is worse than none -- it reads as coverage
  P3  a macro used in a conditional but listed in neither `platform_macros` nor
      `feature_macros` is red. The vocabulary cannot fall behind the code the way
      `.clang-tidy`'s check list did (I22)
  P4  every runner in a CI build matrix maps to a declared platform. A runner nobody declared
      is a platform the layout never considered
  P5  a platform whose state is not `covered` carries `why` and `exit`, and the run prints it.
      The Windows stub stays visible instead of becoming the quiet default it is today
  P6  a platform declared `covered` must have a runner in the test matrix. A branch proves the
      platform was considered; only a leg that runs the tests proves the branch works
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "platforms.json"

CONDITIONAL = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif)\b(.*)$")
MACRO = re.compile(r"[A-Za-z_]\w*")
# A macro that looks like a platform by its spelling -- `__x__`, `_WIN32`, `__riscv` -- is a
# platform macro even if nobody has declared it. This is what keeps the vocabulary honest.
LOOKS_PLATFORM = re.compile(r"^(__[A-Za-z0-9_]+__|_[A-Z][A-Z0-9_]*|__[a-z0-9_]+)$")
RUNNER_LIST = re.compile(r"^\s*os:\s*\[([^\]]*)\]", re.M)


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{PROJECT / CONFIG} does not parse: {exc}"
    except OSError as exc:
        return None, f"{PROJECT / CONFIG} cannot be read: {exc}"


def _read(root: pathlib.Path, rel: str) -> tuple[str | None, str | None]:
    try:
        return (root / rel).read_text(encoding="utf-8", errors="ignore"), None
    except OSError as exc:
        return None, f"{rel} cannot be read: {exc}"


def _shipped(root: pathlib.Path, scope: str) -> list[pathlib.Path]:
    """Source files under `scope` that the repository would actually ship.

    The rules here are about the code, not about the workbench. A bare `rglob` reads
    whatever happens to be on disk, so a benchmark run (which writes `benchmark/build/`) red
    with 443 findings about CMake's own `CompilerIdC/CMakeCCompilerId.c` -- a file git has
    been told to ignore. That is the same defect the P1 rule exists to prevent, committed by
    the gate itself: a conclusion that depends on who ran what before it.

    `--cached --others --exclude-standard` is "what a commit would contain". Outside a git
    work tree (the selftest fixtures) there is no index, so the filesystem walk is the only
    answer and every file is a candidate.
    """
    suffixes = (".hpp", ".h", ".c", ".cpp", ".cc")
    done = subprocess.run(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "--", scope],
        cwd=root, capture_output=True, text=True, check=False,
    )
    if done.returncode != 0:
        base = root / scope
        if not base.is_dir():
            return []
        return sorted(p for p in base.rglob("*") if p.is_file() and p.suffix in suffixes)
    out = []
    for line in done.stdout.splitlines():
        rel = line.strip()
        if not rel or not rel.startswith(scope.rstrip("/") + "/"):
            continue
        path = root / rel
        if path.is_file() and path.suffix in suffixes:
            out.append(path)
    return sorted(out)


def _occurrences(root: pathlib.Path, scopes, watched: set[str]) -> list[tuple[str, str, int, int]]:
    """(file, macro, ordinal, line) for every watched macro in a conditional."""
    found = []
    for scope in scopes:
        for path in _shipped(root, scope):
            rel = path.relative_to(root).as_posix()
            text = path.read_text(encoding="utf-8", errors="ignore")
            counters: dict[str, int] = {}
            for index, line in enumerate(text.splitlines(), 1):
                match = CONDITIONAL.match(line)
                if not match:
                    continue
                for name in MACRO.findall(match.group(2)):
                    if name not in watched:
                        continue
                    counters[name] = counters.get(name, 0) + 1
                    found.append((rel, name, counters[name], index))
    return found


def _runners(root: pathlib.Path, sources) -> dict[str, str]:
    """runner -> first workflow that names it in an `os: [...]` list."""
    out = {}
    for rel in sources:
        text, err = _read(root, rel)
        if err:
            continue
        for match in RUNNER_LIST.finditer(text):
            for runner in (r.strip().strip("'\"") for r in match.group(1).split(",")):
                if runner:
                    out.setdefault(runner, rel)
    return out


def check(root: pathlib.Path) -> tuple[list[str], list[str]]:
    """(failures, declared gaps). The gaps are printed, not failed: they are recorded truth."""
    doc, err = _load(root)
    if err:
        return [err], []

    failures: list[str] = []
    platforms = {str(p.get("id")): p for p in doc.get("platforms") or []}
    if not platforms:
        failures.append("platforms is empty: an inventory that lists nothing proves nothing")

    platform_macros = set(doc.get("platform_macros") or [])
    feature_macros = set(doc.get("feature_macros") or [])
    if not platform_macros:
        failures.append("platform_macros is empty, so no conditional can be recognised")

    scopes = doc.get("scan") or ["include", "src", "benchmark"]
    branches = doc.get("branches") or []

    # P1/P3 run over every conditional in the scanned roots, not over the declarations.
    seen = _occurrences(root, scopes, platform_macros | feature_macros)
    declared = {(str(b.get("file")), str(b.get("macro")), int(b.get("ordinal") or 0)) for b in branches}
    for rel, macro, ordinal, line in seen:
        if macro in feature_macros:
            continue
        if (rel, macro, ordinal) not in declared:
            failures.append(
                f"P1 {rel}:{line} branches on {macro} (occurrence {ordinal}) with no owner; "
                f"add it to {CONFIG} naming the platform it serves"
            )

    # P2: a declaration that no longer describes a branch reads as coverage while proving nothing.
    for branch in branches:
        rel = str(branch.get("file") or "")
        macro = str(branch.get("macro") or "")
        ordinal = int(branch.get("ordinal") or 0)
        owner = str(branch.get("platform") or "")
        if not rel or not macro or ordinal < 1:
            failures.append(f"P2 a branch entry is incomplete: {branch}")
            continue
        if owner not in platforms:
            failures.append(f"P2 {rel}: {macro} #{ordinal} is owned by {owner!r}, which is not a declared platform")
        if not any((rel, macro, ordinal) == (r, m, o) for r, m, o, _ in seen):
            failures.append(
                f"P2 {rel}: no longer branches on {macro} occurrence {ordinal}; "
                "a stale ownership reads as coverage"
            )

    # P3: a platform-looking macro nobody listed. Without this the vocabulary lags the code.
    for scope in scopes:
        for path in _shipped(root, scope):
            rel = path.relative_to(root).as_posix()
            for index, line in enumerate(path.read_text(encoding="utf-8", errors="ignore").splitlines(), 1):
                match = CONDITIONAL.match(line)
                if not match:
                    continue
                for name in MACRO.findall(match.group(2)):
                    if name in platform_macros or name in feature_macros:
                        continue
                    if LOOKS_PLATFORM.match(name):
                        failures.append(
                            f"P3 {rel}:{index} branches on {name}, which looks like a platform macro "
                            f"but is in neither list in {CONFIG}"
                        )

    # P4: every runner a build matrix uses is a platform somebody declared.
    runner_map = doc.get("runner_map") or {}
    for runner, rel in sorted(_runners(root, doc.get("build_matrix_sources") or []).items()):
        pid = runner_map.get(runner)
        if not pid:
            failures.append(f"P4 {rel} builds on {runner}, which {CONFIG} does not map to a platform")
        elif pid not in platforms:
            failures.append(f"P4 {rel} builds on {runner} -> {pid!r}, which is not a declared platform")
        elif platforms[pid].get("state") == "covered":
            # A platform claimed as covered has to be claimed by a branch, or the claim is prose.
            claimed = any(str(b.get("platform")) == pid for b in branches)
            if not claimed:
                failures.append(
                    f"P4 {pid} is marked 'covered' and {rel} builds it, but no branch names one of "
                    f"{sorted(platforms[pid].get('macros') or [])}"
                )

    # P6: `covered` has to mean something. A branch proves the platform was considered;
    # only a test leg proves the branch runs. windows-latest builds this repository and no
    # branch named it for the life of clock.cpp, and even now that it does, nothing runs the
    # clock test there -- so the platform is `untested`, not `covered` (I23).
    for pid, platform in sorted(platforms.items()):
        if platform.get("state") != "covered":
            continue
        if _tests_run(root, doc, pid) is False:
            failures.append(
                f"P6 {pid} is marked 'covered' but no runner in {doc.get('test_matrix_sources')} "
                "maps to it; a branch proves the platform was considered, only a test leg proves it runs"
            )

    # P5: a declared gap must be a complete declaration.
    gaps: list[str] = []
    for pid, platform in sorted(platforms.items()):
        state = str(platform.get("state") or "")
        if state == "covered":
            continue
        for field in ("why", "exit"):
            if not str(platform.get(field) or "").strip():
                failures.append(f"P5 {pid}: state {state!r} with no {field}")
        gaps.append(f"{pid} ({state})")

    return failures, gaps


def _tests_run(root: pathlib.Path, doc: dict, pid: str) -> bool | None:
    """Does any test-matrix runner map to this platform? None when the mapping is unknown."""
    runner_map = doc.get("runner_map") or {}
    for runner in _runners(root, doc.get("test_matrix_sources") or []):
        if runner_map.get(runner) == pid:
            return True
    return False


# --- selftest -------------------------------------------------------------

SOURCE = """#pragma once
#if defined(__linux__)
int hosted();
#else
int fallback();
#endif
"""


def _data(**patch):
    base = {
        "schema": 1,
        "scan": ["include"],
        "platform_macros": ["__linux__", "__APPLE__", "_WIN32"],
        "feature_macros": ["__cplusplus"],
        "runner_map": {"ubuntu-latest": "linux", "windows-latest": "windows"},
        "build_matrix_sources": ["build.yml"],
        "test_matrix_sources": ["build.yml"],
        "platforms": [
            {"id": "linux", "macros": ["__linux__"], "state": "covered"},
            {
                "id": "windows",
                "macros": ["_WIN32"],
                "state": "inherited-fallback",
                "why": "no branch names it",
                "exit": "give it one",
            },
        ],
        "branches": [{"file": "include/a.hpp", "macro": "__linux__", "ordinal": 1, "platform": "linux"}],
    }
    base.update(patch)
    return base


def _fixture(root: pathlib.Path, *, source=SOURCE, doc=None, drop=()):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(doc if doc is not None else _data(), ensure_ascii=False), encoding="utf-8")
    files = {"include/a.hpp": source, "build.yml": "matrix:\n  os: [ubuntu-latest, windows-latest]\n"}
    for rel, text in files.items():
        if rel in drop:
            continue
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="platform-"))
    try:
        builder(tmp)
        failures, gaps = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def _with(**patch):
    return lambda t: _fixture(t, doc=_data(**{k: v for k, v in patch.items()}))


def selftest() -> int:
    print("platform_gate selftest")
    linux_branch = _data()["branches"][0]
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "P1 an unowned platform branch fails",
            "with no owner",
            lambda t: _fixture(t, source=SOURCE.replace("#if defined(__linux__)", "#if defined(__APPLE__)")),
        ),
        (
            "P1 a second branch of the same macro needs its own owner",
            "occurrence 2",
            lambda t: _fixture(
                t,
                source=SOURCE.replace("#else", "#elif defined(__linux__)\nint also();\n#else"),
            ),
        ),
        (
            "P2 an ownership whose branch is gone fails",
            "no longer branches on",
            lambda t: _fixture(
                t,
                source="#pragma once\nint plain();\n",
            ),
        ),
        (
            "P2 an owner that is not a platform fails",
            "which is not a declared platform",
            _with(branches=[{**linux_branch, "platform": "solaris"}]),
        ),
        (
            "P3 a platform-looking macro with no vocabulary entry fails",
            "looks like a platform macro",
            lambda t: _fixture(
                t, source="#pragma once\n#if defined(__riscv)\nint rv();\n#endif\n"
            ),
        ),
        (
            "P3 a feature macro is not mistaken for a platform",
            "",
            lambda t: _fixture(
                t,
                source="#pragma once\n#if defined(__cplusplus)\nint cxx();\n#endif\n",
                doc={**_data(), "branches": [], "build_matrix_sources": []},
            ),
        ),
        (
            "P4 a runner nobody mapped fails",
            "does not map to a platform",
            lambda t: _fixture(
                t, doc={**_data(), "runner_map": {"ubuntu-latest": "linux"}}
            ),
        ),
        (
            "P4 a covered platform with no branch fails",
            "but no branch names one of",
            lambda t: _fixture(
                t,
                source="#pragma once\nint plain();\n",
                doc={**_data(), "branches": []},
            ),
        ),
        (
            "P6 a covered platform with no test leg fails",
            "only a test leg proves it runs",
            lambda t: _fixture(
                t,
                doc={**_data(), "test_matrix_sources": []},
            ),
        ),
        (
            "P5 a declared gap with no exit fails",
            "with no exit",
            _with(platforms=[_data()["platforms"][0], {"id": "windows", "macros": ["_WIN32"], "state": "stub", "why": "w"}]),
        ),
        ("an empty inventory fails", "lists nothing", _with(platforms=[])),
        (
            "a missing platform_macros list fails",
            "no conditional can be recognised",
            _with(platform_macros=[]),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, gaps = check(root)
    if failures:
        print(f"[platform] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    platforms = doc.get("platforms") or []
    covered = [p for p in platforms if p.get("state") == "covered"]
    print(f"[platform] ok {len(platforms)} platform(s), {len(covered)} covered, {len(gaps)} declared gap(s)")
    if gaps:
        print(f"[platform] not covered, and these are carried as facts rather than passes: {', '.join(gaps)}")
    for pid in [str(p.get("id")) for p in platforms if p.get("state") != "covered"]:
        if _tests_run(root, doc, pid) is False:
            print(f"[platform] {pid}: built or not, no test-matrix leg runs there, so its behaviour is unverified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
