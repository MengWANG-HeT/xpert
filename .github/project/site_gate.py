#!/usr/bin/env python3
"""xpert site gate — the page as a reader meets it, not the page as it is written.

Every other document gate reads what a page says: `docsurface_gate` the translations, `nav_gate`
the shelf, `docsexamples_gate` the program behind a number. None of them reads the *rendered
page*, and that is where these six defects lived:

  * the prior figure and the table that repeats its numbers touched on all ten domain pages,
    because the SVG was emitted inline and the table started on the same line;
  * a page title was a sentence, so the menu showed the whole sentence;
  * a decision grid with eighteen columns printed eighteen programme names into cells forty
    pixels wide, and every label ran into its neighbours -- the figure was pinned, so nothing
    could tell that the pinned picture was unreadable;
  * the sidebar jumped to the top on every click and slid along with the article;
  * the two methods were compared only in tables, so "the rule never changes and the model
    does" was an assertion with no curve behind it;
  * a chapter that is a list of pages is not a chapter: it has no way in.

  S1  the prior bars and the table are one block with a margin above and below, in both the
     extension that emits them and the stylesheet that spaces them. Two places, because
     either alone is the defect: a container without a rule is a div that changes nothing.
  S2  the sidebar keeps its own scroll position. The theme's `reset()` pins the current entry
     to the top of the menu on every load, and `onScroll()` mirrors the page offset into it;
     the override has to be shipped, loaded after the theme, and must replace both.
  S3  no page title is longer than a menu entry. 48 characters is the measured width of the
     sidebar at its narrowest; a longer title is a sentence wrapped where a label belongs.
  S4  a decision grid dense enough that a programme name cannot fit is drawn with numbered
     cells and a legend, and `figures.json` records which shape was used so the choice is
     checked against the data rather than trusted.
  S5  the two methods are compared with a curve, not only with a table: a page must publish
     the adaptation figure, its program must be in the tree, and the case where adaptation is
     *not* allowed -- the frozen fallback -- must be one of the curves. Without that lane the
     figure would claim that the Bayesian answer always moves.
  S6  a chapter opens with a way in. The door page states what the chapter is for, tells the
     reader where to start, shows the shape of the thing, and says what it does not claim.
  S7  a formula has a renderer, and the renderer is pinned. Every other page on this site is
     self-contained at read time; the mathematics page is the one that needs a script in the
     reader's browser. Sphinx's default is `mathjax@3`, a floating major, so a 3.x release
     could change how a formula renders with nothing here changing -- the same defect shape
     D12 records for docutils, and the same answer.

Usage:
  site_gate.py [--check | --selftest] [--root DIR]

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
EXTENSION = "docs/sphinx/source/_ext/compliance.py"
STYLESHEET = "docs/sphinx/source/_static/custom.css"
CONF = "docs/sphinx/source/conf.py"
SIDEBAR = "docs/sphinx/source/_static/sidebar.js"
FIGURES = "docs/sphinx/examples/figures.json"
EXAMPLES = "docs/sphinx/examples"
DEVELOPMENT = "development"
BAYES = "bayesian"

TITLE_MAX = 48
# A cell narrower than this cannot hold the longest programme name at 9 pt: measured on the
# washing machine's 18 columns in 900 px, where `protect20` needed about 62 px and had 40.
CELL_MIN_PX = 62


def _pages(root: pathlib.Path):
    return sorted((root / SOURCE).rglob("*.rst"))


def s1_prior_block(root: pathlib.Path) -> list[str]:
    """S1: the bars and their table share one block, and the block has room around it."""
    findings = []
    ext = root / EXTENSION
    css = root / STYLESHEET
    if not ext.is_file():
        return [f"S1 {EXTENSION} is missing"]
    body = ext.read_text(encoding="utf-8")
    if 'nodes.container(classes=["domain-prior"])' not in body:
        findings.append(
            f"S1 {EXTENSION} emits the prior SVG without a `domain-prior` container; an inline"
            f" SVG followed by a table puts the figure and its numbers on the same line"
        )
    elif 'block += nodes.raw' not in body:
        findings.append(
            f"S1 {EXTENSION} builds a container but does not put the SVG in it"
        )
    # A container and a margin separate the figure from the table. They say nothing about the
    # figure's own contents: the bars were drawn past the declared viewport on every domain
    # page and the browser clipped them without a word, so the picture read as crowded rather
    # than truncated. Three things have to be there for that to be a build failure:
    # a guard that refuses to emit an overflowing chart, a viewBox so the chart can shrink on a
    # narrow screen, and the CSS that lets it shrink.
    if "_assert_fits(" not in body:
        findings.append(
            f"S1 {EXTENSION} draws the chart with no `_assert_fits` call; an SVG whose bars "
            f"exceed its height is clipped silently, which is how five pixels went missing "
            f"from every prior chart"
        )
    if "viewBox=" not in body:
        findings.append(
            f"S1 {EXTENSION} writes no `viewBox`; without one the chart cannot scale down and "
            f"a phone gets a horizontally clipped figure"
        )
    if not css.is_file():
        findings.append(f"S1 {STYLESHEET} is missing")
        return findings
    sheet = css.read_text(encoding="utf-8")
    rule = re.search(r"\.domain-prior\s*\{([^}]*)\}", sheet)
    if rule is None:
        findings.append(
            f"S1 {STYLESHEET} has no `.domain-prior` rule; the container would change nothing"
        )
    elif not re.search(r"margin", rule.group(1)):
        findings.append(
            f"S1 {STYLESHEET} `.domain-prior` sets no margin, so the figure still touches what"
            f"is above and below it"
        )
    svg_rule = re.search(r"\.domain-prior svg\s*\{([^}]*)\}", sheet)
    if svg_rule is None:
        findings.append(f"S1 {STYLESHEET} has no `.domain-prior svg` rule")
    elif not re.search(r"max-width\s*:\s*100%", svg_rule.group(1)):
        findings.append(
            f"S1 {STYLESHEET} `.domain-prior svg` sets no `max-width: 100%`, so the chart "
            f"keeps its 420px width on a narrow screen and is clipped horizontally"
        )
    return findings


def s2_sidebar(root: pathlib.Path) -> list[str]:
    """S2: the menu's position is the reader's, not the theme's."""
    findings = []
    conf = root / CONF
    script = root / SIDEBAR
    if not script.is_file():
        return [f"S2 {SIDEBAR} is missing; the theme's menu scroll is still in force"]
    if not conf.is_file() or "sidebar.js" not in conf.read_text(encoding="utf-8"):
        findings.append(f"S2 {CONF} does not load sidebar.js, so the override never ships")
    body = script.read_text(encoding="utf-8")
    for needle, why in (
        ("nav.reset", "does not replace `reset()`, so every load pins the current entry to the top"),
        ("nav.onScroll", "does not replace `onScroll()`, so the menu still slides with the page"),
        ("off('hashchange'", "does not unbind the theme's `hashchange` handler, which calls the"
                             " original `reset()` by reference"),
    ):
        if needle not in body:
            findings.append(f"S2 {SIDEBAR} {why}")
    return findings


