#!/usr/bin/env python3
"""xpert docs-examples gate — the nine F2 pages' programs, figures and vocabulary, checked.

Nine published pages carried one `.. code-block:: python` each. It was not Python:

    $ python3 -c 'x.rule_shape("dishwasher_rule") = [5, 4]'
    SyntaxError: cannot assign to function call here.

It was a REPL transcript written as source — return values typed as `= "eco50"` notes rather
than printed, and a model blob saved to `/tmp/dishwasher_rule.bin` under a pack called
`dishwasher_bayes`, so the illustration of a working loop could not itself run. Nothing
noticed because `literalinclude` appeared zero times in the whole tree, and nine pages drifted
together because they were one template with the name swapped (I54).

Each page now shows a program that compiles, that program's own output, a CSV of the decision
table, and a figure drawn from that CSV. The chain a reader walks is

    enum  ->  page table  ->  CSV `# values=`  ->  figure axis labels

and every link is checked here, because each one has quietly broken in this repository before:
a renamed enum value, a hand-edited table, a figure regenerated from stale data.

Rules:

  X1 every `.. literalinclude::` target on every page under `docs/sphinx/source` resolves and
     is tracked — a link to a file that only exists in the author's working copy is a page
     that will not build, and on 2026-12-08 the front page had two of them (`../../examples/`
     from a page one directory up) while this rule looked only at `source/examples/`
  X2 every program in `docs/sphinx/examples/` (a `.cxx` or a `.c`) has its `.expected`
     transcript, and the program and its transcript are included by at least one page — any
     page, because the front page shows one too. A `.csv` is required only when a page shows
     it, and is forbidden to sit there unshown: the rule is "no generated file nobody reads",
     and forcing a one-row table onto a page whose argument is a single decision would make
     the page worse without making it safer
  X3 an include carries the options that make it readable: `:language: cpp` / `:language: c`,
     `:linenos:`, `:caption:` and `:dedent:` for a snippet cut out of `main()`; `:language:
     text` and a caption for the generated files
  X4 no page under `source/examples/` carries `.. code-block::` at all. The nine transcripts
     were the defect; "no raw code block on a domain page" is what keeps them gone
  X5 an F2 page draws exactly one figure of its own decision, under `../../images/`, named
     `OUT_<page-stem>_*.png`. The existing `.. domain-prior::` shows a uniform histogram on
     all nine pages — evidence for DoD 4, not a picture of the domain
  X6 `figures.json` pins `{csv_sha256, png_sha256}` per figure and both are recomputed here,
     so a figure drawn from data that has since changed is red without a compiler or matplotlib.
     Every drawn figure is covered, not only the decision grids: the four `xpert_sim_*` plots
     were published on two pages for months with neither a pin nor a generator in the tree, and
     the rule walked past them because it globbed `OUT_*_decision.png`. A figure whose generator
     is not in this repository now has to be declared in `figures-unpinned.json` with a reason,
     and the declaration is checked for staleness in both directions -- an entry whose figure is
     gone, or whose figure is now pinned, is red
  X7 each program compiles, and its stdout matches `.expected` and its `--csv` matches `.csv`
     character for character. Abstention is PER FILE, decided by whether the source includes a
     project header: the nine shipped examples do, so on a runner without conan they are
     reported as unchecked with the reason and the places it looked, while a fixture that
     includes only `<cstdio>` still compiles — a gate whose selftest cannot run is a selftest
     that passes by refusing to look.
     A `.c` is compiled with the C compiler and linked with the C++ one, which is exactly what
     the front page tells the reader to do. Compiling it as C++ would accept `void *`
     conversions the language it is written in rejects, so the check would pass on a program
     that builds nowhere; the fixture for this is a `malloc` assigned without a cast.
     The compile LINKS the library's translation units. It did not, until 2026-12-08, and the
     cost was invisible because every page had quietly been written around it: a page could
     show header-only code and nothing else, so `xpert_rule_decide` and `xpert_bayes_load_model`
     were `undefined reference` and three task pages in a row had to explain that the program
     they showed did not call the entry point they were named after. The five TUs under `src/`
     build with nothing but the ETL headers — no conan, no archive — so linking them widens
     nothing. A program must not `#include` one of them, or the symbol is defined twice
  X8 the `Input vocabulary` table's `Values` cell equals the CSV's `# values=` minus
     `unknown`, row by row in the pack's declared dimension order. Everything else in the
     chain is generated; X8 is what keeps the one hand-written table honest

`guides_page.json` and X9 extend the same idea to the task chapter. A guide page is a
promise that a reader can do the task, and the promise is made of parts -- a program that
exists and runs, a figure drawn from it, the seven sections in order, at least three
failures that compile cleanly, and a sentence saying what the page does not claim. Every
one of those is countable, and until now none of them was counted: the chapter had zero
pages, so there was nothing to drift, which is the accident this rule prevents.

  X9.1 a guide page includes a program, the file is tracked, and exactly one distinct
       `.cxx` is involved -- options included, because an unlabelled snippet is unreadable
  X9.2 a guide page draws exactly one figure of its own, under `../../images/`
  X9.3 the seven part headings are present, once each, in the order guides_page.json
       declares; extra headings are reported, never failed, because a guide page is not
       one template copied ten times
  X9.4 `How it goes wrong` is a three-column table with at least three body rows
  X9.5 `Evidence` contains the sentence that says what the page does not claim
  X9.6 the page card carries Before you start / After this page / Out of range
  X9.7 the door page ships no `literalinclude` at all: it is a door, not a tutorial
  X9.8 the door's task table names a `Because` column and fills it in every row

`--selftest` builds one tree per rule that must go red, including X7's one-character diff,
X5's wrong figure name and X9's page missing a part.

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
CONFIG = pathlib.Path(__file__).with_name("domain_page.json")
GUIDE_CONFIG = pathlib.Path(__file__).with_name("guides_page.json")
PAGES = "docs/sphinx/source/examples"
GUIDE_PAGES = "docs/sphinx/source/guides"
EXAMPLES = "docs/sphinx/examples"
# A page may show a C program or a C++ one, and the gate has to compile each with the
# compiler it claims: a C file built as C++ accepts `void*` conversions the language it
# is written in rejects, so the check would pass on code that does not compile anywhere.
PROGRAM_SUFFIXES = (".cxx", ".c")
PINS = f"{EXAMPLES}/figures.json"
UNPINNED = ".github/project/figures-unpinned.json"
IMAGES = "docs/images"
SPHINX_IMAGES = "docs/sphinx/images"

_DIRECTIVE = re.compile(r"^(\s*)\.\.\s+([a-z0-9_-]+)::\s*(.*)$")
_OPTION = re.compile(r"^\s*:([a-zA-Z0-9_+-]+):\s*(.*)$")
_UNDERLINE = re.compile(r"^-{3,}$")
# Every underline character docutils accepts. `_headings` needs the general form because a
# page's H1 uses `=` and its parts use `-`; the canonical sequence is compared against the
# `-` ones only.
_ANY_UNDERLINE = re.compile(r"^([=\-~^\"'+*#`:._]{3,})\s*$")
_ROW_START = re.compile(r"^(\s*)\* - (.*)$")
_CELL = re.compile(r"^(\s*)- (.*)$")


def _sha(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _tracked(root: pathlib.Path) -> tuple[set[str] | None, str]:
    """The paths `git ls-files` reports, or a reason X1 cannot run."""
    if shutil.which("git") is None:
        return None, "git is not on PATH, so X1 cannot tell a tracked file from a local one"
    proc = subprocess.run(["git", "ls-files", "-z"], cwd=root, capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        detail = (proc.stderr or "").strip().splitlines()
        return None, f"git ls-files failed in {root}: {detail[0] if detail else proc.returncode}"
    return {part for part in proc.stdout.split("\0") if part}, ""


def _directives(text: str) -> list[dict]:
    """Every `.. name:: arg` with its option block, as the page writes it."""
    lines = text.splitlines()
    found: list[dict] = []
    for index, line in enumerate(lines):
        match = _DIRECTIVE.match(line)
        if not match:
            continue
        indent = len(match.group(1))
        options: dict[str, str] = {}
        cursor = index + 1
        while cursor < len(lines):
            candidate = lines[cursor]
            if not candidate.strip():
                look = cursor
                while look < len(lines) and not lines[look].strip():
                    look += 1
                if look < len(lines) and _OPTION.match(lines[look]) and len(lines[look]) - len(lines[look].lstrip()) > indent:
                    cursor = look
                    continue
                break
            if len(candidate) - len(candidate.lstrip()) <= indent:
                break
            option = _OPTION.match(candidate)
            if option:
                options[option.group(1)] = option.group(2).strip()
            cursor += 1
        found.append({"line": index + 1, "name": match.group(2), "arg": match.group(3).strip(), "options": options})
    return found


def _section(text: str, title: str) -> str:
    """The body under the H2 whose title is `title`, up to the next H2."""
    lines = text.splitlines()
    for index, line in enumerate(lines[:-1]):
        if line.strip() != title or not _UNDERLINE.match(lines[index + 1].strip()):
            continue
        body: list[str] = []
        for offset in range(index + 2, len(lines)):
            current = lines[offset]
            following = lines[offset + 1] if offset + 1 < len(lines) else ""
            if current.strip() and not current.startswith("..") and _UNDERLINE.match(following.strip()):
                break
            body.append(current)
        return "\n".join(body)
    return ""


def _table(text: str) -> list[list[str]]:
    """Rows of the first `list-table` in `text`; each row is its cells, trimmed."""
    rows: list[list[str]] = []
    current: list[str] | None = None
    cell_indent: int | None = None
    started = False
    for line in text.splitlines():
        if not started:
            started = ".. list-table::" in line
            continue
        start = _ROW_START.match(line)
        if start:
            current = [start.group(2).strip()]
            rows.append(current)
            cell_indent = None
            continue
        if current is None:
            continue
        cell = _CELL.match(line)
        if cell:
            cell_indent = len(cell.group(1))
            current.append(cell.group(2).strip())
            continue
        if line.strip() and cell_indent is not None and len(line) - len(line.lstrip()) > cell_indent:
            current[-1] = f"{current[-1]} {line.strip()}".strip()
    return rows


def _csv_meta(path: pathlib.Path) -> dict:
    """The `# key=value` header of a decision table; `values` keeps dimension order."""
    meta: dict = {"values": [], "dims": []}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("# "):
            continue
        key, _, value = line[2:].partition("=")
        if key == "values":
            dim, _, listing = value.partition(":")
            meta["values"].append((dim, listing.split("|")))
        elif key == "dims":
            meta["dims"] = [part.split(":")[0] for part in value.split(",")]
        else:
            meta[key] = value
    return meta


def _find_etl(env: dict, home: pathlib.Path) -> tuple[str | None, str]:
    """Where the ETL headers are, and where we looked when they were not."""
    looked: list[str] = []
    candidate = env.get("ETL_INC")
    if candidate:
        looked.append(f"$ETL_INC={candidate}")
        if (pathlib.Path(candidate) / "etl" / "limits.h").is_file():
            return candidate, ""
    pattern = home / ".conan2" / "p"
    found = sorted(pattern.glob("etl*/p/include")) if pattern.is_dir() else []
    looked.append(f"{pattern}/etl*/p/include ({len(found)} match(es))")
    usable = [path for path in found if (path / "etl" / "limits.h").is_file()]
    if len(usable) == 1:
        return str(usable[0]), ""
    if len(usable) > 1:
        return None, f"{len(usable)} ETL include trees match, so picking one would be arbitrary: " + "; ".join(looked)
    return None, "; ".join(looked)


def _unpinned(root: pathlib.Path) -> dict:
    """The figures a page publishes that no gate can pin, with their reasons.

    Kept in its own file rather than inside `figures.json`, because that file is rewritten
    whole by `make_figures.py` and by every parallel branch that draws a figure: an exception
    stored there survives neither. The declaration is also checked for staleness -- an entry
    naming a figure that does not exist, or a figure that is now pinned, is red -- so the list
    cannot quietly outlive what it was excusing.
    """
    path = root / UNPINNED
    try:
        doc = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return {}
    except json.JSONDecodeError:
        return {}
    return {str(k): str(v) for k, v in (doc.get("unpinned") or {}).items()}


def _library_tus(root: pathlib.Path) -> list[pathlib.Path]:
    """The translation units a program links, in a stable order.

    All of them, not a subset: `bridge.cpp` reaches into `bayes::` and `platform::`, and a
    hand-picked list would be a second, silently-drifting statement of the dependency graph.
    `version.c` is C, and g++ compiles it as C++ here, which is what the library's own
    single-TU build already relies on.
    """
    src = root / "src"
    if not src.is_dir():
        return []
    tus = [p for p in src.rglob("*") if p.is_file() and p.suffix in {".c", ".cpp"}]
    return sorted(tus, key=lambda p: p.as_posix())


def _guide_findings(root: pathlib.Path, guide: dict, pages: list[pathlib.Path],
                    tracked: set[str] | None) -> list[str]:
    """X9: a task page promises a program, a figure, seven parts and three failures."""
    findings: list[str] = []
    canonical = [str(item) for item in guide.get("canonical") or []]
    door_name = str(guide.get("door") or "index.rst")
    figure_prefix = str(guide.get("figure_prefix") or "")
    card_cells = [str(item) for item in guide.get("page_card") or []]
    fail_columns = [str(item) for item in guide.get("failure_table_columns") or []]
    min_rows = int(guide.get("min_failure_rows") or 0)
    no_claim = str(guide.get("does_not_claim") or "")
    door_spec = guide.get("door_task_table") or {}
    options = guide.get("include_options") or {}

    if not pages:
        return [f"X9 {guide.get('pages')} holds no .rst; a chapter that promises pages and ships none is the "
                f"defect this rule exists for"]
    if not canonical:
        return ["X9 guides_page.json declares no `canonical` part sequence; the seven parts cannot be checked"]

    for page in pages:
        text = page.read_text(encoding="utf-8")
        directives = _directives(text)
        includes = [item for item in directives if item["name"] == "literalinclude"]
        figures = [item for item in directives if item["name"] == "figure"]

        if page.name == door_name:
            # X9.7: a door, not a tutorial. Two branches because they mean different things:
            # a literalinclude is a page shipping a file (never allowed here), while the
            # compile command is a short block the design puts on this page on purpose.
            limit = int(door_spec.get("max_code_blocks", 0))
            blocks = [item for item in directives if item["name"] in ("code-block", "code")]
            if includes:
                findings.append(
                    f"X9.7 {page.name}:{includes[0]['line']} includes {includes[0]['arg']} on the door page; a "
                    f"door ships no literalinclude at all. A reader who needs the file is on the page the "
                    f"table names"
                )
            if len(blocks) > limit:
                findings.append(
                    f"X9.7 {page.name}:{blocks[limit]['line']} is code block {limit + 1} on the door page; it hosts "
                    f"at most {limit} — the compile command — because a door that teaches is a tutorial"
                )
            # X9.8: every task row says why.
            rows = _table(text)
            if len(rows) < 1 + int(door_spec.get("min_rows", 1)):
                findings.append(
                    f"X9.8 {page.name} has {len(rows)} table row(s); the door carries at least "
                    f"{int(door_spec.get('min_rows', 1))} tasks, one per page that exists"
                )
                continue
            header = _cells(rows[0])
            column = str(door_spec.get("because_column") or "Because")
            if column not in header:
                findings.append(f"X9.8 {page.name}: the task table has no {column!r} column; a row without a "
                                f"reason is a link, and this page is a door")
                continue
            at = header.index(column)
            for row in rows[1:]:
                cells = _cells(row)
                if at >= len(cells) or not cells[at]:
                    findings.append(f"X9.8 {page.name}: the row for {cells[0] if cells else '?'!r} leaves "
                                    f"{column!r} empty; every task has a reason it is on this page")
            continue

        # X9.1: one tracked program per page, shown with the options that make it readable.
        programs: set[str] = set()
        for item in includes:
            target = page.parent / item["arg"]
            try:
                rel = target.resolve().relative_to(root.resolve()).as_posix()
            except ValueError:
                rel = item["arg"]
            if not target.is_file():
                findings.append(f"X9.1 {page.name}:{item['line']} includes {item['arg']}, which does not exist")
            elif tracked is not None and rel not in tracked:
                findings.append(
                    f"X9.1 {page.name}:{item['line']} includes {rel}, which `git ls-files` does not report; a page "
                    f"may not link a file the repository does not ship"
                )
            suffix = pathlib.Path(item["arg"]).suffix
            if suffix in PROGRAM_SUFFIXES:
                programs.add(pathlib.Path(item["arg"]).name)
            for key in options.get(suffix) or []:
                if key not in item["options"]:
                    findings.append(
                        f"X9.1 {page.name}:{item['line']} includes {item['arg']} without :{key}:; a snippet with no "
                        f"language or no caption is the shape the nine transcripts had (I54)"
                    )
        if not programs:
            findings.append(
                f"X9.1 {page.name} includes no .cxx program; a task page shows a program that compiles, and a page "
                f"whose only includes are its own transcripts is an essay with samples"
            )
        if len(programs) > 1:
            findings.append(
                f"X9.1 {page.name} shows {len(programs)} different programs ({', '.join(sorted(programs))}); one "
                f"page, one program, so the figure and the transcript cannot come from different builds"
            )

        # X9.2: one figure of this page's own data.
        if len(figures) != 1:
            findings.append(f"X9.2 {page.name} has {len(figures)} `.. figure::`; a task page draws exactly one, "
                            f"produced by the program it shows")
        else:
            figure = figures[0]
            if not figure["arg"].startswith(figure_prefix):
                findings.append(f"X9.2 {page.name}:{figure['line']} points at {figure['arg']}; the figure belongs "
                                f"under {figure_prefix}")
            if not (page.parent / figure["arg"]).is_file():
                findings.append(f"X9.2 {page.name}:{figure['line']} points at {figure['arg']}, which does not exist")
            # "produced by the program it shows" was in the message and in the design, and in
            # no check: `figure_name_hint` sat in guides_page.json unread while a page could
            # draw any picture at all. X6 already ties every `OUT_*_decision.png` to its CSV;
            # this ties the figure to *this page's* program, which is the part a reader is
            # asked to believe.
            drawn = pathlib.Path(figure["arg"]).name
            own = {pathlib.Path(name).stem for name in programs}
            hint = str(guide.get("figure_name_hint") or "OUT_<program-stem>_decision.png")
            want = hint.replace("<program-stem>", sorted(own)[0]) if own else ""
            if own and drawn != want:
                findings.append(
                    f"X9.2 {page.name}:{figure['line']} draws {drawn}, but this page "
                    f"shows {sorted(own)[0]}; the name has to be {want} so the figure and the "
                    f"transcript cannot come from different builds (guides_page.json figure_name_hint)"
                )

        # X9.3: the seven parts, in order, once each.
        parts = [title for _line, title, mark in _headings(text) if mark == "-"]
        found: list[int] = []
        for part in canonical:
            hits = [index for index, title in enumerate(parts) if title == part]
            if not hits:
                findings.append(f"X9.3 {page.name} has no {part!r} section; the seven parts are the page, and a "
                                f"missing one is an unfinished page rather than a shorter one")
            elif len(hits) > 1:
                findings.append(f"X9.3 {page.name} repeats the {part!r} section; the gate cannot tell which body "
                                f"is the one the claim belongs to")
            else:
                found.append(hits[0])
        if len(found) == len(canonical) and found != sorted(found):
            findings.append(f"X9.3 {page.name} has all seven parts out of order; a reader comparing two pages "
                            f"needs the same order in both")

        # X9.4: the failures are a table with a check in it.
        rows = _table(_section(text, "How it goes wrong"))
        start = next((index for index, row in enumerate(rows) if _cells(row) == fail_columns), None)
        if start is None:
            findings.append(f"X9.4 {page.name} has no {fail_columns} table under `How it goes wrong`; a failure "
                            f"listed without its check is a warning, not a failure mode")
        elif len(rows) - start - 1 < min_rows:
            findings.append(f"X9.4 {page.name} lists {len(rows) - start - 1} failure mode(s), the rule asks for "
                            f"{min_rows}; the ones that compile cleanly are the point")

        # X9.5: the page says what it does not claim. Paragraphs are wrapped, so the search
        # collapses whitespace first -- the alternative is a rule that passes or fails on
        # where an author happened to break a line.
        evidence = re.sub(r"\s+", " ", _section(text, "Evidence"))
        if no_claim and no_claim not in evidence:
            findings.append(f"X9.5 {page.name} never says {no_claim!r} in `Evidence`; a page that only lists what "
                            f"covers it leaves the reader to infer a scope it never stated")

        # X9.6: the page card.
        first_part = min((line for line, title, mark in _headings(text) if title in canonical),
                         default=len(text.splitlines()))
        head = "\n".join(text.splitlines()[:first_part])
        card = [cell for row in _table(head) for cell in _cells(row)]
        for label in card_cells:
            if label not in card:
                findings.append(f"X9.6 {page.name} has no {label!r} in its page card; the reader decides whether "
                                f"to read from those three answers")
    return findings


def _guide_facts(guide: dict, pages: list[pathlib.Path]) -> list[str]:
    """What X9 saw, printed whether or not anything failed."""
    canonical = [str(item) for item in guide.get("canonical") or []]
    door_name = str(guide.get("door") or "index.rst")
    facts: list[str] = []
    checked = 0
    for page in pages:
        text = page.read_text(encoding="utf-8")
        parts = [title for _line, title, mark in _headings(text) if mark == "-"]
        words = len([word for line in text.splitlines() if not line.lstrip().startswith("..")
                     for word in line.split()])
        if page.name == door_name:
            facts.append(f"X9 door {page.name}: {words} word(s), {len(_table(text)) - 1} task row(s)")
            continue
        checked += 1
        extras = [title for title in parts if title not in canonical]
        facts.append(f"X9 {page.name}: {words} word(s)" + (f"; extra section(s) {extras}" if extras else ""))
    facts.append(f"X9 {checked} task page(s) and 1 door checked against {len(canonical)} part(s)")
    return facts


def _headings(text: str) -> list[tuple[int, str, str]]:
    """(line, title, underline character) for every section title in a page."""
    lines = text.splitlines()
    found: list[tuple[int, str, str]] = []
    for index, line in enumerate(lines[:-1]):
        title = line.strip()
        if not title or title.startswith(".."):
            continue
        underline = _ANY_UNDERLINE.match(lines[index + 1].strip())
        if underline is None:
            continue
        found.append((index + 1, title, underline.group(1)[0]))
    return found


def _cells(row: list[str]) -> list[str]:
    """A table row's cells with the markup a page card uses removed."""
    return [cell.replace("*", "").strip() for cell in row]


