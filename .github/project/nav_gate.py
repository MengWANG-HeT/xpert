#!/usr/bin/env python3
"""xpert navigation gate — the shape of the site, not the shape of a page.

The other document gates each own one page and its evidence: `domain_page_gate` compares a
domain page to its canonical sections, `docsexamples_gate` compiles the program a page
shows, `docsurface_gate` reads the translations, `citation_gate` resolves the `file:line`
pointers. Nothing owned the *shelf*. That hole shipped, and it looked like this:

    [Concepts]          1 entry   ("Concepts and architecture", with eleven children)
    [Guides by task]   12 entries
    [Domain examples]  10 entries, each titled "X: an F2 example"
    [Evidence]          5 entries

A chapter with one visible entry is not a chapter, it is a folder. Nine page titles carried
`F2`, a label from this project's own maturity scale, into the place a reader looks first.
And three pages sat under Concepts that were not concepts at all — an API contract page, a
benchmark status page, and a 327-word page whose only unique content duplicated the
comparison page above it. Every one of those facts is countable, and none of them was counted.

  N1  every chapter is a shelf a reader can scan: each caption lists between 3 and 12
     documents, every listed document exists, and no caption hides its whole chapter behind
     one entry that has children of its own. The number 12 is not sacred — it is the size of
     the chapter that already worked, and the reason a single-entry chapter is red is that it
     renders as a folder with no contents.
  N2  no reader-facing page speaks this repository's internal shorthand. `F1`/`F2`,
     `flagship`, `skeleton`, `walk-through` and `toy` are maturity codes and development
     slang; a reader meeting `Dryer: an F2 example` in a menu has been handed a build log.
     Three files may still use the label, because explaining it is their job: the page that
     defines it, the glossary, and the compliance mirror page whose sentences a JSON contract
     pins verbatim. Everywhere else is a finding.
  N3  one home per page. A document listed under two captions gives two sidebar entries and
     two "previous/next" chains; a document under none is invisible and Sphinx only warns.
     This rule makes both a failure rather than a warning nobody reads.
  N4  the ten domain pages are the same page about different domains: the same canonical
     section sequence, each within a word band, and each showing its own program and its own
     figure. The washing machine carried three extra sections and thirteen hundred words of
     prose while being the only one with no program to run; the band is what stops "balanced"
     from being an opinion.
  N5  the Bayesian engine is a first-class method, not a section. Its chapter must exist,
     must list at least three pages, and must carry real weight — a 300-word stub chapter is
     the same defect as no chapter, with more clicks.

Usage:
  nav_gate.py [--check | --selftest] [--root DIR]

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys
import tempfile

SOURCE = "docs/sphinx/source"
INDEX = "docs/sphinx/source/index.rst"
SITE = "docs/sphinx/source/index.rst"
DOMAIN_CONTRACT = ".github/project/domain_page.json"
BAYES_CHAPTER = "bayesian"
BAYES_MIN_PAGES = 3
BAYES_MIN_WORDS = 2500
CHAPTER_MIN = 3
CHAPTER_MAX = 12
# The word band is read from domain_page.json per level: the two classes require a different
# number of sections, so a single ceiling in this file would report a correct flagship page as
# padded. The floor is shared, because a page under it is a stub whatever level it claims.
DOMAIN_MIN_WORDS = 1100
DOMAIN_MAX_WORDS = 1700

# Files allowed to speak the maturity label, each for a stated reason.
JARGON_EXEMPT = {
    # defines the two labels; explaining them is the page's entire purpose
    "docs/sphinx/source/framework/fidelity.rst",
    # the definition list a reader is sent to when a term is unfamiliar
    "docs/sphinx/source/framework/glossary.rst",
    # two sentences here are pinned verbatim by domain.json's `must_contain`
    "docs/sphinx/source/compliance/packs.rst",
}

JARGON = (
    (re.compile(r"\bflagship\b", re.I), "flagship"),
    (re.compile(r"\bF[12]\b"), "F1/F2 maturity code"),
    (re.compile(r"\bskeleton\b", re.I), "skeleton"),
    (re.compile(r"\bwalk[- ]through skeleton\b", re.I), "walk-through skeleton"),
    (re.compile(r"\btoy\b", re.I), "toy"),
)


def _titles(text: str) -> list[str]:
    """H1 titles of a document, in order."""
    lines = text.splitlines()
    out = []
    for i, line in enumerate(lines[:-1]):
        if line.strip() and re.fullmatch(r"={3,}", lines[i + 1].strip()):
            out.append(line.strip())
    return out


def _chapters(root: pathlib.Path) -> list[tuple[str, list[str]]]:
    """`(caption, [docname, ...])` for every caption in the site's master toctree.

    Read from the index rather than guessed from the directory tree, because the caption is
    what a reader sees and the directory name is what a maintainer sees. A chapter is a
    caption; a directory is an implementation detail.
    """
    text = (root / INDEX).read_text(encoding="utf-8")
    chapters: list[tuple[str, list[str]]] = []
    for block in re.finditer(
        r"\.\.\s+toctree::\n((?:[ \t]+.*\n|\n)*)", text
    ):
        body = block.group(1)
        cap = re.search(r":caption:\s*(.+)", body)
        if not cap:
            continue
        entries = []
        for line in body.splitlines():
            s = line.strip()
            if not s or s.startswith(":"):
                continue
            m = re.match(r".*<([^>]+)>$", s)
            entries.append(m.group(1) if m else s)
        chapters.append((cap.group(1).strip(), entries))
    return chapters


def _docs(text: str) -> list[str]:
    """docnames referenced by a page's own toctrees."""
    out: list[str] = []
    for block in re.finditer(r"\.\.\s+toctree::\n((?:[ \t]+.*\n|\n)*)", text):
        for line in block.group(1).splitlines():
            s = line.strip()
            if not s or s.startswith(":"):
                continue
            m = re.match(r".*<([^>]+)>$", s)
            out.append(m.group(1) if m else s)
    return out


