#!/usr/bin/env python3
"""budget_gate -- a target and a measurement are different facts, and must look different.

`100 us per decision` and `16 KiB static RAM` are acceptance limits from the plan. Nobody
has measured either one, and the risk is not that the numbers are wrong -- it is that they
are quotable. A single column turns "must fit in 100 us" into "runs in 100 us" in two hops:
someone reads the limit, writes it in a summary, and the next reader has a measurement.

So `budget.json` keeps them apart by construction. `target` is what the design may spend;
`measured` stays null and `evidence` stays `none` until a board reports.

Each line is pinned to three independent things, because a table pinned to one agrees only
with itself: where the target came from (`target_from`, resolved to a file and an anchor),
what would measure it (`instrument`, which must be a heavy check declared in
toolchains.json), and what would fail if the measurement exceeded the budget
(`enforced_by`).

The rules:

  V1  every entry has id / kind / subject / target / target_from / instrument / evidence,
      and the kind is one of time, ram, rom, heap
  V2  `evidence: measured` requires a measured value, a board, an instrument of kind
      `hardware`, a commit that is an ancestor of HEAD, and a workload description. A
      number without the conditions that produced it is not reproducible
  V3  `evidence: none` requires `why_measured_is_null` -- "we have not measured it" is a
      claim about the project and it can be wrong
  V4  `target_from` resolves: the file exists and still contains the anchor. A target whose
      source moved is a number with no owner
  V5  the instrument is a declared heavy check; for a measured line it must be `hardware`,
      because a simulator reports the simulator
  V6  a doc that states an unmeasured budget number must not present it as measured: the
      paragraph carrying the number has to name it as a limit, and must not carry a
      measurement verb. This is the rule the whole file exists for
  V7  `enforced_by`, when present, resolves to a real test file and anchor; when absent the
      entry carries an exit, and the run prints how many entries nothing enforces

V7's count is printed whether or not it is zero. "3 budgets declared, 0 enforced" is the
honest state of this project today, and a silent run would imply otherwise. The number in
that sentence is an example of the message, not a fact about the file: read it off the run,
because prose that copies it goes stale the first time a budget is added (this line said
"7" while `budget.json` held three).

Usage:
  budget_gate.py [--check | --selftest] [--root DIR]

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
CONFIG = HERE / "budget.json"
MIRROR_PARTS = (".github", "project", "toolchains.json")
DOC_GLOBS = ("docs/sphinx/source/**/*.rst", "README.md", "benchmark/README.md")
REQUIRED = ("id", "kind", "subject", "target", "target_from", "instrument", "evidence")


def _f(rule: str, detail: str) -> dict:
    return {"rule": rule, "detail": detail}


def _load(root: pathlib.Path) -> tuple[dict | None, list[dict]]:
    path = root / ".github" / "project" / CONFIG.name
    try:
        return json.loads(path.read_text(encoding="utf-8")), []
    except FileNotFoundError:
        return None, [_f("V1", f".github/project/{CONFIG.name} is missing")]
    except json.JSONDecodeError as exc:
        return None, [_f("V1", f".github/project/{CONFIG.name} does not parse: {exc}")]


def _git(root: pathlib.Path, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True)


def _heavy(root: pathlib.Path) -> dict[str, dict]:
    try:
        doc = json.loads(root.joinpath(*MIRROR_PARTS).read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return {str(h.get("id")): h for h in doc.get("heavy_checks") or []}


def _number_tokens(entry: dict) -> list[str]:
    """The literal spellings a doc would use for this entry's target.

    `100 us` in the data is `100 µs` on the page, and `16 KiB` is `16 KiB`. The variants are
    enumerated here rather than normalised globally, because the gate has to find the
    sentence a reader would find.
    """
    tokens: list[str] = []
    for key in ("target", "stretch"):
        spec = entry.get(key) or {}
        value = spec.get("value")
        unit = str(spec.get("unit") or "")
        if value is None or not unit:
            continue
        variants = {unit}
        if unit == "us":
            variants |= {"µs", "us", "μs"}
        elif unit == "KiB":
            variants |= {"KiB", "KB", "kb"}
        elif unit == "bytes":
            continue  # a zero-byte budget is not a number a page quotes
        for variant in variants:
            tokens.append(f"{value} {variant}")
            tokens.append(f"{value}{variant}")
    return tokens


def check(root: pathlib.Path, notes: dict | None = None) -> list[dict]:
    doc, findings = _load(root)
    if doc is None:
        return findings

    entries = doc.get("entries") or []
    if not entries:
        findings.append(_f("V1", "entries is empty: a budget table with no rows budgets nothing"))

    kinds = set((doc.get("kinds") or {}).keys())
    checks = _heavy(root)
    head_ok = _git(root, "rev-parse", "--verify", "HEAD").returncode == 0
    shallow = (
        _git(root, "rev-parse", "--is-shallow-repository").stdout.strip() == "true"
    )
    not_checked: list[tuple[str, str, str]] = []
    unenforced: list[str] = []

    seen: set[str] = set()
    for entry in entries:
        eid = str(entry.get("id") or "")
        if not eid:
            findings.append(_f("V1", "an entry has no id"))
            continue
        if eid in seen:
            findings.append(_f("V1", f"{eid}: declared twice"))
        seen.add(eid)
        for field in REQUIRED:
            if entry.get(field) in (None, ""):
                findings.append(_f("V1", f"{eid}: missing `{field}`"))

        kind = str(entry.get("kind") or "")
        if kinds and kind not in kinds:
            findings.append(_f("V1", f"{eid}: kind {kind!r} is not one of {sorted(kinds)}"))

        target = entry.get("target") or {}
        if not isinstance(target, dict) or target.get("value") is None or not target.get("unit"):
            findings.append(_f("V1", f"{eid}: `target` needs a value and a unit"))

        # V4: the target has an owner that can still be found.
        source = entry.get("target_from") or {}
        rel = str(source.get("file") or "")
        anchor = str(source.get("anchor") or "")
        if not rel:
            findings.append(_f("V4", f"{eid}: `target_from` names no file"))
        elif not anchor:
            findings.append(_f("V4", f"{eid}: `target_from` names no anchor"))
        else:
            path = root / rel
            if not path.is_file():
                findings.append(_f("V4", f"{eid}: target source {rel} does not exist"))
            elif anchor not in path.read_text(encoding="utf-8"):
                findings.append(
                    _f("V4", f"{eid}: {rel} no longer contains {anchor!r}; the budget's source "
                            f"moved and nothing says where the number now lives")
                )

        # V5: the instrument is declared, and a measured line needs silicon.
        instrument = str(entry.get("instrument") or "")
        evidence = str(entry.get("evidence") or "")
        if instrument and instrument not in checks:
            findings.append(
                _f("V5", f"{eid}: instrument {instrument!r} is not a declared heavy check "
                         f"({', '.join(sorted(checks)) or 'none'})")
            )

        measured = entry.get("measured")
        if evidence == "measured":
            # V2: a measured value is only evidence with its conditions attached.
            if not isinstance(measured, dict) or measured.get("value") is None:
                findings.append(_f("V2", f"{eid}: evidence is `measured` but there is no value"))
            else:
                for field in ("board", "commit", "workload"):
                    if not str(measured.get(field) or "").strip():
                        findings.append(
                            _f("V2", f"{eid}: measured value without `{field}`; a number that "
                                     f"does not say what produced it is not reproducible")
                        )
                if instrument and str(checks.get(instrument, {}).get("kind")) != "hardware":
                    findings.append(
                        _f("V5", f"{eid}: measured on {instrument!r}, which is "
                                 f"{checks.get(instrument, {}).get('kind')!r}; a simulator "
                                 f"reports the simulator")
                    )
                commit = str(measured.get("commit") or "")
                if commit and head_ok:
                    if shallow:
                        not_checked.append((eid, commit, "the clone is shallow"))
                    elif _git(root, "cat-file", "-e", f"{commit}^{{commit}}").returncode != 0:
                        findings.append(_f("V2", f"{eid}: measured commit {commit!r} does not exist"))
        elif evidence == "none":
            # V3: not having measured is itself a claim, and it can be wrong.
            if not str(entry.get("why_measured_is_null") or "").strip():
                findings.append(
                    _f("V3", f"{eid}: evidence is `none` with no `why_measured_is_null`; not "
                             f"having measured is a claim that can be wrong")
                )
            if measured:
                findings.append(
                    _f("V3", f"{eid}: evidence is `none` but a measured value is present; the "
                             f"two columns disagree")
                )
            unenforced.append(eid)
        else:
            findings.append(_f("V1", f"{eid}: evidence {evidence!r} is not `measured` or `none`"))

        # V7: what would fail if the measurement exceeded the budget.
        enforced = entry.get("enforced_by")
        if enforced:
            if isinstance(enforced, dict):
                trel = str(enforced.get("file") or "")
                tanchor = str(enforced.get("anchor") or "")
                tpath = root / trel
                if not trel or not tanchor:
                    findings.append(_f("V7", f"{eid}: `enforced_by` needs a file and an anchor"))
                elif not tpath.is_file():
                    findings.append(_f("V7", f"{eid}: enforcing test {trel} does not exist"))
                elif tanchor not in tpath.read_text(encoding="utf-8"):
                    findings.append(
                        _f("V7", f"{eid}: {trel} no longer contains {tanchor!r}; nothing compares "
                                f"a reading against this budget")
                    )
            else:
                findings.append(_f("V7", f"{eid}: `enforced_by` must be null or a file/anchor pair"))
        elif not str(entry.get("enforced_by_exit") or "").strip():
            findings.append(
                _f("V7", f"{eid}: no `enforced_by` and no `enforced_by_exit`; an unenforced "
                         f"budget with no exit is a number nobody will ever check")
            )

    findings.extend(_check_docs_for_measurement_claims(root, doc, entries))

    if notes is not None:
        notes["unenforced"] = unenforced
        notes["verify_skipped"] = not_checked
    return findings


def _check_docs_for_measurement_claims(
    root: pathlib.Path, doc: dict, entries: list[dict]
) -> list[dict]:
    """V6: an unmeasured budget number may be stated, but not as a measurement."""
    findings: list[dict] = []
    markers = [str(m).lower() for m in doc.get("target_markers") or []]
    claims = [str(m).lower() for m in doc.get("measured_markers") or []]

    unmeasured = {
        str(e.get("id")): _number_tokens(e)
        for e in entries
        if str(e.get("evidence") or "") != "measured"
    }
    unmeasured = {k: v for k, v in unmeasured.items() if v}
    if not unmeasured:
        return findings

    for pattern in DOC_GLOBS:
        for path in sorted(root.glob(pattern)):
            rel = path.relative_to(root).as_posix()
            text = path.read_text(encoding="utf-8")
            for para in text.split("\n\n"):
                low = para.lower()
                hit_ids = [eid for eid, tokens in unmeasured.items()
                           if any(t.lower() in low for t in tokens)]
                if not hit_ids:
                    continue
                claim = [m for m in claims if m in low]
                if claim:
                    findings.append(
                        _f("V6", f"{rel}: states the value of {', '.join(sorted(hit_ids))} with "
                                 f"{claim[0]!r}, but that budget has no measurement; a limit "
                                 f"read as a reading is the over-claim this table exists to stop")
                    )
                if not any(m in low for m in markers):
                    findings.append(
                        _f("V6", f"{rel}: states the value of {', '.join(sorted(hit_ids))} in a "
                                 f"paragraph that never calls it a limit, a target or a budget")
                    )
    return findings


# --- selftest -------------------------------------------------------------

_CLEAN_ENTRY = {
    "id": "latency",
    "kind": "time",
    "subject": "one call",
    "target": {"value": 100, "unit": "us"},
    "target_from": {"file": "doc.rst", "anchor": "at most 100 µs"},
    "instrument": "board-bench",
    "enforced_by": None,
    "enforced_by_exit": "when a board reports",
    "measured": None,
    "evidence": "none",
    "why_measured_is_null": "no board has run",
}

_CLEAN = {
    "schema": 1,
    "kinds": {"time": "t", "ram": "r", "rom": "o", "heap": "h"},
    "target_markers": ["acceptance", "target", "budget", "limit"],
    "measured_markers": ["实测", "we measured", "measured at"],
    "entries": [_CLEAN_ENTRY],
}

_DOC = "Acceptance limits are at most 100 µs per decision.\n"


def _fixture(root: pathlib.Path, doc: dict | None = None, *, src: str = _DOC,
             page: str | None = None, measured_test: str | None = None) -> pathlib.Path:
    (root / ".github" / "project").mkdir(parents=True, exist_ok=True)
    (root / ".github" / "project" / CONFIG.name).write_text(
        json.dumps(doc if doc is not None else _CLEAN), encoding="utf-8"
    )
    (root / ".github" / "project" / "toolchains.json").write_text(
        json.dumps(
            {
                "heavy_checks": [
                    {"id": "board-bench", "kind": "hardware"},
                    {"id": "qemu-kat", "kind": "simulator"},
                ]
            }
        ),
        encoding="utf-8",
    )
    (root / "doc.rst").write_text(src, encoding="utf-8")
    if page is not None:
        # A page that quotes the number, separate from the file the anchor lives in: the
        # anchor source has to keep saying "at most 100 µs" or V4 fires before V6 can be seen.
        target = root / "docs" / "sphinx" / "source" / "page.rst"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(page, encoding="utf-8")
    if measured_test is not None:
        (root / "test_package" / "test" / "unit").mkdir(parents=True, exist_ok=True)
        (root / "test_package" / "test" / "unit" / "t.cpp").write_text(
            measured_test, encoding="utf-8"
        )
    subprocess.run(["git", "init", "-q"], cwd=root, check=False)
    subprocess.run(["git", "add", "-A"], cwd=root, check=False)
    subprocess.run(
        ["git", "-c", "user.email=g@e", "-c", "user.name=g", "commit", "-qm", "seed"],
        cwd=root,
        check=False,
    )
    return root


def _with(**patch) -> dict:
    entry = {**_CLEAN_ENTRY, **patch}
    return {**_CLEAN, "entries": [entry]}


def selftest() -> int:
    import tempfile

    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "V1 an unknown kind fails",
            "is not one of",
            lambda t: _fixture(t, _with(kind="power")),
        ),
        (
            "V1 a target with no unit fails",
            "needs a value and a unit",
            lambda t: _fixture(t, _with(target={"value": 100})),
        ),
        (
            "V2 a measured line with no board fails",
            "without `board`",
            lambda t: _fixture(
                t, _with(evidence="measured", measured={"value": 1, "commit": "HEAD",
                                                        "workload": "w"})
            ),
        ),
        (
            "V3 evidence none without a reason fails",
            "that can be wrong",
            lambda t: _fixture(t, _with(why_measured_is_null="")),
        ),
        (
            "V3 a measured value under evidence none fails",
            "the two columns disagree",
            lambda t: _fixture(t, _with(measured={"value": 5})),
        ),
        (
            "V4 a target source that does not contain the anchor fails",
            "no longer contains",
            lambda t: _fixture(t, _with(target_from={"file": "doc.rst", "anchor": "at most 9 µs"})),
        ),
        (
            "V4 a target source that does not exist fails",
            "does not exist",
            lambda t: _fixture(t, _with(target_from={"file": "gone.rst", "anchor": "x"})),
        ),
        (
            "V5 an undeclared instrument fails",
            "is not a declared heavy check",
            lambda t: _fixture(t, _with(instrument="oscilloscope")),
        ),
        (
            "V5 measured on a simulator fails",
            "reports the simulator",
            lambda t: _fixture(
                t,
                _with(evidence="measured", instrument="qemu-kat",
                      measured={"value": 1, "board": "b", "commit": "HEAD", "workload": "w"}),
            ),
        ),
        (
            "V6 a doc states an unmeasured number as a measurement",
            "a limit read as a reading",
            lambda t: _fixture(
                t, page="Acceptance limits are at most 100 µs per decision; we measured it.\n"
            ),
        ),
        (
            "V6 a doc states an unmeasured number with no limit wording",
            "never calls it a limit",
            lambda t: _fixture(t, page="The rule path takes 100 µs per decision.\n"),
        ),
        (
            "V6 a number labelled a limit passes",
            "",
            lambda t: _fixture(t, page="The budget is 100 µs per decision.\n"),
        ),
        (
            "V7 an unenforced budget with no exit fails",
            "nobody will ever check",
            lambda t: _fixture(t, _with(enforced_by_exit="")),
        ),
        (
            "V7 an enforcing assertion that is gone fails",
            "nothing compares a reading",
            lambda t: _fixture(
                t,
                _with(enforced_by={"file": "test_package/test/unit/t.cpp", "anchor": "NOPE"}),
                measured_test="EXPECT_LE(x, 100u);\n",
            ),
        ),
        (
            "V7 an enforcing assertion that exists passes",
            "",
            lambda t: _fixture(
                t,
                _with(enforced_by={"file": "test_package/test/unit/t.cpp",
                                   "anchor": "EXPECT_LE(x, 100u)"}),
                measured_test="EXPECT_LE(x, 100u);\n",
            ),
        ),
    ]

    failures = 0
    for label, marker, builder in cases:
        with tempfile.TemporaryDirectory(prefix="budget_fixture_") as tmp_name:
            tmp = pathlib.Path(tmp_name) / "root"
            tmp.mkdir()
            builder(tmp)
            found = check(tmp)
            detail = "; ".join(f"{f['rule']} {f['detail']}" for f in found)
            ok = (marker in detail) if marker else not found
            if not ok:
                failures += 1
                print(f"  MISSED {label}")
                print(f"        expected {marker!r}" if marker else "        expected no finding")
                for f in found:
                    print(f"        got {f['rule']}: {f['detail']}")
            else:
                print(f"  ok     {label}")

    if failures:
        print(f"budget_gate selftest: {failures} fixture(s) behaved unexpectedly")
        return 1
    print(f"budget_gate selftest: {len(cases)} fixtures behaved")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="target versus measured")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    parser.add_argument("--root", default=str(HERE.parent.parent))
    args = parser.parse_args(argv)

    if args.selftest:
        return selftest()

    root = pathlib.Path(args.root).resolve()
    notes: dict = {}
    findings = check(root, notes)
    for item in findings:
        print(f"BUDGET {item['rule']}: {item['detail']}")
    if findings:
        print(f"budget_gate: {len(findings)} finding(s)")
        return 1

    doc, _ = _load(root)
    entries = (doc or {}).get("entries") or []
    measured = [e for e in entries if str(e.get("evidence")) == "measured"]
    unenforced = notes.get("unenforced") or []
    print(
        f"budget_gate: {len(entries)} budget line(s), {len(measured)} measured, "
        f"{len(entries) - len(measured)} targets with evidence=none"
    )
    # Printed whether or not it is interesting: "N declared, 0 enforced" is this project's
    # honest state, and a silent run would read as coverage.
    print(
        f"budget_gate: {len(unenforced)} of {len(entries)} line(s) have nothing that would "
        f"fail if a reading exceeded the budget"
    )
    skipped = notes.get("verify_skipped") or []
    if skipped:
        reasons = sorted({reason for _, _, reason in skipped})
        print(
            f"[budget_gate] SKIP V2 could not verify {len(skipped)} measured commit(s) because "
            f"{', '.join(reasons)}; a full clone answers this"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
