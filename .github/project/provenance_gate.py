#!/usr/bin/env python3
"""provenance gate -- a pointer in a manifest has to point at something that carries it.

G11, G14 and G16 are three ledger rows describing one defect. The conformance framework
checks that `claims[].artifact`, `claims[].falsifier` and `sources[].id` are **non-empty**,
and stops there. Three separate reasons that was thinner than it read:

  * `.github/project/docs/compliance.py --check` printed "release-level check OK" while
    looking only for the literal strings `claims:` and `sources:` in each mirror file. It
    never parsed an entry, so an empty artifact was invisible on the online path too --
    the docstring promised more than the code did, which is the defect this whole layer of
    gates exists to refuse;
  * the C++ check that does exist (`conformance.hpp`) runs in the Tests job, which needs
    `:beer:` in the commit message, so an ordinary push never ran it;
  * and even a run of it would only ask "is this string empty", never "does the thing this
    string names exist, get read, and carry the number the sentence states".

The last one is I13. `"rule parity 5000 committed cases, 0 mismatches"` sat over a CSV whose
row count nothing compared to 5000; it holds 5000 today, by luck, and a stale coverage report
still in this tree shows the same line once written `>= 61172`.

So this gate reads the mirror -- the generated export of every `PackManifest` -- and asks the
questions the emptiness check cannot:

  P1  every claim is filled in and its `artifact` resolves to a real path in the repository
  P2  the artifact is read: a compiled test glob matches it, or a file under test_package/,
      src/ or include/ names it and is not the manifest that declares the claim
  P3  a count stated in the claim text is the artifact's own size (csv/tsv/json/jsonl), so
      the sentence and the file cannot disagree
  P4  a source is provenance, not a bibliography: `type` and `confidence` come from the
      declared vocabularies, and anything that is not `model_knowledge` carries url,
      accessed_on, license_note and used_for
  P5  the mirror is an export, not a second opinion: one pinned header holds every claim of
      a pack verbatim, and that same header names its artifacts and falsifiers
  P6  the artifact and the evidence that proves the claim are the same thing. P2 asks whether
      anything reads the artifact; this asks whether what reads it is what `claim-basis.json`
      calls the proof, at the level the claim states

P2 and P3 abstain on claims they cannot judge -- no reader, no stated count -- and the gate
prints how many it abstained on. "4 claims checked" and "4 claims, 3 of which there was
nothing to check" are different statements and only one of them is true here.

Usage:
  provenance_gate.py [--check | --selftest] [--root DIR]

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
PROJECT = pathlib.Path(".github") / "project"
CONFIG = "provenance.json"

FIELDS = ("claim", "artifact", "falsifier")
SOURCE_FIELDS = ("id", "type", "title", "url", "accessed_on", "license_note", "used_for", "confidence")


def _f(rule: str, detail: str) -> dict:
    return {"rule": rule, "detail": detail}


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


def _unquote(value: str) -> str:
    value = value.strip()
    if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
        try:
            return json.loads(value)
        except json.JSONDecodeError:
            return value[1:-1]
    return value


def _mirror_packs(root: pathlib.Path, rel: str) -> list[tuple[str, dict]]:
    """(pack id, flattened mirror) -- the mirror is shallow YAML from a fixed generator."""
    packs: list[tuple[str, dict]] = []
    directory = root / rel if rel else None
    if directory is None or not directory.is_dir():
        return packs
    for path in sorted(directory.glob("*.yml")):
        data: dict = {"claims": [], "sources": [], "evidence": {}}
        section = None
        for raw in path.read_text(encoding="utf-8").splitlines():
            line = raw.rstrip()
            if not line or line.lstrip().startswith("#"):
                continue
            if not line.startswith(" ") and ":" in line:
                key, _, value = line.partition(":")
                key, value = key.strip(), _unquote(value)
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
                    data[section].append({k.strip(): _unquote(v)})
                else:
                    data[section].append(_unquote(item))
                continue
            if ":" in stripped:
                k, _, v = stripped.partition(":")
                if section == "evidence":
                    data["evidence"][k.strip()] = _unquote(v)
                elif data[section] and isinstance(data[section][-1], dict):
                    data[section][-1][k.strip()] = _unquote(v)
        packs.append((str(data.get("id") or path.stem), data))
    return packs


def _records(claims: list) -> list[dict]:
    out = []
    for item in claims or []:
        if isinstance(item, dict):
            out.append({k: str(item.get(k) or "").strip() for k in FIELDS})
        else:
            out.append({"claim": str(item).strip(), "artifact": "", "falsifier": ""})
    return out


def _sources(items: list) -> list[dict]:
    out = []
    for item in items or []:
        if isinstance(item, dict):
            out.append({k: str(item.get(k) or "").strip() for k in SOURCE_FIELDS})
        else:
            out.append({k: "" for k in SOURCE_FIELDS} | {"id": str(item).strip()})
    return out


def _pinned(root: pathlib.Path, rel: str):
    """The headers the mirror was generated from, as rel -> text."""
    path = root / rel if rel else None
    try:
        doc = json.loads(path.read_text(encoding="utf-8")) if path else {}
    except FileNotFoundError:
        return None, f"{rel} is missing"
    except (json.JSONDecodeError, OSError) as exc:
        return None, f"{rel} cannot be read: {exc}"
    hashes = doc.get("source_sha256") if isinstance(doc, dict) else None
    if not isinstance(hashes, dict) or not hashes:
        return None, f"{rel} pins no header"
    texts = {}
    for key in hashes:
        header = root / str(key)
        if header.is_file():
            texts[str(key)] = header.read_text(encoding="utf-8", errors="replace")
    if not texts:
        return None, f"{rel} pins only headers that are not in this tree"
    return texts, None


def _counts(text: str, cfg: dict) -> list[tuple[int, str]]:
    """(number, noun) for every count the claim states, e.g. '5000 committed cases'."""
    nouns_en = [str(n) for n in cfg.get("nouns_en") or []]
    nouns_cjk = [str(n) for n in cfg.get("nouns_cjk") or []]
    found: list[tuple[int, str]] = []
    if nouns_en:
        pattern = re.compile(
            r"(\d[\d,]*)\s+(?:[^\s,]+\s+){0,3}?(?:" + "|".join(re.escape(n) for n in nouns_en) + r")\b"
        )
        for match in pattern.finditer(text):
            found.append((int(match.group(1).replace(",", "")), match.group(0).split()[-1]))
    for noun in nouns_cjk:
        for match in re.finditer(r"(\d[\d,]*)\s*" + re.escape(noun), text):
            found.append((int(match.group(1).replace(",", "")), noun))
    return found


def _size(path: pathlib.Path, header_rows: dict) -> int | None:
    if not path.is_file():
        return None
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    suffix = path.suffix.lower()
    if suffix in (".csv", ".tsv"):
        lines = [line for line in text.splitlines() if line.strip()]
        return max(len(lines) - int(header_rows.get(suffix, 0)), 0)
    if suffix == ".jsonl":
        return len([line for line in text.splitlines() if line.strip()])
    if suffix == ".json":
        try:
            data = json.loads(text)
        except json.JSONDecodeError:
            return None
        return len(data) if isinstance(data, list) else None
    return None


def _readers(root: pathlib.Path, cfg: dict, artifact: str, claim_text: str, declare_in: set[str]) -> list[str]:
    """Who reads this artifact. The manifest that declares it is not a reader of it."""
    hits: set[str] = set()
    for pattern in cfg.get("compiled_globs") or []:
        if pathlib.PurePosixPath(artifact).match(str(pattern)):
            hits.add(f"<compiled by {pattern}>")
    base = artifact.rstrip("/").rsplit("/", 1)[-1]
    inside = artifact.rstrip("/") + "/"
    suffixes = {str(s).lower() for s in cfg.get("reader_suffixes") or []}
    # Build output is not evidence: those files exist on the machine that ran cmake and on no
    # clone, so counting them makes P2 answer a question about the host.
    skip = {str(d) for d in cfg.get("reader_skip_dirs") or []}
    for name in cfg.get("reader_roots") or []:
        directory = root / str(name)
        if not directory.is_dir():
            continue
        for path in sorted(directory.rglob("*")):
            if not path.is_file():
                continue
            rel = path.relative_to(root).as_posix()
            if skip & set(path.relative_to(root).parts):
                continue
            # the artifact does not read itself, and the manifest that declares the claim is
            # the claim's home rather than its evidence
            if rel == artifact or rel.startswith(inside) or rel in declare_in:
                continue
            if path.suffix.lower() not in suffixes and path.name != "CMakeLists.txt":
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            if claim_text and claim_text in text:
                continue
            if artifact in text or base in text:
                hits.add(rel)
    return sorted(hits)


def _evidence(root: pathlib.Path) -> dict[tuple[str, str], dict]:
    """(pack, claim text) -> its claim-basis entry, keyed the way claim_gate C7 keys it.

    The key used to be the claim text alone, which was correct only while every claim
    string was unique to one pack. F2 domains legitimately share wording -- "conservative
    fallback" is the same claim in every skeleton -- so the text-only index resolved each
    of them to whichever pack happened to be last in the file, and P6 passed by ordering
    rather than by evidence until a batch with different evidence pointers landed.
    """
    try:
        doc = json.loads((root / PROJECT / "claim-basis.json").read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return {}
    out: dict[tuple[str, str], dict] = {}
    for claim in doc.get("claims") or []:
        subject = claim.get("subject") or {}
        pack = subject.get("pack")
        value = subject.get("value")
        if pack and value:
            out[(str(pack), str(value))] = claim
    return out


def _correspondence(root: pathlib.Path, pack_id: str, claim: dict, basis: dict[tuple[str, str], dict]):
    """P6 findings + whether the rule decided or abstained for this claim."""
    entry = basis.get((pack_id, claim["claim"]))
    artifact = claim["artifact"]
    if entry is None:
        # C7 owns "a manifest claim with no claim-basis entry"; P6 must not restate it, and
        # must not read silence as agreement either.
        return [], False
    test = entry.get("test") or {}
    file = str(test.get("file") or "")
    if not file:
        return [], False
    if not (root / file).is_file():
        return [
            _f(
                "P6",
                f"{pack_id}: claim {claim['claim']!r} is proved by {file!r}, which is not in the tree",
            )
        ], True
    if artifact == file:
        return [], True
    body = (root / file).read_text(encoding="utf-8", errors="replace")
    # The full path is not what a test says: `parity_test.cpp` builds it from RESOURCES_PATH
    # and a literal file name, so the test names the artifact the way a reader would.
    if artifact in body or artifact.rstrip("/").rsplit("/", 1)[-1] in body:
        return [], True
    return [
        _f(
            "P6",
            f"{pack_id}: claim {claim['claim']!r} names artifact {artifact!r}, while "
            f"{PROJECT / 'claim-basis.json'} says the proof is {file!r} -- and that file never "
            f"mentions the artifact. Two pointers, two things: a reader cannot tell which one "
            f"the claim rests on",
        )
    ], True


def check(root: pathlib.Path):
    cfg, err = _load(root)
    if cfg is None:
        return [_f("P0", str(err))], {}

    notes = {
        "packs": 0,
        "claims": 0,
        "sources": 0,
        "read": 0,
        "counted": 0,
        "no_count": 0,
        "model_knowledge": 0,
        "corroborated": 0,
        "no_correspondence": 0,
    }
    findings: list[dict] = []

    packs = _mirror_packs(root, str(cfg.get("mirror") or ""))
    if not packs:
        findings.append(
            _f("P1", f"{cfg.get('mirror')!r} holds no pack mirror; a gate with no data cannot see a claim")
        )
        return findings, notes
    notes["packs"] = len(packs)

    pins, pin_err = _pinned(root, str(cfg.get("header_pins") or ""))
    if pins is None:
        findings.append(_f("P5", f"{pin_err}; the mirror cannot be traced back to a header"))

    vocab = cfg.get("sources") or {}
    basis = _evidence(root)
    header_rows = cfg.get("count", {}).get("header_rows") or {}

    for pack_id, data in packs:
        claims = _records(data.get("claims"))
        notes["claims"] += len(claims)

        # P5 first: the headers that declare this pack are also what P2 must not count as
        # readers of it, so the answer is needed before the per-claim rules run.
        holders: set[str] = set()
        # P5 asks for the whole entry, not just the sentence: a header that carries the claim
        # text but not the artifact or the falsifier next to it is a header that was edited
        # separately from the mirror, and the mirror is then a second source of truth.
        must = [(field, claim[field]) for claim in claims for field in FIELDS if claim[field]]
        if pins is not None:
            if not must:
                findings.append(
                    _f("P1", f"{pack_id}: declares no claim text; an unnamed claim backs nothing")
                )
            else:
                holders = {
                    rel for rel, text in pins.items() if pack_id in text and all(v in text for _, v in must)
                }
                if not holders:
                    absent = [(field, value) for field, value in must if not any(value in t for t in pins.values())]
                    if absent:
                        field, value = absent[0]
                        findings.append(
                            _f(
                                "P5",
                                f"{pack_id}: the mirror's {field} {value!r} appears in no pinned header "
                                f"-- the export has drifted from the code it claims to export",
                            )
                        )
                    else:
                        findings.append(
                            _f(
                                "P5",
                                f"{pack_id}: each of its entries is in some pinned header but no single "
                                f"header declares them all, so the mirror is not the export of one "
                                f"manifest()",
                            )
                        )

        for claim in claims:
            name = claim["claim"] or "<empty>"
            for field in FIELDS:
                if not claim[field]:
                    findings.append(
                        _f(
                            "P1",
                            f"{pack_id}: claim {name!r} has no {field}; conformance.hpp refuses this "
                            f"too, but only in the Tests job, which needs `:beer:` to run",
                        )
                    )
            artifact = claim["artifact"]
            if not artifact:
                continue
            pure = pathlib.PurePosixPath(artifact)
            if pure.is_absolute() or ".." in pure.parts:
                findings.append(
                    _f(
                        "P1",
                        f"{pack_id}: artifact {artifact!r} points outside the repository; evidence "
                        f"that is not in the tree cannot be checked out",
                    )
                )
                continue
            if not (root / artifact).exists():
                findings.append(
                    _f(
                        "P1",
                        f"{pack_id}: artifact {artifact!r} does not exist; the claim's evidence is a "
                        f"path, not a thing",
                    )
                )
                continue

            readers = _readers(root, cfg, artifact, claim["claim"], holders)
            if readers:
                notes["read"] += 1
            else:
                findings.append(
                    _f(
                        "P2",
                        f"{pack_id}: nothing reads artifact {artifact!r} -- no compiled test matches "
                        f"it and no file under {', '.join(str(r) for r in cfg.get('reader_roots') or [])} "
                        f"names it, so it backs the claim by proximity",
                    )
                )

            wanted = _counts(claim["claim"], cfg.get("count") or {})
            if not wanted:
                notes["no_count"] += 1
                continue
            agreed = True
            for number, noun in wanted:
                size = _size(root / artifact, header_rows)
                if size is None:
                    agreed = False
                    findings.append(
                        _f(
                            "P3",
                            f"{pack_id}: claim says {number} {noun} but {artifact!r} is not a countable "
                            f"file (csv/tsv/json/jsonl), so the number in the sentence is unchecked",
                        )
                    )
                elif size != number:
                    agreed = False
                    findings.append(
                        _f(
                            "P3",
                            f"{pack_id}: claim says {number} {noun} and {artifact!r} holds {size}; the "
                            f"number in the sentence is not the number in the file (I13)",
                        )
                    )
            if agreed:
                notes["counted"] += 1

        for claim in claims:
            found, decided = _correspondence(root, pack_id, claim, basis)
            findings.extend(found)
            if decided:
                notes["corroborated"] += 1
            elif claim["claim"]:
                notes["no_correspondence"] += 1

        for source in _sources(data.get("sources")):
            notes["sources"] += 1
            who = f"{pack_id}: source {source['id'] or '<unnamed>'!r}"
            if not source["id"]:
                findings.append(_f("P4", f"{pack_id}: a source has no id; nothing can cite it"))
            if source["type"] not in (vocab.get("type") or []):
                findings.append(
                    _f(
                        "P4",
                        f"{who} declares type {source['type']!r}, which is not one of "
                        f"{', '.join(str(t) for t in vocab.get('type') or [])}",
                    )
                )
            if source["confidence"] not in (vocab.get("confidence") or []):
                findings.append(
                    _f(
                        "P4",
                        f"{who} declares confidence {source['confidence']!r}, which is not one of "
                        f"{', '.join(str(c) for c in vocab.get('confidence') or [])}",
                    )
                )
            if source["type"] == vocab.get("self_evident"):
                # No address by nature. Printed as a number rather than passed over: a claim
                # resting on model knowledge rests on this repository's own say-so.
                notes["model_knowledge"] += 1
                continue
            if source["type"] in (vocab.get("type") or []):
                for field in vocab.get("reachable_required") or []:
                    if not source[str(field)]:
                        findings.append(
                            _f(
                                "P4",
                                f"{who} is a {source['type']} with no {field}; a {source['type']} this "
                                f"repository cannot reach is a citation, not a source",
                            )
                        )
                url = source["url"]
                if url and not url.startswith(("http://", "https://")):
                    findings.append(
                        _f("P4", f"{who} carries url {url!r}, which is not an address")
                    )

    return findings, notes


# --- selftest -------------------------------------------------------------

PACK = "fixture_rule"
HEADER = "include/xpert/examples/fixture.hpp"
ARTIFACT = "test_package/resources/cases.csv"
READER = "test_package/test/unit/fixture_test.cpp"
COUNTED = "fixture parity 3 committed cases, 0 mismatches"
UNCOUNTED = "fixture conservative fallback"
FALSIFIER = "反向变异必须被捕获"


def _fixture(
    root: pathlib.Path,
    *,
    claim: str = COUNTED,
    artifact: str = ARTIFACT,
    falsifier: str = FALSIFIER,
    mirror_claim: str | None = None,
    header: str | None = None,
    reader: bool = True,
    reader_text: str | None = None,
    evidence_file: str | None = None,
    exists: bool = True,
    rows: int = 3,
    source: dict | None = None,
    pins: bool = True,
    mirror: bool = True,
    extra: dict | None = None,
):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    # The real config, not a copy of its shape: a fixture that restates the schema keeps
    # passing after the schema moves, which is how a selftest rots into decoration.
    (project / CONFIG).write_text((HERE / CONFIG).read_text(encoding="utf-8"), encoding="utf-8")

    if mirror:
        lines = [
            f"# manifest mirror for pack '{PACK}' (generated by gen_compliance.py)",
            f"id: {PACK}",
            "version: 0.1.0",
            "safety_class: NotApplicable",
            "fidelity: Skeleton",
            "validity: Unverified",
            "evidence:",
            "  safety_class: Declared",
            "standards:",
            "thresholds:",
            "claims:",
            f"  - claim: {claim if mirror_claim is None else mirror_claim}",
            f"    artifact: {artifact}",
            f"    falsifier: {falsifier}",
            "sources:",
        ]
        chosen = source if source is not None else {
            "id": "fixture_source",
            "type": "model_knowledge",
            "title": "fixture assumption",
            "confidence": "low",
        }
        first = True
        for key in SOURCE_FIELDS:
            value = str(chosen.get(key) or "")
            if not value:
                continue
            lines.append(f"  - {key}: {value}" if first else f"    {key}: {value}")
            first = False
        target = root / "docs" / "sphinx" / "source" / "_data" / "compliance" / "packs" / f"{PACK}.yml"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text("\n".join(lines) + "\n", encoding="utf-8")

    if header is None:
        header = f'    "{PACK}"\n    {{"{claim}", "{artifact}", "{falsifier}"}},\n'
    hp = root / HEADER
    hp.parent.mkdir(parents=True, exist_ok=True)
    hp.write_text(header, encoding="utf-8")

    basis = root / PROJECT / "claim-basis.json"
    basis.write_text(
        json.dumps(
            {
                "schema": 1,
                "claims": [
                    {
                        "id": "fixture-claim",
                        "text": claim,
                        "level": 2,
                        "gate": "provenance_gate.py:P6",
                        "subject": {"pack": PACK, "field": "claims", "value": claim},
                        "test": {"file": evidence_file if evidence_file is not None else READER,
                                 "anchor": "TEST(X, Y)"},
                    }
                ],
            }
        ),
        encoding="utf-8",
    )

    if pins:
        pin = root / "docs" / "sphinx" / "source" / "_data" / "compliance" / "provenance.json"
        pin.parent.mkdir(parents=True, exist_ok=True)
        pin.write_text(json.dumps({"source_sha256": {HEADER: "0" * 64}}), encoding="utf-8")

    if artifact and exists:
        ap = root / artifact
        if artifact == ARTIFACT:
            content = "header\n" + "".join(f"row{i}\n" for i in range(rows))
        elif artifact == READER:
            content = "// compiled test\nTEST(X, Y) {}\n"
        else:
            content = "".join(f"line{i}\n" for i in range(rows))
        ap.parent.mkdir(parents=True, exist_ok=True)
        ap.write_text(content, encoding="utf-8")

    for rel, text in (extra or {}).items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    if reader:
        rp = root / READER
        rp.parent.mkdir(parents=True, exist_ok=True)
        text = reader_text if reader_text is not None else f"// reads {pathlib.PurePosixPath(artifact).name}\n"
        rp.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, build) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="provenance-"))
    try:
        build(tmp)
        findings, _ = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f["detail"] for f in findings) if marker else not findings
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        for f in findings:
            print(f"        got {f['rule']}: {f['detail']}")
        if not findings:
            print("        got nothing")
    return hit


def _two_pack_basis(*entries) -> str:
    """A claim-basis.json where two packs declare the same claim text.

    Each entry is `(pack, test_file, last)`; `last=True` puts it at the end of the file,
    which is what the old text-keyed index resolved to regardless of which pack was asking.
    """
    claims = []
    for pack, test_file, last in entries:
        claims.append(
            {
                "id": f"{pack}-shared-claim",
                "text": UNCOUNTED,
                "level": 2,
                "gate": "provenance_gate.py:P6",
                "subject": {"pack": pack, "field": "claims", "value": UNCOUNTED},
                "test": {"file": test_file, "anchor": "TEST(X, Y)"},
                "_last": last,
            }
        )
    claims.sort(key=lambda c: (not c["_last"], c["_last"]))
    for claim in claims:
        claim.pop("_last")
    return json.dumps({"schema": 1, "claims": claims})


def selftest() -> int:
    print("provenance_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "P1 an artifact that is not there fails",
            "does not exist",
            lambda t: _fixture(t, claim=UNCOUNTED, artifact="test_package/resources/nope.csv", exists=False),
        ),
        (
            "P1 an artifact outside the repository fails",
            "points outside the repository",
            lambda t: _fixture(t, claim=UNCOUNTED, artifact="../outside.csv", exists=False),
        ),
        (
            "P1 an empty artifact fails",
            "has no artifact",
            lambda t: _fixture(t, claim=UNCOUNTED, artifact=""),
        ),
        (
            "P1 an empty falsifier fails",
            "has no falsifier",
            lambda t: _fixture(t, claim=UNCOUNTED, falsifier=""),
        ),
        (
            "P2 an artifact nothing reads fails",
            "nothing reads artifact",
            lambda t: _fixture(t, reader=False),
        ),
        (
            "P2 the manifest that declares the claim is not a reader of it",
            "nothing reads artifact",
            lambda t: _fixture(t, reader_text=f'// {COUNTED} over {ARTIFACT}\n'),
        ),
        (
            "P2 a compiled test is read by definition",
            "",
            lambda t: _fixture(t, claim=UNCOUNTED, artifact=READER, reader=False),
        ),
        (
            "P2 a reader that only exists because someone ran cmake is not a reader",
            "nothing reads artifact",
            lambda t: _fixture(
                t,
                reader=False,
                extra={"test_package/build/x/DependInfo.cmake": f"# reads {ARTIFACT}\n"},
            ),
        ),
        (
            "P3 the number in the sentence is the number in the file",
            "",
            lambda t: _fixture(t, claim="fixture parity 5 committed cases", rows=5),
        ),
        (
            "P3 a sentence and a file that disagree fail",
            "holds 4",
            lambda t: _fixture(t, claim="fixture parity 3 committed cases", rows=4),
        ),
        (
            "P3 a count over an uncountable artifact fails",
            "not a countable file",
            lambda t: _fixture(t, claim="fixture 3 cases", artifact="test_package/resources/notes.txt"),
        ),
        (
            "P3 a claim that states no count abstains instead of guessing",
            "",
            lambda t: _fixture(t, claim=UNCOUNTED),
        ),
        (
            "P4 a confidence outside the vocabulary fails",
            "which is not one of",
            lambda t: _fixture(
                t,
                source={"id": "s", "type": "model_knowledge", "title": "t", "confidence": "certain"},
            ),
        ),
        (
            "P4 a vendor manual with no address fails",
            "with no url",
            lambda t: _fixture(t, source={"id": "s", "type": "vendor_manual", "title": "t", "confidence": "high"}),
        ),
        (
            "P4 a reachable source with url but no access date fails",
            "with no accessed_on",
            lambda t: _fixture(
                t,
                source={
                    "id": "s",
                    "type": "paper",
                    "title": "t",
                    "url": "https://example.com/p.pdf",
                    "confidence": "high",
                },
            ),
        ),
        (
            "P4 model_knowledge needs no address",
            "",
            lambda t: _fixture(
                t, source={"id": "s", "type": "model_knowledge", "title": "t", "confidence": "medium"}
            ),
        ),
        (
            "P6 a claim string two packs share resolves to this pack's own evidence",
            "",
            # Every F2 skeleton declares "conservative fallback", so the text is not an
            # identity. The decoy entry for another pack is written last, which is exactly
            # the ordering that made the text-keyed index pass by luck.
            lambda t: _fixture(
                t,
                claim=UNCOUNTED,
                extra={
                    str(PROJECT / "claim-basis.json"): _two_pack_basis(
                        (PACK, READER, False),
                        ("other_rule", "test_package/test/unit/other_test.cpp", True),
                    ),
                    "test_package/test/unit/other_test.cpp": "// unrelated\n",
                },
            ),
        ),
        (
            "P6 the same shared claim fails when this pack's own evidence is elsewhere",
            "never mentions the artifact",
            lambda t: _fixture(
                t,
                claim=UNCOUNTED,
                extra={
                    str(PROJECT / "claim-basis.json"): _two_pack_basis(
                        (PACK, "test_package/test/unit/other_test.cpp", False),
                        ("other_rule", READER, True),
                    ),
                    "test_package/test/unit/other_test.cpp": "// unrelated\n",
                },
            ),
        ),
        (
            "P6 an artifact the claim-basis evidence never names fails",
            "never mentions the artifact",
            # The reader that satisfies P2 and the file claim-basis calls the proof are
            # deliberately different files: that gap is what P6 exists to see.
            lambda t: _fixture(
                t,
                claim="fixture parity 3 cases, 0 mismatches",
                extra={"test_package/test/unit/other_test.cpp": "// unrelated\n"},
                evidence_file="test_package/test/unit/other_test.cpp",
            ),
        ),
        (
            "P6 an artifact the evidence names by file name passes",
            "",
            lambda t: _fixture(
                t,
                claim="fixture parity 3 cases, 0 mismatches",
                reader_text='// reads "/cases.csv"\n',
            ),
        ),
        (
            "P6 evidence that is not in the tree fails",
            "which is not in the tree",
            lambda t: _fixture(t, claim="fixture parity 3 cases", evidence_file="test_package/test/unit/ghost.cpp"),
        ),
        (
            "P5 a sentence no pinned header carries fails",
            "the mirror's claim",
            lambda t: _fixture(t, mirror_claim="hand written claim"),
        ),
        (
            "P5 a header that carries the claim but not its falsifier fails",
            "the mirror's falsifier",
            lambda t: _fixture(t, header=f'    "{PACK}"\n    {{"{COUNTED}", "{ARTIFACT}"}},\n'),
        ),
        (
            "P5 a header that carries the claim but not its artifact fails",
            "the mirror's artifact",
            lambda t: _fixture(t, header=f'    "{PACK}"\n    {{"{COUNTED}", "{FALSIFIER}"}},\n'),
        ),
        (
            "P5 a mirror that cannot be traced to a header fails",
            "is missing",
            lambda t: _fixture(t, pins=False),
        ),
        (
            "P1 an absent mirror fails rather than passing on no data",
            "holds no pack mirror",
            lambda t: _fixture(t, mirror=False),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main(argv: list[str]) -> int:
    if "--selftest" in argv:
        return selftest()

    root = pathlib.Path(".")
    for i, arg in enumerate(argv):
        if arg == "--root" and i + 1 < len(argv):
            root = pathlib.Path(argv[i + 1])
    root = root.resolve()

    findings, notes = check(root)
    if findings:
        print(f"[provenance] FAIL {len(findings)} problem(s)")
        for finding in findings:
            print(f"  {finding['rule']} {finding['detail']}")
        return 1
    if not notes:
        print("[provenance] FAIL cannot run")
        return 2
    print(
        f"[provenance] ok {notes['packs']} pack(s), {notes['claims']} claim(s), "
        f"{notes['sources']} source(s): every artifact resolves and is read "
        f"({notes['read']}/{notes['claims']}); P3 counted {notes['counted']} claim(s) and abstained "
        f"on {notes['no_count']} (no count stated); {notes['model_knowledge']} source(s) rest on "
        f"model_knowledge alone and carry no address by design; "
        f"P6 corroborated {notes['corroborated']} claim(s) against claim-basis.json and abstained "
        f"on {notes['no_correspondence']} (no test evidence to compare)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