def _missing(root: pathlib.Path, doc: str) -> bool:
    return not (root / SOURCE / f"{doc}.rst").is_file()


def n1_chapters(root: pathlib.Path, chapters) -> list[str]:
    findings = []
    if not chapters:
        return ["N1 no captioned toctree found in the index; the site has no chapters at all"]
    for caption, entries in chapters:
        if not (CHAPTER_MIN <= len(entries) <= CHAPTER_MAX):
            findings.append(
                f"N1 chapter {caption!r} lists {len(entries)} document(s); a reader scans a "
                f"shelf of {CHAPTER_MIN}-{CHAPTER_MAX}. Split the chapter, or move a page to "
                f"the one it belongs to"
            )
        for doc in entries:
            if _missing(root, doc):
                findings.append(f"N1 chapter {caption!r} lists {doc!r}, which has no .rst file")
        if len(entries) == 1:
            child = root / SOURCE / f"{entries[0]}.rst"
            if child.is_file():
                kids = _docs(child.read_text(encoding="utf-8"))
                if len(kids) >= CHAPTER_MIN:
                    findings.append(
                        f"N1 chapter {caption!r} hides {len(kids)} page(s) behind the single "
                        f"entry {entries[0]!r}; it renders as a folder. List the pages, or "
                        f"give the chapter enough of its own entries to be a shelf"
                    )
    return findings


_LITERAL = re.compile(r"``.+?``")
_ROLE = re.compile(r":[a-z]+:`[^`]*`")


def _prose(line: str) -> str:
    """The line with inline literals and role targets blanked out.

    `PackMaturity::Skeleton` is an enumerator, `dryer-bayes-skeleton` is a claim id, and a
    rule that cannot tell an identifier from a sentence would demand renaming the code.
    """
    return _ROLE.sub(" ", _LITERAL.sub(" ", line))


README = "README.md"


def n2_jargon(root: pathlib.Path) -> list[str]:
    findings = []
    # README.md is the first page a reader meets and no toctree lists it, so a rule that
    # walked only `source/*.rst` would leave the one surface a stranger reads first
    # ungoverned. Its sentences are pinned by domain.json, which is why it needs the same
    # vocabulary rule as the site rather than a separate one.
    pages = list(sorted((root / SOURCE).rglob("*.rst")))
    if (root / README).is_file():
        pages.append(root / README)
    for page in pages:
        rel = page.relative_to(root).as_posix()
        if rel in JARGON_EXEMPT:
            continue
        for i, line in enumerate(page.read_text(encoding="utf-8").splitlines(), 1):
            if ".. " in line and line.strip().startswith(".."):
                continue
            prose = _prose(line)
            for pattern, label in JARGON:
                if pattern.search(prose):
                    findings.append(
                        f"N2 {rel}:{i} says {label!r} ({line.strip()[:60]!r}); this is a "
                        f"repository-internal label, and a reader has not been taught it"
                    )
                    break
    return findings


