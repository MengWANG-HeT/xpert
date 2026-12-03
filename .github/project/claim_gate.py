#!/usr/bin/env python3
"""claim_gate -- a claim and its evidence must be the same size.

Three sentences were published this month that the repository could not support: a parity
number from a corpus that was never committed, a shared interface no pack implemented, and a
domain count that disagreed with the packs. None of them were lies; each was a sentence
written before the evidence existed, and nothing compared the two afterwards.

`claim-basis.json` is that comparison, made into data. Every claim carries a level, the gate
that would red if it drifted, and the commit it was established at.

The rules:

  C1  every claim has id / text / level / gate, levels are 1..5, ids are unique
  C2  level >= 3 names a board and an instrument, and the instrument is a heavy check already
      declared in toolchains.json; level >= 4 needs an instrument of kind `hardware`, because
      a simulator cannot prove silicon
  C3  below level 5 the claim text carries no performance vocabulary -- a simulator will
      produce nanoseconds per call that describe the simulator
  C4  the gate a claim cites exists and contains the rules it cites, so a claim cannot point
      at a gate that does not check it
  C5  the commit a claim was established at exists and is an ancestor of HEAD. In a shallow
      clone that question cannot be answered at all, and answering "does not exist" is a
      false statement -- the commit exists upstream, the runner simply was not given it.
      So a shallow clone reports C5 as NOT checked, with the count, and the fix belongs to
      the checkout: `project-gates` asks for the full history
  C6  a test a claim cites exists, contains the anchor, and is compiled by the test glob --
      an assertion in a file nobody builds proves nothing
  C7  every PackManifest declaration has an evidence pointer: safety_class, fidelity and each
      claims[] entry of every mirrored pack must be the subject of some claim
  C8  a safety class is rendered at the level its evidence supports: `Verified` requires a
      level >= 4 claim for that pack, `Declared` requires the absence of one, and the mirror
      must state which
  C9  a performance number in the docs is either backed by a level 5 claim or sits in a
      paragraph that calls itself a target. Those are the only two honest ways to print one

C9 is deliberately paragraph-level, not sentence-level: `100 us per decision` in a paragraph
that also says "acceptance remains pending" is a stated goal, and the temptation to ban the
token outright would delete the goal instead of labelling it.

Usage:
  claim_gate.py [--check | --selftest] [--root DIR]

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
CONFIG = HERE / "claim-basis.json"
PROJECT = HERE
TOOLS = HERE / "toolchains.json"
MIRROR_PARTS = ("docs", "sphinx", "source", "_data", "compliance", "packs")
TEST_GLOBS = ("test_package/test/unit/*.cpp",)
DOC_GLOBS = ("docs/sphinx/source/**/*.rst",)

REQUIRED = ("id", "text", "level", "gate")


def _word(haystack: str, needle: str) -> bool:
    """Does `needle` appear in `haystack` as a unit rather than inside a word?

    Substring matching made `mW` fire on "mW"-less words and `us` fire on "us" inside
    "because" -- a perf vocabulary check that reds on prose is a check people disable.
    """
    pattern = r"(?<![a-z0-9])" + re.escape(needle) + r"(?![a-z0-9])"
    return re.search(pattern, haystack) is not None


def _f(rule: str, detail: str) -> dict:
    return {"rule": rule, "detail": detail}


def _load(root: pathlib.Path) -> tuple[dict | None, list[dict]]:
    """The basis under `root`, not the one next to this file.

    The first version read `CONFIG` -- an absolute path to the repository's own copy -- so
    every fixture checked the real repository and passed for the wrong reason. A fixture that
    reads outside its sandbox proves nothing about the rules.
    """
    path = root / ".github" / "project" / CONFIG.name
    try:
        return json.loads(path.read_text(encoding="utf-8")), []
    except FileNotFoundError:
        return None, [_f("C1", f".github/project/{CONFIG.name} is missing")]
    except json.JSONDecodeError as exc:
        return None, [_f("C1", f".github/project/{CONFIG.name} does not parse: {exc}")]


def _git(root: pathlib.Path, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True)


def _heavy_checks(root: pathlib.Path) -> dict[str, dict]:
    try:
        doc = json.loads((root / ".github" / "project" / "toolchains.json").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    return {str(h.get("id")): h for h in doc.get("heavy_checks") or []}


def _mirror_packs(root: pathlib.Path) -> list[tuple[str, dict]]:
    """(pack id, parsed mirror) -- a flattened view, because the mirror is YAML written by a
    generator with a fixed, shallow shape and pyyaml is not guaranteed on every machine."""
    packs: list[tuple[str, dict]] = []
    directory = root.joinpath(*MIRROR_PARTS)
    if not directory.is_dir():
        return packs
    for path in sorted(directory.glob("*.yml")):
        data: dict = {"claims": [], "evidence": {}}
        section = None
        for raw in path.read_text(encoding="utf-8").splitlines():
            line = raw.rstrip()
            if not line or line.lstrip().startswith("#"):
                continue
            if not line.startswith(" ") and ":" in line:
                key, _, value = line.partition(":")
                key, value = key.strip(), value.strip()
                if value:
                    data[key] = value
                    section = None
                else:
                    section = key
                    data.setdefault(key, [])
                continue
            if section is None:
                continue
            stripped = line.strip()
            if stripped.startswith("- "):
                item = stripped[2:].strip()
                if section == "evidence":
                    continue
                if ":" in item:
                    k, _, v = item.partition(":")
                    data[section].append({k.strip(): v.strip()})
                else:
                    data[section].append(item)
                continue
            if ":" in stripped:
                k, _, v = stripped.partition(":")
                if section == "evidence":
                    data["evidence"][k.strip()] = v.strip()
                elif data[section] and isinstance(data[section][-1], dict):
                    data[section][-1][k.strip()] = v.strip()
        packs.append((str(data.get("id") or path.stem), data))
    return packs


def _compiled_tests(root: pathlib.Path) -> set[str]:
    found: set[str] = set()
    for pattern in TEST_GLOBS:
        for path in root.glob(pattern):
            found.add(path.relative_to(root).as_posix())
    return found


def _shallow(root: pathlib.Path) -> bool:
    """Is this a shallow clone, i.e. is any history question unanswerable here?"""
    out = _git(root, "rev-parse", "--is-shallow-repository")
    return out.returncode == 0 and out.stdout.strip() == "true"


def check(root: pathlib.Path, notes: dict | None = None) -> list[dict]:
    doc, findings = _load(root)
    if doc is None:
        return findings

    claims = doc.get("claims") or []
    if not claims:
        findings.append(_f("C1", "claims is empty: a basis that supports nothing proves nothing"))

    levels = doc.get("levels") or {}
    perf_words = [str(w).lower() for w in doc.get("perf_vocabulary") or []]
    checks = _heavy_checks(root)
    compiled = _compiled_tests(root)
    head_ok = _git(root, "rev-parse", "--verify", "HEAD").returncode == 0

    seen: set[str] = set()
    not_checked: list[tuple[str, str, str]] = []
    for claim in claims:
        cid = str(claim.get("id") or "")
        if not cid:
            findings.append(_f("C1", "a claim has no id"))
            continue
        if cid in seen:
            findings.append(_f("C1", f"{cid}: declared twice"))
        seen.add(cid)
        for field in REQUIRED:
            if claim.get(field) in (None, ""):
                findings.append(_f("C1", f"{cid}: missing `{field}`"))

        # C1: the level is one of the five, and every one has a definition.
        level = claim.get("level")
        if not isinstance(level, int) or str(level) not in levels:
            findings.append(
                _f("C1", f"{cid}: level {level!r} is not one of {sorted(levels)}")
            )
            continue

        # C2: evidence above level 2 has to name where it came from.
        if level >= 3:
            board = str(claim.get("board") or "")
            instrument = str(claim.get("instrument") or "")
            if not board:
                findings.append(_f("C2", f"{cid}: level {level} with no `board`"))
            if not instrument:
                findings.append(_f("C2", f"{cid}: level {level} with no `instrument`"))
            elif instrument not in checks:
                findings.append(
                    _f(
                        "C2",
                        f"{cid}: instrument {instrument!r} is not a declared heavy check "
                        f"({', '.join(sorted(checks)) or 'none declared'}); evidence from an "
                        f"unregistered instrument is how an experiment becomes a published number",
                    )
                )
            elif level >= 4 and str(checks[instrument].get("kind")) != "hardware":
                findings.append(
                    _f(
                        "C2",
                        f"{cid}: level {level} needs a `hardware` instrument, but {instrument!r} "
                        f"is {checks[instrument].get('kind')!r}; a simulator cannot prove silicon",
                    )
                )
            elif board and checks.get(instrument, {}).get("boards"):
                if board not in checks[instrument]["boards"]:
                    findings.append(
                        _f(
                            "C2",
                            f"{cid}: board {board!r} is not one of {instrument!r}'s declared "
                            f"boards",
                        )
                    )

        # C3: below level 5 the text may not speak in performance.
        if level < 5:
            low = str(claim.get("text") or "").lower()
            hit = [w for w in perf_words if w in low]
            if hit:
                findings.append(
                    _f(
                        "C3",
                        f"{cid}: level {level} claim states {hit[0]!r}; only a level 5 claim may "
                        f"carry a measured quantity",
                    )
                )

        # C4: the cited gate exists and contains the cited rules.
        gate = str(claim.get("gate") or "")
        gate_file, _, rules = gate.partition(":")
        if not gate_file:
            findings.append(_f("C4", f"{cid}: `gate` is empty"))
        else:
            path = root / ".github" / "project" / gate_file
            if not path.is_file():
                findings.append(_f("C4", f"{cid}: gate {gate_file!r} does not exist"))
            elif rules:
                text = path.read_text(encoding="utf-8")
                missing = [r for r in (x.strip() for x in rules.split(",")) if r and r not in text]
                if missing:
                    findings.append(
                        _f(
                            "C4",
                            f"{cid}: {gate_file} has no rule {', '.join(missing)}; a claim "
                            f"cannot cite a rule that does not check it",
                        )
                    )

        # C5: the commit is real and behind us.
        commit = str(claim.get("commit") or "")
        if commit:
            if not head_ok:
                not_checked.append((cid, commit, "this is not a git work tree"))
            elif _shallow(root):
                # `checkout@v7` clones with depth 1 unless asked otherwise, so a history
                # question has no answer here. Reporting "does not exist" would be false, and
                # reporting nothing would be the silent green this directory exists to refuse.
                not_checked.append((cid, commit, "the clone is shallow"))
            else:
                exists = _git(root, "cat-file", "-e", f"{commit}^{{commit}}")
                if exists.returncode != 0:
                    findings.append(_f("C5", f"{cid}: commit {commit!r} does not exist"))
                elif _git(root, "merge-base", "--is-ancestor", commit, "HEAD").returncode != 0:
                    findings.append(
                        _f("C5", f"{cid}: commit {commit!r} is not an ancestor of HEAD; evidence "
                                  f"from an unmerged branch is a proposal, not a basis")
                    )

        # C6: a cited test must be one the build actually compiles.
        test = claim.get("test") or {}
        if test:
            rel = str(test.get("file") or "")
            anchor = str(test.get("anchor") or "")
            path = root / rel
            if not rel:
                findings.append(_f("C6", f"{cid}: `test` names no file"))
            elif not path.is_file():
                findings.append(_f("C6", f"{cid}: test file {rel} does not exist"))
            elif not anchor:
                findings.append(_f("C6", f"{cid}: test {rel} names no anchor"))
            elif anchor not in path.read_text(encoding="utf-8"):
                findings.append(
                    _f("C6", f"{cid}: {rel} no longer contains {anchor!r}; the assertion that "
                             f"carries this claim is gone")
                )
            elif compiled and rel not in compiled:
                findings.append(
                    _f("C6", f"{cid}: {rel} is not compiled by {TEST_GLOBS[0]}, so its assertions "
                             f"never run")
                )

        if claim.get("artifact"):
            artifact = str(claim["artifact"])
            if not (root / artifact).exists():
                findings.append(_f("C1", f"{cid}: artifact {artifact} does not exist"))

    if notes is not None:
        notes["c5_not_checked"] = not_checked
    findings.extend(_check_manifest_surface(root, doc, claims))
    findings.extend(_check_safety_rendering(root, claims))
    findings.extend(_check_documented_numbers(root, doc, claims))
    return findings


def _subjects(claims: list[dict]) -> dict[str, set[str]]:
    """pack id -> the manifest slots some claim points at."""
    out: dict[str, set[str]] = {}
    for claim in claims:
        subject = claim.get("subject") or {}
        pack = subject.get("pack")
        if not pack:
            continue
        out.setdefault(str(pack), set())
        field = subject.get("field")
        value = subject.get("value")
        out[str(pack)].add(f"{field}={value}" if field else str(field))
    return out


def _check_manifest_surface(root: pathlib.Path, doc: dict, claims: list[dict]) -> list[dict]:
    """C7: every declaration in a mirrored PackManifest has an evidence pointer."""
    findings: list[dict] = []
    packs = _mirror_packs(root)
    if not packs:
        findings.append(
            _f("C7", "no pack mirror found; C7 cannot see any manifest declaration")
        )
        return findings
    # Before anything can be a subject, it has to be an identity. Two mirror files declaring
    # the same manifest id make "which pack does this claim belong to" unanswerable, and they
    # make the id a bad address: `xpert_pack_manifest_json` resolves rule packs first, so the
    # second pack with that id is unreachable through the C ABI (I28).
    by_id: dict[str, list[str]] = {}
    for pack_id, _ in packs:
        by_id.setdefault(pack_id, []).append(pack_id)
    for pack_id, instances in sorted(by_id.items()):
        if len(instances) > 1:
            findings.append(
                _f(
                    "C7",
                    f"{pack_id!r} is declared by {len(instances)} mirror file(s); one id cannot "
                    f"address two packs, so nothing here can say which manifest a claim is about",
                )
            )

    subjects = _subjects(claims)
    for pack_id, mirror in packs:
        owned = subjects.get(pack_id, set())
        for field in ("safety_class", "fidelity"):
            if not any(s.startswith(f"{field}=") for s in owned):
                findings.append(
                    _f(
                        "C7",
                        f"{pack_id}: declares `{field}: {mirror.get(field)}` with no claim "
                        f"pointing at it; a manifest field nobody backs is a label",
                    )
                )
        for entry in mirror.get("claims") or []:
            value = entry.get("claim") if isinstance(entry, dict) else str(entry)
            if not value:
                continue
            if f"claims={value}" not in owned:
                findings.append(
                    _f(
                        "C7",
                        f"{pack_id}: manifest claim {value!r} has no entry in "
                        f"{CONFIG.name}; the manifest states it and nothing checks it",
                    )
                )
    return findings


def _check_safety_rendering(root: pathlib.Path, claims: list[dict]) -> list[dict]:
    """C8: a safety class is rendered no higher than its evidence."""
    findings: list[dict] = []
    packs = _mirror_packs(root)
    if not packs:
        return findings
    silicon = {
        str((c.get("subject") or {}).get("pack"))
        for c in claims
        if isinstance(c.get("level"), int) and c["level"] >= 4 and (c.get("subject") or {}).get("pack")
    }
    for pack_id, mirror in packs:
        safety = str(mirror.get("safety_class") or "")
        if not safety or safety in ("NotApplicable", "?"):
            continue
        rendered = str((mirror.get("evidence") or {}).get("safety_class") or "")
        if not rendered:
            findings.append(
                _f(
                    "C8",
                    f"{pack_id}: the mirror does not state how `{safety}` is rendered; "
                    f"regenerate it with .github/project/docs/compliance.py",
                )
            )
            continue
        want = "Verified" if pack_id in silicon else "Declared"
        if rendered != want:
            findings.append(
                _f(
                    "C8",
                    f"{pack_id}: renders `{safety}` as {rendered}, but its evidence supports "
                    f"{want}"
                    + ("" if want == "Verified" else " (no level >= 4 claim names a hardware instrument)")
                    + "; a safety class rendered above its evidence is the over-claim this "
                      "gate exists to refuse",
                )
            )
    return findings


def _check_documented_numbers(root: pathlib.Path, doc: dict, claims: list[dict]) -> list[dict]:
    """C9: a printed number is either measured or labelled a target."""
    findings: list[dict] = []
    perf_words = [str(w).lower() for w in doc.get("perf_vocabulary") or []]
    markers = [str(m).lower() for m in doc.get("target_markers") or []]
    level5 = [
        c for c in claims if isinstance(c.get("level"), int) and c["level"] >= 5
    ]
    level5_docs = {
        str((c.get("documents") or {}).get("file")) for c in level5 if c.get("documents")
    }

    for pattern in DOC_GLOBS:
        for path in sorted(root.glob(pattern)):
            rel = path.relative_to(root).as_posix()
            text = path.read_text(encoding="utf-8")
            for para in text.split("\n\n"):
                low = para.lower()
                hit = [w for w in perf_words if _word(low, w)]
                if not hit:
                    continue
                if any(m in low for m in markers):
                    continue
                if rel in level5_docs:
                    continue
                findings.append(
                    _f(
                        "C9",
                        f"{rel}: states {hit[0]!r} in a paragraph that neither calls it a target "
                        f"nor is covered by a level 5 claim; a measurement and a goal are read "
                        f"differently and must look different",
                    )
                )
    return findings


# --- selftest -------------------------------------------------------------

_CLEAN = {
    "schema": 1,
    "levels": {"1": "a", "2": "b", "3": "c", "4": "d", "5": "e"},
    "perf_vocabulary": ["µs"],
    "target_markers": ["target"],
    "claims": [
        {
            "id": "c-ok",
            "text": "the thing holds",
            "level": 2,
            "gate": "claim_gate.py:C1",
            "commit": "HEAD",
            "test": {"file": "test_package/test/unit/t.cpp", "anchor": "EXPECT_TRUE(ok);"},
        }
    ],
}

_MIRROR = """\
id: demo
version: 0.1.0
safety_class: ClassA
fidelity: Frozen
validity: Reference
evidence:
  safety_class: Declared
