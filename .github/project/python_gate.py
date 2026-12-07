#!/usr/bin/env python3
"""xpert Python gate — the gate scripts are code too, and nothing was reading them.

Measured before this gate existed: 25 files under `.github/project/` decide whether every
other claim in this repository holds, and no linter looked at one of them. MegaLinter runs in
`security-linters.yml`, but `.mega-linter.yml` sets `FILTER_REGEX_INCLUDE: "(include|src)/"`
and `ENABLE: "C,CPP"`, so its counts are 4 C files plus 40-43 C++ files -- exactly the 44 that
`gates.py format` covers. A whole-language blind spot, not an oversight in one job.

The blind spot matters because these files fail in ways that stay green. Measured on the tree
this gate was written against: an unused `import re`, two imports stranded below a constant,
an `f"..."` with no placeholder, and `l` used as a loop variable twice. None of them changes a
verdict today; all of them are the shape of the mistake that does -- `gaps_gate.py` built its
`git grep -E` pattern inside an f-string, and rewriting it as a plain string kept the doubled
braces `{{1,2}}`, which `git grep -E` rejects. The gate reported "citations cannot be
counted" instead of a count, and its own 11 fixtures caught it. Text that is also a regex is
exactly what a linter exists to keep an eye on.

The rules:

  P1  every Python file in scope is really linted, and the count is checked against the
      inventory this gate computed. "Linted 0 files, no findings" is the failure mode P1
      refuses, so an include pattern that stops matching cannot shrink the set in silence.
  P2  the ruff that ran is the ruff that was pinned. A printed version is a log line; a
      compared one is a gate (Q7). When the binary is absent the gate says SKIP with the
      count of files it therefore could not read, and `ci.sh` carries that into the summary.
  P3  what is out of scope is named and counted, not dropped. Scaffold-pinned files are the
      template's code: `scaffold_gate` already guarantees they are byte-identical to the
      pin, and this project cannot edit them without spending a fork slot, so linting them
      would manufacture a red nobody may fix. The generated harness views under
      `.agents/skills/` are copies of `.github/skills/_shared/skillkit/`; linting both
      reports every finding twice and trains the reader to ignore the second one.
  P3a an exclusion must name something that exists. A mistyped path skips nothing while the
      config reads as if the file were handled, which is the count-blind failure P3's
      bookkeeping cannot see. Two of them were live when this rule was written.
  P4  a finding is reported with file, line and rule, and the gate exits non-zero. The bare
      count ruff prints by default is not enough to act on.

Scope is `.github/project/**/*.py` only. `docs/`, `test_package/` and the skillkit are real
Python too, and leaving them out is a decision this file states rather than hides: they are
next, not now, and `python.json` names them as not covered.
"""

from __future__ import annotations

import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "python.json"

VERSION_RE = re.compile(r"(\d+\.\d+\.\d+)")


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except (OSError, json.JSONDecodeError) as exc:
        return None, f"{PROJECT / CONFIG} cannot be read: {exc}"


def inventory(root: pathlib.Path, doc: dict) -> tuple[list[pathlib.Path], list[str], list[str]]:
    """Return (in_scope, excluded_scaffold, excluded_generated).

    Scope is computed from `include`, then narrowed by the two exclusion lists. Every
    excluded path that actually exists is returned so P3 can print it: a file that vanishes
    from the count without being named is the silent-shrink defect P1 exists to catch.
    """
    included: list[pathlib.Path] = []
    for pattern in doc.get("include") or []:
        included.extend(sorted(root.glob(str(pattern))))

    scaffold = {str(p) for p in doc.get("exclude_scaffold") or []}
    generated_dirs = [str(p) for p in doc.get("exclude_generated") or []]

    in_scope: list[pathlib.Path] = []
    hit_scaffold: list[str] = []
    hit_generated: list[str] = []
    for path in included:
        rel = path.relative_to(root).as_posix()
        if rel in scaffold:
            hit_scaffold.append(rel)
            continue
        if any(rel.startswith(prefix) for prefix in generated_dirs):
            hit_generated.append(rel)
            continue
        in_scope.append(path)
    return in_scope, sorted(hit_scaffold), sorted(hit_generated)


def ruff_binary() -> str | None:
    return shutil.which("ruff")


def ruff_version(exe: str) -> str | None:
    try:
        out = subprocess.run([exe, "--version"], capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.SubprocessError):
        return None
    match = VERSION_RE.search((out.stdout or "") + (out.stderr or ""))
    return match.group(1) if match else None


