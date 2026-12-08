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

  X1 every `.. literalinclude::` target resolves and is tracked — a link to a file that only
     exists in the author's working copy is a page that will not build
  X2 every `docs/sphinx/examples/<name>.cxx` has its `.expected` and `.csv` siblings, and all
     three are included by at least one page; a generated file nobody shows drifts unread
  X3 an include carries the options that make it readable: `:language:`, `:linenos:`,
     `:caption:` and `:dedent:` for a snippet cut out of `main()`; `:language: text` and a
     caption for the two generated files
  X4 no page under `source/examples/` carries `.. code-block::` at all. The nine transcripts
     were the defect; "no raw code block on a domain page" is what keeps them gone
  X5 an F2 page draws exactly one figure of its own decision, under `../../images/`, named
     `OUT_<page-stem>_*.png`. The existing `.. domain-prior::` shows a uniform histogram on
     all nine pages — evidence for DoD 4, not a picture of the domain
  X6 `figures.json` pins `{csv_sha256, png_sha256}` per figure and both are recomputed here,
     so a figure drawn from data that has since changed is red without a compiler or matplotlib
  X7 each program compiles, and its stdout matches `.expected` and its `--csv` matches `.csv`
     character for character. Abstention is PER FILE, decided by whether the source includes a
     project header: the nine shipped examples do, so on a runner without conan they are
     reported as unchecked with the reason and the places it looked, while a fixture that
     includes only `<cstdio>` still compiles — a gate whose selftest cannot run is a selftest
     that passes by refusing to look
  X8 the `Input vocabulary` table's `Values` cell equals the CSV's `# values=` minus
     `unknown`, row by row in the pack's declared dimension order. Everything else in the
     chain is generated; X8 is what keeps the one hand-written table honest

`--selftest` builds one tree per rule that must go red, including X7's one-character diff and
X5's wrong figure name.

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
PAGES = "docs/sphinx/source/examples"
EXAMPLES = "docs/sphinx/examples"
PINS = f"{EXAMPLES}/figures.json"
IMAGES = "docs/images"
SPHINX_IMAGES = "docs/sphinx/images"

_DIRECTIVE = re.compile(r"^(\s*)\.\.\s+([a-z0-9_-]+)::\s*(.*)$")
_OPTION = re.compile(r"^\s*:([a-zA-Z0-9_+-]+):\s*(.*)$")
_UNDERLINE = re.compile(r"^-{3,}$")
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


