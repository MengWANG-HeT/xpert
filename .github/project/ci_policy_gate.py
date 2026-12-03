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

Y3 is the one that must be demonstrated on a real workflow, not only on a fixture:
wiring `qemu-kat` into an ordinary job is exactly the shape this project has to
refuse (contract 3.2, Q8).
"""

from __future__ import annotations

import json
import pathlib
import shutil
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


def _fixture(root: pathlib.Path, *, checks=None, workflows=None, ci_sh=None, meta=None, entry=True,
             boards=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    doc = {"schema": 1, "heavy_checks": checks if checks is not None else [dict(GOOD_CHECK)]}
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
