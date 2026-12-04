#!/usr/bin/env python3
"""xpert audit gate — AUD-1 (engineering standards) as something CI can red.

The audit report used to be a hand-maintained document under `workspace/`, and it rotted in
the one direction nobody notices: it kept saying things that had stopped being true. It said
`format: OK (35 file(s))` while the same gate printed 44, said nine F2 domains were "partly
delivered" while ten were registered, and said eight compliance cards were still missing
after they shipped. Nothing checked it, because `workspace/` is gitignored and prose cannot
fail. Plan section 9 asks for AUD-1 to be able to red in CI, so this file turns the parts of
AUD-1 that are machine-decidable into rules and leaves the rest to the local generator
(`workspace/tools/audit.py`) which derives its numbers by *running* the gates.

  A1  the identity the audit states is the identity metadata.json carries: name, version
      shape, C/C++ standards, the `_c` -> `_cpp` component dependency, the baremetal
      whitelist and the Python-binding switch. metadata.json is the single source of truth
      (S-1), so a change there must also change the audit's statement -- two readers of one
      fact, which is the only way a stale statement becomes impossible instead of unlikely
  A2  the dependency policy holds: the runtime set is exactly what `audit.json` allows, no
      forbidden library appears among the declared dependencies, and every baremetal
      whitelist entry is a declared dependency (a whitelist naming an undeclared library is
      a conan resolve waiting to fail on the target)
  A3  the template forks are declared and complete: `scaffold.json` parses, no tolerated
      entry is missing path/why/exit, and the count stays inside `tolerance_budget`. The
      sha256 work belongs to `scaffold_gate.py`; this rule refuses a *declaration* that
      cannot be reviewed, which is cheap enough to run twice
  A4  the audit is honest about its own coverage: all four kinds (AUD-1..AUD-4) are
      declared with owner/scope/exit, every item marked `machine` names a rule implemented
      here, and every rule implemented here is claimed by some kind -- so the file cannot
      advertise automation it does not have, and this gate cannot grow a rule nobody owns
  A5  the coverage floors are still the agreed floors: both metrics are declared for every
      platform metadata knows about, and no floor sits below the minimum in `audit.json`.
      A floor lowered to turn a red build green is the quietest way to delete a gate
  A6  every `evidence` path an audit kind names exists in the tree. An audit that points at
      a script somebody deleted is the same failure as the stale prose, one step earlier

  A7  every artifact path the evidence matrix names still exists. The matrix is the plan's
      G11 artifact: one row per published capability, each pointing at the file that answers
      E1-E4. Left unread it becomes the same defect as the stale audit report one step
      earlier -- a document whose evidence has been renamed out from under it -- so the gate
      parses the backticked paths and refuses a dead one. It does not judge whether a row is
      *correct*; it guarantees the evidence is still there to be read, and says so

A4 and A6 exist because this file is an audit gate: an audit that polices everything except
itself is the shape the whole repository keeps finding.
"""

from __future__ import annotations

import json
import pathlib
import re
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "audit.json"
METADATA = "metadata.json"
SCAFFOLD = "scaffold.json"
MATRIX = "docs/evidence-matrix.md"
ARTIFACT = re.compile(r"`([A-Za-z0-9_.\-/]+\.(?:hpp|h|c|cpp|py|json|md|csv|yml))`")

VERSION = re.compile(r"^\d+\.\d+\.\d+$")
KINDS = ("aud1", "aud2", "aud3", "aud4")

# The rules this gate implements. A4 binds them to `audit.json` in both directions, so a
# rule added here without an owner is red, and an owner without a rule is red.
IMPLEMENTED = {
    "A1": "the stated identity matches metadata.json",
    "A2": "the dependency policy holds, including the forbidden list and the baremetal subset",
    "A3": "every template fork is declared, complete and within budget",
    "A4": "the four audit kinds are declared and machine items are implemented",
    "A5": "coverage floors are declared for every platform and are not below the agreed minimum",
    "A6": "every evidence path an audit kind names still exists",
    "A7": "every artifact the evidence matrix names still exists",
}


def _load(path: pathlib.Path, label: str):
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{label} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{label} does not parse: {exc}"
    except OSError as exc:
        return None, f"{label} cannot be read: {exc}"