def s3_titles(root: pathlib.Path) -> list[str]:
    """S3: a page title is a label, not a sentence."""
    findings = []
    for page in _pages(root):
        lines = page.read_text(encoding="utf-8").splitlines()
        for i, line in enumerate(lines):
            if i + 1 < len(lines) and re.fullmatch(r"[=\-~^]{3,}", lines[i + 1] or ""):
                title = line.strip()
                if not title:
                    continue
                if len(title) > TITLE_MAX:
                    findings.append(
                        f"S3 {page.relative_to(root).as_posix()}:{i + 1} title is {len(title)} "
                        f"characters ({title[:52]!r}); the menu wraps it where a label belongs"
                    )
                break
    return findings


def s4_dense_grids(root: pathlib.Path) -> list[str]:
    """S4: a grid too dense for words is drawn with numbers and a legend, and says so."""
    pins = root / FIGURES
    if not pins.is_file():
        return [f"S4 {FIGURES} is missing"]
    data = json.loads(pins.read_text(encoding="utf-8"))
    figures = data.get("figures") or {}
    findings = []
    for domain, entry in sorted(figures.items()):
        table = root / EXAMPLES / f"{domain}.csv"
        if not table.is_file():
            continue
        cols = None
        for line in table.read_text(encoding="utf-8").splitlines():
            if line.startswith("# dims="):
                first = line[7:].split(",")[0]
                cols = int(first.split(":")[1])
                break
        if cols is None:
            continue
        # The drawn width is the figure width less what the axis labels take, which is what the
        # generator measures; the pin records the shape so this checks the decision, not a guess.
        fits = (900 * 0.70 / cols) >= CELL_MIN_PX
        want = "words" if fits else "numbered"
        got = entry.get("cell_labels")
        if got is None:
            findings.append(
                f"S4 {domain} is pinned with no `cell_labels`; which shape was drawn has to be"
                f" recorded next to the hashes"
            )
        elif got != want:
            findings.append(
                f"S4 {domain} has {cols} column(s), so a cell holds {900 * 0.70 / cols:.0f} px "
                f"and needs {want} labels, but was drawn with {got}"
            )
    return findings