def _findings(root: pathlib.Path, doc: dict, guide: dict | None = None) -> tuple[list[str], list[str]]:
    """Return (findings, facts). Facts are printed whether or not anything failed."""
    findings: list[str] = []
    facts: list[str] = []
    pages_dir = root / PAGES
    examples_dir = root / EXAMPLES
    if not pages_dir.is_dir():
        return [f"{pages_dir} is not a directory; the page set cannot be read"], facts

    pages = sorted(pages_dir.glob("*.rst"))
    guide_dir = root / str((guide or {}).get("pages") or "")
    # X2 asks whether a generated file is shown by a page at all; a guide page shows one for
    # the same reason a domain page does, so the map it builds has to see both directories.
    # Leaving the guides out made every program added for that chapter report as unread.
    guide_pages = sorted(guide_dir.glob("*.rst")) if guide and guide_dir.is_dir() else []
    tracked, tracked_error = _tracked(root)

    # --- X1 -------------------------------------------------------------------------
    if tracked is None:
        findings.append(f"X1 {tracked_error}")
    else:
        skipped_pages = 0
        # Every page, for the same reason X2 scans every page: the front page links a file too,
        # and an unresolved include there produced eight build warnings while this rule -- which
        # exists to catch exactly that -- was looking only at `source/examples/`.
        for page in [*pages, *guide_pages, *sorted((root / "docs/sphinx/source").glob("*.rst"))]:
            if page.name == "_domain_template.rst":
                # The template's includes name `<domain>.cxx`, which is a placeholder and not a
                # path: the page is `:orphan:` and excluded from the build, so there is nothing
                # for a link to resolve to and nothing a reader could follow.
                skipped_pages += 1
                continue
            for directive in _directives(page.read_text(encoding="utf-8")):
                if directive["name"] != "literalinclude":
                    continue
                target = page.parent / directive["arg"]
                try:
                    rel = target.resolve().relative_to(root.resolve()).as_posix()
                except ValueError:
                    rel = directive["arg"]
                if not target.is_file():
                    findings.append(f"X1 {page.name}:{directive['line']} includes {directive['arg']}, which does not exist")
                elif rel not in tracked:
                    findings.append(
                        f"X1 {page.name}:{directive['line']} includes {rel}, which `git ls-files` does not report; "
                        f"a page may not link a file the repository does not ship"
                    )
        if skipped_pages:
            facts.append(f"X1 {skipped_pages} page(s) skipped: _domain_template.rst (an orphan template whose include paths are placeholders)")

    # --- X2 -------------------------------------------------------------------------
    included: dict[str, set[str]] = {}
    # Every page, not only the two chapters this gate otherwise walks. The front page shows a
    # program too, and a rule that asks "does any page show this" has to mean any page. The walk
    # is recursive for the same reason: a chapter that is not `examples/` or `guides/` -- the
    # Bayesian chapter is one -- shows a program of its own, and a non-recursive glob made every
    # such program report as output nobody shows. The template is skipped because its include
    # paths are placeholders, not files.
    every_page = [
        path
        for path in sorted((root / "docs/sphinx/source").rglob("*.rst"))
        if path.name != "_domain_template.rst"
    ]
    for page in every_page:
        for directive in _directives(page.read_text(encoding="utf-8")):
            if directive["name"] == "literalinclude":
                included.setdefault(pathlib.Path(directive["arg"]).name, set()).add(page.name)
    programs = (
        sorted(p for suffix in PROGRAM_SUFFIXES for p in examples_dir.glob(f"*{suffix}"))
        if examples_dir.is_dir()
        else []
    )
    if not programs:
        findings.append(f"X2 {EXAMPLES} holds no {' or '.join(PROGRAM_SUFFIXES)}; the pages show nothing runnable")
    for program in programs:
        # `.expected` is unconditional: a page that shows a program shows what it prints, and
        # a transcript nobody generates is a transcript that drifts (I54).
        if not program.with_suffix(".expected").is_file():
            findings.append(
                f"X2 {program.with_suffix('.expected').relative_to(root).as_posix()} is missing; {program.name} "
                f"has no generated transcript and the page would show output nobody produced"
            )
        # `.csv` is required only when a page shows one. A page whose argument is a single
        # decision needs no table, and demanding one would either force a decorative table
        # onto it or force the program to grow a `--csv` mode that prints a one-row file
        # pretending to be data. What the rule still forbids is the other direction: a `.csv`
        # that exists and that no page reads.
        table = program.with_suffix(".csv")
        shown = table.name in included
        if shown and not table.is_file():
            findings.append(
                f"X2 {table.relative_to(root).as_posix()} is missing; a page shows it and {program.name} "
                f"does not produce it"
            )
        for name in (program.name, program.with_suffix(".expected").name):
            if name not in included:
                findings.append(f"X2 {EXAMPLES}/{name} is not included by any page; generated output nobody shows drifts unread")
        if table.is_file() and not shown:
            findings.append(
                f"X2 {EXAMPLES}/{table.name} is generated and included by no page; generated output nobody shows "
                f"drifts unread"
            )
    if programs:
        tables = sum(1 for prog in programs if prog.with_suffix(".csv").is_file())
        facts.append(f"X2 {len(programs)} program(s), each with .expected; {tables} with a .csv table")

    # --- X3 -------------------------------------------------------------------------
    for page in pages:
        for directive in _directives(page.read_text(encoding="utf-8")):
            if directive["name"] != "literalinclude":
                continue
            suffix = pathlib.Path(directive["arg"]).suffix
            if suffix == ".cxx":
                required = (("language", "cpp"), ("linenos", None), ("caption", None), ("dedent", None))
            elif suffix == ".c":
                required = (("language", "c"), ("linenos", None), ("caption", None), ("dedent", None))
            elif suffix in (".expected", ".csv"):
                required = (("language", "text"), ("caption", None))
            else:
                continue
            where = f"{page.name}:{directive['line']}"
            for key, value in required:
                if key not in directive["options"]:
                    findings.append(
                        f"X3 {where} includes {directive['arg']} without :{key}:; the block renders as an "
                        f"unlabelled snippet ({suffix} needs {[f':{k}:' for k, _ in required]})"
                    )
                elif value is not None and directive["options"][key] != value:
                    findings.append(
                        f"X3 {where} includes {directive['arg']} with :{key}: {directive['options'][key]!r}, "
                        f"the rule wants {value!r}"
                    )
            if suffix in PROGRAM_SUFFIXES and "dedent" in directive["options"] and not directive["options"]["dedent"].isdigit():
                findings.append(f"X3 {where} :dedent: must be a number, got {directive['options']['dedent']!r}")

    # --- X4 -------------------------------------------------------------------------
    for page in pages:
        for index, line in enumerate(page.read_text(encoding="utf-8").splitlines()):
            if ".. code-block::" in line or ".. code::" in line:
                findings.append(
                    f"X4 {page.name}:{index + 1} carries `{line.strip()}`; a domain page shows no hand-written "
                    f"code — the program, its transcript and its table live in {EXAMPLES} and are included"
                )
    source_root = root / "docs/sphinx/source"
    site_python = sum(
        1
        for path in source_root.rglob("*.rst")
        for line in path.read_text(encoding="utf-8").splitlines()
        if "code-block:: python" in line
    )
    facts.append(f"X4 `.. code-block:: python` across docs/sphinx/source: {site_python}")

    # --- X5 -------------------------------------------------------------------------
    levels = doc.get("level_by_page") or {}
    f1 = sorted(name for name, level in levels.items() if level == "f1")
    f2_pages = [page for page in pages if page.name != "_domain_template.rst" and levels.get(page.name, "f2") != "f1"]
    for page in f2_pages:
        figures = [item for item in _directives(page.read_text(encoding="utf-8")) if item["name"] == "figure"]
        if len(figures) != 1:
            findings.append(
                f"X5 {page.name} has {len(figures)} `.. figure::`; an F2 page draws exactly one figure of its own "
                f"decision (the prior histogram is a directive, not a figure)"
            )
            continue
        figure = figures[0]
        target = page.parent / figure["arg"]
        if not figure["arg"].startswith("../../images/"):
            findings.append(f"X5 {page.name}:{figure['line']} points at {figure['arg']}; the figure belongs under ../../images/")
        if not target.is_file():
            findings.append(f"X5 {page.name}:{figure['line']} points at {figure['arg']}, which does not exist")
        prefix = f"OUT_{page.stem}_"
        if not pathlib.Path(figure["arg"]).name.startswith(prefix):
            findings.append(
                f"X5 {page.name}:{figure['line']} uses {pathlib.Path(figure['arg']).name}; the name must start with "
                f"{prefix!r} so one domain cannot be illustrated with another's data"
            )
    facts.append(
        f"X5 {len(f2_pages)} F2 page(s) checked; not checked: _domain_template.rst (a template)"
        + (f", {', '.join(f1)} (f1)" if f1 else "")
    )

    # --- X6 -------------------------------------------------------------------------
    pins_path = root / PINS
    pins: dict = {}
    if not pins_path.is_file():
        findings.append(f"X6 {PINS} is missing; nothing ties a figure to the data it was drawn from")
    else:
        try:
            pins = json.loads(pins_path.read_text(encoding="utf-8")).get("figures") or {}
        except json.JSONDecodeError as exc:
            findings.append(f"X6 {PINS} does not parse: {exc}")
        if not pins:
            findings.append(f"X6 {PINS} pins no figure")
        for domain, pin in sorted(pins.items()):
            # A grid is one figure per CSV, named after the program that wrote it. A curve
            # table is one figure per *panel*, so its entry names its CSV explicitly and its
            # PNG carries the panel's name -- one curve CSV can write several PNGs, and
            # deriving the file name from the entry key would ask for a CSV that no program
            # produces.
            if str(pin.get("kind") or "") == "curves":
                if not str(pin.get("csv") or ""):
                    findings.append(
                        f"X6 {domain}: a curves pin with no `csv`; which table drew this figure "
                        f"has to be written down, because the file name cannot say it"
                    )
                    continue
                table = root / EXAMPLES / str(pin["csv"])
                figure = root / IMAGES / f"OUT_{domain}.png"
            else:
                table = root / EXAMPLES / f"{domain}.csv"
                figure = root / IMAGES / f"OUT_{domain}_decision.png"
            if not table.is_file():
                findings.append(f"X6 {domain}: pinned, but {EXAMPLES}/{table.name} is missing")
            else:
                want, got = str(pin.get("csv_sha256") or ""), _sha(table)
                if want != got:
                    findings.append(f"X6 {domain}: {EXAMPLES}/{table.name} hashes {got[:12]}, the pin says {want[:12]}; redraw and re-pin")
            if not figure.is_file():
                findings.append(f"X6 {domain}: pinned, but {IMAGES}/{figure.name} is missing")
            else:
                want, got = str(pin.get("png_sha256") or ""), _sha(figure)
                if want != got:
                    findings.append(f"X6 {domain}: {IMAGES}/{figure.name} hashes {got[:12]}, the pin says {want[:12]}")
            rendered = root / SPHINX_IMAGES / figure.name
            if not rendered.is_file():
                findings.append(
                    f"X6 {SPHINX_IMAGES}/{figure.name} is missing; a page resolves "
                    f"`../../images/` against {SPHINX_IMAGES} and build.py copies it there, so the pin "
                    f"covers a file the build never renders"
                )
            elif table.is_file() and figure.is_file() and _sha(rendered) != _sha(figure):
                findings.append(
                    f"X6 {SPHINX_IMAGES}/{figure.name} differs from {IMAGES}/{figure.name}; "
                    f"the pinned figure and the rendered one are not the same bytes"
                )
        declared = _unpinned(root)
        for entry, why in sorted(declared.items()):
            # Declared unpinned means it *must not* be pinned: if someone found a way to pin it,
            # the exception is now an outdated excuse and the file has to lose the entry.
            if entry in pins:
                findings.append(
                    f"X6 {entry} is declared unpinned in {UNPINNED} and is also pinned; the exception "
                    f"outlived its reason, so delete the entry"
                )
            if not str(why).strip():
                findings.append(
                    f"X6 {entry} is declared unpinned with no reason; an exception without a why is how "
                    f"the exception becomes the rule"
                )
            if not (root / IMAGES / f"OUT_{entry}.png").is_file():
                findings.append(
                    f"X6 {entry} is declared unpinned in {UNPINNED} but {IMAGES}/OUT_{entry}.png does not "
                    f"exist; a declaration about a figure that is gone is a comment"
                )
        # Every drawn figure, not only the decision grids. A figure nobody pins is a figure
        # nobody can check, and the four `xpert_sim_*` plots had been published on two pages
        # since before this rule existed: their generator lives in a git-ignored directory and
        # needs a model file, so they cannot be redrawn from a clean clone. That is a fact worth
        # declaring, not one worth hiding -- but it has to be declared, or the next figure skips
        # the pin the same way and nobody notices for another month.
        for drawn in sorted((root / IMAGES).glob("OUT_*.png")):
            entry = drawn.stem.removeprefix("OUT_")
            if entry.endswith("_decision"):
                entry = entry.removesuffix("_decision")
            if entry not in pins and entry not in declared:
                findings.append(
                    f"X6 {IMAGES}/{drawn.name} is neither pinned nor declared unpinned; a figure nothing "
                    f"pins is a figure nobody can check, and {UNPINNED} is where an exception is meant to "
                    f"live, with its reason"
                )
        if pins:
            facts.append(f"X6 {len(pins)} figure(s) pinned")
        if declared:
            facts.append(f"X6 {len(declared)} figure(s) declared unpinned, with reason")

    # --- X7 -------------------------------------------------------------------------
    if programs:
        etl, why = _find_etl(dict(os.environ), pathlib.Path.home())
        compiler = shutil.which("g++") or shutil.which("c++")
        c_compiler = shutil.which("gcc") or shutil.which("cc")
        if compiler is None:
            facts.append("[skip] X7 no C++ compiler on PATH, so the programs cannot be run here")
        else:
            work = pathlib.Path(tempfile.mkdtemp())
            matched = 0
            skipped: list[str] = []
            try:
                for program in programs:
                    # Abstention is per file, not per run: a program that includes no project header
                    # compiles without ETL, so a gate that abstained globally would let its own
                    # selftest pass by refusing to look. The nine shipped examples all include
                    # `xpert/...`, which is why they still skip on a runner without conan.
                    needs_project = bool(
                        re.search(r'#\s*include\s*[<"]xpert/', program.read_text(encoding="utf-8"))
                    )
                    if needs_project and etl is None:
                        skipped.append(program.name)
                        continue
                    exe = work / program.stem
                    # A `.c` page is compiled as C and linked as C++, because that is what the
                    # page tells the reader to do: "the C interface is implemented by C++ code,
                    # the final executable must link the C++ runtime". Compiling it as C++ would
                    # accept `void *` conversions the language it is written in rejects, so the
                    # check would pass on a program that does not build anywhere.
                    is_c = program.suffix == ".c"
                    if is_c and c_compiler is None:
                        skipped.append(program.name)
                        continue
                    obj = work / f"{program.stem}.o"
                    if is_c:
                        cargs = [c_compiler, "-std=c11", "-Wall", "-Wextra", "-Werror"]
                        if needs_project:
                            cargs += ["-I", str(root / "include"), "-isystem", etl]
                        build = subprocess.run(
                            [*cargs, "-c", str(program), "-o", str(obj)],
                            capture_output=True, text=True, check=False,
                        )
                        if build.returncode == 0:
                            link = [compiler, "-std=c++17", str(obj)]
                            if needs_project:
                                link += ["-I", str(root / "include"), "-isystem", etl]
                                link += [str(tu) for tu in _library_tus(root)]
                            build = subprocess.run(
                                [*link, "-o", str(exe)], capture_output=True, text=True, check=False,
                            )
                        if build.returncode != 0:
                            first = (build.stderr or "").strip().splitlines()[:2]
                            findings.append(f"X7 {program.name} does not compile: {' / '.join(first)}")
                            continue
                        command = []  # already built
                    else:
                        command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror"]
                    if needs_project and not is_c:
                        command += ["-I", str(root / "include"), "-isystem", etl]
                        # Link the library's translation units. Without them a page could only
                        # show header-only code, so `xpert_rule_decide` and `xpert_bayes_load_model`
                        # — the two things a task page most needs to demonstrate — were
                        # `undefined reference` and every page had to apologise for not calling
                        # the entry point it was named after. The five TUs below build with
                        # nothing but the ETL headers (verified: no conan, no archive), so this
                        # does not widen the gate's dependencies. A program must not `#include`
                        # one of them, or the symbol is defined twice.
                        command += [str(tu) for tu in _library_tus(root)]
                    if command:
                        build = subprocess.run(
                            [*command, str(program), "-o", str(exe)],
                            capture_output=True, text=True, check=False,
                        )
                        if build.returncode != 0:
                            first = (build.stderr or "").strip().splitlines()[:2]
                            findings.append(f"X7 {program.name} does not compile: {' / '.join(first)}")
                            continue
                    ok = True
                    for args, suffix, what in (([], ".expected", "stdout"), (["--csv"], ".csv", "--csv")):
                        sibling = program.with_suffix(suffix)
                        run = subprocess.run([str(exe), *args], capture_output=True, text=True, check=False)
                        if run.returncode != 0:
                            findings.append(f"X7 {program.name} {what} exited {run.returncode}: {(run.stderr or '').strip()[:160]}")
                            ok = False
                            continue
                        if not sibling.is_file():
                            continue  # X2 named it
                        if run.stdout != sibling.read_text(encoding="utf-8"):
                            findings.append(
                                f"X7 {program.name} {what} differs from {sibling.name}; the page shows a transcript "
                                f"the program does not print — regenerate it from the program"
                            )
                            ok = False
                    matched += 1 if ok else 0
            finally:
                shutil.rmtree(work, ignore_errors=True)
            checked = len(programs) - len(skipped)
            if skipped:
                head = (
                    f"X7 {matched}/{checked} program(s) compiled and matched their files"
                    if checked
                    else "X7 nothing compiled here"
                )
                facts.append(
                    f"{head}; {len(skipped)} need the project headers and this runner has no ETL "
                    f"(looked at {why}) — run `conan create .` once, or set ETL_INC, to check them"
                )
            else:
                facts.append(f"X7 {matched}/{checked} program(s) compiled and matched their files")

    # --- X8 -------------------------------------------------------------------------
    for page in f2_pages:
        rows = _table(_section(page.read_text(encoding="utf-8"), "Input vocabulary"))
        if len(rows) < 2:
            findings.append(f"X8 {page.name} has no `Input vocabulary` list-table; the vocabulary a reader checks is not there")
            continue
        table = root / EXAMPLES / f"{page.stem}.csv"
        if not table.is_file():
            continue  # X6 named it
        meta = _csv_meta(table)
        body = rows[1:]
        if len(body) != len(meta["values"]):
            findings.append(
                f"X8 {page.name}: the table has {len(body)} row(s), the pack declares {len(meta['values'])} "
                f"dimension(s) ({', '.join(dim for dim, _ in meta['values'])}); one row per dimension, in the pack's order"
            )
        for (dimension, declared), row in zip(meta["values"], body):
            if len(row) < 2:
                findings.append(f"X8 {page.name}: the row for {dimension!r} has {len(row)} cell(s); a row is Dimension, Values, Unknown means")
                continue
            page_values = [value.strip() for value in row[1].split(",") if value.strip()]
            csv_values = [value for value in declared if value != "unknown"]
            if page_values != csv_values:
                findings.append(
                    f"X8 {page.name}: row {row[0]!r} ({dimension}) lists {page_values}, the decision table declares "
                    f"{csv_values} (from {EXAMPLES}/{page.stem}.csv `# values={dimension}:...`); the page table and the "
                    f"figure's axis labels come from the same place and must not disagree"
                )

    # --- X9 -------------------------------------------------------------------------
    if guide:
        findings.extend(_guide_findings(root, guide, guide_pages, tracked))
        facts.extend(_guide_facts(guide, guide_pages))
    return findings, facts