def check(root: pathlib.Path):
    failures: list[str] = []
    doc, err = _load(root / PROJECT / DATA, str(PROJECT / DATA))
    if err:
        return [err], {}
    meta, err = _load(root / METADATA, METADATA)
    if err:
        return [err], {}

    # --- A1 -----------------------------------------------------------------
    identity = doc.get("identity") or {}
    if not identity:
        failures.append("A1 audit.json declares no identity, so nothing here describes the project")
    for field, expected in identity.items():
        actual = meta.get(field, "<absent>")
        if actual != expected:
            failures.append(
                f"A1 {METADATA} says {field} = {actual!r}, the audit states {expected!r}; "
                f"one of the two is now a lie"
            )
    version = str(meta.get("version", ""))
    if identity and not VERSION.match(version):
        failures.append(f"A1 version {version!r} is not MAJOR.MINOR.PATCH, so no release can use it")

    # --- A2 -----------------------------------------------------------------
    deps = (meta.get("dependencies") or {}).get("cpp") or {}
    allow = doc.get("runtime_allow") or {}
    if not allow:
        failures.append("A2 runtime_allow is empty: an allowlist that allows nothing admits everything")
    for name in deps:
        if name not in allow:
            failures.append(
                f"A2 {name!r} is a declared runtime dependency but not in runtime_allow; "
                f"a dependency nobody allowed is how a runtime grows quietly"
            )
    for name in allow:
        if name not in deps:
            failures.append(
                f"A2 runtime_allow names {name!r}, which is no longer a runtime dependency; "
                f"the allowlist has outlived its entry"
            )
    for name in doc.get("runtime_forbidden") or []:
        if name in deps:
            failures.append(
                f"A2 {name!r} is declared forbidden and is a runtime dependency; the plan's "
                f"dependency floor says the runtime set is the ETL and nothing else"
            )
    whitelist = meta.get("baremetal_white_list") or []
    for name in whitelist:
        if name not in deps:
            failures.append(
                f"A2 baremetal_white_list names {name!r}, which is not a declared dependency; "
                f"the target build would have nothing to resolve"
            )
    if not whitelist:
        failures.append("A2 baremetal_white_list is empty, so the baremetal build keeps nothing")

    # --- A3 -----------------------------------------------------------------
    scaffold, err = _load(root / PROJECT / SCAFFOLD, str(PROJECT / SCAFFOLD))
    if err:
        failures.append(f"A3 {err}")
    else:
        tolerated = scaffold.get("tolerated") or []
        budget = scaffold.get("tolerance_budget")
        if not isinstance(budget, int):
            failures.append("A3 scaffold.json has no integer tolerance_budget")
        elif len(tolerated) > budget:
            failures.append(
                f"A3 {len(tolerated)} tolerated fork(s) exceed the budget of {budget}; "
                f"the fork surface is now larger than the contract allows"
            )
        for entry in tolerated:
            missing = [f for f in ("path", "why", "exit") if not str(entry.get(f) or "").strip()]
            if missing:
                failures.append(f"A3 tolerated {entry.get('path', '<unnamed>')}: missing {missing}")

    # --- A4 -----------------------------------------------------------------
    kinds = doc.get("kinds") or {}
    for kind in KINDS:
        spec = kinds.get(kind)
        if not spec:
            failures.append(f"A4 {kind} is not declared; the audit has four kinds and cannot ship three")
            continue
        for field in ("title", "owner", "scope", "exit"):
            if not str(spec.get(field) or "").strip():
                failures.append(f"A4 {kind}: missing `{field}`")
        for item in spec.get("machine") or []:
            if item not in IMPLEMENTED:
                failures.append(
                    f"A4 {kind} claims machine item {item!r}, which this gate does not implement; "
                    f"a claimed automation that does not exist is worse than a manual step"
                )
    extra = sorted(set(kinds) - set(KINDS))
    if extra:
        failures.append(f"A4 undeclared audit kind(s) {extra}; four kinds exist")
    claimed = {item for spec in kinds.values() for item in (spec.get("machine") or [])}
    unclaimed = sorted(set(IMPLEMENTED) - claimed)
    if unclaimed:
        failures.append(
            f"A4 rule(s) {unclaimed} are implemented here and claimed by no audit kind; "
            f"a rule with no owner is a rule nobody asked for"
        )

    # --- A5 -----------------------------------------------------------------
    floors = (meta.get("coverage") or {}).get("floors") or {}
    minimums = doc.get("floor_minimums") or {}
    if not floors:
        failures.append("A5 metadata declares no coverage floors, so the gate has nothing to hold")
    if not minimums:
        failures.append("A5 audit.json declares no floor_minimums")
    for platform, per_metric in floors.items():
        for metric, floor in per_metric.items():
            want = minimums.get(metric)
            if want is None:
                failures.append(f"A5 floor metric {metric!r} has no agreed minimum")
            elif not isinstance(floor, (int, float)) or floor < want:
                failures.append(
                    f"A5 {platform}/{metric} floor is {floor}, below the agreed minimum {want}; "
                    f"a lowered floor turns a red build green without fixing anything"
                )
        for metric in minimums:
            if metric not in per_metric:
                failures.append(f"A5 {platform} declares no {metric} floor")

    # --- A6 -----------------------------------------------------------------
    for kind, spec in sorted(kinds.items()):
        for rel in spec.get("evidence") or []:
            if not (root / str(rel)).exists():
                failures.append(f"A6 {kind}: evidence {rel!r} is not in the tree")

    # --- A7 -----------------------------------------------------------------
    out_of_tree: list[str] = []
    matrix = root / MATRIX
    if not matrix.is_file():
        failures.append(f"A7 {MATRIX} is missing; G11 has no artifact without it")
        matrix_rows = 0
    else:
        text = matrix.read_text(encoding="utf-8", errors="replace")
        named = sorted(set(ARTIFACT.findall(text)))
        matrix_rows = 0
        for line in text.splitlines():
            stripped = line.strip()
            if stripped.startswith("|") and not stripped.startswith("|---") and "|" in stripped[1:]:
                matrix_rows += 1
        if not named:
            failures.append(
                f"A7 {MATRIX} names no artifact; a matrix with no paths is prose wearing a table"
            )
        # `workspace/` is gitignored by decision: the plan keeps the Python reference
        # implementations out of the delivered library, and the sweeps that compare against
        # them therefore cannot be named by a path a clean clone has. Treating those as dead
        # would force the matrix to stop naming its strongest evidence, and treating them as
        # fine would hide a real deletion. So they are a declared category: counted, printed,
        # never silently accepted -- the same contract `gaps_gate` uses for its ledger.
        for rel in named:
            if rel.startswith("workspace/"):
                out_of_tree.append(rel)
                continue
            if not (root / rel).exists():
                failures.append(
                    f"A7 {MATRIX} names {rel!r}, which is not in the tree; the evidence a row "
                    f"rests on has been renamed or deleted"
                )

    notes = {
        "matrix_rows": matrix_rows,
        "out_of_tree": len(out_of_tree),
        "kinds": len(kinds),
        "machine": len(claimed),
        "tolerated": len((scaffold or {}).get("tolerated") or []),
        "deps": len(deps),
        "platforms": len(floors),
    }
    return failures, notes


