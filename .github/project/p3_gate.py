#!/usr/bin/env python3
"""xpert gate inventory (P3) — the closure artifact.

An inventory that cannot fail is a note. This file makes three things true:

  * **no third state** — an entry is `covered` (a file exists and ci.sh runs it) or
    `deferred` (it carries `why` + `trigger`). Anything else is a decision nobody made.
  * **the plan cannot shrink** — every id in `plan_targets` keeps an owner in
    `plan_coverage`, so deleting an entry is not how a requirement disappears.
  * **Q5** — every `*_gate.py` in this directory is named by a covered entry, so a
    gate that is written and never wired is red instead of forgotten.
  * **Q7** — a `closure` block may declare this inventory frozen, and then every number
    it states is recomputed here. Freezing is a claim like any other: "19 covered, 0
    deferred" is a fact about this file today, and the day it stops being true the
    document that said it should be red rather than quietly historical. The document
    the block is summarising (`workspace/qa/CLOSURE.md`) lives where CI cannot see it,
    so the numbers that can only come from it are reported as unchecked, with the count.

`--selftest` builds one inventory per rule that must go red. A rule whose failure has
never been observed is a rule nobody should trust (contract 3.3).

清单闭包门禁：无第三态、计划不缩水、目录里没有未登记的门禁。
"""

from __future__ import annotations

import json
import pathlib
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
INVENTORY = "p3-gates.json"
STATES = ("covered", "deferred")


def _load(root: pathlib.Path):
    path = root / PROJECT / INVENTORY
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / INVENTORY} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{PROJECT / INVENTORY} does not parse: {exc}"
    except OSError as exc:
        return None, f"{PROJECT / INVENTORY} cannot be read: {exc}"


def _run_problem(by, project_dir: pathlib.Path, ci_text: str):
    """Return why `by` does not name something ci.sh runs, or None."""
    name, _, inline = by.partition(":")
    if not (project_dir / name).is_file():
        return f"covered names {name!r}, which does not exist here"
    if name.endswith("_gate.py"):
        if "*_gate.py" not in ci_text:
            return f"{name!r} is a gate file, but ci.sh does not glob '*_gate.py'"
        return None
    if name == "ci.sh":
        if not inline:
            return "an inline check must be written 'ci.sh:<check-name>', not bare 'ci.sh'"
        if inline not in ci_text:
            return f"ci.sh has no check named {inline!r}"
        return None
    return f"{name!r} is neither a *_gate.py nor an inline ci.sh check"


LEDGER = pathlib.Path("workspace") / "qa" / "gaps.md"

# A fact either is derivable from the inventory, or needs the ledger (`workspace/`, which a
# clean clone does not have). The second group is reported as unchecked rather than guessed.
INVENTORY_FACTS = (
    "entries",
    "covered",
    "deferred",
    "anchors",
    "gate_files",
    "plan_targets",
    "plan_owned",
)
LEDGER_FACTS = ("ledger_rows", "ledger_done", "ledger_partial", "ledger_open")


def _ledger_facts(root: pathlib.Path) -> dict[str, int] | None:
    path = root / LEDGER
    if not path.is_file():
        return None
    rows = 0
    status: dict[str, int] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) != 6 or cells[0] in ("id",) or set(cells[0]) <= set("-: "):
            continue
        rows += 1
        status[cells[5]] = status.get(cells[5], 0) + 1
    return {
        "ledger_rows": rows,
        "ledger_done": status.get("已完成", 0),
        "ledger_partial": status.get("部分完成", 0),
        # "open" is every row that is not closed: partial work, work not started, and
        # registered debt. One number, because the closure question is "is anything left".
        "ledger_open": rows - status.get("已完成", 0),
    }