def lint(exe: str, files: list[pathlib.Path], root: pathlib.Path, args: list[str]):
    """Run ruff in JSON mode so a finding carries rule, line and file."""
    argv = [exe, "check", "--output-format=json", *args]
    argv.extend(str(p.relative_to(root)) for p in files)
    proc = subprocess.run(argv, capture_output=True, text=True, timeout=600, cwd=root)
    if proc.returncode not in (0, 1):
        return None, f"ruff exited {proc.returncode}: {(proc.stderr or '').strip()[:400]}"
    try:
        payload = json.loads(proc.stdout or "[]")
    except json.JSONDecodeError as exc:
        return None, f"ruff output is not JSON: {exc}"
    findings = []
    for item in payload:
        loc = item.get("location") or {}
        findings.append(
            {
                "file": item.get("filename", "?"),
                "line": loc.get("row", 0),
                "rule": item.get("code") or "?",
                "message": item.get("message", ""),
            }
        )
    return findings, None


def check(root: pathlib.Path) -> tuple[list[str], dict]:
    """Return (failures, stats). stats carries what the summary must print."""
    doc, err = _load(root)
    if err:
        return [f"P0 {err}"], {}
    failures: list[str] = []
    stats: dict = {}

    in_scope, hit_scaffold, hit_generated = inventory(root, doc)
    stats["in_scope"] = len(in_scope)
    stats["scaffold"] = hit_scaffold
    stats["generated"] = hit_generated

    # P3a: an exclusion that matches nothing is a silent shrink in reverse -- the path was
    # mistyped, so the file it was meant to skip is being linted while the config reads as if
    # it were handled. Checked by name, because the count cannot show which one is wrong.
    for name in doc.get("exclude_scaffold") or []:
        if not (root / str(name)).is_file():
            failures.append(
                f"P3a exclude_scaffold names {name!r}, which is not a file; a mistyped path "
                "skips nothing and reads as if it did"
            )
    for prefix in doc.get("exclude_generated") or []:
        if not (root / str(prefix)).exists():
            failures.append(
                f"P3a exclude_generated names {prefix!r}, which does not exist; a mistyped "
                "prefix hides the fact that the generated view was linted anyway"
            )

    if not in_scope:
        failures.append(
            "P1 the inventory is empty: every rule below would pass over nothing, which is "
            "the failure this gate was written to refuse"
        )
        return failures, stats

    # P1: `expected_files` is optional and deliberately not the primary guard. A hardcoded
    # count has to be edited every time a gate is added, which trains people to bump it
    # without reading why it moved. The primary guard is that the inventory cannot be empty
    # (above) plus P3a's stale-exclusion check; the count, when declared, is a second pair of
    # eyes rather than the load-bearing rule.
    declared = doc.get("expected_files")
    if isinstance(declared, int) and declared != len(in_scope):
        failures.append(
            f"P1 the inventory found {len(in_scope)} file(s) but python.json states "
            f"{declared}; if a gate was added, update the number -- if one was not, the "
            "include pattern stopped matching something"
        )

    exe = ruff_binary()
    if exe is None:
        stats["skip"] = (
            f"ruff is not on PATH, so {len(in_scope)} Python file(s) were NOT linted; "
            "provision.py installs it from tools.json when pip is available"
        )
        return failures, stats

    found = ruff_version(exe)
    pin = str(doc.get("pin") or "")
    stats["version"] = found
    stats["pin"] = pin
    if not found:
        failures.append(f"P2 {exe} --version printed no version number, so the pin is unverified")
    elif pin and found != pin:
        failures.append(
            f"P2 ruff on PATH reports {found}, but python.json pins {pin}; a linter release "
            "changes the rule set, and a new rule turning red on an untouched tree is a red "
            "nobody can explain"
        )

    findings, lint_err = lint(exe, in_scope, root, list(doc.get("args") or []))
    if lint_err:
        failures.append(f"P4 {lint_err}")
        return failures, stats

    stats["findings"] = len(findings)
    for item in findings:
        failures.append(f"P4 {item['file']}:{item['line']} {item['rule']} {item['message']}")
    return failures, stats


