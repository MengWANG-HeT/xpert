#!/usr/bin/env python3
"""xpert domain-page gate — G15's "页面同构", which had no executor.

The plan requires ten domain pages to be isomorphic (section 7.3's eight-item template).
Nothing checked it, and the three pages that existed had already drifted apart:

    template     "Decision cascade (rule engine)" ... "Disclaimer and \\"may not say\\""
    washing      "Decision cascade (rule engine)" ... "Disclaimer"
    dryer        "Decision cascade" ... "Thresholds and constraints" ... "Disclaimer"

A reader comparing two domains had no fixed place to look, and a page missing a whole section
was indistinguishable from a page that had one. This gate reads the heading sequence out of
every page under `docs/sphinx/source/examples` and compares it to the canonical sequence in
`domain_page.json`, in order.

Rules:

  R1  a checked page carries exactly the canonical sequence for its level, in order
  R2  `pending` names pages that exist -- a rename must not silently drop a page out of
      the check, which is how an exemption turns into a hole
  R3  every checked page renders the fidelity banner (`.. domain-banner::`), because the
      mirror is the single source of truth for fidelity and a hand-written banner is the
      drift `domain_gate` exists to stop
  R4  every F2 page renders the dual-engine table (`.. domain-coexistence::`)
  R6  every F2 page draws its prior distribution (`.. domain-prior::`) -- plan 7.2 requires a
      uniform-prior figure per domain, and "the page shows one" was another sentence with no
      executor until this rule existed
  R5  every checked page carries each required phrase in `required_phrases`, because a page
      can have all ten headings and still imply accuracy it has never measured (DoD 7)

`pending` is a counted debt, not a silent exemption: the summary prints how many pages were
not checked, and the list is exact. When it empties, ten pages are isomorphic and the number
stops being printed. `--selftest` pins every rule with a fixture that must go red.

Exit: 0 clean, 1 findings, 2 cannot run (config absent or unparseable).
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys
import tempfile

CONFIG = pathlib.Path(__file__).with_name("domain_page.json")
ROOT = pathlib.Path(__file__).resolve().parents[2]

# A section heading is a non-empty line followed by a run of 3+ dashes. The document title uses
# `=` and is not a section; restricting to `-` is what makes "the page has ten sections" a fact
# rather than a count that includes the title. A page that renamed a section's underline would
# report that section missing, which is the intended answer.
_UNDERLINE = re.compile(r"^-{3,}$")
# The template's title is literally `<Title>: an F2 example`; a placeholder is not a section.
_TITLE_PLACEHOLDER = re.compile(r"^<[^>]+>")


def _sections(text: str) -> list[str]:
    lines = text.splitlines()
    out: list[str] = []
    for i, line in enumerate(lines[:-1]):
        stripped = line.strip()
        if not stripped or stripped.startswith(".."):
            continue
        underline = lines[i + 1].strip()
        if not _UNDERLINE.match(underline):
            continue
        if _TITLE_PLACEHOLDER.match(stripped):
            continue
        out.append(stripped)
    return out


def _level(name: str, doc: dict) -> str:
    return (doc.get("level_by_page") or {}).get(name, "f2")


def _expected(doc: dict, level: str) -> list[str]:
    """The canonical sequence for a level, with any extras where the data says they go.

    This used to name `Learning demonstration` in code and splice the extras after it. That is
    a heading from the data living in the rule that checks the data, so the sequence and its
    gate disagreed the moment the shared section list changed -- and it did, when `Behaviour
    comparison` moved into the shared set and pushed the learning section off the end. The
    anchor is data now: `extras_after` names the section the extras follow, and its absence
    means "append", which is what a section that is not shared by all ten pages should be.
    """
    canon = doc.get("canonical") or {}
    base = list(canon.get("f2") or [])
    if level != "f1":
        return base
    extras = list(canon.get("f1_extra") or [])
    if not extras:
        return base
    anchor = canon.get("extras_after")
    if anchor in base:
        at = base.index(anchor) + 1
        base[at:at] = extras
    else:
        base.extend(extras)
    return base


def _findings(root: pathlib.Path, doc: dict) -> tuple[list[str], int, int]:
    """Return (findings, checked, pending_seen)."""
    pages_dir = root / doc.get("pages", "docs/sphinx/source/examples")
    pending = set(doc.get("pending") or [])
    if not pages_dir.is_dir():
        return [f"{pages_dir} is not a directory; the page set cannot be read"], 0, 0

    findings: list[str] = []
    checked = 0
    pending_seen = 0

    available = {p.name for p in sorted(pages_dir.glob("*.rst"))}
    for name in sorted(pending):
        if name not in available:
            findings.append(
                f"{name}: listed as pending but not present; a rename silently removes a page from the "
                f"check, which is an exemption that turned into a hole"
            )

    for path in sorted(pages_dir.glob("*.rst")):
        name = path.name
        if name in pending:
            pending_seen += 1
            continue
        # `_domain_template.rst` is not published (it is `:orphan:`), but it is the shape the ten
        # pages are copied from, so a template that drifts is a drift in all of them: it is checked
        # like any other page rather than skipped.
        text = path.read_text(encoding="utf-8")
        level = _level(name, doc)
        expected = _expected(doc, level)
        actual = _sections(text)
        checked += 1

        if actual != expected:
            missing = [s for s in expected if s not in actual]
            extra = [s for s in actual if s not in expected]
            if missing:
                findings.append(f"{name}: missing section(s) {missing}")
            if extra:
                findings.append(f"{name}: unexpected section(s) {extra}")
            if not missing and not extra:
                findings.append(
                    f"{name}: the canonical sections are all present but out of order; a fixed shape is the "
                    f"only thing that makes two domains comparable"
                )

        if ".. domain-banner::" not in text:
            findings.append(
                f"{name}: no `.. domain-banner::`; a hand-written fidelity banner is the drift the "
                f"compliance mirror exists to prevent"
            )
        if level != "f1" and ".. domain-coexistence::" not in text:
            findings.append(f"{name}: no `.. domain-coexistence::`; plan 7.2 requires the dual-engine statement")
        if level != "f1" and ".. domain-prior::" not in text:
            findings.append(
                f"{name}: no `.. domain-prior::`; plan 7.2 requires the uniform-prior figure, and a page "
                f"without the directive shows no distribution at all"
            )

        for phrase in (doc.get("required_phrases") or {}).get(level) or []:
            if not any(alt.lower() in text.lower() for alt in phrase.get("any") or []):
                findings.append(
                    f"{name}: does not state {phrase['id']!r} ({phrase.get('why', 'required phrase')})"
                )

    return findings, checked, pending_seen


def check(root: pathlib.Path) -> int:
    try:
        doc = json.loads(CONFIG.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as e:
        print(f"[domain-page] cannot run: {CONFIG.name}: {e}")
        return 2

    findings, checked, pending_seen = _findings(root, doc)
    if findings:
        print(f"[domain-page] {len(findings)} finding(s) over {checked} checked page(s)")
        for f in findings:
            print(f"  - {f}")
        return 1
    suffix = f", {pending_seen} pending (not checked)" if pending_seen else ""
    print(f"[domain-page] ok {checked} page(s) isomorphic{suffix}")
    return 0


# ---------------------------------------------------------------------------
# selftest
# ---------------------------------------------------------------------------

_GOOD = """Doc: a domain example
=========================