def _closure(root: pathlib.Path, doc: dict, entries: list[dict], anchors: int,
             project_dir: pathlib.Path) -> tuple[list[str], int]:
    """Q7: the numbers a frozen inventory states must still be the numbers it has."""
    block = doc.get("closure")
    if not block:
        return [], 0

    failures: list[str] = []
    covered = sum(1 for e in entries if e.get("status") == "covered")
    derived = {
        "entries": len(entries),
        "covered": covered,
        "deferred": len(entries) - covered,
        "anchors": anchors,
        "gate_files": len(list(project_dir.glob("*_gate.py"))),
        "plan_targets": len(doc.get("plan_targets") or []),
        "plan_owned": len([k for k in (doc.get("plan_coverage") or {}) if not k.startswith("_")]),
    }

    if not block.get("version"):
        failures.append("Q7 closure without a `version`: a freeze nobody can name is a note")
    criteria = block.get("criteria") or []
    if not criteria:
        failures.append("Q7 closure with no criteria: freezing without saying what was frozen")

    ledger = _ledger_facts(root)
    unchecked = 0
    for criterion in criteria:
        cid = str(criterion.get("id") or "?")
        fact = str(criterion.get("fact") or "")
        if not criterion.get("text"):
            failures.append(f"Q7 {cid}: no text, so the reader cannot tell what was declared")
        if fact in INVENTORY_FACTS:
            want = criterion.get("equals")
            if not isinstance(want, int):
                failures.append(f"Q7 {cid}: `equals` must be an integer, got {want!r}")
            elif derived[fact] != want:
                failures.append(
                    f"Q7 {cid}: closure states {fact}={want}, this inventory has "
                    f"{derived[fact]}; the frozen document is now describing a different file"
                )
        elif fact in LEDGER_FACTS:
            if ledger is None:
                unchecked += 1
                continue
            want = criterion.get("equals")
            if not isinstance(want, int):
                failures.append(f"Q7 {cid}: `equals` must be an integer, got {want!r}")
            elif ledger[fact] != want:
                failures.append(
                    f"Q7 {cid}: closure states {fact}={want}, {LEDGER} has {ledger[fact]}; the "
                    f"ledger moved without the freeze being revisited"
                )
        else:
            failures.append(
                f"Q7 {cid}: fact {fact!r} is not one this gate can compute, so the number is "
                f"asserted rather than checked (known: {', '.join(INVENTORY_FACTS + LEDGER_FACTS)})"
            )
    return failures, unchecked


def check(root: pathlib.Path, notes: dict | None = None) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    project_dir = root / PROJECT
    ci_path = project_dir / "ci.sh"
    ci_text = ci_path.read_text(encoding="utf-8") if ci_path.is_file() else ""

    entries = doc.get("entries") or []
    targets = doc.get("plan_targets") or []
    coverage = {k: v for k, v in (doc.get("plan_coverage") or {}).items() if not k.startswith("_")}

    failures: list[str] = []
    if not entries:
        failures.append("entries is empty: an inventory that lists nothing proves nothing")
    if not targets:
        failures.append("plan_targets is empty: deleting the plan must not shrink the plan")

    seen: dict[str, dict] = {}
    for entry in entries:
        eid = entry.get("id")
        if not eid:
            failures.append(f"entry without id: {entry!r}")
            continue
        if eid in seen:
            failures.append(f"duplicate id: {eid}")
        seen[eid] = entry

        state = entry.get("status")
        if state not in STATES:
            failures.append(f"{eid}: status {state!r} is a third state (covered|deferred only)")
        elif state == "deferred":
            for field in ("why", "trigger"):
                if not entry.get(field):
                    failures.append(f"{eid}: deferred without `{field}`")
        else:
            by = entry.get("by")
            if not by:
                failures.append(f"{eid}: covered without `by` (which check runs it?)")
            else:
                problem = _run_problem(by, project_dir, ci_text)
                if problem:
                    failures.append(f"{eid}: {problem}")

    missing = sorted(set(targets) - set(coverage), key=lambda s: (len(s), s))
    extra = sorted(set(coverage) - set(targets), key=lambda s: (len(s), s))
    if missing:
        failures.append(f"plan items with no owner: {', '.join(missing)}")
    if extra:
        failures.append(f"coverage names items outside plan_targets: {', '.join(extra)}")

    for item, owner in sorted(coverage.items()):
        name = owner.get("owner")
        if name == "template":
            if not owner.get("by"):
                failures.append(f"{item}: owned by `template` without naming the job that covers it")
        elif name not in seen:
            failures.append(f"{item}: owner {name!r} is not an entry in this inventory")

    # Q6: every entry carries an evidence anchor, and no anchor is orphaned. A gate
    # whose reason is not recorded is a gate nobody can retire when the reason expires.
    anchors = {k: v for k, v in (doc.get("evidence_anchors") or {}).items() if not k.startswith("_")}
    if not anchors:
        failures.append("Q6 evidence_anchors is empty: a gate set with no recorded reasons")
    for eid in seen:
        if eid not in anchors:
            failures.append(f"Q6 {eid}: no evidence anchor (why does this gate exist?)")
    for aid in sorted(set(anchors) - set(seen)):
        failures.append(f"Q6 anchor {aid!r} names no entry in this inventory")
    for aid, text in sorted(anchors.items()):
        if aid in seen and not str(text).strip():
            failures.append(f"Q6 {aid}: anchor is empty")

    # Q7: a closure declaration is a claim about this file, and claims are recomputed.
    closure_failures, unchecked = _closure(root, doc, entries, len(anchors), project_dir)
    failures.extend(closure_failures)
    if notes is not None:
        notes["closure_unchecked"] = unchecked
        notes["frozen"] = bool(doc.get("closure"))

    # Q5: a gate file that no covered entry names is a gate that never runs.
    wired = {str(entry.get("by", "")).partition(":")[0] for entry in entries if entry.get("status") == "covered"}
    for gate in sorted(project_dir.glob("*_gate.py")):
        if gate.name not in wired:
            failures.append(f"Q5: {gate.name} exists but no covered entry names it")

    return failures