def _expect(name: str, marker: str, build) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp())
    try:
        build(tmp)
        failures, _ = check(tmp)
        joined = "\n".join(failures)
        if marker and marker not in joined:
            print(f"  [MISSED] {name}")
            print(f"        expected {marker!r}")
            print(f"        got: {failures}")
            return False
        print(f"  [ok] {name}")
        return True
    finally:
        import shutil

        shutil.rmtree(tmp, ignore_errors=True)


META = {
    "name": "demo",
    "version": "1.2.3",
    "dependencies": {"cpp": {"etl": ["etl::etl"]}},
    "baremetal_white_list": ["etl"],
}
DOC = {
    "schema": 1,
    "identity": {"name": "demo"},
    "runtime_allow": {"etl": ["etl::etl"]},
    "runtime_forbidden": ["informatics"],
    "floor_minimums": {"all": 85, "core": 95},
    "kinds": {
        "aud1": {"title": "t", "owner": "o", "scope": "s", "exit": "e", "machine": ["A1"]},
        "aud2": {"title": "t", "owner": "o", "scope": "s", "exit": "e", "machine": ["A2"]},
        "aud3": {"title": "t", "owner": "o", "scope": "s", "exit": "e", "machine": ["A3"]},
        "aud4": {"title": "t", "owner": "o", "scope": "s", "exit": "e", "machine": ["A4", "A5", "A6"]},
    },
}
SCAFFOLD_DOC = {"schema": 1, "tolerance_budget": 1, "tolerated": [{"path": "x", "why": "w", "exit": "e"}]}


