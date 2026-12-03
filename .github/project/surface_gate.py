#!/usr/bin/env python3
"""xpert surface gate — one canonical skills tree, and every view that mirrors it.

The skills tree is the only artefact in this repository that is *mirrored* rather than
generated: `.github/skills` is canonical and `.agents/skills` is a copy of it, committed in a
derived instance because a fresh clone cannot hold a symlink and Windows checks one out as
text. Two copies of anything drift, and this one did -- the same manifest was corrected twice,
once in canonical and once in the copy (I37).

  S1  the validator's own tests run and pass. `skillkit` decides whether every skill, the
      manifest and the routing table agree, and until now nothing ran its 254 lines of tests:
      `.github/misc` is the only test directory the pipeline discovers. A validator nobody
      validates is a validator whose bugs ship -- and one of those ten tests is precisely
      "a diverging copy in a view is rejected", which is S3's own rule
  S2  `skillkit validate --strict` passes, and the tree it validated holds at least one
      skill. A green run over an empty tree reads exactly like a green run over a valid one
  S3  every view agrees with canonical, in whichever state it is in. A view with tracked
      files must be byte-identical to canonical; a view with no tracked files must be absent
      or a link and must be ignored by git. Absence is a passing state -- `.claude/skills`
      and `.codex/skills` only exist for the harnesses someone actually uses
  S4  the skillkit state file is not tracked. It records the resolved canonical path, which
      is an absolute path on whichever host ran `sync`; committing it would leak a home
      directory into the repository and pin one machine's layout
  S5  the numbers are printed, so "compared 0 of 3" cannot pass as clean

Two honest notes on scope.

S2 subsumes S3's agreement half: `validate --strict` already reports "copy view differs from
.github/skills", which is how the drift probe reddened all three rules at once. S3 is kept
anyway because the two lists of views are not the same list. `surface.json` is this project's
declaration of which views exist and who reads them; `skillkit`'s `VIEWS` tuple is the
template's, arrives through a pinned fork, and can gain or lose an entry when the template
moves. A project that checks only the template's list is checking whatever the template
happens to check today.

The rule this gate does *not* restate: whether the copy should exist at all. That belongs to
`.github/workflows/sync-template.yml`, which decides it per instance, and this gate accepts
both answers as long as the tree and the document agree.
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
CONFIG = "surface.json"

RAN_TESTS = re.compile(r"Ran (\d+) tests?")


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


def _git(root: pathlib.Path, *args: str) -> tuple[list[str], str | None]:
    try:
        out = subprocess.run(
            ["git", *args], cwd=root, capture_output=True, text=True, check=True
        ).stdout
    except (OSError, subprocess.CalledProcessError) as exc:
        return [], f"`git {' '.join(args)}` did not run ({exc.__class__.__name__})"
    return [line for line in out.splitlines() if line.strip()], None


def _tracked_under(root: pathlib.Path, rel: str) -> tuple[list[str], str | None]:
    return _git(root, "ls-files", "--", rel)


def _ignored(root: pathlib.Path, rel: str) -> bool | None:
    """True/False, or None when git cannot answer."""
    try:
        done = subprocess.run(
            ["git", "check-ignore", "-q", rel], cwd=root, capture_output=True
        )
    except OSError:
        return None
    if done.returncode == 0:
        return True
    if done.returncode == 1:
        return False
    return None


def _mirror_files(root: pathlib.Path, rel: str, doc: dict) -> dict[str, pathlib.Path]:
    """Relative path -> file, skipping the parts a view is never asked to carry."""
    skip_parts = {str(p) for p in doc.get("mirror_skip") or []}
    skip_suffixes = {str(s) for s in doc.get("mirror_skip_suffixes") or []}
    base = root / rel
    out: dict[str, pathlib.Path] = {}
    if not base.is_dir():
        return out
    for path in sorted(base.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(base)
        if set(relative.parts) & skip_parts or path.suffix in skip_suffixes:
            continue
        out[relative.as_posix()] = path
    return out


def _s1(root: pathlib.Path, doc: dict) -> tuple[list[str], dict]:
    """The validator's own tests have to run somewhere, and this is the somewhere."""
    tests = str(doc.get("tests") or "")
    directory = root / tests
    if not directory.is_dir():
        return [f"S1 {tests} is missing; the validator has no tests to run"], {"s1": "absent"}
    files = sorted(directory.glob("test_*.py"))
    if not files:
        return [
            f"S1 {tests} holds no test_*.py; an empty directory passes every rule that "
            f"counts failures"
        ], {"s1": "empty"}

    try:
        done = subprocess.run(
            [sys.executable, "-m", "unittest", "discover", "-s", tests, "-t", tests],
            cwd=root, capture_output=True, text=True, timeout=300,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return [f"S1 the skillkit tests did not run ({exc.__class__.__name__})"], {"s1": "error"}

    output = f"{done.stdout}\n{done.stderr}"
    match = RAN_TESTS.search(output)
    ran = int(match.group(1)) if match else 0
    if done.returncode != 0 or ran == 0:
        tail = "\n".join(
            line for line in output.strip().splitlines() if line.strip()
        )[-1500:]
        return [
            f"S1 the skillkit test suite is red (exit {done.returncode}, {ran} test(s) ran):\n{tail}"
        ], {"s1": "red", "ran": ran}
    return [], {"s1": "ok", "ran": ran}


def _s2(root: pathlib.Path, doc: dict) -> tuple[list[str], dict]:
    """validate --strict, plus a tree that is not empty."""
    canonical = str(doc.get("canonical") or "")
    skills = sorted(p.parent for p in (root / canonical).rglob("SKILL.md"))
    if not skills:
        return [
            f"S2 {canonical} holds no SKILL.md. `validate` passing over an empty tree is "
            f"indistinguishable from passing over a valid one"
        ], {"skills": 0, "s2": "empty"}

    driver = root / str(doc.get("driver") or "")
    if not driver.is_file():
        return [f"S2 {doc.get('driver')} is missing; nobody can validate the tree"], {"s2": "absent"}
    try:
        done = subprocess.run(
            [sys.executable, str(driver), "validate", "--strict"],
            cwd=root, capture_output=True, text=True, timeout=300,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return [f"S2 `validate --strict` did not run ({exc.__class__.__name__})"], {"s2": "error"}
    if done.returncode != 0:
        tail = "\n".join(
            line for line in f"{done.stdout}\n{done.stderr}".splitlines() if line.strip()
        )[-1500:]
        return [f"S2 `validate --strict` is red (exit {done.returncode}):\n{tail}"], {"s2": "red"}
    return [], {"skills": len(skills), "s2": "ok"}


def _s3_and_s4(root: pathlib.Path, doc: dict) -> tuple[list[str], dict]:
    """A view agrees with canonical, or is honestly absent."""
    failures: list[str] = []
    canonical = str(doc.get("canonical") or "")
    source = _mirror_files(root, canonical, doc)
    committed = linked = absent = 0

    for view in doc.get("views") or []:
        rel = str(view.get("path") or "")
        tracked, err = _tracked_under(root, rel)
        if err:
            failures.append(f"S3 {rel}: {err}")
            continue
        if tracked:
            committed += 1
            target = _mirror_files(root, rel, doc)
            missing = sorted(set(source) - set(target))
            extra = sorted(set(target) - set(source))
            differing = [
                name for name in sorted(set(source) & set(target))
                if source[name].read_bytes() != target[name].read_bytes()
            ]
            if missing or extra or differing:
                parts = []
                if missing:
                    parts.append(f"{len(missing)} missing ({', '.join(missing[:3])})")
                if extra:
                    parts.append(f"{len(extra)} extra ({', '.join(extra[:3])})")
                if differing:
                    parts.append(f"{len(differing)} differing ({', '.join(differing[:3])})")
                failures.append(
                    f"S3 {rel} is a committed view and no longer matches {canonical}: "
                    f"{'; '.join(parts)}. Two copies drift; edit the canonical tree and "
                    f"re-run `python {doc.get('driver')} sync --view-mode copy`."
                )
            continue

        path = root / rel
        if path.is_symlink():
            linked += 1
            if path.resolve() != (root / canonical).resolve():
                failures.append(
                    f"S3 {rel} is a link to {path.resolve()}, not to {canonical}"
                )
            continue

        if path.exists():
            # Present on disk, absent from the index: a generated view, which git must ignore.
            absent += 1
            verdict = _ignored(root, rel)
            if verdict is None:
                failures.append(f"S3 {rel}: git could not say whether the path is ignored")
            elif not verdict:
                failures.append(
                    f"S3 {rel} exists but is neither tracked nor ignored. One `git add -A` "
                    f"would commit a generated copy of {canonical}."
                )
            continue

        absent += 1

    state = str(doc.get("state") or "")
    if state:
        tracked_state, err = _tracked_under(root, state)
        if err:
            failures.append(f"S4 {state}: {err}")
        elif tracked_state:
            failures.append(
                f"S4 {state} is tracked. It records the resolved canonical path -- an "
                f"absolute path on the host that last ran sync -- so committing it publishes "
                f"a home directory and pins one machine's layout."
            )

    return failures, {"committed": committed, "linked": linked, "absent": absent}


def check(root: pathlib.Path) -> tuple[list[str], dict]:
    doc, err = _load(root)
    if err:
        return [err], {}

    failures, notes = [], {}
    for rule in (_s1, _s2):
        found, extra = rule(root, doc)
        failures.extend(found)
        notes.update(extra)
    found, extra = _s3_and_s4(root, doc)
    failures.extend(found)
    notes.update(extra)
    return failures, notes


# --- selftest -------------------------------------------------------------

SKILL = """---
name: demo
description: Use when a demonstration is needed.
---

# Demo

Body.
"""

MANIFEST = {
    "agent": {"id": "demo-agent"},
    "skills": [{"id": "demo", "family": "task", "title": "demo", "intents": ["demo"]}],
}


def _fixture(root: pathlib.Path, *, view="copy", tests=True, driver=True, state=False,
             canonical=True, red_test=False, tests_without_files=False):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps({
        "schema": 1,
        "canonical": ".github/skills",
        "views": [{"path": ".agents/skills", "for": "a harness"}],
        "driver": ".github/skills/_shared/skillkit/cli.py",
        "tests": ".github/skills/_shared/skillkit/tests",
        "state": ".github/skills/_shared/.skillkit/views.json",
        "mirror_skip": ["__pycache__", ".skillkit"],
        "mirror_skip_suffixes": [".pyc"],
    }, indent=2), encoding="utf-8")

    skills = root / ".github" / "skills"
    if canonical:
        (skills / "demo").mkdir(parents=True, exist_ok=True)
        (skills / "demo" / "SKILL.md").write_text(SKILL, encoding="utf-8")
        (skills / "manifest.json").write_text(json.dumps(MANIFEST), encoding="utf-8")

    # The driver is a real program in the fixture: a stub that always exits 0 would let S2
    # pass while validating nothing, which is the defect S2 exists to prevent.
    if driver:
        (skills / "_shared" / "skillkit").mkdir(parents=True, exist_ok=True)
        (skills / "_shared" / "skillkit" / "cli.py").write_text(
            "import sys, pathlib\n"
            "root = pathlib.Path.cwd() / '.github' / 'skills'\n"
            "if 'validate' in sys.argv:\n"
            "    n = len(list(root.rglob('SKILL.md')))\n"
            "    print('ok: 0 warning(s), 0 error(s)' if n else 'failed: empty')\n"
            "    sys.exit(0 if n else 1)\n"
            "sys.exit(2)\n",
            encoding="utf-8",
        )

    if tests and not tests_without_files:
        tests_dir = skills / "_shared" / "skillkit" / "tests"
        tests_dir.mkdir(parents=True, exist_ok=True)
        body = "self.assertFalse(True)" if red_test else "self.assertTrue(True)"
        (tests_dir / "test_demo.py").write_text(
            "import unittest\n\n\nclass T(unittest.TestCase):\n"
            f"    def test_one(self):\n        {body}\n",
            encoding="utf-8",
        )
    elif tests_without_files:
        (skills / "_shared" / "skillkit" / "tests").mkdir(parents=True, exist_ok=True)

    if state:
        state_dir = skills / "_shared" / ".skillkit"
        state_dir.mkdir(parents=True, exist_ok=True)
        (state_dir / "views.json").write_text(
            '{"views": {".agents/skills": {"target": "/home/someone/xpert/.github/skills"}}}',
            encoding="utf-8",
        )

    if view == "copy":
        target = root / ".agents" / "skills"
        target.mkdir(parents=True, exist_ok=True)
        for src in skills.rglob("*"):
            if not src.is_file():
                continue
            rel = src.relative_to(skills)
            if set(rel.parts) & {"__pycache__", ".skillkit"} or src.suffix == ".pyc":
                continue
            dst = target / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(src.read_bytes())
    elif view == "diverged":
        target = root / ".agents" / "skills"
        (target / "demo").mkdir(parents=True, exist_ok=True)
        (target / "demo" / "SKILL.md").write_text(SKILL + "\nextra\n", encoding="utf-8")
        (target / "manifest.json").write_text(json.dumps(MANIFEST), encoding="utf-8")
    elif view == "missing-file":
        target = root / ".agents" / "skills"
        target.mkdir(parents=True, exist_ok=True)
        for src in skills.rglob("*"):
            if not src.is_file() or src.suffix == ".pyc":
                continue
            rel = src.relative_to(skills)
            if set(rel.parts) & {"__pycache__", ".skillkit"}:
                continue
            if rel.as_posix() == "manifest.json":
                continue  # one canonical file simply not mirrored
            dst = target / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(src.read_bytes())
    elif view == "present-ignored":
        (root / ".agents" / "skills" / "demo").mkdir(parents=True, exist_ok=True)
        (root / ".agents" / "skills" / "demo" / "SKILL.md").write_text(SKILL, encoding="utf-8")
        (root / ".gitignore").write_text("/.agents/skills\n", encoding="utf-8")
    elif view == "present-unignored":
        (root / ".agents" / "skills" / "demo").mkdir(parents=True, exist_ok=True)
        (root / ".agents" / "skills" / "demo" / "SKILL.md").write_text(SKILL, encoding="utf-8")

    subprocess.run(["git", "init", "-q"], cwd=root, check=True)
    # A committed view is committed on purpose, so the fixture has to say so: without
    # `git add -f` the copy is merely present, and S3 tests a different branch.
    if view in ("copy", "diverged", "missing-file"):
        subprocess.run(["git", "add", "-f", ".agents/skills"], cwd=root,
                       check=True, capture_output=True)
    if state:
        subprocess.run(
            ["git", "add", "-f", ".github/skills/_shared/.skillkit/views.json"],
            cwd=root, check=True, capture_output=True,
        )
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="surface-"))
    try:
        builder(tmp)
        failures, notes = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f[:200]}")
    return hit