def check(root: pathlib.Path) -> int:
    try:
        doc = json.loads(CONFIG.read_text(encoding="utf-8"))
        guide = json.loads(GUIDE_CONFIG.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"[docsexamples] cannot run: {exc}")
        return 2
    findings, facts = _findings(root, doc, guide)
    for fact in facts:
        print(f"[docsexamples] {fact}")
    if findings:
        print(f"[docsexamples] {len(findings)} finding(s)")
        for item in findings:
            print(f"  - {item}")
        return 1
    print("[docsexamples] ok")
    return 0


# ---------------------------------------------------------------------------
# selftest
# ---------------------------------------------------------------------------

_CSV = (
    "# xpert decision table v1\n"
    "# domain=doc\n"
    "# dims=ware:3,soil:3\n"
    "# values=ware:ceramic|glass|unknown\n"
    "# values=soil:light|heavy|unknown\n"
    "# labels=eco50\n"
    "case,d0,d1,label\n"
    "0,0,0,eco50\n"
)

_PROGRAM = """#include <cstdio>
int main(int argc, char** argv) {
    if (argc > 1 && argv != nullptr) {
        std::printf(
            "# xpert decision table v1\\n"
            "# domain=doc\\n"
            "# dims=ware:3,soil:3\\n"
            "# values=ware:ceramic|glass|unknown\\n"
            "# values=soil:light|heavy|unknown\\n"
            "# labels=eco50\\n"
            "case,d0,d1,label\\n"
            "0,0,0,eco50\\n");
        return 0;
    }
    std::printf("doc_rule: 1 case\\n");
    return 0;
}
"""