def s5_curves(root: pathlib.Path) -> list[str]:
    """S5: the two methods are compared over time, including the case that must not move."""
    findings = []
    page = None
    for candidate in _pages(root):
        text = candidate.read_text(encoding="utf-8")
        if "adaptation" in candidate.name and ".. figure::" in text:
            page = candidate
            break
    if page is None:
        return [
            "S5 no page publishes an adaptation figure; the difference between a fixed rule and"
            " a model that learns is still asserted in tables only"
        ]
    text = page.read_text(encoding="utf-8")
    rel = page.relative_to(root).as_posix()
    if "m0_frozen" not in text:
        findings.append(
            f"S5 {rel} shows curves without the frozen lane; a figure that only shows a moving"
            f" curve claims that the Bayesian answer always adapts, and it does not"
        )
    if "literalinclude" not in text:
        findings.append(f"S5 {rel} shows a figure with no program behind it")
    figures = re.findall(r"\.\. figure::\s*(\S+)", text)
    pins = root / FIGURES
    pinned = json.loads(pins.read_text(encoding="utf-8")).get("figures") or {} if pins.is_file() else {}
    for ref in figures:
        stem = pathlib.Path(ref).stem
        key = stem[4:] if stem.startswith("OUT_") else stem
        if key not in pinned:
            findings.append(f"S5 {rel} shows {stem!r}, which is not pinned in {FIGURES}")
    return findings


DOOR_PARTS = (
    ("what the chapter is for", r"^this chapter\b"),
    ("where to start", r"where to start"),
    ("the shape of the thing", r"(pipeline|structure|stages)"),
    ("what it does not claim", r"does not claim"),
)

# The chapter this rule was written for. The requirement is the reader's, not the rule's: the
# development chapter was a flat list of three pages, so "how is this built and what can I
# repeat" had to be answered by opening all three. A door is not demanded of the other chapters
# here -- they already have one, and rewriting five pages to satisfy a new rule is how a gate
# turns into a project. What is demanded of them is weaker and already true: if a chapter has a
# page named `index`, that page has to say what the chapter is, not just list its children.
DOOR_CHAPTERS = {"Development and provenance"}


def s6_doors(root: pathlib.Path) -> list[str]:
    """S6: a chapter opens with a way in, and the development chapter carries the four parts."""
    findings = []
    for caption, entries in _captions(root):
        door = next((e for e in entries if e.split("/")[-1] == "index"), None)
        if door is None:
            if caption in DOOR_CHAPTERS:
                findings.append(
                    f"S6 chapter {caption!r} has no door page; a shelf with no way in is a list"
                )
            continue
        path = root / SOURCE / f"{door}.rst"
        if not path.is_file():
            findings.append(f"S6 chapter {caption!r} lists {door!r}, which is not a page")
            continue
        text = path.read_text(encoding="utf-8")
        # A page is a door when it says something before its first section heading: a list of
        # links is a table of contents, and the sidebar already is one.
        head = re.split(r"\n[-=~^]{3,}\s*\n", text, maxsplit=2)
        intro = head[1] if len(head) > 1 else ""
        if len(intro.split()) < 40:
            findings.append(
                f"S6 {door}.rst opens with {len(intro.split())} word(s); a door says what the"
                f" chapter is for before it lists anything"
            )
        if caption not in DOOR_CHAPTERS:
            continue
        low = text.lower()
        missing = [why for why, pattern in DOOR_PARTS
                   if not re.search(pattern, low, re.MULTILINE)]
        if missing:
            findings.append(f"S6 {door}.rst lacks {', '.join(missing)}")
    return findings