claims:
  - claim: the thing holds
    artifact: somewhere
"""

_TEST = "EXPECT_TRUE(ok);\n"


def _fixture(root: pathlib.Path, doc: dict, *, mirror: str | None = _MIRROR,
             test: str | None = _TEST, docs: dict[str, str] | None = None,
             extra: dict[str, str] | None = None) -> pathlib.Path:
    (root / ".github" / "project").mkdir(parents=True, exist_ok=True)
    (root / ".github" / "project" / CONFIG.name).write_text(json.dumps(doc), encoding="utf-8")
    (root / ".github" / "project" / "toolchains.json").write_text(
        json.dumps(
            {
                "heavy_checks": [
                    {"id": "qemu-kat", "kind": "simulator", "boards": ["m3-an385"]},
                    {"id": "board-bench", "kind": "hardware", "boards": ["bench_config"]},
                ]
            }
        ),
        encoding="utf-8",
    )
    (root / ".github" / "project" / "claim_gate.py").write_text(
        "C1 = 1\nC2 = 2\nC3 = 3\nC4 = 4\nC5 = 5\nC6 = 6\nC7 = 7\nC8 = 8\nC9 = 9\n",
        encoding="utf-8",
    )
    (root / "test_package" / "test" / "unit").mkdir(parents=True, exist_ok=True)
    if test is not None:
        (root / "test_package" / "test" / "unit" / "t.cpp").write_text(test, encoding="utf-8")
    packs = root.joinpath(*MIRROR_PARTS)
    packs.mkdir(parents=True, exist_ok=True)
    if mirror is not None:
        (packs / "demo.yml").write_text(mirror, encoding="utf-8")
    for rel, body in (extra or {}).items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(body, encoding="utf-8")
    if docs:
        for rel, body in docs.items():
            path = root / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=root, check=False)
    subprocess.run(["git", "add", "-A"], cwd=root, check=False)
    subprocess.run(
        ["git", "-c", "user.email=g@e", "-c", "user.name=g", "commit", "-qm", "seed"],
        cwd=root,
        check=False,
    )
    return root


def _fixture_shallow(root: pathlib.Path, doc: dict) -> pathlib.Path:
    """The same tree, marked shallow the way `git clone --depth 1` marks it.

    `rev-parse --is-shallow-repository` answers "true" when `.git/shallow` holds a commit,
    which is exactly the state that made the real run report fourteen commits as absent.
    """
    _fixture(root, doc)
    head = subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"],
                          capture_output=True, text=True).stdout.strip()
    (root / ".git" / "shallow").write_text(head + "\n", encoding="utf-8")
    return root


def _c7_doc(**subject):
    doc = json.loads(json.dumps(_CLEAN))
    doc["claims"][0]["subject"] = subject
    return doc


def _expect_shallow() -> int:
    """C5 must distinguish "absent" from "unanswerable here" (I30).

    The first real run reported `commit 'a64f14e' does not exist` fourteen times on a depth-1
    clone. The commits exist; the checkout did not include them. A rule that states a falsehood
    is worse than one that abstains, so the shallow case must abstain *and* be counted -- an
    abstention nobody prints is the silent green `ci.sh` rule 1 forbids.
    """
    import tempfile

    doc = {
        **_CLEAN,
        "claims": [
            {**_CLEAN["claims"][0], "id": "deep", "commit": "a" * 40,
             "subject": {"pack": "demo", "field": "safety_class", "value": "ClassA"}},
            {**_CLEAN["claims"][0], "id": "fid", "commit": "b" * 40,
             "subject": {"pack": "demo", "field": "fidelity", "value": "Frozen"}},
            {**_CLEAN["claims"][0], "id": "man", "commit": "c" * 40,
             "subject": {"pack": "demo", "field": "claims", "value": "the thing holds"}},
        ],
    }
    checks = []
    for label, shallow in (("a full clone", False), ("a shallow clone", True)):
        with tempfile.TemporaryDirectory(prefix="claim_shallow_") as tmp_name:
            tmp = pathlib.Path(tmp_name) / "root"
            tmp.mkdir()
            _fixture(tmp, doc)
            if shallow:
                head = subprocess.run(["git", "-C", str(tmp), "rev-parse", "HEAD"],
                                      capture_output=True, text=True).stdout.strip()
                (tmp / ".git" / "shallow").write_text(head + "\n", encoding="utf-8")
            notes: dict = {}
            found = check(tmp, notes)
            c5 = [f for f in found if f["rule"] == "C5"]
            skipped = notes.get("c5_not_checked") or []
        if shallow:
            # Nothing absent, nothing claimed absent, and every claim accounted for.
            ok = not c5 and len(skipped) == 3
            detail = f"C5 findings={len(c5)}, not_checked={len(skipped)}"
        else:
            # A full clone can answer, so three unknown commits are three findings.
            ok = len(c5) == 3 and not skipped
            detail = f"C5 findings={len(c5)}, not_checked={len(skipped)}"
        checks.append((f"C5 {label} {'abstains and counts' if shallow else 'reports absence'}",
                       ok, detail))

    ok = 0
    for name, hit, detail in checks:
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        expected the other way round: {detail}")
        ok += hit
    return ok


def selftest() -> int:
    import tempfile

    # C7/C8 read a mirror that declares two fields and one claim, so the clean fixture needs
    # claims pointing at all three.
    clean = json.loads(json.dumps(_CLEAN))
    clean["claims"] = [
        {**_CLEAN["claims"][0], "subject": {"pack": "demo", "field": "safety_class",
                                            "value": "ClassA"}},
        {**_CLEAN["claims"][0], "id": "c-fid", "subject": {"pack": "demo", "field": "fidelity",
                                                           "value": "Frozen"}},
        {**_CLEAN["claims"][0], "id": "c-manifest",
         "subject": {"pack": "demo", "field": "claims", "value": "the thing holds"}},
    ]

    cases: list[tuple[str, str, callable]] = [
        ("green fixture passes", "", lambda t: _fixture(t, clean)),
        (
            "C1 a level outside 1..5 fails",
            "is not one of",
            lambda t: _fixture(t, {**clean, "claims": [{**clean["claims"][0], "level": 9}]}),
        ),
        (
            "C2 level 3 without an instrument fails",
            "no `instrument`",
            lambda t: _fixture(
                t, {**clean, "claims": [{**clean["claims"][0], "level": 3, "board": "m3-an385"}]}
            ),
        ),
        (
            "C2 an instrument nobody declared fails",
            "is not a declared heavy check",
            lambda t: _fixture(
                t,
                {
                    **clean,
                    "claims": [
                        {**clean["claims"][0], "level": 3, "board": "m3-an385",
                         "instrument": "oscilloscope"}
                    ],
                },
            ),
        ),
        (
            "C2 level 4 with a simulator fails",
            "a simulator cannot prove silicon",
            lambda t: _fixture(
                t,
                {
                    **clean,
                    "claims": [
                        {**clean["claims"][0], "level": 4, "board": "m3-an385",
                         "instrument": "qemu-kat"}
                    ],
                },
            ),
        ),
        (
            "C3 a level 2 claim stating microseconds fails",
            "only a level 5 claim may carry a measured quantity",
            lambda t: _fixture(
                t, {**clean, "claims": [{**clean["claims"][0], "text": "runs in 30 µs"}]}
            ),
        ),
        (
            "C4 a gate that does not exist fails",
            "does not exist",
            lambda t: _fixture(
                t, {**clean, "claims": [{**clean["claims"][0], "gate": "nope_gate.py:C1"}]}
            ),
        ),
        (
            "C4 a rule the gate does not have fails",
            "cannot cite a rule that does not check it",
            lambda t: _fixture(
                t, {**clean, "claims": [{**clean["claims"][0], "gate": "claim_gate.py:C99"}]}
            ),
        ),
        (
            "C5 a commit that is not an ancestor fails",
            "does not exist",
            lambda t: _fixture(
                t, {**clean, "claims": [{**clean["claims"][0], "commit": "0" * 40}]}
            ),
        ),
        (
            "C6 an anchor the test no longer contains fails",
            "no longer contains",
            lambda t: _fixture(
                t,
                {**clean, "claims": [{**clean["claims"][0],
                                      "test": {"file": "test_package/test/unit/t.cpp",
                                               "anchor": "EXPECT_FALSE(ok);"}}]},
            ),
        ),
        (
            "C6 a test nobody compiles fails",
            "never run",
            lambda t: _fixture(
                t,
                {**clean, "claims": [{**clean["claims"][0],
                                      "test": {"file": "docs/example.cpp",
                                               "anchor": "EXPECT_TRUE(ok);"}}]},
                # The file has to exist: C6 reports a missing file first, and a fixture that
                # never reaches the rule it names passes for the wrong reason.
                extra={"docs/example.cpp": "EXPECT_TRUE(ok);\n"},
            ),
        ),
        (
            "C7 a manifest field no claim points at fails",
            "a manifest field nobody backs is a label",
            lambda t: _fixture(t, {**clean, "claims": [clean["claims"][0]]}),
        ),
        (
            "C8 a safety class rendered above its evidence fails",
            "a safety class rendered above its evidence",
            lambda t: _fixture(t, clean, mirror=_MIRROR.replace("Declared", "Verified")),
        ),
        (
            "C8 a mirror that does not state the rendering fails",
            "does not state how",
            lambda t: _fixture(t, clean, mirror=_MIRROR.replace("  safety_class: Declared\n", "")),
        ),
        (
            "C9 an unlabelled performance number in the docs fails",
            "must look different",
            lambda t: _fixture(
                t, clean, docs={"docs/sphinx/source/x.rst": "It uses 12 µs.\n"}
            ),
        ),
        (
            "C9 the same number labelled a target passes",
            "",
            lambda t: _fixture(
                t,
                clean,
                docs={"docs/sphinx/source/x.rst": "The target is 12 µs.\n"},
            ),
        ),
    ]

    failures = 0
    for label, marker, builder in cases:
        with tempfile.TemporaryDirectory(prefix="claim_fixture_") as tmp_name:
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

    shallow_ok = _expect_shallow()
    shallow_total = 2
    if failures or shallow_ok != shallow_total:
        print(
            f"claim_gate selftest: {failures + (shallow_total - shallow_ok)} fixture(s) "
            f"behaved unexpectedly"
        )
        return 1
    print(f"claim_gate selftest: {len(cases) + shallow_total} fixtures behaved")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="claim basis gate")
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
        print(f"CLAIM {item['rule']}: {item['detail']}")
    if findings:
        print(f"claim_gate: {len(findings)} finding(s)")
        return 1

    doc, _ = _load(root)
    claims = (doc or {}).get("claims") or []
    by_level: dict[int, int] = {}
    for claim in claims:
        level = claim.get("level")
        if isinstance(level, int):
            by_level[level] = by_level.get(level, 0) + 1
    spread = ", ".join(f"L{k}={v}" for k, v in sorted(by_level.items()))
    print(f"claim_gate: {len(claims)} claim(s) ({spread})")
    # Printed whether or not it is empty: a rule that says nothing when it checked nothing is
    # indistinguishable from one that checked everything and found nothing.
    checked = [c for c in claims if c.get("commit")]
    skipped = notes.get("c5_not_checked") or []
    print(
        f"claim_gate: C5 verified the establishing commit of {len(checked) - len(skipped)} of "
        f"{len(checked)} claim(s)"
    )
    if skipped:
        reasons = sorted({reason for _, _, reason in skipped})
        # The `[name] SKIP` prefix is how `ci.sh` counts a check that did not run; printed in
        # the same shape as the other gates so the summary says "1 skipped check" instead of
        # implying this pass covered the commit ancestry.
        print(
            f"[claim_gate] SKIP C5 could not verify {len(skipped)} claim(s) because "
            f"{', '.join(reasons)}; a full clone answers this"
        )
    if not any(k >= 4 for k in by_level):
        print(
            "claim_gate: no claim reaches level 4, so every safety class renders Declared; "
            "that is the honest state until a board runs one"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