def _findings(root: pathlib.Path, doc: dict) -> tuple[list[str], list[str]]:
    """Return (findings, facts). Facts are printed whether or not anything failed."""
    findings: list[str] = []
    facts: list[str] = []
    pages_dir = root / PAGES
    examples_dir = root / EXAMPLES
    if not pages_dir.is_dir():
        return [f"{pages_dir} is not a directory; the page set cannot be read"], facts

    pages = sorted(pages_dir.glob("*.rst"))
    tracked, tracked_error = _tracked(root)

    # --- X1 -------------------------------------------------------------------------
    if tracked is None:
        findings.append(f"X1 {tracked_error}")
    else:
        skipped_pages = 0
        for page in pages:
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
    for page in pages:
        for directive in _directives(page.read_text(encoding="utf-8")):
            if directive["name"] == "literalinclude":
                included.setdefault(pathlib.Path(directive["arg"]).name, set()).add(page.name)
    programs = sorted(examples_dir.glob("*.cxx")) if examples_dir.is_dir() else []
    if not programs:
        findings.append(f"X2 {EXAMPLES} holds no .cxx; the pages show nothing runnable")
    for program in programs:
        for suffix in (".expected", ".csv"):
            sibling = program.with_suffix(suffix)
            if not sibling.is_file():
                findings.append(
                    f"X2 {sibling.relative_to(root).as_posix()} is missing; {program.name} has no generated "
                    f"{suffix.lstrip('.')} and the page would show output nobody produced"
                )
        for name in (program.name, program.with_suffix(".expected").name, program.with_suffix(".csv").name):
            if name not in included:
                findings.append(f"X2 {EXAMPLES}/{name} is not included by any page; generated output nobody shows drifts unread")
    if programs:
        facts.append(f"X2 {len(programs)} program(s), each with .expected and .csv")

    # --- X3 -------------------------------------------------------------------------
    for page in pages:
        for directive in _directives(page.read_text(encoding="utf-8")):
            if directive["name"] != "literalinclude":
                continue
            suffix = pathlib.Path(directive["arg"]).suffix
            if suffix == ".cxx":
                required = (("language", "cpp"), ("linenos", None), ("caption", None), ("dedent", None))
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
            if suffix == ".cxx" and "dedent" in directive["options"] and not directive["options"]["dedent"].isdigit():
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
            table = root / EXAMPLES / f"{domain}.csv"
            figure = root / IMAGES / f"OUT_{domain}_decision.png"
            if not table.is_file():
                findings.append(f"X6 {domain}: pinned, but {EXAMPLES}/{domain}.csv is missing")
            else:
                want, got = str(pin.get("csv_sha256") or ""), _sha(table)
                if want != got:
                    findings.append(f"X6 {domain}: {EXAMPLES}/{domain}.csv hashes {got[:12]}, the pin says {want[:12]}; redraw and re-pin")
            if not figure.is_file():
                findings.append(f"X6 {domain}: pinned, but {IMAGES}/OUT_{domain}_decision.png is missing")
            else:
                want, got = str(pin.get("png_sha256") or ""), _sha(figure)
                if want != got:
                    findings.append(f"X6 {domain}: {IMAGES}/OUT_{domain}_decision.png hashes {got[:12]}, the pin says {want[:12]}")
            rendered = root / SPHINX_IMAGES / f"OUT_{domain}_decision.png"
            if not rendered.is_file():
                findings.append(
                    f"X6 {SPHINX_IMAGES}/OUT_{domain}_decision.png is missing; a page resolves "
                    f"`../../images/` against {SPHINX_IMAGES} and build.py copies it there, so the pin "
                    f"covers a file the build never renders"
                )
            elif table.is_file() and figure.is_file() and _sha(rendered) != _sha(figure):
                findings.append(
                    f"X6 {SPHINX_IMAGES}/OUT_{domain}_decision.png differs from {IMAGES}/OUT_{domain}_decision.png; "
                    f"the pinned figure and the rendered one are not the same bytes"
                )
        for drawn in sorted((root / IMAGES).glob("OUT_*_decision.png")):
            domain = drawn.stem.removeprefix("OUT_").removesuffix("_decision")
            if domain not in pins:
                findings.append(f"X6 {IMAGES}/{drawn.name} has no pin; a figure nothing pins is a figure nobody can check")
        if pins:
            facts.append(f"X6 {len(pins)} figure(s) pinned")

    # --- X7 -------------------------------------------------------------------------
    if programs:
        etl, why = _find_etl(dict(os.environ), pathlib.Path.home())
        compiler = shutil.which("g++") or shutil.which("c++")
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
                    command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror"]
                    if needs_project:
                        command += ["-I", str(root / "include"), "-isystem", etl]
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
    return findings, facts


def check(root: pathlib.Path) -> int:
    try:
        doc = json.loads(CONFIG.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        print(f"[docsexamples] cannot run: {CONFIG.name}: {exc}")
        return 2
    findings, facts = _findings(root, doc)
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
    (examples / "figures.json").write_text(
        json.dumps({"figures": {"doc": {"csv_sha256": _sha(examples / "doc.csv"), "png_sha256": _sha(images / "OUT_doc_decision.png")}}}),
        encoding="utf-8",
    )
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


def _add_page(root: pathlib.Path, name: str, text: str) -> None:
    (root / PAGES / name).write_text(text, encoding="utf-8")
    subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)


def _verdict(root: pathlib.Path, doc: dict, needle: str | None = None) -> tuple[bool, str]:
    """True when the tree passes (or fails with `needle`); plus what to print when it does not."""
    findings, _facts = _findings(root, doc)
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
        return _verdict(root, doc, "has no pin")

    def x6_no_pins(root: pathlib.Path, doc: dict):
        (root / EXAMPLES / "figures.json").unlink()
        return _verdict(root, doc, "is missing")

    cases.append(("X6 data changed under the figure fails", x6_data))
    cases.append(("X6 a redrawn figure that was not re-pinned fails", x6_redrawn))
    cases.append(("X6 a figure with no pin fails", x6_unpinned))
    cases.append(("X6 a missing figures.json fails", x6_no_pins))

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