def s7_math(root: pathlib.Path) -> list[str]:
    """S7: a formula has a renderer in the reader's browser, and it is pinned."""
    findings = []
    conf = root / CONF
    if not conf.is_file():
        return [f"S7 {CONF} is missing"]
    text = conf.read_text(encoding="utf-8")
    match = re.search(r"^mathjax_path\s*=\s*['\"]([^'\"]+)['\"]", text, re.MULTILINE)
    if match is None:
        findings.append(
            f"S7 {CONF} sets no `mathjax_path`, so the renderer is Sphinx's default "
            f"`mathjax@3` -- a floating major for the one script a reader has to load"
        )
    # The version may sit in the path (`/npm/mathjax@3.2.2/es5/`) or in a query; what has to be
    # there is three numbers with two dots, not a bare major.
    elif not re.search(r"\d+\.\d+\.\d+", match.group(1)):
        findings.append(
            f"S7 {CONF} pins MathJax as {match.group(1)!r}, which names no exact version; "
            f"`mathjax@3` is a major, and a minor release may re-render every formula"
        )
    # A renderer with no formula on any page is a dependency nobody can see; a formula with no
    # renderer is raw LaTeX in the reader's face.
    chapter = root / SOURCE / BAYES
    equations = 0
    for page in sorted(chapter.glob("*.rst")):
        equations += len(re.findall(r"^\.\. math::", page.read_text(encoding="utf-8"), re.MULTILINE))
    if equations == 0:
        findings.append(
            f"S7 no page under {BAYES}/ carries a `.. math::` block; the mathematics page is "
            f"the reason this site loads a renderer at all"
        )
    return findings


def _captions(root: pathlib.Path):
    """(caption, [doc, ...]) in file order, read from the top-level toctree."""
    index = root / INDEX
    chapters = []
    if not index.is_file():
        return chapters
    current = None
    entries: list[str] = []
    in_toctree = False
    for line in index.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith(".. toctree::"):
            if current is not None:
                chapters.append((current, entries))
            current, entries, in_toctree = None, [], True
            continue
        if not in_toctree:
            continue
        if stripped.startswith(":caption:"):
            current = stripped.split(":", 2)[2].strip()
            continue
        if not stripped:
            continue
        if stripped.startswith(":"):
            continue
        # A toctree ends at the first non-indented line.
        if line and not line[0].isspace():
            in_toctree = False
            if current is not None:
                chapters.append((current, entries))
            current, entries = None, []
            continue
        entries.append(stripped)
    if in_toctree and current is not None:
        chapters.append((current, entries))
    return [(c, e) for c, e in chapters if c]


def _findings(root: pathlib.Path) -> list[str]:
    out: list[str] = []
    out += s1_prior_block(root)
    out += s2_sidebar(root)
    out += s3_titles(root)
    out += s4_dense_grids(root)
    out += s5_curves(root)
    out += s6_doors(root)
    out += s7_math(root)
    return out


# --- selftest --------------------------------------------------------------


def _base(root: pathlib.Path) -> pathlib.Path:
    """The smallest tree in which all six rules can pass, so a fixture moves one thing."""
    (root / SOURCE / "_ext").mkdir(parents=True, exist_ok=True)
    (root / SOURCE / "_static").mkdir(parents=True, exist_ok=True)
    (root / EXAMPLES).mkdir(parents=True, exist_ok=True)
    (root / SOURCE / "_ext" / "compliance.py").write_text(
        'block = nodes.container(classes=["domain-prior"])\n'
        'block += nodes.raw("", "<svg viewBox=\'0 0 1 1\'/>", format="html")\n'
        '_assert_fits(svg, width, height)\n',
        encoding="utf-8",
    )
    (root / SOURCE / "_static" / "custom.css").write_text(
        ".domain-prior {\n    margin: 1.4em 0;\n}\n"
        ".domain-prior svg {\n    max-width: 100%;\n}\n", encoding="utf-8"
    )
    (root / SOURCE / "conf.py").write_text(
        "mathjax_path = 'https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-mml-chtml.js'\n"
        "html_js_files = ['sidebar.js']\n",
        encoding="utf-8",
    )
    (root / SOURCE / "bayesian").mkdir(parents=True, exist_ok=True)
    (root / SOURCE / "bayesian" / "math.rst").write_text(
        "Math\n====\n\n.. math::\n\n   q_k = a / b\n", encoding="utf-8")
    (root / SOURCE / "_static" / "sidebar.js").write_text(
        "nav.reset = function () {};\n"
        "nav.onScroll = function () {};\n"
        "window.jQuery(window).off('hashchange', themeReset);\n",
        encoding="utf-8",
    )
    (root / EXAMPLES / "d0.csv").write_text(
        "# dims=a:4\ncase,d0,label\n0,0,x\n", encoding="utf-8"
    )
    (root / EXAMPLES / "figures.json").write_text(
        json.dumps({"figures": {"d0": {"csv_sha256": "0", "png_sha256": "0",
                                       "cell_labels": "words"}}}),
        encoding="utf-8",
    )
    # A chapter with a door page, and the page the door lists.
    (root / SOURCE / "guide").mkdir(parents=True, exist_ok=True)
    (root / SOURCE / "guide" / "index.rst").write_text(
        "Guide\n=====\n\n"
        "This chapter is the way in. It answers what the thing is built from and what a reader"
        " can repeat without a service nobody can inspect, which is the only reason the pages"
        " behind it exist at all.\n\n"
        "Where to start\n--------------\n\n"
        "The pipeline\n------------\n\n"
        "What this chapter does not claim\n--------------------------------\n",
        encoding="utf-8",
    )
    (root / SOURCE / "guide" / "a.rst").write_text("A\n=\n\ntext\n", encoding="utf-8")
    (root / SOURCE / "guide" / "b.rst").write_text("B\n=\n\ntext\n", encoding="utf-8")
    (root / SOURCE / "adaptation-curves.rst").write_text(
        "Curves\n======\n\n.. figure:: ../images/OUT_d0_trend.png\n\n"
        "`m0_frozen` keeps it flat.\n\n.. literalinclude:: ../examples/d0.cxx\n",
        encoding="utf-8",
    )
    (root / EXAMPLES / "figures.json").write_text(
        json.dumps({"figures": {
            "d0": {"csv_sha256": "0", "png_sha256": "0", "cell_labels": "words"},
            "d0_trend": {"csv_sha256": "0", "png_sha256": "0"},
        }}),
        encoding="utf-8",
    )
    (root / INDEX).write_text(
        ".. toctree::\n   :caption: Development and provenance\n\n"
        "   guide/index\n   guide/a\n   guide/b\n",
        encoding="utf-8",
    )
    return root