_EXPECTED = "doc_rule: 1 case\n"

_PAGE = """Doc: an F2 example
==================

.. domain-banner:: doc_rule
   :title: Fidelity

Dual-engine coexistence
-----------------------

.. domain-coexistence::

.. domain-prior:: doc_bayes

This example is uncalibrated and falls back to ``m0_alpha`` (Fallback).

Input vocabulary
----------------

.. list-table::
   :header-rows: 1
   :widths: 18 42 40

   * - Dimension
     - Values
     - Unknown means
   * - Ware
     - ceramic, glass
     - the load was not classified
   * - Soil
     - light, heavy
     - the soil was not read

Derived facts and conditions
----------------------------

None.

Decision cascade (rule engine)
------------------------------

The cascade.

.. literalinclude:: ../../examples/doc.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: doc.cxx
   :start-after: // [rule]
   :end-before: // [/rule]

.. figure:: ../../images/OUT_doc_decision.png
   :alt: the four cases
   :width: 900
   :align: center

   Each cell is one call.

.. literalinclude:: ../../examples/doc.csv
   :language: text
   :caption: doc.csv

Inference topology (Bayesian engine)
------------------------------------

The topology.

.. literalinclude:: ../../examples/doc.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: doc.cxx
   :start-after: // [bayes]
   :end-before: // [/bayes]

Output vocabulary
-----------------

The vocabulary.

Thresholds and constraint roles
-------------------------------

Thresholds.

Learning demonstration
----------------------

Learning.

.. literalinclude:: ../../examples/doc.expected
   :language: text
   :caption: doc.expected

Provenance and assumptions
--------------------------

Provenance.

Disclaimer and "may not say"
----------------------------

No accuracy is claimed.
"""


