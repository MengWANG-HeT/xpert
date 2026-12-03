#!/usr/bin/env python3
"""xpert CI policy gate — heavy work stays out of online CI.

`toolchains.json` declares the checks that cannot run in CI and the one workflow that
may reach each of them. This file makes that declaration binding:

  Y1  every heavy check has a unique id and a complete declaration
  Y2  every declared entry path exists here (a declaration that outlives its code
      reads as current while pointing at nothing)
  Y3  no workflow mentions a heavy check's marker unless that workflow is its
      declared caller — this is the rule that catches "someone wired the emulator
      into a push job"
  Y4  ci.sh never runs a heavy check
  Y5  a declared caller is still gated: the calling job carries the declared
      condition, and the switch that opens it is still closed in metadata.json

`local_only` is the other half of the same question. A gate whose input is gitignored runs
in ci.sh and abstains there, so `heavy_checks` has nothing to say about it and neither does
anything else -- it is the one shape contract 3.1 refuses, a gate with no answer to "who runs
it, and when". These four rules make the answer binding:

  Y7  a local-only declaration is complete, and its id is not also a heavy check; the two
      contracts are opposites (heavy = never in ci.sh, local-only = in ci.sh and abstaining),
      so one id in both lists would mean neither rule can be trusted
  Y8  the path it *needs* is really untracked. An alibi over a tracked file is an excuse for
      not checking something CI could check, which is worse than the silence it replaces
  Y9  the gate really reads that path, so a declaration cannot outlive the input it names and
      go on describing a gate that moved
  Y10 the local entry names a file that exists. "Run it on your workstation" is not an answer
      unless the command is one somebody can type

Y3 is the one that must be demonstrated on a real workflow, not only on a fixture:
wiring `qemu-kat` into an ordinary job is exactly the shape this project has to
refuse (contract 3.2, Q8).
"""

from __future__ import annotations

import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "toolchains.json"
WORKFLOWS = pathlib.Path(".github") / "workflows"
CI_SH = pathlib.Path(".github") / "project" / "ci.sh"
METADATA = "metadata.json"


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


def _text(path: pathlib.Path) -> str:
    try:
        return path.read_text(encoding="utf-8")
    except OSError:
        return ""


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    checks = doc.get("heavy_checks") or []
    failures: list[str] = []
    if not checks:
        failures.append("heavy_checks is empty: a policy that declares nothing admits everything")

    ids: dict[str, dict] = {}
    for hc in checks:
        hid = hc.get("id")
        if not hid:
            failures.append(f"heavy check without id: {hc!r}")
            continue
        if hid in ids:
            failures.append(f"duplicate heavy check id: {hid}")
        ids[hid] = hc

        # Y1: a declaration is complete or it is absent.
        for field in ("kind", "entry", "where", "why_not_ci", "markers", "allowed_callers"):
            if field not in hc:
                failures.append(f"{hid}: Y1 missing `{field}`")
        if not hc.get("markers"):
            failures.append(f"{hid}: Y1 has no markers, so Y3 cannot see a workflow call it")
        if hc.get("kind") not in ("simulator", "hardware", "model"):
            failures.append(f"{hid}: Y1 kind {hc.get('kind')!r} is not simulator|hardware|model")

        # Y2: the entry still exists (workspace-resident entries are optional by design).
        entry = hc.get("entry")
        if entry and not hc.get("optional_entry") and not (root / entry).is_file():
            failures.append(f"{hid}: Y2 entry {entry!r} does not exist")

    wf_dir = root / WORKFLOWS
    # Y6: a declared board is a file stem that exists. A fictional name reads as a
    # complete inventory of what can be measured, which is worse than no list at all.
    for hid, hc in ids.items():
        source = hc.get("board_source")
        if not source:
            continue
        board_dir = root / source
        if not board_dir.is_dir():
            failures.append(f"{hid}: Y6 board_source {source!r} is not a directory")
            continue
        real = {p.stem for p in board_dir.glob("*.json")}
        if not real:
            failures.append(f"{hid}: Y6 board_source {source!r} has no board file")
        for board in hc.get("boards") or []:
            if board not in real:
                failures.append(f"{hid}: Y6 declares board {board!r}, which is not a file in {source}")

    wf_dir = root / WORKFLOWS
    workflows = sorted(wf_dir.glob("*.yml")) + sorted(wf_dir.glob("*.yaml"))
    workflow_text = {f"{WORKFLOWS.as_posix()}/{w.name}": _text(w) for w in workflows}

    # Y3: only the declared caller may mention a heavy check.
    for hid, hc in ids.items():
        allowed = {c.get("entry") for c in hc.get("allowed_callers") or []}
        for wf, text in workflow_text.items():
            if wf in allowed:
                continue
            for marker in hc.get("markers") or []:
                if marker in text:
                    failures.append(
                        f"{hid}: Y3 {wf} mentions {marker!r}, but it is not a declared caller"
                    )

    # Y4: the online hook never runs heavy work.
    ci_text = _text(root / CI_SH)
    for hid, hc in ids.items():
        for marker in hc.get("markers") or []:
            if marker in ci_text:
                failures.append(f"{hid}: Y4 ci.sh mentions {marker!r}")

    # Y5: a declared caller is still closed.
    meta_path = root / METADATA
    try:
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        failures.append(f"Y5 cannot read {METADATA}: {exc}")
        meta = {}

    switches = (meta.get("workflow_triggers") or {}) if isinstance(meta, dict) else {}
    for hid, hc in ids.items():
        for caller in hc.get("allowed_callers") or []:
            wf = caller.get("entry")
            gate = caller.get("protected_by")
            condition = caller.get("condition")
            origin = caller.get("reached_from")
            if wf not in workflow_text:
                failures.append(f"{hid}: Y5 declared caller {wf!r} does not exist")
                continue
            if condition:
                host_wf = origin or wf
                host_text = workflow_text.get(host_wf, "")
                if condition not in host_text:
                    failures.append(
                        f"{hid}: Y5 {host_wf} no longer carries the {condition!r} condition"
                    )
            if origin:
                if origin not in workflow_text:
                    failures.append(f"{hid}: Y5 reached_from {origin!r} does not exist")
                elif f"if: needs.controller.outputs.{condition} == 'true'" not in workflow_text[origin]:
                    failures.append(
                        f"{hid}: Y5 {origin} no longer gates {wf!r} on {condition}"
                    )
            if gate and switches.get("on_board") is not False:
                failures.append(
                    f"{hid}: Y5 {gate} is reachable because workflow_triggers.on_board is "
                    f"{switches.get('on_board')!r}, not false"
                )

    failures.extend(_local_only(root, doc, ids))
    return failures