.. domain-banner:: doc
   :title: Fidelity

.. domain-coexistence::

.. domain-prior:: p

This example is uncalibrated and falls back to ``m0_alpha`` (Fallback).

Dual-engine coexistence
-----------------------

Input vocabulary
----------------

Derived facts and conditions
----------------------------

Decision cascade (rule engine)
------------------------------

Inference topology (Bayesian engine)
------------------------------------

Output vocabulary
-----------------

Thresholds and constraint roles
-------------------------------

Learning demonstration
----------------------

Behaviour comparison
--------------------

Provenance and assumptions
--------------------------

Disclaimer and "may not say"
----------------------------
"""


def _fixture(*, page: str = _GOOD, pending=(), extra_pages: dict | None = None) -> tuple[dict, pathlib.Path]:
    doc = json.loads(CONFIG.read_text(encoding="utf-8"))
    doc["pending"] = list(pending)
    doc["level_by_page"] = {}
    tmp = pathlib.Path(tempfile.mkdtemp())
    pages = tmp / doc["pages"]
    pages.mkdir(parents=True)
    (pages / "doc.rst").write_text(page, encoding="utf-8")
    for name, text in (extra_pages or {}).items():
        (pages / name).write_text(text, encoding="utf-8")
    return doc, tmp


def selftest() -> int:
    cases: list[tuple[str, bool, dict, pathlib.Path]] = []

    doc, root = _fixture()
    cases.append(("the canonical page passes", True, doc, root))

    doc, root = _fixture(page=_GOOD.replace("Output vocabulary\n-----------------\n", ""))
    cases.append(("R1 a missing section fails", False, doc, root))

    swapped = _GOOD.replace(
        "Input vocabulary\n----------------\n\nDerived facts and conditions\n----------------------------",
        "Derived facts and conditions\n----------------------------\n\nInput vocabulary\n----------------",
    )
    doc, root = _fixture(page=swapped)
    cases.append(("R1 the right sections out of order fail", False, doc, root))

    doc, root = _fixture(page=_GOOD.replace(".. domain-banner:: doc\n   :title: Fidelity\n", ""))
    cases.append(("R3 a missing fidelity banner fails", False, doc, root))

    doc, root = _fixture(page=_GOOD.replace(".. domain-coexistence::\n", ""))
    cases.append(("R4 a missing coexistence table fails", False, doc, root))

    doc, root = _fixture(page=_GOOD.replace(".. domain-coexistence::\n", ".. domain-coexistence::\n\n.. domain-prior:: p\n"))
    cases.append(("R4 a present coexistence table passes", True, doc, root))

    doc, root = _fixture(page=_GOOD.replace("\n.. domain-prior:: p\n", "\n"))
    cases.append(("R6 a missing prior figure fails", False, doc, root))

    doc, root = _fixture(page=_GOOD.replace("uncalibrated and falls back to ``m0_alpha`` (Fallback)", "accurate"))
    cases.append(("R5 a page implying accuracy fails", False, doc, root))

    # The canonical sequence lives in the config, not in the fixture: a fixture that restated it
    # would pass on its own text rather than on the rule.
    doc, root = _fixture()
    doc["canonical"]["f2"] = list(reversed(doc["canonical"]["f2"]))
    cases.append(("R1 the expected order comes from the config", False, doc, root))

    doc, root = _fixture(pending=("renamed_away.rst",))
    doc["pending"] = ["renamed_away.rst"]
    cases.append(("R2 a pending page that vanished fails", False, doc, root))

    doc, root = _fixture()
    doc["pending"] = ["doc.rst"]
    cases.append(("R2 a pending page is not checked", True, doc, root))

    behaved = 0
    for label, want_pass, doc, root in cases:
        findings, _, _ = _findings(root, doc)
        got_pass = not findings
        good = got_pass == want_pass
        behaved += 1 if good else 0
        mark = "ok" if good else "FAIL"
        print(f"  [{mark}] {label}" + ("" if got_pass else f"  -> {findings[0][:96]}"))
    print(f"{behaved}/{len(cases)} fixtures behaved")
    return 0 if behaved == len(cases) else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--selftest", action="store_true", help="run the fixture suite")
    ap.add_argument("--root", default=str(ROOT), help="repository root")
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    return check(pathlib.Path(args.root))


if __name__ == "__main__":
    sys.exit(main())