def n3_one_home(root: pathlib.Path, chapters) -> list[str]:
    findings = []
    home: dict[str, list[str]] = {}
    for caption, entries in chapters:
        for doc in entries:
            home.setdefault(doc, []).append(caption)
    for doc, caps in sorted(home.items()):
        if len(caps) > 1:
            findings.append(
                f"N3 {doc!r} is listed under {caps}; two captions give it two sidebar entries "
                f"and two previous/next chains"
            )
    listed = set(home)
    reached = set(listed)
    for page in sorted((root / SOURCE).rglob("*.rst")):
        # A toctree entry is relative to the page holding it: compliance/index.rst says
        # `evidence`, not `compliance/evidence`, and a rule that forgot would report every
        # sub-page of every door as invisible.
        base = page.parent.relative_to(root / SOURCE).as_posix()
        for entry in _docs(page.read_text(encoding="utf-8")):
            reached.add(entry if base == "." else f"{base}/{entry}")
    for page in sorted((root / SOURCE).rglob("*.rst")):
        stem = page.relative_to(root / SOURCE).with_suffix("").as_posix()
        if stem.startswith("examples/_") or stem == "index":
            continue
        if stem not in reached:
            findings.append(f"N3 {stem!r} is in no chapter; Sphinx only warns, so it ships invisible")
    return findings


def n4_domains(root: pathlib.Path) -> list[str]:
    contract = root / DOMAIN_CONTRACT
    if not contract.is_file():
        return [f"N4 {DOMAIN_CONTRACT} is missing; the canonical sequence is unknown"]
    doc = json.loads(contract.read_text(encoding="utf-8"))
    canonical = list(doc["canonical"]["f2"]) + list(doc["canonical"]["f1_extra"])
    pages_dir = root / str(doc.get("pages") or "docs/sphinx/source/examples")
    levels = doc.get("level_by_page") or {}
    bands = doc.get("word_band") or {}
    findings = []
    for page in sorted(pages_dir.glob("*.rst")):
        if page.stem.startswith("_"):
            continue
        text = page.read_text(encoding="utf-8")
        words = len(text.split())
        low, high = (bands.get(levels.get(page.name, "f2"))
                     or [DOMAIN_MIN_WORDS, DOMAIN_MAX_WORDS])
        if not (low <= words <= high):
            findings.append(
                f"N4 {page.name} carries {words} word(s), outside {low}-"
                f"{high}; ten pages a reader compares must not differ by a factor"
            )
        if ".. literalinclude::" not in text:
            findings.append(
                f"N4 {page.name} shows no program; a domain page that cannot be run is a "
                f"description of a domain, and the other nine can be run"
            )
        if not re.search(r"^\.\.\s+(figure|domain-prior)::", text, re.M):
            findings.append(f"N4 {page.name} draws no figure; every domain page draws its own")
        for h2 in _h2(text):
            if h2 not in canonical:
                findings.append(
                    f"N4 {page.name} has section {h2!r}, which is neither in the shared "
                    f"sequence nor in domain_page.json's declared extras"
                )
    return findings


def _h2(text: str) -> list[str]:
    lines = text.splitlines()
    return [
        line.strip()
        for i, line in enumerate(lines[:-1])
        if line.strip() and re.fullmatch(r"-{3,}", lines[i + 1].strip())
    ]


def n5_bayes(root: pathlib.Path) -> list[str]:
    chapter = root / SOURCE / BAYES_CHAPTER
    if not chapter.is_dir():
        return [f"N5 there is no {BAYES_CHAPTER}/ chapter; the Bayesian engine is a method, not a section"]
    pages = sorted(chapter.glob("*.rst"))
    findings = []
    if len(pages) < BAYES_MIN_PAGES:
        findings.append(
            f"N5 the Bayesian chapter has {len(pages)} page(s); {BAYES_MIN_PAGES} is the floor "
            f"for a method this library treats as one of its two halves"
        )
    total = sum(len(p.read_text(encoding="utf-8").split()) for p in pages)
    if total < BAYES_MIN_WORDS:
        findings.append(
            f"N5 the Bayesian chapter carries {total} word(s), under {BAYES_MIN_WORDS}; a stub "
            f"chapter is the same defect as no chapter, with more clicks"
        )
    engines = root / SOURCE / "framework" / "engines.rst"
    if engines.is_file() and BAYES_CHAPTER not in engines.read_text(encoding="utf-8"):
        findings.append(
            f"N5 framework/engines.rst compares the two engines and never points at the "
            f"{BAYES_CHAPTER}/ chapter, so the reader has to find it in the menu"
        )
    return findings