LOCAL_FIELDS = ("gate", "needs", "where", "local_entry", "why_local", "ci_behaviour", "exit")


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


def _commands_path(entry: str, root: pathlib.Path) -> str | None:
    """The first token of a command line that names an existing file, or None."""
    for token in entry.replace('"', " ").replace("'", " ").split():
        candidate = token.rstrip(",;")
        if "/" not in candidate and not candidate.endswith((".py", ".sh")):
            continue
        if (root / candidate).is_file():
            return candidate
    return None


def _local_only(root: pathlib.Path, doc: dict, ids: dict) -> list[str]:
    section = doc.get("local_only") or {}
    entries = section.get("checks")
    failures: list[str] = []
    if not isinstance(entries, list):
        failures.append(
            "Y7 `local_only` has no `checks` list. A section that declares nothing admits "
            "every gate that abstains in CI, which is the state this section exists to end."
        )
        return failures

    for item in entries:
        lid = item.get("id") or "<no id>"
        for field in LOCAL_FIELDS:
            if not str(item.get(field) or "").strip():
                failures.append(f"{lid}: Y7 missing `{field}`")
        if lid in ids:
            failures.append(
                f"{lid}: Y7 is declared both heavy and local-only. They are opposite "
                f"contracts -- ci.sh must never run a heavy check, and a local-only gate runs "
                f"there and abstains -- so one id cannot hold both."
            )
        if item.get("ci_behaviour") not in ("SKIP", "ABSENT"):
            failures.append(
                f"{lid}: Y7 ci_behaviour {item.get('ci_behaviour')!r} is not SKIP|ABSENT"
            )

        gate = str(item.get("gate") or "")
        if gate and not (root / gate).is_file():
            failures.append(f"{lid}: Y7 gate {gate!r} does not exist")

        needs = str(item.get("needs") or "")
        if needs:
            verdict = _ignored(root, needs)
            if verdict is None:
                failures.append(f"{lid}: Y8 git could not say whether {needs!r} is ignored")
            elif not verdict:
                failures.append(
                    f"{lid}: Y8 needs {needs!r}, which is tracked. An input CI can see is an "
                    f"input CI can check; declaring it local-only is an excuse for not doing "
                    f"that, and the excuse is worse than the silence it replaces."
                )
            if gate and (root / gate).is_file():
                text = (root / gate).read_text(encoding="utf-8", errors="replace")
                if needs not in text:
                    failures.append(
                        f"{lid}: Y9 {gate} never mentions {needs!r}. The declaration describes "
                        f"a gate whose input is somewhere else."
                    )

        entry = str(item.get("local_entry") or "")
        if entry and not _commands_path(entry, root):
            failures.append(
                f"{lid}: Y10 local_entry {entry!r} names no file that exists. A command nobody "
                f"can run is a note, not an entry point."
            )
    return failures


