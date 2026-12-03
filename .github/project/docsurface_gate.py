#!/usr/bin/env python3
"""xpert docs-surface gate — a generated page must come from the tree, on a clean checkout.

The compliance pages render a mirror that used to live under `workspace/` (gitignored),
so a clean clone had no data, the extension degraded to a notice, and the docs build
stayed green while the page said nothing (I10). The mirror is tracked now, which makes
absence a defect rather than an environment difference:

  D1 every required mirror file exists and nothing renders an empty page
  D2 standards.yml carries exactly the declared industries — a page missing one is drift
  D3 provenance.json pins the sha256 of every declared source, so editing a pack without
     re-running the generator is red even where ETL is absent and the C++ dump cannot run
  D4 every pack mirror has a claims and a sources section (an empty section is a page
     that promises evidence and shows none)
  D5 the extension reads the tracked mirror and has no degradation path left — the whole
     point is that a missing artefact fails the build instead of printing a notice

D5 is the rule that keeps this from silently reverting: re-adding `_degrade_note` and
calling it from a directive would restore the false green, and the string check catches
it in the same commit it is written.
"""

from __future__ import annotations

import hashlib
import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "docsurface.json"
import ast  # noqa: E402 - used only by the D5 check below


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


def _sha(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    mirror = root / str(doc.get("mirror") or "")
    sources = doc.get("sources") or []
    industries = doc.get("industries") or []
    failures: list[str] = []

    if not str(doc.get("mirror") or "").strip():
        failures.append("D1 no `mirror` is declared")
        return failures
    if not sources:
        failures.append("D3 `sources` is empty: provenance would pin nothing")
    if not industries:
        failures.append("D2 `industries` is empty: the standards page would claim nothing")

    # D1: the tracked mirror is present and not vacuous.
    for rel in doc.get("required_mirror_files") or []:
        path = mirror / rel
        if not path.exists():
            failures.append(f"D1 {path.relative_to(root)} is missing; run {doc.get('generator')}")

    standards = mirror / "standards.yml"
    packs_dir = mirror / "packs"

    # D2: the standards registry is complete.
    if standards.is_file():
        text = standards.read_text(encoding="utf-8")
        present = set(re.findall(r"^\s*-\s*id:\s*(\S+)", text, re.MULTILINE))
        for ind in industries:
            if ind not in present:
                failures.append(f"D2 standards.yml is missing industry {ind!r}")
        extra = sorted(present - set(industries))
        if extra:
            failures.append(f"D2 standards.yml names industries not declared here: {', '.join(extra)}")

    # D4: each pack mirror carries the sections the page renders.
    declared_packs = doc.get("packs") or []
    if not declared_packs:
        failures.append("D4 `packs` is empty: a deleted mirror would look like a smaller site")
    if packs_dir.is_dir():
        pack_files = sorted(packs_dir.glob("*.yml"))
        present = {p.stem for p in pack_files}
        for name in declared_packs:
            if name not in present:
                failures.append(
                    f"D4 declared pack {name!r} has no mirror file; run {doc.get('generator')}"
                )
        for name in sorted(present - set(declared_packs)):
            failures.append(f"D4 pack mirror {name!r} is not declared in docsurance.json here")
        for path in pack_files:
            text = path.read_text(encoding="utf-8")
            for section in ("claims:", "sources:", "standards:"):
                if section not in text:
                    failures.append(f"D4 {path.name}: no {section.rstrip(':')} section")
    elif declared_packs:
        failures.append(f"D4 {packs_dir.relative_to(root)} is missing")

    # D3: the mirror can be traced to the sources it claims.
    provenance = mirror / "provenance.json"
    if provenance.is_file():
        try:
            recorded = (json.loads(provenance.read_text(encoding="utf-8")).get("source_sha256")) or {}
        except json.JSONDecodeError as exc:
            failures.append(f"D3 provenance.json does not parse: {exc}")
            recorded = None
        if recorded is not None:
            for rel in sources:
                want = recorded.get(rel)
                if not want:
                    failures.append(f"D3 provenance.json does not record {rel}")
                    continue
                local = root / rel
                if not local.is_file():
                    failures.append(f"D3 {rel} is missing")
                elif _sha(local) != want:
                    failures.append(
                        f"D3 {rel} changed since the mirror was generated; "
                        f"run {doc.get('generator')} and commit the result"
                    )
            for rel in sorted(set(recorded) - set(sources)):
                failures.append(f"D3 provenance records {rel}, which is not a declared source")

    # D5: the extension reads the tracked mirror and cannot degrade.
    #
    # Prose is not evidence: the module docstring explains the history, so a substring
    # search for "degrade" would flag the very note that records why the path was removed.
    # This reads the syntax tree instead -- the shape of the code, not the words about it.
    ext = root / str(doc.get("extension") or "docs/sphinx/source/_ext/compliance.py")
    if not ext.is_file():
        failures.append(f"D5 {ext.relative_to(root)} is missing")
    else:
        try:
            tree = ast.parse(ext.read_text(encoding="utf-8"))
        except SyntaxError as exc:
            failures.append(f"D5 {ext.relative_to(root)} does not parse: {exc}")
            tree = None

        if tree is not None:
            funcs = {n.name: n for n in ast.walk(tree) if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef))}
            classes = {n.name for n in ast.walk(tree) if isinstance(n, ast.ClassDef)}

            if "_degrade_note" in funcs:
                failures.append(
                    f"D5 {ext.relative_to(root)} still defines _degrade_note; a missing mirror "
                    "must fail the build, not render a notice"
                )

            root_fn = funcs.get("_mirror_root")
            if root_fn is None:
                failures.append(f"D5 {ext.relative_to(root)} has no _mirror_root()")
            else:
                segment = ast.get_source_segment(ext.read_text(encoding="utf-8"), root_fn) or ""
                if "_data" not in segment:
                    failures.append(
                        f"D5 {ext.relative_to(root)}: _mirror_root() does not read the tracked "
                        "_data/ mirror"
                    )
                if "workspace" in segment:
                    failures.append(
                        f"D5 {ext.relative_to(root)}: _mirror_root() still reads workspace/"
                    )

            if "MissingMirror" not in classes:
                failures.append(
                    f"D5 {ext.relative_to(root)} has no MissingMirror; absence of the mirror must "
                    "raise instead of degrading"
                )
            else:
                # Some function must actually raise it, or the class is decoration.
                raises = [
                    n for n in ast.walk(tree)
                    if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "MissingMirror"
                ]
                if not raises:
                    failures.append(
                        f"D5 {ext.relative_to(root)} defines MissingMirror but never raises it"
                    )

    return failures


