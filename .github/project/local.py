#!/usr/bin/env python3
"""local -- run the gates whose input is not in the repository.

`ci.sh` is the online hook, and it runs every gate. A few of them cannot decide anything
there: their input is gitignored, so on a clean clone they abstain and print how much they
did not check. That abstention is honest, and it is also a hole -- nothing in CI can verify
what those gates claim, and contract 3.1 refuses a gate that cannot answer "who runs it, and
when".

`toolchains.json: local_only` is that answer, and this file is what makes it executable.
It reads the declaration and runs each gate it names, so the list is not restated here: a
gate added to the data shows up in this runner, and a gate removed from the data stops
running. `ci_policy_gate` Y7-Y10 keeps the declaration honest -- the input must really be
untracked, the gate must really read it, and the entry point named in the data must exist.

Usage:
  python3 .github/project/local.py            # run every declared gate
  python3 .github/project/local.py --list     # print what would run, and why
  python3 .github/project/local.py --selftest # prove the runner can go red

Exit: 0 every gate passed, 1 a gate failed, 2 the declaration itself is unusable.

A gate that abstains here as well is not a pass. This runner fails on `SKIP` even though
`ci.sh` tolerates it, because running the runner is the one moment where the input is
supposed to be present -- if it is not, the person who ran it needs to know now.
"""

from __future__ import annotations

import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

DATA = pathlib.Path(".github") / "project" / "toolchains.json"
TIMEOUT_S = 600


def _load(root: pathlib.Path) -> list[dict]:
    path = root / DATA
    try:
        doc = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        raise SystemExit(f"local: {DATA} is missing")
    except (json.JSONDecodeError, OSError) as exc:
        raise SystemExit(f"local: {DATA} cannot be read: {exc}")
    section = doc.get("local_only") or {}
    checks = section.get("checks")
    if not isinstance(checks, list):
        raise SystemExit("local: toolchains.json has no local_only.checks list")
    return [c for c in checks if c.get("gate")]


def _run(root: pathlib.Path, gate: str) -> tuple[int, str]:
    try:
        done = subprocess.run(
            [sys.executable, gate], cwd=root, capture_output=True, text=True,
            timeout=TIMEOUT_S,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return 1, f"{gate} did not run ({exc.__class__.__name__})"
    return done.returncode, f"{done.stdout}{done.stderr}".strip()


def run(root: pathlib.Path, *, quiet: bool = False) -> int:
    """Run every declared gate; `quiet` keeps the fixtures' own output out of --selftest."""
    say = (lambda *a, **k: None) if quiet else print
    checks = _load(root)
    if not checks:
        say("[local] nothing declared; a runner with an empty list vouches for nothing")
        return 0

    failures = 0
    for check in checks:
        lid, gate = check.get("id"), check.get("gate")
        needs = check.get("needs")
        missing = needs and not (root / needs).exists()
        code, output = _run(root, gate)
        # `ci.sh` treats SKIP as an honest abstention; here it is the reason to stop, because
        # this is the only place the input is expected to be present.
        skipped = "SKIP" in output
        if code == 0 and not skipped:
            say(f"[local] ok {lid}")
        elif skipped and missing:
            failures += 1
            say(f"[local] FAIL {lid}: it abstained here too, and {needs} is absent")
        elif code != 0:
            failures += 1
            say(f"[local] FAIL {lid} (exit {code})")
        else:
            failures += 1
            say(f"[local] FAIL {lid}: it abstained although {needs} is present")
        for line in output.splitlines():
            say(f"        {line}")

    say(f"[local] {len(checks) - failures}/{len(checks)} declared gate(s) decided")
    return 1 if failures else 0


# --- selftest -------------------------------------------------------------

def _fixture(root: pathlib.Path, *, gates=None, needs=True) -> pathlib.Path:
    (root / ".github" / "project").mkdir(parents=True, exist_ok=True)
    entries = gates if gates is not None else [{
        "id": "demo", "gate": "gate_ok.py", "needs": "plan/note.md",
        "where": "workstation", "local_entry": "python3 .github/project/local.py",
        "why_local": "the note is gitignored", "ci_behaviour": "SKIP", "exit": "when the note ships",
    }]
    (root / DATA).write_text(json.dumps({"schema": 1, "local_only": {"checks": entries}}),
                             encoding="utf-8")
    if needs:
        (root / "plan").mkdir(parents=True, exist_ok=True)
        (root / "plan" / "note.md").write_text("| G0 | x |\n", encoding="utf-8")
    (root / "gate_ok.py").write_text("print('[demo] ok 1 row(s)')\n", encoding="utf-8")
    (root / "gate_skip.py").write_text(
        "print('[demo] SKIP plan/note.md is absent'); raise SystemExit(0)\n", encoding="utf-8")
    (root / "gate_red.py").write_text(
        "print('[demo] FAIL 1 problem(s)'); raise SystemExit(1)\n", encoding="utf-8")
    return root


def _expect(name: str, want: int, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="local-"))
    try:
        builder(tmp)
        # Quiet: a fixture that is supposed to red prints `FAIL`, and a passing selftest must
        # not put that word in the CI log for a reader or a scanner to trip over.
        got = run(tmp, quiet=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = got == want
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected exit {want}, got {got}")
    return hit


def selftest() -> int:
    print("local.py selftest")
    cases = [
        ("a gate that decides passes", 0, lambda t: _fixture(t)),
        ("a gate that abstains with its input present fails", 1,
         lambda t: _fixture(t, gates=[{
             "id": "demo", "gate": "gate_skip.py", "needs": "plan/note.md",
             "where": "w", "local_entry": "python3 .github/project/local.py",
             "why_local": "x", "ci_behaviour": "SKIP", "exit": "y"}])),
        ("a gate that abstains with its input absent fails", 1,
         lambda t: _fixture(t, needs=False, gates=[{
             "id": "demo", "gate": "gate_skip.py", "needs": "plan/note.md",
             "where": "w", "local_entry": "python3 .github/project/local.py",
             "why_local": "x", "ci_behaviour": "SKIP", "exit": "y"}])),
        ("a gate that fails fails the runner", 1,
         lambda t: _fixture(t, gates=[{
             "id": "demo", "gate": "gate_red.py", "needs": "plan/note.md",
             "where": "w", "local_entry": "python3 .github/project/local.py",
             "why_local": "x", "ci_behaviour": "SKIP", "exit": "y"}])),
        ("an empty declaration is not a pass with work behind it", 0,
         lambda t: _fixture(t, gates=[])),
    ]
    results = [_expect(*case) for case in cases]
    bad = len(results) - sum(results)
    print(f"{sum(results)}/{len(results)} fixtures behaved")
    return 1 if bad else 0


def main() -> int:
    root = pathlib.Path(".").resolve()
    if "--selftest" in sys.argv:
        return selftest()
    if "--list" in sys.argv:
        for check in _load(root):
            print(f"{check.get('id'):16s} {check.get('gate'):40s} needs {check.get('needs')}")
            print(f"{'':16s} why: {check.get('why_local')}")
            print(f"{'':16s} ci : {check.get('ci_behaviour')}")
        return 0
    return run(root)


if __name__ == "__main__":
    sys.exit(main())
