#!/usr/bin/env python3
"""xpert neutral gate — the surface the template's own gate cannot see.

The template's `gates.py neutral` scans exactly three paths (`.github/skills`,
`Codegen-Starter.txt`, `CONTRIBUTING.md`). Everything else is a derived project's own
neighbourhood, and that is where identity leaks live: `.github/workflows/` carried
`/home/fcpp/WorkProject/Plan` while every CI run stayed green (I16).

  N1  no upstream identity phrase or foreign home directory anywhere on our surface
  N2  every declared debt entry is complete and still accurate
  N3  a workflow may not hardcode a home path as an env value; it must come from
      `vars.` or `secrets.`, so the value is a repository setting, not a person

N2 is the rule that keeps the ledger honest: a debt entry whose text has been removed
is stale, and a stale entry reads as current while pointing at nothing.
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
DATA = "neutral.json"
WORKFLOWS = ".github/workflows/"
HOME_PATH = re.compile(r"(/home/[A-Za-z0-9_.-]+|[A-Za-z]:\\\\Users\\\\|/Users/[A-Za-z0-9_.-]+)")


def _load(root: pathlib.Path):
    path = root / PROJECT / DATA
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / DATA} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{PROJECT / DATA} does not parse: {exc}"
    except OSError as exc:
        return None, f"{PROJECT / DATA} cannot be read: {exc}"


def _tracked(root: pathlib.Path) -> list[str]:
    done = subprocess.run(
        ["git", "ls-files", "-z"], cwd=root, capture_output=True, text=True, check=False
    )
    if done.returncode != 0:
        return []
    return [p for p in done.stdout.split("\0") if p]


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    scan = doc.get("scan") or {}
    patterns = doc.get("patterns") or {}
    debt = doc.get("debt") or []
    skip_files = set(scan.get("skip_files") or [])
    template_scope = tuple(scan.get("template_owned_scope") or ())

    identity = re.compile(patterns.get("identity") or r"(?!x)x")
    machine = re.compile(patterns.get("machine_path") or r"(?!x)x")

    failures: list[str] = []
    if not patterns.get("identity") or not patterns.get("machine_path"):
        failures.append("N1 patterns are missing from the data file")

    # A debt entry silences exactly one (path, contains) pair. Any other hit is red.
    relieved = {(d.get("path"), d.get("contains")) for d in debt}
    debt_text = {d.get("path"): "" for d in debt}
    for d in debt:
        path = root / str(d.get("path"))
        try:
            debt_text[d.get("path")] = path.read_text(encoding="utf-8")
        except OSError:
            debt_text[d.get("path")] = ""

    def skipped(rel: str) -> bool:
        """skip_files names a file or a directory; a bare path is exact, a directory is a prefix."""
        return any(rel == s or rel.startswith(s.rstrip("/") + "/") for s in skip_files)

    files = [f for f in _tracked(root) if not skipped(f) and not f.startswith(template_scope)]
    for rel in files:
        path = root / rel
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            continue

        for lineno, line in enumerate(text.splitlines(), start=1):
            for regex, label in ((identity, "identity"), (machine, "foreign home path")):
                if not regex.search(line):
                    continue
                if any(p == rel and c and c in line for p, c in relieved):
                    continue
                failures.append(f"N1 {rel}:{lineno}: {label} in {line.strip()[:90]!r}")

        # N3: a workflow env value must be a reference, not a person's directory.
        if rel.startswith(WORKFLOWS):
            for lineno, line in enumerate(text.splitlines(), start=1):
                match = re.match(r"^\s+([A-Z][A-Z0-9_]*):\s*(\S.*)$", line)
                if not match:
                    continue
                value = match.group(2).strip()
                if any(pth == rel and c and c in line for pth, c in relieved):
                    continue
                if HOME_PATH.search(value) and "${{" not in value:
                    failures.append(
                        f"N3 {rel}:{lineno}: {match.group(1)} hardcodes {value!r}; "
                        "use ${{ vars.<NAME> }} or ${{ secrets.<NAME> }}"
                    )

    # N2: a declaration is complete, and it is still true.
    for d in debt:
        did = d.get("id") or "<no id>"
        for field in ("id", "path", "contains", "why", "exit"):
            if not d.get(field):
                failures.append(f"N2 debt {did}: missing `{field}`")
        if d.get("path") and d.get("contains"):
            if d["contains"] not in debt_text.get(d["path"], ""):
                failures.append(
                    f"N2 debt {did}: {d['path']} no longer contains {d['contains']!r}; "
                    "the declaration outlived its code"
                )

    return failures


# --- selftest -------------------------------------------------------------

IDENTITY = "fcpp template"


def _fixture(root: pathlib.Path, *, files=None, debt=None, patterns=None, skip_extra=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    doc = {
        "schema": 1,
        "scan": {
            "template_owned_scope": [".github/skills"],
            "skip_files": [f"{PROJECT.as_posix()}/neutral_gate.py", f"{PROJECT.as_posix()}/neutral.json"]
            + ([skip_extra] if skip_extra else []),
        },
        "patterns": patterns
        or {"identity": "fcpp template", "machine_path": "/home/(zc|fcpp)"},
        "debt": debt if debt is not None else [],
    }
    (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")

    (root / ".github" / "workflows").mkdir(parents=True, exist_ok=True)
    (root / ".github" / "workflows" / "ok.yml").write_text("jobs:\n  a:\n    env:\n      X: ${{ vars.X }}\n", encoding="utf-8")

    for rel, text in (files if files is not None else {}).items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    subprocess.run(["git", "init", "-q"], cwd=root, check=False)
    subprocess.run(["git", "add", "-A"], cwd=root, check=False)
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="neutral-"))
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


def selftest() -> int:
    print("neutral_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "N1 identity phrase in a workflow fails",
            "N1",
            lambda t: _fixture(t, files={".github/workflows/x.yml": f"# {IDENTITY}\n"}),
        ),
        (
            "N1 foreign home path in a script fails",
            "N1",
            lambda t: _fixture(t, files={"tools/x.sh": "cd /home/fcpp/plan\n"}),
        ),
        (
            "N1 template-owned scope is left to the template gate",
            "",
            lambda t: _fixture(t, files={".github/skills/s/SKILL.md": f"# {IDENTITY}\n"}),
        ),
        (
            "N1 a skip_files directory is not scanned",
            "",
            lambda t: _fixture(
                t,
                files={f"{PROJECT.as_posix()}/patches/p.patch": "cd /home/fcpp/x\n"},
                skip_extra=f"{PROJECT.as_posix()}/patches",
            ),
        ),
        (
            "N3 hardcoded home path as an env value fails",
            "N3",
            lambda t: _fixture(
                t, files={".github/workflows/x.yml": "env:\n  ROOT: /srv/../home/nobody/plan\n"}
            ),
        ),
        (
            "N2 incomplete debt fails",
            "N2 debt",
            lambda t: _fixture(t, debt=[{"id": "D1", "path": "a.txt", "contains": "x"}]),
        ),
        (
            "N2 stale debt fails",
            "outlived its code",
            lambda t: _fixture(
                t,
                files={"a.txt": "clean now\n"},
                debt=[{"id": "D1", "path": "a.txt", "contains": "leak", "why": "w", "exit": "e"}],
            ),
        ),
        (
            "a declared debt relieves exactly that hit",
            "",
            lambda t: _fixture(
                t,
                files={"a.txt": "path=/home/fcpp/x\n"},
                debt=[
                    {
                        "id": "D1",
                        "path": "a.txt",
                        "contains": "/home/fcpp/x",
                        "why": "w",
                        "exit": "e",
                    }
                ],
            ),
        ),
        (
            "debt does not relieve N3 on a different line",
            "N3",
            lambda t: _fixture(
                t,
                files={
                    ".github/workflows/x.yml": "env:\n  A: /home/fcpp/one\n  B: /home/fcpp/two\n"
                },
                debt=[
                    {"id": "D1", "path": ".github/workflows/x.yml", "contains": "/home/fcpp/one", "why": "w", "exit": "e"}
                ],
            ),
        ),
        (
            "debt does not relieve a different line",
            "N1",
            lambda t: _fixture(
                t,
                files={"a.txt": "path=/home/fcpp/x\nother=/home/fcpp/y\n"},
                debt=[
                    {
                        "id": "D1",
                        "path": "a.txt",
                        "contains": "/home/fcpp/x",
                        "why": "w",
                        "exit": "e",
                    }
                ],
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
    failures = check(root)
    if failures:
        print(f"[neutral] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    print(f"[neutral] ok {len(doc.get('debt') or [])} declared debt entr(ies)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
