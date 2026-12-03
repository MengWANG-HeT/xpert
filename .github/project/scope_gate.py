#!/usr/bin/env python3
"""xpert scope gate — a route that exists must be declared, and a route that is off
must say why and when it would come on.

`scope.json` declares every switch that gates a wired route, and every route that is
wired into the orchestrator. The gate binds that file to the tree:

  S1  a declared switch exists in metadata.json and has the declared value
  S2  a declared route is really wired: its workflow exists, the caller exists, and
      the calling job carries the declared condition
  S3  every declaration carries a `why` and an `exit` — "it is off" without a reason
      and a removal condition is an accident waiting for someone to flip it
  S4  the reverse direction: every `uses: ./.github/workflows/X.yml` in the
      orchestrator is declared, so a new route cannot appear undescribed
  S5  a route that only an emoji intent can start declares that starvation: `starved`
      with a `why` and an `exit`. The docs build is the case that produced this rule --
      it ran only on a `:book:` push, so a docs-breaking commit landed green and the
      breakage survived a week (I30). A trigger that cannot fire on its own is a fact
      worth stating in data, because the next person to read the route should not have
      to rediscover it

S4 is the one that keeps this from becoming a list nobody updates.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "scope.json"
METADATA = "metadata.json"
WORKFLOWS = ".github/workflows"
USES = re.compile(r"uses:\s*\./(\.github/workflows/[A-Za-z0-9_.-]+\.ya?ml)")


def _load(path: pathlib.Path, label: str):
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{label} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{label} does not parse: {exc}"
    except OSError as exc:
        return None, f"{label} cannot be read: {exc}"


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root / PROJECT / DATA, f"{PROJECT / DATA}")
    if err:
        return [err]
    meta, err = _load(root / METADATA, METADATA)
    if err:
        return [err]

    switches = doc.get("switches") or []
    routes = doc.get("wired_routes") or []
    failures: list[str] = []
    if not switches:
        failures.append("S3 no switch is declared: a scope file that declares nothing admits everything")
    if not routes:
        failures.append("S3 no wired route is declared")

    triggers = (meta.get("workflow_triggers") or {}) if isinstance(meta, dict) else {}

    # S1 + S3 for switches.
    for sw in switches:
        name = sw.get("switch")
        if not name:
            failures.append("S3 a switch entry has no `switch` name")
            continue
        for field in ("where", "why", "exit"):
            if not sw.get(field):
                failures.append(f"S3 switch {name}: missing `{field}`")
        if name not in triggers:
            failures.append(f"S1 switch {name}: not present in {METADATA}:workflow_triggers")
            continue
        if triggers[name] is not sw.get("value"):
            failures.append(
                f"S1 switch {name}: {METADATA} says {triggers[name]!r}, scope.json says {sw.get('value')!r}"
            )

    # S2 + S3 for routes, and S4 in the other direction.
    declared = {r.get("workflow") for r in routes if r.get("workflow")}
    caller_text = ""
    caller = None
    for route in routes:
        name = route.get("name") or route.get("workflow") or "<unnamed>"
        for field in ("workflow", "called_from", "job", "why", "exit"):
            if not route.get(field):
                failures.append(f"S3 route {name}: missing `{field}`")
        # An always-on route has no switch; it must say so with `always_on: true`
        # rather than by omitting the field, which is indistinguishable from an oversight.
        if not route.get("gated_by") and route.get("always_on") is not True:
            failures.append(f"S3 route {name}: no `gated_by`, and it is not marked `always_on`")

        wf = route.get("workflow")
        if wf and not (root / wf).is_file():
            failures.append(f"S2 route {name}: {wf} does not exist")
        origin = route.get("called_from")
        if origin:
            if not (root / origin).is_file():
                failures.append(f"S2 route {name}: caller {origin} does not exist")
            else:
                caller = origin
                caller_text = (root / origin).read_text(encoding="utf-8")

        if wf and caller_text and f"uses: ./{wf}" not in caller_text:
            failures.append(f"S2 route {name}: {caller} never calls ./{wf}")

        condition = route.get("condition")
        if condition and caller_text and condition not in caller_text:
            failures.append(f"S2 route {name}: {caller} no longer carries {condition!r}")

        gate = route.get("gated_by")
        if gate and gate not in {s.get("switch") for s in switches}:
            failures.append(f"S2 route {name}: gated_by {gate!r} is not a declared switch")

        # S5: a route nothing but an emoji intent can start must say so, and say what would
        # unstarve it. Silence here is how a weekly-blind build looks like a covered route.
        starved = route.get("starved")
        if starved is not None:
            if not isinstance(starved, list) or not starved:
                failures.append(
                    f"S5 route {name}: `starved` must name the paths whose change does not "
                    f"wake this route"
                )
            else:
                for rel in starved:
                    if not (root / str(rel)).exists():
                        failures.append(
                            f"S5 route {name}: starved path {rel!r} does not exist, so the "
                            f"declaration describes nothing"
                        )
            for field in ("starved_why", "starved_exit"):
                if not str(route.get(field) or "").strip():
                    failures.append(
                        f"S5 route {name}: declares starvation but no `{field}`; a blind spot "
                        f"without a reason and an exit is an accident waiting to be trusted"
                    )

    if caller_text:
        for target in sorted(set(USES.findall(caller_text))):
            if target not in declared:
                failures.append(
                    f"S4 {caller} calls {target}, which scope.json does not declare"
                )

    return failures


# --- selftest -------------------------------------------------------------

SWITCH = {
    "switch": "on_board",
    "value": False,
    "where": "metadata.json:workflow_triggers.on_board",
    "why": "hardware in the loop",
    "exit": "when a board runner exists",
}
ROUTE = {
    "name": "board",
    "workflow": ".github/workflows/board.yml",
    "called_from": ".github/workflows/orchestrator.yml",
    "job": "board",
    "gated_by": "on_board",
    "condition": "trigger_on_board",
    "why": "wired but off",
    "exit": "delete both together",
}
ORCH = "jobs:\n  board:\n    if: needs.c.outputs.trigger_on_board == 'true'\n    uses: ./.github/workflows/board.yml\n"


def _fixture(root: pathlib.Path, *, switches=None, routes=None, orchestrator=ORCH, meta=None, board=True):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    doc = {
        "schema": 1,
        "switches": switches if switches is not None else [dict(SWITCH)],
        "wired_routes": routes if routes is not None else [dict(ROUTE)],
    }
    (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")

    wf = root / WORKFLOWS
    wf.mkdir(parents=True, exist_ok=True)
    if board:
        (wf / "board.yml").write_text("on: workflow_call\n", encoding="utf-8")
    if orchestrator is not None:
        (wf / "orchestrator.yml").write_text(orchestrator, encoding="utf-8")

    (root / METADATA).write_text(
        json.dumps(meta if meta is not None else {"workflow_triggers": {"on_board": False}}),
        encoding="utf-8",
    )
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="scope-"))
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
    print("scope_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "S1 switch value disagrees with metadata fails",
            "scope.json says",
            lambda t: _fixture(t, meta={"workflow_triggers": {"on_board": True}}),
        ),
        (
            "S1 switch absent from metadata fails",
            "not present in",
            lambda t: _fixture(t, meta={"workflow_triggers": {"build": True}}),
        ),
        (
            "S3 switch without exit fails",
            "missing `exit`",
            lambda t: _fixture(t, switches=[{k: v for k, v in SWITCH.items() if k != "exit"}]),
        ),
        (
            "S5 a starved route without a why fails",
            "declares starvation but no `starved_why`",
            lambda t: _fixture(t, routes=[{**ROUTE, "starved": ["docs/"], "starved_exit": "x"}]),
        ),
        (
            "S5 a starved route naming a path that does not exist fails",
            "describes nothing",
            lambda t: _fixture(
                t,
                routes=[{**ROUTE, "starved": ["nope/"], "starved_why": "w", "starved_exit": "x"}],
            ),
        ),
        (
            "S5 an empty starved list fails",
            "must name the paths",
            lambda t: _fixture(
                t, routes=[{**ROUTE, "starved": [], "starved_why": "w", "starved_exit": "x"}]
            ),
        ),
        (
            "S3 route without why fails",
            "missing `why`",
            lambda t: _fixture(t, routes=[{k: v for k, v in ROUTE.items() if k != "why"}]),
        ),
        (
            "S2 missing workflow file fails",
            "does not exist",
            lambda t: _fixture(t, board=False),
        ),
        (
            "S2 caller no longer calls the workflow fails",
            "never calls",
            lambda t: _fixture(t, orchestrator="jobs:\n  a:\n    runs-on: x\n"),
        ),
        (
            "S2 caller lost its condition fails",
            "no longer carries",
            lambda t: _fixture(t, orchestrator="jobs:\n  b:\n    uses: ./.github/workflows/board.yml\n"),
        ),
        (
            "S4 undeclared route in the orchestrator fails",
            "does not declare",
            lambda t: _fixture(
                t,
                orchestrator=ORCH + "  other:\n    uses: ./.github/workflows/ghost.yml\n",
            ),
        ),
        (
            "empty declarations fail",
            "declares nothing",
            lambda t: _fixture(t, switches=[], routes=[]),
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
        print(f"[scope] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root / PROJECT / DATA, DATA)
    print(
        f"[scope] ok {len(doc.get('switches') or [])} switch(es), "
        f"{len(doc.get('wired_routes') or [])} wired route(s)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