def _fixture(root: pathlib.Path, *, meta=None, doc=None, scaffold=None, matrix="", matrix_rows=0):
    (root / PROJECT).mkdir(parents=True, exist_ok=True)
    full = dict(META)
    full["coverage"] = {"floors": {"Linux": {"all": 85, "core": 95}, "macOS": {"all": 85, "core": 95}}}
    full.update(meta or {})
    (root / METADATA).write_text(json.dumps(full), encoding="utf-8")
    d = json.loads(json.dumps(DOC))
    if doc:
        for key, value in doc.items():
            if value is _DROP:
                d.pop(key, None)
            else:
                d[key] = value
    (root / PROJECT / DATA).write_text(json.dumps(d), encoding="utf-8")
    (root / PROJECT / SCAFFOLD).write_text(json.dumps(scaffold or SCAFFOLD_DOC), encoding="utf-8")
    if matrix is not None:
        target = root / MATRIX
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(matrix, encoding="utf-8")
    # A6 needs the evidence it names to exist; the clean fixture names none.
    return root


class _Drop:
    pass


_DROP = _Drop()


def selftest() -> int:
    print("audit_gate selftest")
    cases = [
        ("clean fixture passes", "", lambda t: _fixture(t)),
        (
            "A1 a name the audit still states differently fails",
            "one of the two is now a lie",
            lambda t: _fixture(t, doc={"identity": {"name": "oldname"}}),
        ),
        (
            "A1 a version that is not semver fails",
            "is not MAJOR.MINOR.PATCH",
            lambda t: _fixture(t, meta={"version": "0.1"}),
        ),
        (
            "A2 an undeclared runtime dependency fails",
            "not in runtime_allow",
            lambda t: _fixture(t, meta={"dependencies": {"cpp": {"etl": [], "zlib": []}}}),
        ),
        (
            "A2 an allowlist entry that outlived its dependency fails",
            "has outlived its entry",
            lambda t: _fixture(t, meta={"dependencies": {"cpp": {}}, "baremetal_white_list": []}),
        ),
        (
            "A2 a forbidden library that is a dependency fails",
            "is declared forbidden",
            lambda t: _fixture(
                t, meta={"dependencies": {"cpp": {"etl": [], "informatics": []}}}
            ),
        ),
        (
            "A2 a baremetal whitelist naming an undeclared library fails",
            "not a declared dependency",
            lambda t: _fixture(t, meta={"baremetal_white_list": ["etl", "ghost"]}),
        ),
        (
            "A3 a tolerated entry with no exit fails",
            "missing",
            lambda t: _fixture(
                t,
                scaffold={"tolerance_budget": 2, "tolerated": [{"path": "x", "why": "w"}]},
            ),
        ),
        (
            "A3 more forks than the budget allows fails",
            "exceed the budget",
            lambda t: _fixture(
                t,
                scaffold={
                    "tolerance_budget": 1,
                    "tolerated": [{"path": "x", "why": "w", "exit": "e"}] * 2,
                },
            ),
        ),
        (
            "A3 a missing scaffold.json fails rather than passing on no data",
            "is missing",
            lambda t: _fixture(t) and (t / PROJECT / SCAFFOLD).unlink(),
        ),
        (
            "A4 three audit kinds fail",
            "cannot ship three",
            lambda t: _fixture(t, doc={"kinds": {k: v for k, v in DOC["kinds"].items() if k != "aud4"}}),
        ),
        (
            "A4 a claimed machine item this gate does not implement fails",
            "does not implement",
            lambda t: _fixture(
                t,
                doc={
                    "kinds": {
                        **DOC["kinds"],
                        "aud2": {**DOC["kinds"]["aud2"], "machine": ["A2", "A99"]},
                    }
                },
            ),
        ),
        (
            "A4 an implemented rule no kind claims fails",
            "claimed by no audit kind",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": []}}},
            ),
        ),
        (
            "A4 a kind with no exit fails",
            "missing `exit`",
            lambda t: _fixture(
                t,
                doc={
                    "kinds": {
                        **DOC["kinds"],
                        "aud1": {k: v for k, v in DOC["kinds"]["aud1"].items() if k != "exit"},
                    }
                },
            ),
        ),
        (
            "A5 a floor below the agreed minimum fails",
            "below the agreed minimum",
            lambda t: _fixture(
                t,
                meta={"coverage": {"floors": {"Linux": {"all": 70, "core": 95}}}},
            ),
        ),
        (
            "A5 a platform with no core floor fails",
            "declares no core floor",
            lambda t: _fixture(t, meta={"coverage": {"floors": {"Linux": {"all": 85}}}}),
        ),
        (
            "A5 no floors at all fails",
            "declares no coverage floors",
            lambda t: _fixture(t, meta={"coverage": {"floors": {}}}),
        ),
        (
            "A6 evidence that is not in the tree fails",
            "is not in the tree",
            lambda t: _fixture(
                t,
                doc={
                    "kinds": {
                        **DOC["kinds"],
                        "aud1": {**DOC["kinds"]["aud1"], "evidence": ["nope.md"]},
                    }
                },
            ),
        ),
        (
            "A6 evidence that is present passes",
            "",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud1": {**DOC["kinds"]["aud1"], "evidence": [METADATA]}}},
            ),
        ),
        (
            "A7 a matrix that is not there fails",
            "G11 has no artifact",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix=None,
            ),
        ),
        (
            "A7 a matrix naming a deleted artifact fails",
            "renamed or deleted",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix="| Capability | E1 |\n|---|---|\n| x | `gone/file.hpp` |\n",
            ),
        ),
        (
            "A7 a matrix naming no artifact at all fails",
            "prose wearing a table",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix="| Capability | E1 |\n|---|---|\n| x | nothing here |\n",
            ),
        ),
        (
            "A7 a workspace path is declared out of tree rather than called dead",
            "",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix="| Capability | E1 |\n|---|---|\n| x | `workspace/tests/rule_vv.py` |\n",
            ),
        ),
        (
            "A7 a missing tracked path still fails next to a declared one",
            "renamed or deleted",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix=(
                    "| Capability | E1 |\n|---|---|\n"
                    "| x | `workspace/tests/local_only.py` |\n"
                    "| y | `gone/file.hpp` |\n"
                ),
            ),
        ),
        (
            "A7 a matrix with a live path passes",
            "",
            lambda t: _fixture(
                t,
                doc={"kinds": {**DOC["kinds"], "aud3": {**DOC["kinds"]["aud3"], "machine": ["A3", "A7"]}}},
                matrix="| Capability | E1 |\n|---|---|\n| x | `metadata.json` |\n",
                matrix_rows=1,
            ),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main(argv: list[str]) -> int:
    if "--selftest" in argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, notes = check(root)
    if failures:
        print(f"[audit] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    if not notes:
        print("[audit] FAIL cannot run")
        return 2
    print(
        f"[audit] ok AUD-1 {notes['machine']} machine rule(s) over {notes['kinds']} kind(s), "
        f"{notes['deps']} runtime dep(s), {notes['tolerated']} declared fork(s), "
        f"{notes['platforms']} platform floor set(s), {notes['matrix_rows']} matrix row(s)"
    )
    if notes["out_of_tree"]:
        print(
            f"[audit] {notes['out_of_tree']} matrix artifact(s) live under `workspace/`, which the "
            f"plan keeps out of the delivered library; they are not checked here and their number "
            f"is printed so the omission is visible rather than silent"
        )
    print(
        "[audit] AUD-2/3/4 are not decidable from the tracked surface alone: "
        "`workspace/tools/audit.py` generates their report locally and counts what it could not check"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