# --- selftest -------------------------------------------------------------

GOOD_CHECK = {
    "id": "demo-heavy",
    "kind": "simulator",
    "entry": "tools/run_demo.sh",
    "where": "workstation",
    "why_not_ci": "needs an emulator",
    "markers": ["tools/run_demo.sh"],
    "allowed_callers": [],
}


GOOD_LOCAL = {
    "id": "demo-local",
    "gate": ".github/project/gate_demo.py",
    "needs": "plan/note.md",
    "where": "workstation",
    "local_entry": "python3 .github/project/local.py",
    "why_local": "the note quotes a gitignored plan",
    "ci_behaviour": "SKIP",
    "exit": "when the note ships",
}


def _fixture(root: pathlib.Path, *, checks=None, workflows=None, ci_sh=None, meta=None, entry=True,
             boards=None, local=None, local_needs=True, ignored=True, gate_text=None,
             local_section=False):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    doc = {"schema": 1, "heavy_checks": checks if checks is not None else [dict(GOOD_CHECK)]}
    if not local_section:
        doc["local_only"] = {
            "_why": "fixture", "checks": local if local is not None else [dict(GOOD_LOCAL)]
        }

    # A local-only declaration is only true when its input is ignored, so the fixture has to
    # model the ignore rule -- otherwise Y8's "this is tracked" branch is the one under test
    # and the fixture proves the opposite of what it claims.
    (root / ".gitignore").write_text("/plan/\n" if ignored else "", encoding="utf-8")
    (root / "plan").mkdir(exist_ok=True)
    if local_needs:
        (root / "plan" / "note.md").write_text("| G0 | x |\n", encoding="utf-8")
    (root / ".github" / "project" / "local.py").write_text("print('ok')\n", encoding="utf-8")
    (root / ".github" / "project" / "gate_demo.py").write_text(
        gate_text if gate_text is not None else "LEDGER = 'plan/note.md'\n", encoding="utf-8")
    (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
    (project / "ci.sh").write_text(ci_sh if ci_sh is not None else "#!/usr/bin/env bash\necho ok\n", encoding="utf-8")

    wf_dir = root / WORKFLOWS
    wf_dir.mkdir(parents=True, exist_ok=True)
    for name, text in (workflows if workflows is not None else {"push.yml": "jobs:\n  a:\n    runs-on: x\n"}).items():
        (wf_dir / name).write_text(text, encoding="utf-8")

    board_dir = root / "boards"
    board_dir.mkdir(exist_ok=True)
    for stem in (boards if boards is not None else []):
        (board_dir / f"{stem}.json").write_text("{}", encoding="utf-8")

    (root / "tools").mkdir(exist_ok=True)
    if entry:
        (root / "tools" / "run_demo.sh").write_text("#!/bin/sh\n", encoding="utf-8")

    (root / METADATA).write_text(
        json.dumps(meta if meta is not None else {"workflow_triggers": {"on_board": False}}),
        encoding="utf-8",
    )
    subprocess.run(["git", "init", "-q"], cwd=root, check=True)
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="cipolicy-"))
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
    print("ci_policy_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "Y1 duplicate id fails",
            "duplicate heavy check id",
            lambda t: _fixture(t, checks=[dict(GOOD_CHECK), dict(GOOD_CHECK)]),
        ),
        (
            "Y1 missing why_not_ci fails",
            "Y1 missing `why_not_ci`",
            lambda t: _fixture(t, checks=[{k: v for k, v in GOOD_CHECK.items() if k != "why_not_ci"}]),
        ),
        (
            "Y1 empty markers fails",
            "Y1 has no markers",
            lambda t: _fixture(t, checks=[dict(GOOD_CHECK, markers=[])]),
        ),
        (
            "Y2 stale entry fails",
            "Y2 entry",
            lambda t: _fixture(t, entry=False),
        ),
        (
            "Y6 a fictional board name fails",
            "Y6 declares board",
            lambda t: _fixture(
                t,
                checks=[dict(GOOD_CHECK, boards=["real-board", "ghost-board"], board_source="boards")],
                boards=["real-board"],
            ),
        ),
        (
            "Y6 a real board name passes",
            "",
            lambda t: _fixture(
                t,
                checks=[dict(GOOD_CHECK, boards=["real-board"], board_source="boards")],
                boards=["real-board"],
            ),
        ),
        (
            "Y6 a missing board_source directory fails",
            "is not a directory",
            lambda t: _fixture(
                t,
                checks=[dict(GOOD_CHECK, boards=[], board_source="no-such-dir")],
            ),
        ),
        (
            "Y3 wired into a push job fails",
            "Y3",
            lambda t: _fixture(t, workflows={"push.yml": "jobs:\n  a:\n    run: bash tools/run_demo.sh\n"}),
        ),
        (
            "Y4 ci.sh running heavy work fails",
            "Y4 ci.sh mentions",
            lambda t: _fixture(t, ci_sh="#!/usr/bin/env bash\nbash tools/run_demo.sh\n"),
        ),
        (
            "Y5 caller no longer carries its condition fails",
            "Y5",
            lambda t: _fixture(
                t,
                checks=[
                    dict(
                        GOOD_CHECK,
                        allowed_callers=[
                            {
                                "entry": ".github/workflows/board.yml",
                                "reached_from": ".github/workflows/orchestrator.yml",
                                "protected_by": "on-board",
                                "condition": "trigger_on_board",
                            }
                        ],
                    )
                ],
                workflows={
                    "board.yml": "jobs:\n  a:\n    run: bash tools/run_demo.sh\n",
                    "orchestrator.yml": "jobs:\n  b:\n    uses: ./.github/workflows/board.yml\n",
                },
            ),
        ),
        (
            "Y5 opened switch fails",
            "Y5 on-board is reachable",
            lambda t: _fixture(
                t,
                checks=[
                    dict(
                        GOOD_CHECK,
                        allowed_callers=[
                            {
                                "entry": ".github/workflows/board.yml",
                                "reached_from": ".github/workflows/orchestrator.yml",
                                "protected_by": "on-board",
                                "condition": "trigger_on_board",
                            }
                        ],
                    )
                ],
                workflows={
                    "board.yml": "jobs:\n  a:\n    if: needs.c.outputs.trigger_on_board == 'true'\n    run: x\n",
                    "orchestrator.yml": "jobs:\n  b:\n    if: needs.controller.outputs.trigger_on_board == 'true'\n    uses: ./.github/workflows/board.yml\n",
                },
                meta={"workflow_triggers": {"on_board": True}},
            ),
        ),
        (
            "empty heavy_checks fails",
            "heavy_checks is empty",
            lambda t: _fixture(t, checks=[]),
        ),
        (
            "Y7 a local-only entry missing a field fails",
            "Y7 missing `why_local`",
            lambda t: _fixture(t, local=[{k: v for k, v in GOOD_LOCAL.items() if k != "why_local"}]),
        ),
        (
            "Y7 the same id declared heavy and local-only fails",
            "declared both heavy and local-only",
            lambda t: _fixture(
                t,
                checks=[dict(GOOD_CHECK, id="demo-local")],
                local=[dict(GOOD_LOCAL)],
            ),
        ),
        (
            "Y7 an unknown ci_behaviour fails",
            "is not SKIP|ABSENT",
            lambda t: _fixture(t, local=[dict(GOOD_LOCAL, ci_behaviour="maybe")]),
        ),
        (
            "Y7 a gate file that is not there fails",
            "does not exist",
            lambda t: _fixture(t, local=[dict(GOOD_LOCAL, gate=".github/project/gone.py")]),
        ),
        (
            "Y8 a needs path that is tracked fails",
            "which is tracked",
            lambda t: _fixture(t, ignored=False),
        ),
        (
            "Y9 a gate that never reads its needs path fails",
            "never mentions",
            lambda t: _fixture(t, gate_text="LEDGER = 'somewhere/else.md'\n"),
        ),
        (
            "Y10 a local entry naming no existing file fails",
            "names no file that exists",
            lambda t: _fixture(t, local=[dict(GOOD_LOCAL, local_entry="run it on your workstation")]),
        ),
        (
            "Y7 a section without a checks list fails",
            "has no `checks` list",
            lambda t: _fixture(t, local_section=True),
        ),
        (
            "a complete local-only declaration passes",
            "",
            lambda t: _fixture(t),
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
        print(f"[ci-policy] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    checks = doc.get("heavy_checks") or []
    wired = sum(len(hc.get("allowed_callers") or []) for hc in checks)
    boards = sum(len(hc.get("boards") or []) for hc in checks)
    print(f"[ci-policy] ok {len(checks)} heavy check(s), {wired} declared caller(s), {boards} board(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