def selftest() -> int:
    print("surface_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        ("S1 a missing test directory fails", "has no tests to run",
         lambda t: _fixture(t, tests=False)),
        ("S1 a test directory with no test file fails", "holds no test_*.py",
         lambda t: _fixture(t, tests_without_files=True)),
        ("S1 a red suite fails", "is red",
         lambda t: _fixture(t, red_test=True)),
        ("S2 a missing driver fails", "nobody can validate the tree",
         lambda t: _fixture(t, driver=False)),
        ("S2 a tree with no skill fails", "holds no SKILL.md",
         lambda t: _fixture(t, canonical=False, view=None)),
        ("S3 a committed copy that diverges fails", "no longer matches",
         lambda t: _fixture(t, view="diverged")),
        ("S3 a committed copy that has a missing file fails", "no longer matches",
         lambda t: _fixture(t, view="missing-file")),
        ("S3 an untracked view git does not ignore fails", "neither tracked nor ignored",
         lambda t: _fixture(t, view="present-unignored")),
        ("S3 an untracked ignored view passes", "",
         lambda t: _fixture(t, view="present-ignored")),
        ("S3 an absent view passes", "", lambda t: _fixture(t, view="absent")),
        ("S4 a tracked state file fails", "publishes a home directory",
         lambda t: _fixture(t, state=True)),
    ]
    results = [_expect(*case) for case in cases]
    bad = len(results) - sum(results)
    print(f"{sum(results)}/{len(results)} fixtures behaved")
    return 1 if bad else 0


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, notes = check(root)
    if failures:
        print(f"[surface] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    print(
        f"[surface] ok {notes['skills']} canonical skill(s); S1 ran {notes['ran']} test(s); "
        f"S3 {notes['committed']} committed view(s), {notes['linked']} link(s), "
        f"{notes['absent']} absent or ignored"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