# --- selftest -------------------------------------------------------------

BASE_ENTRY = {"id": "demo", "from": "project", "status": "deferred", "why": "w", "trigger": "t"}


def _fixture(tmp: pathlib.Path, *, entries=None, targets=None, coverage=None, gates=(), ci_glob=True,
             anchors="default", closure=None, ledger=None):
    project = tmp / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    for name in gates:
        (project / name).write_text("#!/usr/bin/env python3\nimport sys\nsys.exit(0)\n", encoding="utf-8")
    glob_line = "gates=(.github/project/*_gate.py)\n" if ci_glob else "gates=()\n"
    (project / "ci.sh").write_text(
        "#!/usr/bin/env bash\n" + glob_line + "--- compliance (release-level)\n--- skills contract\n",
        encoding="utf-8",
    )
    doc = {
        "schema": 1,
        "plan_targets": targets if targets is not None else ["G0"],
        "plan_coverage": coverage if coverage is not None else {"G0": {"owner": "template", "by": "job.yml"}},
        "entries": entries if entries is not None else [dict(BASE_ENTRY)],
        "evidence_anchors": {"demo": "fixture reason"} if anchors == "default" else anchors,
    }
    if closure is not None:
        doc["closure"] = closure
    if ledger is not None:
        path = tmp / LEDGER
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(ledger, encoding="utf-8")
    (project / INVENTORY).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
    return tmp


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="p3-"))
    try:
        builder(tmp)
        failures = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    verdict = "ok" if hit else "MISSED"
    print(f"  [{verdict}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def selftest() -> int:
    print("p3_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "third state fails",
            "is a third state",
            lambda t: _fixture(t, entries=[dict(BASE_ENTRY, status="in-progress")]),
        ),
        (
            "deferred without trigger fails",
            "deferred without `trigger`",
            lambda t: _fixture(t, entries=[{k: v for k, v in BASE_ENTRY.items() if k != "trigger"}]),
        ),
        (
            "covered naming a missing file fails",
            "does not exist here",
            lambda t: _fixture(t, entries=[{"id": "demo", "status": "covered", "by": "nope_gate.py:R1"}]),
        ),
        (
            "covered naming an unwired gate fails",
            "does not glob",
            lambda t: _fixture(
                t,
                entries=[{"id": "demo", "status": "covered", "by": "real_gate.py:R1"}],
                gates=["real_gate.py"],
                ci_glob=False,
            ),
        ),
        (
            "covered naming a missing inline check fails",
            "has no check named",
            lambda t: _fixture(t, entries=[{"id": "demo", "status": "covered", "by": "ci.sh:ghost"}]),
        ),
        (
            "plan shrink fails",
            "plan items with no owner",
            lambda t: _fixture(t, targets=["G0", "G1"], coverage={"G0": {"owner": "template", "by": "job.yml"}}),
        ),
        (
            "coverage outside the plan fails",
            "outside plan_targets",
            lambda t: _fixture(
                t,
                targets=["G0"],
                coverage={
                    "G0": {"owner": "template", "by": "job.yml"},
                    "G99": {"owner": "template", "by": "job.yml"},
                },
            ),
        ),
        (
            "Q5 orphan gate fails",
            "Q5",
            lambda t: _fixture(t, gates=["stray_gate.py"]),
        ),
        (
            "Q7 a frozen count that no longer holds fails",
            "the frozen document is now describing a different file",
            lambda t: _fixture(
                t,
                closure={"version": "1.0", "criteria": [{"id": "K1", "text": "x", "fact": "entries", "equals": 3}]},
            ),
        ),
        (
            "Q7 a frozen count that still holds passes",
            "",
            lambda t: _fixture(
                t,
                closure={"version": "1.0", "criteria": [{"id": "K1", "text": "x", "fact": "entries", "equals": 1}]},
            ),
        ),
        (
            "Q7 a fact this gate cannot compute fails rather than passing",
            "is not one this gate can compute",
            lambda t: _fixture(
                t,
                closure={"version": "1.0", "criteria": [{"id": "K1", "text": "x", "fact": "vibes", "equals": 1}]},
            ),
        ),
        (
            "Q7 a closure with no version fails",
            "without a `version`",
            lambda t: _fixture(
                t,
                closure={"criteria": [{"id": "K1", "text": "x", "fact": "entries", "equals": 1}]},
            ),
        ),
        (
            "Q7 a closure with no criteria fails",
            "no criteria",
            lambda t: _fixture(t, closure={"version": "1.0", "criteria": []}),
        ),
        (
            "Q7 a ledger fact is unchecked when the ledger is absent",
            "",
            lambda t: _fixture(
                t,
                closure={"version": "1.0",
                         "criteria": [{"id": "K1", "text": "x", "fact": "ledger_rows", "equals": 42}]},
            ),
        ),
        (
            "Q7 a ledger fact that disagrees with the ledger fails",
            "the ledger moved",
            lambda t: _fixture(
                t,
                closure={"version": "1.0",
                         "criteria": [{"id": "K1", "text": "x", "fact": "ledger_rows", "equals": 1}]},
                ledger="| id | a | b | c | d | 状态 |\n|---|---|---|---|---|---|\n"
                       "| G1 | x | y | z | w | 已完成 |\n| G2 | x | y | z | w | 部分完成 |\n",
            ),
        ),
        (
            "Q6 entry without an anchor fails",
            "no evidence anchor",
            lambda t: _fixture(t, anchors={}),
        ),
        (
            "Q6 orphan anchor fails",
            "names no entry",
            lambda t: _fixture(t, anchors={"demo": "reason", "ghost": "reason"}),
        ),
        (
            "duplicate id fails",
            "duplicate id",
            lambda t: _fixture(t, entries=[dict(BASE_ENTRY), dict(BASE_ENTRY)]),
        ),
        (
            "owner pointing at a missing entry fails",
            "is not an entry",
            lambda t: _fixture(t, coverage={"G0": {"owner": "ghost", "by": "x"}}),
        ),
        (
            "template owner without a job fails",
            "without naming the job",
            lambda t: _fixture(t, coverage={"G0": {"owner": "template"}}),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    total = len(cases)
    print(f"  {passed}/{total} fixtures behaved")
    return 0 if passed == total else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    notes: dict = {}
    failures = check(root, notes)
    if failures:
        print(f"[p3] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    entries = doc.get("entries") or []
    covered = sum(1 for e in entries if e.get("status") == "covered")
    gates = len(list((root / PROJECT).glob("*_gate.py")))
    anchors = len([k for k in (doc.get("evidence_anchors") or {}) if not k.startswith("_")])
    print(
        f"[p3] ok {len(entries)} entries ({covered} covered), "
        f"{len(doc.get('plan_targets') or [])} plan targets, {gates} gate file(s), "
        f"{anchors} anchor(s)"
    )
    # The freeze is printed on every run, and so is what it could not check. A frozen
    # inventory that reports nothing is indistinguishable from one whose closure block was
    # deleted, which is the shape this whole directory keeps finding.
    block = doc.get("closure") or {}
    if not block:
        print("[p3] not frozen: no `closure` block, so nothing here says the set is finished")
        return 0
    unchecked = notes.get("closure_unchecked", 0)
    print(
        f"[p3] frozen at v{block.get('version')} ({block.get('declared_on')}): "
        f"{len([c for c in block.get('criteria') or [] if c.get('fact') in INVENTORY_FACTS])} "
        f"criterion(a) recomputed from this file"
        + (
            f"; {unchecked} NOT checked here because they need {LEDGER}"
            if unchecked
            else ""
        )
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