def _fixture(root: pathlib.Path, *, files: dict[str, str], config: dict | None = None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    data = {
        "schema": 1,
        "include": [".github/project/*.py"],
        "exclude_scaffold": [],
        "exclude_generated": [],
        "args": ["--select=E,F"],
        "pin": "0.14.10",
    }
    if config:
        data.update(config)
    (project / CONFIG).write_text(json.dumps(data), encoding="utf-8")
    for rel, text in files.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


CLEAN = "import sys\n\nprint(sys.argv)\n"
UNUSED = "import re\nimport sys\n\nprint(sys.argv)\n"


def _fake_ruff(directory: pathlib.Path, version: str) -> pathlib.Path:
    """A stand-in `ruff` so the pin rule can be seen to fail without installing one.

    `check()` finds ruff through PATH, so a fixture that answers `--version` with the wrong
    number and `check` with an empty JSON list isolates P2: everything else in the run stays
    green, which is what makes the fixture about the pin rather than about linting.
    """
    bin_dir = directory / "bin"
    bin_dir.mkdir(parents=True, exist_ok=True)
    exe = bin_dir / "ruff"
    exe.write_text(
        "#!/bin/sh\n"
        f'case "$1" in --version) echo "ruff {version}"; exit 0;; esac\n'
        'echo "[]"\n',
        encoding="utf-8",
    )
    exe.chmod(0o755)
    return bin_dir


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="py-"))
    saved = os.environ.get("PATH", "")
    try:
        builder(tmp)
        failures, _ = check(tmp)
    finally:
        os.environ["PATH"] = saved
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def selftest() -> int:
    print("python_gate selftest")

    def with_files(**files):
        return lambda t: _fixture(t, files={f".github/project/{k}.py": v for k, v in files.items()})

    cases = [
        ("green fixture passes", "", with_files(clean=CLEAN)),
        ("P4 an unused import fails", "F401", with_files(bad=UNUSED)),
        (
            "P1 an empty inventory fails rather than passing on nothing",
            "inventory is empty",
            lambda t: _fixture(
                t,
                files={".github/project/a.py": CLEAN},
                config={"include": [".github/project/*.nothing"]},
            ),
        ),
        (
            "P1 a declared count that disagrees with the tree fails",
            "the include pattern stopped matching something",
            lambda t: _fixture(
                t, files={".github/project/a.py": CLEAN}, config={"expected_files": 7}
            ),
        ),
        (
            "P3 a scaffold-pinned file is excluded by name",
            "",
            lambda t: _fixture(
                t,
                files={".github/project/a.py": CLEAN, ".github/project/pinned.py": UNUSED},
                config={"exclude_scaffold": [".github/project/pinned.py"]},
            ),
        ),
        (
            "P3 an excluded generated view is not linted twice",
            "",
            lambda t: _fixture(
                t,
                files={".github/project/a.py": CLEAN, ".github/project/_gen/bad.py": UNUSED},
                config={
                    "include": [".github/project/**/*.py"],
                    "exclude_generated": [".github/project/_gen/"],
                },
            ),
        ),
        (
            "P3a an exclusion naming a path that is not there fails",
            "skips nothing",
            lambda t: _fixture(
                t,
                files={".github/project/a.py": CLEAN},
                config={"exclude_scaffold": [".github/project/gone.py"]},
            ),
        ),
        (
            "P2 a ruff that disagrees with the pin fails",
            "but python.json pins",
            lambda t: (
                _fixture(t, files={".github/project/a.py": CLEAN}),
                os.environ.__setitem__(
                    "PATH", f"{_fake_ruff(t, '0.15.0')}{os.pathsep}{os.environ.get('PATH', '')}"
                ),
            ),
        ),
        (
            "P2 a ruff that matches the pin passes",
            "",
            lambda t: (
                _fixture(t, files={".github/project/a.py": CLEAN}),
                os.environ.__setitem__(
                    "PATH", f"{_fake_ruff(t, '0.14.10')}{os.pathsep}{os.environ.get('PATH', '')}"
                ),
            ),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()
    root = pathlib.Path(".").resolve()
    failures, stats = check(root)
    if failures:
        print(f"[python] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    if stats.get("skip"):
        # Only the SKIP prefix when nothing was linted: `ci.sh` counts a gate as skipped by
        # that prefix, and a gate that linted the files but could not verify the pin is not a
        # skipped gate -- that distinction is the whole point of reporting P2 separately.
        print(f"[python] SKIP {stats['skip']}")
        return 0

    print(
        f"[python] ok {stats['in_scope']} file(s) linted with ruff {stats['version']} "
        f"(pin {stats['pin']}): {stats.get('findings', 0)} finding(s)"
    )
    if stats.get("scaffold") or stats.get("generated"):
        print(
            f"[python] out of scope, by name: {len(stats.get('scaffold') or [])} scaffold-pinned "
            f"file(s), {len(stats.get('generated') or [])} generated view(s)"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