def _findings(root: pathlib.Path) -> list[str]:
    chapters = _chapters(root)
    out: list[str] = []
    out += n1_chapters(root, chapters)
    out += n2_jargon(root)
    out += n3_one_home(root, chapters)
    out += n4_domains(root)
    out += n5_bayes(root)
    return out


# ---------------------------------------------------------------------------
# selftest
# ---------------------------------------------------------------------------

_F2 = ["Dual-engine coexistence", "Input vocabulary", "Learning demonstration"]
_EXTRAS = ["Stage timing"]


def _write(root: pathlib.Path, rel: str, text: str) -> None:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _page(title: str, sections, words: int = 1200, extra: str = "") -> str:
    """A page of roughly `words` words, so the word-band rule has something to measure."""
    body = "\n".join(f"{s}\n{'-' * len(s)}\n\n" + ("word " * 40) for s in sections)
    used = len((body + " " + extra).split()) + len(title.split()) + 2
    filler = "word " * max(0, words - used)
    return f"{title}\n{'=' * len(title)}\n\n{filler}\n\n{body}\n\n{extra}\n"


def _site(root: pathlib.Path, *, concepts: int = 4, jargon_title: bool = False,
          dup: bool = False, bayes_pages: int = 3, bayes_words: int = 2600,
          domain_words: int = 1200, domain_program: bool = True) -> pathlib.Path:
    """One well-formed site, with a switch per rule that must be able to go red."""
    concepts_docs = [
        f"framework/p{i}" for i in range(concepts)
    ] + ["framework/engines", "framework/fidelity", "framework/glossary"]
    bayes_docs = [f"bayesian/p{i}" for i in range(bayes_pages)]
    idx = "\n".join(
        [
            "Site",
            "====",
            "",
            ".. toctree::",
            "   :caption: Concepts",
            "",
            *[f"   {d}" for d in concepts_docs],
            "",
            ".. toctree::",
            "   :caption: Bayesian adaptation",
            "",
            *[f"   {d}" for d in bayes_docs],
            "",
            ".. toctree::",
            "   :caption: Domain examples",
            "",
            *[f"   examples/d{i}" for i in range(3)],
            "",
        ]
    )
    if dup:
        idx += ".. toctree::\n   :caption: Extra\n\n   framework/p0\n   framework/p1\n   framework/p2\n"
    _write(root, "docs/sphinx/source/index.rst", idx)
    for i in range(concepts):
        title = "Dryer: an F2 example" if (jargon_title and i == 0) else f"Concept {i}"
        _write(root, f"docs/sphinx/source/framework/p{i}.rst", _page(title, ["A", "B"]))
    for i in range(bayes_pages):
        _write(root, f"docs/sphinx/source/bayesian/p{i}.rst",
               _page(f"Bayes {i}", ["A", "B"], words=bayes_words))
    _write(root, "docs/sphinx/source/framework/engines.rst",
           _page("Two engines", ["A"], extra="see :doc:`../bayesian/p0`"))
    _write(root, "docs/sphinx/source/framework/fidelity.rst", _page("Labels", ["F1 and F2"]))
    _write(root, "docs/sphinx/source/framework/glossary.rst", _page("Glossary", ["F1"]))
    _write(root, ".github/project/domain_page.json",
           json.dumps({"pages": "docs/sphinx/source/examples",
                       "canonical": {"f2": _F2, "f1_extra": _EXTRAS}}, ensure_ascii=False))
    prog = "\n.. literalinclude:: ../../examples/d.expected\n   :language: text\n" if domain_program else ""
    for i in range(3):
        _write(root, f"docs/sphinx/source/examples/d{i}.rst",
               _page(f"Domain {i}", _F2,
                     words=domain_words,
                     extra=prog + "\n.. domain-prior:: d0\n"))
    return root