_GUIDE_DOOR = """Guides by task
==============

The door.

.. list-table::
   :header-rows: 1

   * - Task
     - Page
     - Because
   * - do the thing
     - doc-guide
     - the program on that page is the shortest proof it works
   * - look the thing up
     - reference
     - a contract answers what a call returns, not what to do first
   * - understand the thing
     - framework
     - the comparison lives there

.. code-block:: sh

   g++ -std=c++17 docs/sphinx/examples/doc.cxx
"""

_GUIDE_PAGE = """Doing the thing
===============

The lead.

.. list-table:: Page card
   :header-rows: 0

   * - **Before you start**
     - a table
     - **After this page**
     - a pack
   * - **Evidence**
     - ``interface-split-is-declared``
     - **Out of range**
     - proof

The task
--------

What finishing means.

What you need
-------------

.. list-table::
   :header-rows: 1

   * - Header
     - Responsible for
   * - ``doc.hpp``
     - the thing

A minimal program
-----------------

.. literalinclude:: ../../examples/doc.cxx
   :language: cpp
   :linenos:
   :dedent: 4
   :caption: doc.cxx — the program

.. literalinclude:: ../../examples/doc.expected
   :language: text
   :caption: doc.expected — what it prints

Where the numbers come from
---------------------------

From the pack.

How it goes wrong
-----------------

.. list-table::
   :header-rows: 1

   * - Symptom
     - Cause
     - Check
   * - one
     - two
     - three
   * - four
     - five
     - six
   * - seven
     - eight
     - nine

Evidence
--------

One claim id covers part of this page. This page does not claim the thing is
correct.

Figure
------

.. figure:: ../../images/OUT_doc_decision.png
   :alt: the thing

   Cells. **It does not show a confidence.**
"""