# --- selftest -------------------------------------------------------------

GOOD_EXT = """\
class MissingMirror(Exception):
    pass


def _require(text):
    raise MissingMirror(text)


def _mirror_root():
    return HERE / "_data" / "compliance"
"""


def _fixture(root: pathlib.Path, *, mirror=True, standards=None, packs=None, provenance=None,
             extension=None, sources=("src.hpp",)):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (root / "src.hpp").write_text("// pack\n", encoding="utf-8")
    src_sha = _sha(root / "src.hpp")

    m = root / "mirror"
    if mirror:
        (m / "packs").mkdir(parents=True, exist_ok=True)
        (m / "sources").mkdir(parents=True, exist_ok=True)
        (m / "standards.yml").write_text(
            standards if standards is not None
            else "industries:\n  - id: appliance\n  - id: industrial\n",
            encoding="utf-8")
        for name, text in (packs if packs is not None
                           else {"p.yml": "id: p\nstandards:\nclaims:\nsources:\n"}).items():
            (m / "packs" / name).write_text(text, encoding="utf-8")
        prov = provenance if provenance is not None else {"source_sha256": {s: src_sha for s in sources}}
        (m / "provenance.json").write_text(json.dumps(prov), encoding="utf-8")

    ext = root / "ext.py"
    ext.write_text(extension if extension is not None else GOOD_EXT, encoding="utf-8")

    (project / DATA).write_text(json.dumps({
        "schema": 1,
        "mirror": "mirror",
        "generator": ".github/project/docs/compliance.py",
        "sources": list(sources),
        "required_mirror_files": ["standards.yml", "packs", "sources", "provenance.json"],
        "extension": "ext.py",
        "industries": ["appliance", "industrial"],
        "packs": ["p"] if (packs is None or packs) else [],
    }, indent=2), encoding="utf-8")
    return root


def _fixture_extra_provenance(root: pathlib.Path):
    """Provenance that also pins a file nobody declared as a source."""
    _fixture(root)
    prov = root / "mirror" / "provenance.json"
    data = json.loads(prov.read_text(encoding="utf-8"))
    data["source_sha256"]["other.hpp"] = "0" * 64
    prov.write_text(json.dumps(data), encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="docsurface-"))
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
    print("docsurface_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        ("D1 a missing mirror fails", "is missing", lambda t: _fixture(t, mirror=False)),
        (
            "D2 a missing industry fails",
            "is missing industry",
            lambda t: _fixture(t, standards="industries:\n  - id: appliance\n"),
        ),
        (
            "D2 an undeclared industry fails",
            "not declared here",
            lambda t: _fixture(t, standards="industries:\n  - id: appliance\n  - id: industrial\n  - id: ghost\n"),
        ),
        (
            "D3 a stale source hash fails",
            "changed since the mirror was generated",
            lambda t: _fixture(t, provenance={"source_sha256": {"src.hpp": "0" * 64}}),
        ),
        (
            "D3 a source missing from provenance fails",
            "does not record",
            lambda t: _fixture(t, provenance={"source_sha256": {}}),
        ),
        (
            "D3 provenance naming a non-source fails",
            "not a declared source",
            lambda t: _fixture_extra_provenance(t),
        ),
        (
            "D4 a pack without claims fails",
            "no claims section",
            lambda t: _fixture(t, packs={"p.yml": "id: p\nstandards:\nsources:\n"}),
        ),
        (
            "D4 an empty pack directory fails",
            "a deleted mirror would look like a smaller site",
            lambda t: _fixture(t, packs={}),
        ),
        (
            "D4 a declared pack with no mirror fails",
            "has no mirror file",
            lambda t: _fixture(t, packs={"other.yml": "id: o\nstandards:\nclaims:\nsources:\n"}),
        ),
        (
            "D5 a restored degradation path fails",
            "still defines _degrade_note",
            lambda t: _fixture(t, extension="def _degrade_note(t):\n    pass\n"),
        ),
        (
            "D5 an extension pointing at workspace fails",
            "still reads workspace/",
            lambda t: _fixture(
                t,
                extension=GOOD_EXT.replace('/ "_data" / "compliance"', '/ "workspace" / "compliance"'),
            ),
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
        print(f"[docsurface] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    mirror = root / str(doc.get("mirror"))
    packs = len(list((mirror / "packs").glob("*.yml")))
    print(
        f"[docsurface] ok {packs} pack mirror(s), "
        f"{len(doc.get('industries') or [])} industri(es), "
        f"{len(doc.get('sources') or [])} pinned source(s)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