def _verdict(root: pathlib.Path, expect: str) -> tuple[bool, str]:
    findings = _findings(root)
    if expect == "clean":
        return (not findings), "; ".join(findings)[:160]
    return (any(expect in f for f in findings), "; ".join(findings)[:160])


def selftest() -> int:
    cases: list[tuple[str, callable]] = []

    cases.append(("N0 the well-formed site passes", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp())), "clean")))

    def one_entry_chapter():
        root = pathlib.Path(tempfile.mkdtemp())
        _site(root)
        # the shape that shipped: a caption with one entry that has children
        door = "docs/sphinx/source/framework/door.rst"
        kids = ["p1", "p2", "p3", "engines", "fidelity", "glossary"]
        _write(root, door, "Door\n====\n\n.. toctree::\n\n"
               + "".join(f"   {k}\n" for k in kids) + "\n" + "word " * 200)
        idx = (root / "docs/sphinx/source/index.rst").read_text(encoding="utf-8")
        idx = idx.replace("   framework/p0\n", "   framework/door\n").replace(
            "   framework/p1\n   framework/p2\n   framework/p3\n"
            "   framework/engines\n   framework/fidelity\n   framework/glossary\n", "")
        _write(root, "docs/sphinx/source/index.rst", idx)
        return _verdict(root, "hides")

    cases.append(("N1 a chapter that hides its pages behind one entry fails", one_entry_chapter))

    def empty_chapter():
        root = pathlib.Path(tempfile.mkdtemp())
        _site(root)
        idx = (root / "docs/sphinx/source/index.rst").read_text(encoding="utf-8")
        _write(root, "docs/sphinx/source/index.rst",
               idx + ".. toctree::\n   :caption: Empty\n\n   framework/p0\n")
        return _verdict(root, "is listed under")

    cases.append(("N3 a page in two chapters fails", empty_chapter))

    cases.append(("N2 a jargon title fails", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp()), jargon_title=True), "N2")))
    cases.append(("N4 a domain page shorter than the band fails", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp()), domain_words=300), "N4")))
    cases.append(("N4 a domain page with no program fails", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp()), domain_program=False), "shows no program")))
    cases.append(("N5 a two-page Bayesian chapter fails", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp()), bayes_pages=2), "N5")))
    cases.append(("N5 a stub Bayesian chapter fails", lambda: _verdict(_site(pathlib.Path(tempfile.mkdtemp()), bayes_words=200), "under 2500")))

    def readme_jargon():
        root = _site(pathlib.Path(tempfile.mkdtemp()))
        _write(root, "README.md", "# Title\n\nThe flagship domain is the one we built.\n")
        return _verdict(root, "README.md")

    cases.append(("N2 jargon in the README fails, because no toctree lists it", readme_jargon))

    def orphan():
        root = pathlib.Path(tempfile.mkdtemp())
        _site(root)
        _write(root, "docs/sphinx/source/framework/stray.rst", _page("Stray", ["A"]))
        return _verdict(root, "is in no chapter")

    cases.append(("N3 a page in no chapter fails", orphan))

    behaved = 0
    for label, run in cases:
        try:
            good, detail = run()
        except Exception as exc:  # a fixture that cannot run proved nothing
            good, detail = False, f"{type(exc).__name__}: {exc}"
        behaved += 1 if good else 0
        print(f"  [{'ok' if good else 'FAIL'}] {label}" + ("" if good else f"  -> {detail}"))
    print(f"{behaved}/{len(cases)} fixtures behaved")
    return 0 if behaved == len(cases) else 1


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="the shape of the site, not the shape of a page")
    ap.add_argument("--check", action="store_true", help="check the tree (the default)")
    ap.add_argument("--selftest", action="store_true", help="run the fixture suite")
    ap.add_argument("--root", default=".", help="repository root")
    args = ap.parse_args(argv)

    if args.selftest:
        return selftest()

    root = pathlib.Path(args.root).resolve()
    if not (root / INDEX).is_file():
        print(f"nav_gate: cannot run -- {INDEX} is absent", flush=True)
        return 2
    findings = _findings(root)
    for f in findings:
        print(f"  - {f}", flush=True)
    if findings:
        print(f"[nav] {len(findings)} finding(s)", flush=True)
        return 1
    chapters = _chapters(root)
    sizes = ", ".join(f"{c}={len(e)}" for c, e in chapters)
    print(f"[nav] ok {len(chapters)} chapter(s): {sizes}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