def _guide_doc(doc: dict | None = None) -> dict:
    guide = json.loads(json.dumps(doc or json.loads(GUIDE_CONFIG.read_text(encoding="utf-8"))))
    guide["pages"] = GUIDE_PAGES
    return guide


def _fixture(doc: dict | None = None) -> tuple[dict, pathlib.Path]:
    """A one-domain tree that passes every rule until a fixture breaks one of them."""
    doc = json.loads(json.dumps(doc or json.loads(CONFIG.read_text(encoding="utf-8"))))
    doc["pages"] = PAGES
    tmp = pathlib.Path(tempfile.mkdtemp())
    pages = tmp / PAGES
    examples = tmp / EXAMPLES
    images = tmp / IMAGES
    for directory in (pages, examples, images, tmp / "include"):
        directory.mkdir(parents=True, exist_ok=True)
    (pages / "doc.rst").write_text(_PAGE, encoding="utf-8")
    (examples / "doc.cxx").write_text(_PROGRAM, encoding="utf-8")
    (examples / "doc.expected").write_text(_EXPECTED, encoding="utf-8")
    (examples / "doc.csv").write_text(_CSV, encoding="utf-8")
    (images / "OUT_doc_decision.png").write_bytes(b"\x89PNG\r\n\x1a\nfixture")
    sphinx_images = tmp / SPHINX_IMAGES
    sphinx_images.mkdir(parents=True, exist_ok=True)
    (sphinx_images / "OUT_doc_decision.png").write_bytes(b"\x89PNG\r\n\x1a\nfixture")
    guide_pages = tmp / GUIDE_PAGES
    guide_pages.mkdir(parents=True, exist_ok=True)
    (guide_pages / "index.rst").write_text(_GUIDE_DOOR, encoding="utf-8")
    (guide_pages / "doc-guide.rst").write_text(_GUIDE_PAGE, encoding="utf-8")
    (examples / "figures.json").write_text(
        json.dumps({"figures": {"doc": {"csv_sha256": _sha(examples / "doc.csv"), "png_sha256": _sha(images / "OUT_doc_decision.png")}}}),
        encoding="utf-8",
    )
    # An empty declaration file, because X6 reads it unconditionally: a fixture tree has to
    # look like a tree where somebody could have written an exception, and the tests that
    # exercise one overwrite this.
    unpinned = tmp / UNPINNED
    unpinned.parent.mkdir(parents=True, exist_ok=True)
    unpinned.write_text(json.dumps({"schema": 1, "unpinned": {}}), encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=tmp, capture_output=True, check=False)
    subprocess.run(["git", "add", "-A"], cwd=tmp, capture_output=True, check=False)
    return doc, tmp


def _rewrite(path: pathlib.Path, old: str, new: str) -> None:
    text = path.read_text(encoding="utf-8")
    if old not in text:
        raise AssertionError(f"fixture edit did not apply: {old[:60]!r}")
    path.write_text(text.replace(old, new, 1), encoding="utf-8")


def _page(root: pathlib.Path) -> pathlib.Path:
    return root / PAGES / "doc.rst"


def _examples(root: pathlib.Path) -> pathlib.Path:
    return root / EXAMPLES


def _guide_page(root: pathlib.Path) -> pathlib.Path:
    return root / GUIDE_PAGES / "doc-guide.rst"


def _guide_door(root: pathlib.Path) -> pathlib.Path:
    return root / GUIDE_PAGES / "index.rst"


def _add_page(root: pathlib.Path, name: str, text: str) -> None:
    (root / PAGES / name).write_text(text, encoding="utf-8")
    subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)


def _verdict(root: pathlib.Path, doc: dict, needle: str | None = None) -> tuple[bool, str]:
    """True when the tree passes (or fails with `needle`); plus what to print when it does not."""
    findings, _facts = _findings(root, doc, _guide_doc())
    if needle is None:
        return not findings, (findings[0] if findings else "")
    hits = [item for item in findings if needle in item]
    return bool(hits), (findings[0] if findings else "")