def _verdict(root: pathlib.Path, expect: str) -> tuple[bool, str]:
    try:
        findings = _findings(root)
    except Exception as exc:  # a fixture that dies has not proved anything
        return (False, f"{type(exc).__name__}: {exc}")
    if expect == "clean":
        return (not findings), "; ".join(findings)[:200]
    return (any(expect in f for f in findings), "; ".join(findings)[:200])


def selftest() -> int:
    cases: list[tuple[str, object]] = []
    cases.append(("S0 the well-formed site passes",
                  lambda: _verdict(_base(pathlib.Path(tempfile.mkdtemp())), "clean")))

    def no_container():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_ext" / "compliance.py").write_text(
            'out.append(nodes.raw("", svg, format="html"))\n', encoding="utf-8")
        return _verdict(root, "S1")

    def no_overflow_guard():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_ext" / "compliance.py").write_text(
            'block = nodes.container(classes=["domain-prior"])\n'
            'block += nodes.raw("", "<svg viewBox=\'0 0 1 1\'/>", format="html")\n',
            encoding="utf-8")
        return _verdict(root, "no `_assert_fits` call")

    def no_viewbox():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_ext" / "compliance.py").write_text(
            'block = nodes.container(classes=["domain-prior"])\n'
            'block += nodes.raw("", "<svg/>", format="html")\n'
            '_assert_fits(svg, width, height)\n', encoding="utf-8")
        return _verdict(root, "writes no `viewBox`")

    def rigid_chart():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_static" / "custom.css").write_text(
            ".domain-prior {\n    margin: 1.4em 0;\n}\n"
            ".domain-prior svg {\n    display: block;\n}\n", encoding="utf-8")
        return _verdict(root, "max-width: 100%")

    def no_margin():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_static" / "custom.css").write_text(
            ".domain-prior {\n    display: block;\n}\n", encoding="utf-8")
        return _verdict(root, "sets no margin")

    def no_script():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_static" / "sidebar.js").unlink()
        return _verdict(root, "S2")

    def unbind_missing():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "_static" / "sidebar.js").write_text(
            "nav.reset = function () {};\nnav.onScroll = function () {};\n", encoding="utf-8")
        return _verdict(root, "hashchange")

    def long_title():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "guide" / "a.rst").write_text(
            "A title that is really a whole sentence about the loop\n"
            "======================================================\n\ntext\n", encoding="utf-8")
        return _verdict(root, "S3")

    def dense_words():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / EXAMPLES / "d0.csv").write_text(
            "# dims=a:18\ncase,d0,label\n0,0,x\n", encoding="utf-8")
        return _verdict(root, "S4")

    def unrecorded_shape():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / EXAMPLES / "figures.json").write_text(
            json.dumps({"figures": {"d0": {"csv_sha256": "0", "png_sha256": "0"},
                                    "d0_trend": {"csv_sha256": "0", "png_sha256": "0"}}}),
            encoding="utf-8")
        return _verdict(root, "cell_labels")

    def no_frozen_lane():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "adaptation-curves.rst").write_text(
            "Curves\n======\n\n.. figure:: ../images/OUT_d0_trend.png\n\ntext\n\n"
            ".. literalinclude:: ../examples/d0.cxx\n", encoding="utf-8")
        return _verdict(root, "frozen lane")

    def chapter_without_door():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / INDEX).write_text(
            ".. toctree::\n   :caption: Development and provenance\n\n"
            "   guide/a\n   guide/b\n",
            encoding="utf-8")
        return _verdict(root, "no door page")

    def floating_mathjax():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "conf.py").write_text(
            "mathjax_path = 'https://cdn.jsdelivr.net/npm/mathjax@3/es5/tex-mml-chtml.js'\n"
            "html_js_files = ['sidebar.js']\n", encoding="utf-8")
        return _verdict(root, "names no exact version")

    def no_renderer():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "conf.py").write_text(
            "html_js_files = ['sidebar.js']\n", encoding="utf-8")
        return _verdict(root, "sets no `mathjax_path`")

    def thin_door():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "guide" / "index.rst").write_text(
            "Guide\n=====\n\nThis chapter is a shelf with a great many pages behind it and "
            "nothing at all in front of them for a reader who has just arrived here.\n",
            encoding="utf-8")
        return _verdict(root, "lacks")

    def list_that_is_not_a_door():
        root = _base(pathlib.Path(tempfile.mkdtemp()))
        (root / SOURCE / "other").mkdir(parents=True, exist_ok=True)
        (root / SOURCE / "other" / "index.rst").write_text(
            "Other\n=====\n\nSee below.\n", encoding="utf-8")
        (root / SOURCE / "other" / "x.rst").write_text("X\n=\n\ntext\n", encoding="utf-8")
        (root / INDEX).write_text(
            (root / INDEX).read_text(encoding="utf-8")
            + "\n.. toctree::\n   :caption: Other\n\n   other/index\n   other/x\n",
            encoding="utf-8")
        return _verdict(root, "opens with")

    for name, build in [
        ("S1 a bare SVG beside its table fails", no_container),
        ("S1 a chart with no overflow guard fails", no_overflow_guard),
        ("S1 a chart with no viewBox fails", no_viewbox),
        ("S1 a chart that cannot shrink fails", rigid_chart),
        ("S1 a container with no margin fails", no_margin),
        ("S2 a missing override fails", no_script),
        ("S2 an override that leaves the handler bound fails", unbind_missing),
        ("S3 a sentence for a title fails", long_title),
        ("S4 a grid too dense for words, drawn with words, fails", dense_words),
        ("S4 a pinned figure with no recorded shape fails", unrecorded_shape),
        ("S5 curves without the frozen lane fail", no_frozen_lane),
        ("S6 a chapter with no door page fails", chapter_without_door),
        ("S6 a door page with no way in fails", thin_door),
        ("S6 an index page that is only a link list fails", list_that_is_not_a_door),
        ("S7 a floating MathJax major fails", floating_mathjax),
        ("S7 no renderer declared fails", no_renderer),
    ]:
        cases.append((name, build))

    passed = 0
    for name, build in cases:
        ok, detail = build()
        passed += 1 if ok else 0
        print(f"  [{'ok' if ok else 'MISSED'}] {name}")
        if not ok:
            print(f"        got: {detail}")
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="the page as a reader meets it")
    ap.add_argument("--check", action="store_true", help="check the tree (the default)")
    ap.add_argument("--selftest", action="store_true", help="run the fixture suite")
    ap.add_argument("--root", default=".", help="repository root")
    args = ap.parse_args(argv)

    if args.selftest:
        return selftest()

    root = pathlib.Path(args.root).resolve()
    if not (root / INDEX).is_file():
        print(f"site_gate: cannot run -- {INDEX} is absent", flush=True)
        return 2
    findings = _findings(root)
    for f in findings:
        print(f"  - {f}", flush=True)
    if findings:
        print(f"[site] {len(findings)} finding(s)", flush=True)
        return 1
    print("[site] ok prior block, sidebar, titles, grid labels, curves, chapter doors, math renderer", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