def selftest() -> int:
    """Every rule gets a tree that must go red, and the unbroken tree that must not."""

    def case_pass(root: pathlib.Path, doc: dict) -> tuple[bool, str]:
        return _verdict(root, doc)

    cases: list[tuple[str, callable]] = []

    # --- the tree itself -------------------------------------------------------------
    cases.append(("the fixture tree passes every rule", case_pass))

    # --- X1 --------------------------------------------------------------------------
    def x1_untracked(root: pathlib.Path, doc: dict):
        subprocess.run(["git", "rm", "--cached", "-q", f"{EXAMPLES}/doc.cxx"], cwd=root, capture_output=True, check=False)
        return _verdict(root, doc, "git ls-files")

    cases.append(("X1 an include that git does not report fails", x1_untracked))
    def x1_absent(root: pathlib.Path, doc: dict):
        (_examples(root) / "doc.csv").unlink()
        return _verdict(root, doc, "which does not exist")

    cases.append(("X1 an include with no file behind it fails", x1_absent))

    # --- X2 --------------------------------------------------------------------------
    def x2_no_csv(root: pathlib.Path, doc: dict):
        (_examples(root) / "doc.csv").unlink()
        return _verdict(root, doc, "is missing")

    def x2_unshown(root: pathlib.Path, doc: dict):
        _rewrite(
            _page(root),
            ".. literalinclude:: ../../examples/doc.expected\n   :language: text\n   :caption: doc.expected\n",
            "",
        )
        # The guide page includes the same transcript, so dropping it from the domain page is
        # no longer enough to make the file unread: X2 asks whether *a* page shows it.
        _rewrite(
            _guide_page(root),
            ".. literalinclude:: ../../examples/doc.expected\n   :language: text\n"
            "   :caption: doc.expected — what it prints\n",
            "",
        )
        return _verdict(root, doc, "not included by any page")

    cases.append(("X2 a program without its .csv fails", x2_no_csv))
    cases.append(("X2 a generated file no page includes fails", x2_unshown))

    # --- X3 --------------------------------------------------------------------------
    def x3_no_linenos(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "   :linenos:\n   :dedent: 4\n   :caption: doc.cxx\n", "   :dedent: 4\n   :caption: doc.cxx\n")
        return _verdict(root, doc, "without :linenos:")

    def x3_no_dedent(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "   :linenos:\n   :dedent: 4\n   :caption: doc.cxx\n", "   :linenos:\n   :caption: doc.cxx\n")
        return _verdict(root, doc, "without :dedent:")

    def x3_python(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "   :language: text\n   :caption: doc.expected", "   :language: python\n   :caption: doc.expected")
        return _verdict(root, doc, "the rule wants 'text'")

    cases.append(("X3 an include without :linenos: fails", x3_no_linenos))
    cases.append(("X3 a main() snippet without :dedent: fails", x3_no_dedent))
    cases.append(("X3 a transcript labelled python fails", x3_python))

    # --- X4 --------------------------------------------------------------------------
    def x4_code_block(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "The cascade.\n", 'The cascade.\n\n.. code-block:: python\n\n   x.rule_shape("doc_rule") = [2, 2]\n')
        return _verdict(root, doc, "code-block:: python")

    cases.append(("X4 a hand-written code block on a domain page fails", x4_code_block))

    # --- X5 --------------------------------------------------------------------------
    def x5_bad_name(root: pathlib.Path, doc: dict):
        (root / SPHINX_IMAGES / "doc_table.png").write_bytes(b"\x89PNG\r\n\x1a\nother")
        _rewrite(_page(root), "OUT_doc_decision.png", "doc_table.png")
        return _verdict(root, doc, "the name must start with")

    def x5_two(root: pathlib.Path, doc: dict):
        _rewrite(
            _page(root),
            "   Each cell is one call.\n",
            "   Each cell is one call.\n\n.. figure:: ../../images/OUT_doc_decision.png\n   :alt: again\n   :width: 900\n\n   Again.\n",
        )
        return _verdict(root, doc, "`.. figure::`")

    def x5_dir(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "../../images/OUT_doc_decision.png", "../../examples/OUT_doc_decision.png")
        return _verdict(root, doc, "belongs under ../../images/")

    def x5_absent(root: pathlib.Path, doc: dict):
        (root / SPHINX_IMAGES / "OUT_doc_decision.png").unlink()
        return _verdict(root, doc, "which does not exist")

    cases.append(("X5 a figure named dishwasher_table.png fails", x5_bad_name))
    cases.append(("X5 two figures on one page fail", x5_two))
    cases.append(("X5 a figure outside ../../images/ fails", x5_dir))
    cases.append(("X5 a figure whose file is absent fails", x5_absent))

    # --- X6 --------------------------------------------------------------------------
    def x6_data(root: pathlib.Path, doc: dict):
        with (_examples(root) / "doc.csv").open("a", encoding="utf-8") as handle:
            handle.write("1,1,1,eco50\n")
        return _verdict(root, doc, "redraw")

    def x6_redrawn(root: pathlib.Path, doc: dict):
        (root / IMAGES / "OUT_doc_decision.png").write_bytes(b"\x89PNG\r\n\x1a\nredrawn")
        return _verdict(root, doc, "hashes")

    def x6_unpinned(root: pathlib.Path, doc: dict):
        (root / IMAGES / "OUT_other_decision.png").write_bytes(b"\x89PNG\r\n\x1a\nx")
        return _verdict(root, doc, "neither pinned nor declared unpinned")

    def x6_no_pins(root: pathlib.Path, doc: dict):
        (root / EXAMPLES / "figures.json").unlink()
        return _verdict(root, doc, "is missing")

    cases.append(("X6 data changed under the figure fails", x6_data))
    cases.append(("X6 a redrawn figure that was not re-pinned fails", x6_redrawn))
    cases.append(("X6 a figure with no pin fails", x6_unpinned))
    cases.append(("X6 a missing figures.json fails", x6_no_pins))

    def x6_declared_with_reason(root: pathlib.Path, doc: dict):
        # The four `xpert_sim_*` plots have no generator in this repository. Declaring one is
        # the honest answer; declaring it with an empty reason is not.
        other = root / IMAGES / "OUT_other.png"
        other.write_bytes(b"\x89PNG\r\n\x1a\nsim")
        (root / UNPINNED).write_text(
            json.dumps({"unpinned": {"other": "no generator in the tree; the data lives in a "
                                                "gitignored directory"}}),
            encoding="utf-8",
        )
        return _verdict(root, doc)

    def x6_declared_without_reason(root: pathlib.Path, doc: dict):
        other = root / IMAGES / "OUT_other.png"
        other.write_bytes(b"\x89PNG\r\n\x1a\nsim")
        (root / UNPINNED).write_text(json.dumps({"unpinned": {"other": "  "}}), encoding="utf-8")
        return _verdict(root, doc, "with no reason")

    def x6_declared_but_pinned(root: pathlib.Path, doc: dict):
        other = root / IMAGES / "OUT_other.png"
        other.write_bytes(b"\x89PNG\r\n\x1a\nsim")
        (root / UNPINNED).write_text(json.dumps({"unpinned": {"doc": "stale"}}), encoding="utf-8")
        return _verdict(root, doc, "outlived its reason")

    def x6_declared_but_absent(root: pathlib.Path, doc: dict):
        (root / UNPINNED).write_text(json.dumps({"unpinned": {"gone": "it left"}}), encoding="utf-8")
        return _verdict(root, doc, "is a comment")

    cases.append(("X6 a figure declared unpinned with a reason passes", x6_declared_with_reason))
    cases.append(("X6 a figure declared unpinned with no reason fails", x6_declared_without_reason))
    cases.append(("X6 a declaration that outlived its reason fails", x6_declared_but_pinned))
    cases.append(("X6 a declaration for a figure that is gone fails", x6_declared_but_absent))

    # --- X7 --------------------------------------------------------------------------
    def x7_character(root: pathlib.Path, doc: dict):
        (_examples(root) / "doc.expected").write_text("doc_rule: 1 casE\n", encoding="utf-8")
        return _verdict(root, doc, "stdout differs")

    def x7_csv(root: pathlib.Path, doc: dict):
        text = (_examples(root) / "doc.csv").read_text(encoding="utf-8").replace("eco50", "eco5O")
        (_examples(root) / "doc.csv").write_text(text, encoding="utf-8")
        return _verdict(root, doc, "--csv differs")

    def x7_broken(root: pathlib.Path, doc: dict):
        (_examples(root) / "doc.cxx").write_text("int main( { return 0; }\n", encoding="utf-8")
        return _verdict(root, doc, "does not compile")

    cases.append(("X7 a transcript wrong by one character fails", x7_character))
    cases.append(("X7 the csv wrong by one character fails", x7_csv))
    cases.append(("X7 a program that does not compile fails", x7_broken))

    # The linking half. `doc.cxx` is header-only, so it would compile in a gate that linked
    # nothing -- which is what X7 did, and why no page could call `xpert_rule_decide`. This
    # fixture adds a translation unit under `src/` and a program that calls it, so the gate
    # has to link to stay green. It abstains like every other X7 case when ETL is absent.
    def x7_links_a_tu(root: pathlib.Path, doc: dict) -> tuple[bool, str]:
        include = root / "include" / "xpert"
        include.mkdir(parents=True, exist_ok=True)
        (include / "doc_lib.hpp").write_text("int doc_lib_answer();\n", encoding="utf-8")
        src = root / "src"
        src.mkdir(parents=True, exist_ok=True)
        (src / "doc_lib.cpp").write_text("int doc_lib_answer() { return 1; }\n", encoding="utf-8")
        (_examples(root) / "doc.cxx").write_text(
            '#include <cstdio>\n#include "xpert/doc_lib.hpp"\n'
            'int main(int argc, char** argv) {\n'
            '    if (doc_lib_answer() != 1) { return 2; }\n'
            '    if (argc > 1 && argv != nullptr) {\n'
            '        std::printf(\n'
            '            "# xpert decision table v1\\n"\n'
            '            "# domain=doc\\n"\n'
            '            "# dims=ware:3,soil:3\\n"\n'
            '            "# values=ware:ceramic|glass|unknown\\n"\n'
            '            "# values=soil:light|heavy|unknown\\n"\n'
            '            "# labels=eco50\\n"\n'
            '            "case,d0,d1,label\\n"\n'
            '            "0,0,0,eco50\\n");\n'
            '        return 0;\n    }\n'
            '    std::printf("doc_rule: 1 case\\n");\n'
            '    return 0;\n}\n',
            encoding="utf-8",
        )
        subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)
        return _verdict(root, doc)

    cases.append(("X7 links the library, so a page may call an entry point", x7_links_a_tu))

    def x7_c_is_c(root: pathlib.Path, doc: dict) -> tuple[bool, str]:
        # `malloc` returns `void *`. Assigning it to `int *` without a cast is valid C and a
        # hard error in C++, so this file compiles only if the gate used the C compiler. It is
        # the difference between checking that a page's C builds and checking that some C-like
        # text builds.
        src = root / EXAMPLES / "doc_c.c"
        src.write_text(
            "#include <stdio.h>\n#include <stdlib.h>\n"
            "int main(void) {\n    int *p = malloc(sizeof *p);\n"
            "    if (p == NULL) { return 1; }\n    *p = 4;\n"
            '    printf("%d\\n", *p);\n    free(p);\n    return 0;\n}\n',
            encoding="utf-8",
        )
        src.with_suffix(".expected").write_text("4\n", encoding="utf-8")
        _rewrite(
            _page(root),
            ".. literalinclude:: ../../examples/doc.cxx",
            ".. literalinclude:: ../../examples/doc_c.c\n"
            "   :language: c\n   :linenos:\n   :dedent: 4\n   :caption: doc_c.c\n\n"
            ".. literalinclude:: ../../examples/doc_c.expected\n"
            "   :language: text\n   :caption: doc_c.expected\n\n"
            ".. literalinclude:: ../../examples/doc.cxx",
        )
        subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)
        return _verdict(root, doc)

    cases.append(("X7 compiles a .c with the C compiler, not as C++", x7_c_is_c))

    # --- X8 --------------------------------------------------------------------------
    def x8_removed(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "     - ceramic, glass\n", "     - ceramic\n")
        return _verdict(root, doc, "lists ['ceramic']")

    def x8_renamed(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "     - ceramic, glass\n", "     - ceramic, crystal\n")
        return _verdict(root, doc, "lists ['ceramic', 'crystal']")

    def x8_unknown(root: pathlib.Path, doc: dict):
        _rewrite(_page(root), "     - ceramic, glass\n", "     - ceramic, glass, unknown\n")
        return _verdict(root, doc, "'unknown'")

    def x8_reordered(root: pathlib.Path, doc: dict):
        _rewrite(
            _page(root),
            "   * - Ware\n     - ceramic, glass\n     - the load was not classified\n"
            "   * - Soil\n     - light, heavy\n     - the soil was not read\n",
            "   * - Soil\n     - light, heavy\n     - the soil was not read\n"
            "   * - Ware\n     - ceramic, glass\n     - the load was not classified\n",
        )
        return _verdict(root, doc, "(ware) lists ['light', 'heavy']")

    cases.append(("X8 a value removed from the page table fails", x8_removed))
    cases.append(("X8 a value renamed on the page fails", x8_renamed))
    cases.append(("X8 the unknown value listed on the page fails", x8_unknown))
    cases.append(("X8 a reordered page table fails", x8_reordered))

    # --- X9 --------------------------------------------------------------------------
    def x9_no_program(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_page(root),
            ".. literalinclude:: ../../examples/doc.cxx\n   :language: cpp\n   :linenos:\n"
            "   :dedent: 4\n   :caption: doc.cxx — the program\n\n",
            "",
        )
        return _verdict(root, doc, "includes no .cxx program")

    def x9_untracked(root: pathlib.Path, doc: dict):
        subprocess.run(["git", "rm", "--cached", "-q", f"{EXAMPLES}/doc.cxx"], cwd=root, capture_output=True, check=False)
        return _verdict(root, doc, "X9.1")

    def x9_two_figures(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_page(root),
            "   Cells. **It does not show a confidence.**\n",
            "   Cells.\n\n.. figure:: ../../images/OUT_doc_decision.png\n   :alt: again\n\n   Again.\n",
        )
        return _verdict(root, doc, "`.. figure::`")

    def x9_figure_outside(root: pathlib.Path, doc: dict):
        _rewrite(_guide_page(root), "../../images/OUT_doc_decision.png", "../../examples/OUT_doc_decision.png")
        return _verdict(root, doc, "belongs under ../../images/")

    def x9_figure_absent(root: pathlib.Path, doc: dict):
        (root / SPHINX_IMAGES / "OUT_doc_decision.png").unlink()
        return _verdict(root, doc, "which does not exist")

    def x9_figure_named_after_the_page(root: pathlib.Path, doc: dict):
        # The design says the figure comes from the program the page shows; naming it after
        # the page was allowed by every check while `figure_name_hint` went unread.
        named = root / SPHINX_IMAGES / "OUT_doc_guide_decision.png"
        named.write_bytes(b"\x89PNG\r\n\x1a\nfixture")
        _rewrite(_guide_page(root), "OUT_doc_decision.png", "OUT_doc_guide_decision.png")
        return _verdict(root, doc, "the name has to be OUT_doc_decision.png")


    def x9_missing_part(root: pathlib.Path, doc: dict):
        _rewrite(_guide_page(root), "Where the numbers come from\n---------------------------\n\nFrom the pack.\n\n", "")
        return _verdict(root, doc, "Where the numbers come from")

    def x9_out_of_order(root: pathlib.Path, doc: dict):
        text = _guide_page(root).read_text(encoding="utf-8")
        where = "Where the numbers come from\n---------------------------\n\nFrom the pack.\n\n"
        how = (
            "How it goes wrong\n-----------------\n\n.. list-table::\n   :header-rows: 1\n\n"
            "   * - Symptom\n     - Cause\n     - Check\n   * - one\n     - two\n     - three\n"
            "   * - four\n     - five\n     - six\n   * - seven\n     - eight\n     - nine\n\n"
        )
        assert where in text and how in text
        _guide_page(root).write_text(
            text.replace(where, "\x00").replace(how, where).replace("\x00", how), encoding="utf-8"
        )
        return _verdict(root, doc, "out of order")

    def x9_two_failures(root: pathlib.Path, doc: dict):
        _rewrite(_guide_page(root), "   * - seven\n     - eight\n     - nine\n", "")
        return _verdict(root, doc, "failure mode(s)")

    def x9_no_disclaimer(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_page(root),
            "One claim id covers part of this page. This page does not claim the thing is\ncorrect.",
            "One claim id covers part of this page.",
        )
        return _verdict(root, doc, "does not claim")

    def x9_no_card(root: pathlib.Path, doc: dict):
        text = _guide_page(root).read_text(encoding="utf-8")
        start = text.index(".. list-table:: Page card")
        end = text.index("The task\n--------")
        _guide_page(root).write_text(text[:start] + text[end:], encoding="utf-8")
        return _verdict(root, doc, "page card")

    def x9_door_code(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_door(root),
            "   g++ -std=c++17 docs/sphinx/examples/doc.cxx\n",
            "   g++ -std=c++17 docs/sphinx/examples/doc.cxx\n\n"
            ".. literalinclude:: ../../examples/doc.cxx\n   :language: cpp\n",
        )
        return _verdict(root, doc, "ships no literalinclude at all")

    def x9_door_two_blocks(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_door(root),
            "   g++ -std=c++17 docs/sphinx/examples/doc.cxx\n",
            "   g++ -std=c++17 docs/sphinx/examples/doc.cxx\n\n.. code-block:: sh\n\n   ./a.out\n",
        )
        return _verdict(root, doc, "is code block 2")

    def x9_no_because(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_door(root),
            "   * - understand the thing\n     - framework\n     - the comparison lives there\n",
            "   * - understand the thing\n     - framework\n     - \n",
        )
        return _verdict(root, doc, "leaves 'Because' empty")

    def x9_no_linenos(root: pathlib.Path, doc: dict):
        _rewrite(
            _guide_page(root),
            "   :linenos:\n   :dedent: 4\n   :caption: doc.cxx — the program\n",
            "   :dedent: 4\n   :caption: doc.cxx — the program\n",
        )
        return _verdict(root, doc, "without :linenos:")

    cases.append(("X9 a guide page with no program fails", x9_no_program))
    cases.append(("X9 a guide include git does not report fails", x9_untracked))
    cases.append(("X9 a guide page with two figures fails", x9_two_figures))
    cases.append(("X9 a guide figure outside ../../images/ fails", x9_figure_outside))
    cases.append(("X9 a guide figure whose file is absent fails", x9_figure_absent))
    cases.append(("X9 a guide figure named after the page, not its program, fails", x9_figure_named_after_the_page))
    cases.append(("X9 a guide page missing a part fails", x9_missing_part))
    cases.append(("X9 a guide page whose parts are out of order fails", x9_out_of_order))
    cases.append(("X9 a guide page with two failure rows fails", x9_two_failures))
    cases.append(("X9 a guide page whose Evidence claims without limit fails", x9_no_disclaimer))
    cases.append(("X9 a guide page with no page card fails", x9_no_card))
    cases.append(("X9 the door page shipping code fails", x9_door_code))
    cases.append(("X9 the door page with a second code block fails", x9_door_two_blocks))
    cases.append(("X9 a door row with an empty Because fails", x9_no_because))
    cases.append(("X9 a guide include without :linenos: fails", x9_no_linenos))

    # --- X7's lookup, which is pure and decides whether X7 may run at all --------------
    def x7_lookup() -> list[tuple[str, bool, str]]:
        home = pathlib.Path(tempfile.mkdtemp())
        out: list[tuple[str, bool, str]] = []
        try:
            declared = home / "declared"
            (declared / "etl").mkdir(parents=True)
            (declared / "etl" / "limits.h").write_text("", encoding="utf-8")
            found, _ = _find_etl({"ETL_INC": str(declared)}, home)
            out.append(("X7 uses $ETL_INC when it carries the headers", found == str(declared), ""))

            one = home / ".conan2" / "p" / "etl1" / "p" / "include"
            (one / "etl").mkdir(parents=True)
            (one / "etl" / "limits.h").write_text("", encoding="utf-8")
            found, _ = _find_etl({}, home)
            out.append(("X7 falls back to the single conan2 match", found == str(one), ""))

            two = home / ".conan2" / "p" / "etl2" / "p" / "include"
            (two / "etl").mkdir(parents=True)
            (two / "etl" / "limits.h").write_text("", encoding="utf-8")
            found, why = _find_etl({}, home)
            out.append(("X7 abstains when two conan2 matches make the choice arbitrary", found is None and "arbitrary" in why, why[:80]))

            found, why = _find_etl({}, home / "nowhere")
            out.append(("X7 abstains and names where it looked", found is None and "conan2" in why, why[:80]))
        finally:
            shutil.rmtree(home, ignore_errors=True)
        return out

    behaved = 0
    total = len(cases) + 4
    for label, run in cases:
        doc, root = _fixture()
        try:
            good, detail = run(root, doc)
        finally:
            shutil.rmtree(root, ignore_errors=True)
        behaved += 1 if good else 0
        print(f"  [{'ok' if good else 'FAIL'}] {label}" + ("" if good else f"  -> {detail[:110]}"))

    for label, good, detail in x7_lookup():
        behaved += 1 if good else 0
        print(f"  [{'ok' if good else 'FAIL'}] {label}" + ("" if good else f"  -> {detail}"))

    print(f"{behaved}/{total} fixtures behaved")
    return 0 if behaved == total else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--selftest", action="store_true", help="run the fixture suite")
    parser.add_argument("--root", default=str(ROOT), help="repository root")
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    return check(pathlib.Path(args.root))


if __name__ == "__main__":
    sys.exit(main())
