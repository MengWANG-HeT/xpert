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
  D6 a translated page is translated: no non-header fuzzy entry, and a .mo that serves
     exactly what its .po declares — compared by content, because git keeps no mtime.
     The msgid is joined across its `""` continuations before the entry is judged, because
     `sphinx-intl update` wraps a long msgid over several lines and a one-line regex reads
     the empty first fragment: `index.po` carried a fuzzy entry for seven releases that said
     the site had two domain examples when it had nine, and this rule could not see it
  D10 inline markup has to end at a word boundary. docutils closes `**strong**` only when
      the closing run is followed by a non-word character; `**仓内 5,000 条样例**上零差异`
      closes against a CJK letter, so the marker is never recognised and the page renders
      literal asterisks. Measured: the zh build of examples/washing_machine warned
      `Inline strong start-string without end-string` and every static rule in this file
      passed, because the defect lives in the translation, not in its source, and only a
      build was looking. Same rule for `*emphasis*` and ``literal``  (I33)

      The role form `:strong:`x`` is a second syntax for the same markup, and it is the one
      the catalogs actually contain -- Sphinx writes a translated `**bold**` as a role,
      because a role survives `sphinx-intl update` where the asterisks get re-derived and
      drift. The rule did not read that form, so on 2026-12-08 the build warned three times
      (`examples/washing_machine` entry 2 and entry 160, `framework/mcu-soc` entry 42) while
      this gate was green. Four strings were wrong; both sides are reported now.

      The opening side is the dangerous one. Measured on docutils 0.20.1,
      `它们:strong:`不是目标板数字`。` produces **no warning at all**: docutils fails to see the
      role, reads the backticks as an unroled `title_reference`, and renders the literal text
      `:strong:` in front of a `<cite>` element. `framework/mcu-soc` shipped exactly that on
      its zh page, silently, until it was found by grepping the built HTML for the marker. A
      static rule is the only thing that can catch a class the build does not complain about
      (I33)

  D11 a catalog with nothing in it is not a translation. `compliance/index.po` shipped with a
      header and zero entries while its page carried 26 sentences, so the zh site rendered
      all of them in English -- and every rule here stayed green. D6 compares the .mo with
      its .po (both empty, so they agreed); D7 looks each entry's `#:` reference up in the
      source (no entries, nothing to look up); the build renders the fallback silently. The
      same shape as D1 refusing a vacuous mirror: an empty artefact passes every rule that
      checks its contents. D11 requires a catalog to translate something, and prints the
      per-page coverage so a partial translation is a number a reader can weigh instead of
      a silence. Coverage is printed, never gated: how much of a page must be translated is
      a product decision, and this gate does not make product decisions. Measured when the
      rule landed: 14 of 19 catalogs were complete, `framework/glossary` was at 39% and
      `compliance/third-party` at 57%, and `compliance/index` at 0% (I35)

  D12 a rule that encodes a library's behaviour declares the version it measured, and the
      installer pins exactly that version. D10's boundary set is *measured* behaviour, not a
      specification -- docutils 0.20.1 rejects `**x**（` and 0.21 accepts it -- so the rule is
      correct only on the version the build renders with. That version was not requested
      anywhere: it arrived because pip backtracked sphinx 7.4.7's `docutils<0.22` against
      another requirement, and 0.21 satisfies the same range. D10's first version was written
      from a 0.23 probe and was green while the build warned four times (I36), which is what a
      rule does when its ground truth floats. D12 requires the calibrated library to be pinned
      by exact version on the install line of the workflow that builds the docs, and requires
      the rule named in `used_by` to still exist -- a calibration that outlives its rule is a
      note about code that is gone.

      Deliberately scoped to the catalogs, not to the .rst sources. In a .rst file `*` is
      also a bullet and a paragraph is spread over lines, so the same scan there reports
      eight fictions in this tree and none of them is a defect. The English sources build
      clean today; if that changes, the fix is a rule that understands blocks, not this one
      pointed at more files.
  D9 a page that instantiates a domain directive must name a pack that exists: the
     extension raises MissingMirror for an unknown id, so a typo in a filled-in template
     turns the whole build red, and until now nothing checked it before the build
  D8 a page carrying an unfilled placeholder is a template, not a page, and must be in
     `exclude_patterns` — Sphinx reads every .rst under source/, so a template with
     `<domain>` in it asks the compliance extension for a pack literally called "<domain>"
     and raises. That build has been failing since the extension stopped degrading to a
     notice (30b9773) and nobody saw it, because the docs job only runs on a `:book:` push
     (I30)

  D13 a catalog has to cover its page, not merely contain entries. D7 reads the catalog in
      one direction -- no entry may translate a sentence the source dropped. It cannot see a
      sentence the source gained and the catalog never learned, which renders in English on
      the translated site and reports as nothing. Two things are decidable without Sphinx and
      both are exact: a section title is always extracted, so every title of a page with a
      catalog must be a msgid (91 titles, 0 missing when this landed), and an entry whose
      msgid is prose may not carry a byte-identical msgstr (575 translated entries, 19
      identical, all 19 literals or link targets, 0 prose). A catalog whose `#:` references
      name a different page is a copy of another page's translations. What D13 cannot prove
      is the paragraph added inside an existing section; the exact check for that is
      `sphinx-intl update` reporting zero new entries, which the docs job already runs and
      nobody reads
  D14 a term the glossary defines must be a term the project has. The page calls itself the
      single authoritative definition of every xpert term, so a term defined twice is not
      authoritative, and an identifier-shaped term that appears nowhere in `include/` or
      `src/` names an entity this repository does not have. `BayesEngine` was exactly that:
      the glossary defined an engine while `interfaces.json` had already recorded that the
      Bayesian side is a split interface with no such type (I15). Concepts the project talks
      about without owning -- SiL/MiL/HiL, QEMU, Renode -- are declared in
      `glossary_external` with a reason each

  D15 a catalog's untranslated prose is a declared debt, not a silence. D11 prints the
      coverage but is forbidden from failing on it, on the ground that how much must be
      translated is a product decision. That is right, and it left a hole with a specific
      shape: on 2026-12-08 ten domain pages were rewritten to a shared structure, 150
      sentences became new msgids, every one of them rendered in English on the Chinese
      site, and **no rule went red** -- D11 printed the same percentage it had printed the
      day before, because the catalog had grown rather than shrunk. The debt is now a
      number somebody writes down in `translation-debt.json` with a reason and an exit, the
      same shape as `figures-unpinned.json` and `budget.json`. A catalog carrying
      untranslated prose and no declaration is red; so is a declaration the working tree has
      outgrown, and so is one that is stale because the work is now done.

D5 is the rule that keeps this from silently reverting: re-adding `_degrade_note` and
calling it from a directive would restore the false green, and the string check catches
it in the same commit it is written.
"""

from __future__ import annotations

import ast
import gettext
import hashlib
import json
import pathlib
import re
import shutil
import sys
import tempfile
import unicodedata

PROJECT = pathlib.Path(".github") / "project"
DATA = "docsurface.json"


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


def _live_po(text: str) -> str:
    """Drop retired (`#~`) and previous-msgid (`#|`) comments before parsing entries.

    Both comment forms quote text that is no longer an entry: `#~` is an entry the source
    has since removed, `#|` is the msgid an entry used to have. They read exactly like an
    entry, so a regex over the raw file keys the comparison on strings the catalog was
    never asked to serve — the .mo looks correct and the gate reports it as wrong.
    """
    return "\n".join(
        line for line in text.splitlines() if not line.lstrip().startswith(("#~", "#|"))
    )


_PO_STRING = r'"((?:[^"\\]|\\.)*)"'


def _unescape(fragment: str) -> str:
    """Turn a .po quoted fragment into the string gettext keys the catalog on."""
    return fragment.encode("latin-1", "backslashreplace").decode("unicode_escape")


def _po_strings(prefix: str, block: str) -> str | None:
    """The full value of `prefix` in `block`, joining its continuation lines."""
    match = re.search(rf"^{prefix}\s+((?:{_PO_STRING}\s*)+)", block, re.M)
    if not match:
        return None
    return "".join(_unescape(part) for part in re.findall(_PO_STRING, match.group(1)))


DEBT = ".github/project/translation-debt.json"


def _prose_debt(root: pathlib.Path, doc: dict) -> list[str]:
    """D15: untranslated prose is allowed only where a declaration says how much and why.

    D11 prints a percentage and never fails, so a rewritten page can ship half in English with
    every rule green: the catalog still has entries and the tree still builds. This is the rule
    that makes the gap a statement -- a number, a reason and an exit -- instead of a silence.
    """
    from json import JSONDecodeError

    declared: dict[str, dict] = {}
    path = root / DEBT
    if path.is_file():
        try:
            raw = json.loads(path.read_text(encoding="utf-8"))
        except JSONDecodeError as exc:
            return [f"D15 {DEBT} is not valid JSON: {exc}"]
        declared = {k: v for k, v in (raw.get("debt") or {}).items() if not k.startswith("_")}
    findings: list[str] = []
    measured: dict[str, int] = {}
    for key, _entries, countable in _catalogs(root, doc):
        left = sum(1 for msgid, value in countable.items()
                   if not value.strip() and _is_sentence(msgid))
        measured[key] = left
        entry = declared.get(key)
        if entry is None:
            if left:
                findings.append(
                    f"D15 {key}.po leaves {left} prose sentence(s) untranslated and declares "
                    f"no allowance in {DEBT}; a page that renders half in English is a silence "
                    f"no rule was counting"
                )
            continue
        allowed = int(entry.get("allowed") or 0)
        if left > allowed:
            findings.append(
                f"D15 {key}.po leaves {left} prose sentence(s) untranslated but declares "
                f"{allowed}; the page grew past its declared debt without the declaration moving"
            )
        if left < allowed:
            findings.append(
                f"D15 {key}.po declares {allowed} untranslated sentence(s) but has {left}; "
                f"the allowance has outlived the debt it was written for -- lower it or drop it"
            )
        for field in ("why", "exit"):
            if not str(entry.get(field) or "").strip():
                findings.append(f"D15 {DEBT} entry {key!r} has no {field}; a declared gap says why")
    for key in sorted(declared):
        if key not in measured:
            findings.append(
                f"D15 {DEBT} declares {key!r}, which is not a catalog in this tree"
            )
    return findings

def _po_entries(text: str) -> dict[str, str]:
    """msgid -> msgstr for every entry the .po declares (fuzzy entries excluded)."""
    out: dict[str, str] = {}
    for block in re.split(r"\n\s*\n", _live_po(text)):
        if "#, fuzzy" in block:
            continue
        key, value = _po_strings("msgid", block), _po_strings("msgstr", block)
        if key and value is not None:
            out[key] = value
    return out


# docutils bounds an inline marker on the *outside* by punctuation, not by "not a word
# character". The rule was measured, not assumed, and the version matters: the build renders
# with 0.20.1, which the docs workflow now pins explicitly, while a fresh `pip install
# docutils` gives 0.21+, and 0.21 loosened this. The first version of D10 used `\w` as the
# test -- right for letters, wrong for the full-width `（` a Chinese sentence puts after a
# bold run, which 0.20.1 rejects and 0.21 accepts. That rule passed the gate while the build
# warned four times, which is why the rule is now derived from docutils itself AND D12
# refuses to let the calibrated version float again.
#
# Both directions, verified character by character against 0.20.1 with zero mismatches:
#   closing run: followed by whitespace, end of text, an ASCII character in `'")]}>-/:.,;!?\`,
#                or a non-ASCII character whose category is Po/Pe/Pd/Pi/Pf
#   opening run: preceded by whitespace, start of text, an ASCII character in `'"([{<-/:`,
#                or a non-ASCII character whose category is Po/Ps/Pd/Pi/Pf
# The asymmetry is real: `（` may open a marker and may not close one, `）` the reverse.
#
# One place where this is deliberately STRICTER than the build. Whether `（` after a closing
# marker warns depends on the rest of the paragraph, because docutils decides it while
# backtracking over the whole line rather than one character at a time:
#   `x ``A``（y 和 ``B``   -> no warning
#   `x ``A`` 和 ``B``（y`  -> `Inline literal start-string without end-string`
# A static rule cannot follow that, and a rule that is right sometimes is worse than one that
# always asks for the same fix. So an opening bracket after a closing marker is reported, and
# the answer is always the same: put a space there. It costs a space and removes the paragraph
# shape from the equation.
_ASCII_CLOSE = set("'\")]}>-/:.,;!?\\")
_ASCII_OPEN = set("'\"([{<-/:")
_CLOSE_CATS = frozenset({"Po", "Pe", "Pd", "Pi", "Pf"})
_OPEN_CATS = frozenset({"Po", "Ps", "Pd", "Pi", "Pf"})

# Longest first, and literals before strong: ``**x**`` is a literal that happens to contain
# asterisks, so the literal pass has to mask it before the strong pass can claim it.
_DELIMS = (("``", "literal"), ("**", "strong"), ("*", "emphasis"))

# A literal inside a strong run is NOT legal markup, whatever the rule below once said.
# Measured on docutils 0.20.1: `**``weight_missing`` is bold.**` parses to
# `<strong>``weight_missing`` is bold.</strong>` -- the backticks are part of the strong text
# and the page shows them. Six English strings and five Chinese ones rendered that way, and
# the `nested` exemption further down was suppressing the one report that would have said so.
# The exemption is still needed for the boundary passes (the literal's neighbours really are
# the `*` of the enclosing run, which is not a boundary defect); what changes is that the
# nesting itself is now reported, once, and masked so the boundary passes stay quiet.
_NESTED_LITERAL = re.compile(r"\*\*((?:(?!\*\*).)+?)\*\*")

# The role form is a second syntax for the same thing, and it is the one the catalogs use:
# Sphinx writes a translated `**bold**` as `:strong:`bold`` because a role survives a
# re-translation where the asterisks do not. `_DELIMS` above does not see it, so the three
# warnings the build reported on 2026-12-08 (`examples/washing_machine` twice,
# `framework/mcu-soc` once) were all of this shape and this rule stayed green through them.
#
# Both sides are checked, and the opening side matters more than the warnings suggest:
# measured on docutils 0.20.1, `它们:strong:`不是目标板数字`。` produces **no warning at all**.
# docutils fails to see the role, then reads the backticks as an unroled `title_reference`,
# so the page renders the literal text `:strong:` followed by a `<cite>` element. Absence of
# a warning is not correctness here; the rendered text is what has to be right.
_ROLE = re.compile(r"(?<!\\):([a-zA-Z][\w:+.-]*):`([^`\n]+)`")

# Seen from inside a nested run, a marker's neighbours are the markers of the run that
# encloses it. Those neighbours are not boundary defects -- the literal in `**``origin``**`
# really is flanked by `*` -- so the boundary passes have to stay quiet about them. What the
# old comment here got wrong is the first half: it called the nesting itself legal, and
# `_NESTED_LITERAL` above exists because it is not.
_NESTS_WITH = {"literal": "*", "strong": "`", "emphasis": "`"}


def _bounds(ch: str, ascii_set: set[str], cats: frozenset[str]) -> bool:
    """True when `ch` may sit on the outside of a marker in that direction."""
    if ch.isspace():
        return True
    if ch.isascii():
        return ch in ascii_set
    return unicodedata.category(ch) in cats


def _nesting_problems(text: str, rel: str) -> list[str]:
    """D10, the half that also applies to a msgid.

    The boundary rules below cannot be run on an untranslated msgid: in a `.rst` file `*` is
    also a bullet, a table's `**` can span cells, and a paragraph is spread over lines, so the
    same scan on the source reports fictions. Nesting is different -- `**...**` wrapping a
    ``literal`` is wrong in both languages and in the same way -- so it is checked on the
    msgid as well, which is the only way the English page can be covered. The page renders
    from the `.rst`; the `.po` carries the same string; scanning it here reaches both.
    """
    problems: list[str] = []
    for match in _NESTED_LITERAL.finditer(text):
        if "``" not in match.group(1):
            continue
        problems.append(
            f"D10 {rel}: `{match.group(0)[:40]}` puts a literal inside a strong run. docutils "
            f"does not nest them: the strong text keeps the backticks, so the page shows them "
            f"literally. Choose one -- bold the words around the identifier, or keep the "
            f"identifier as a literal and drop the bold."
        )
    return problems


def _inline_markup_problems(text: str, rel: str) -> list[str]:
    """D10: an inline marker that is not bounded by punctuation is not a marker."""
    problems: list[str] = _nesting_problems(text, rel)
    nesting = [m for m in _NESTED_LITERAL.finditer(text) if "``" in m.group(1)]
    masked = text
    for match in reversed(nesting):
        masked = masked[: match.start()] + " " * (match.end() - match.start()) + masked[match.end() :]
    for delim, kind in _DELIMS:
        pattern = re.compile(r"(?<!\\)" + re.escape(delim) + r"(.+?)" + re.escape(delim), re.S)
        for match in pattern.finditer(masked):
            shown = match.group(0)[:40]
            start, end = match.span()
            before = masked[start - 1] if start else ""
            after = masked[end] if end < len(masked) else ""
            nest = _NESTS_WITH.get(kind, "")
            nested_after = bool(nest) and after.startswith(nest)
            nested_before = bool(nest) and before == nest
            if after and not nested_after and not _bounds(after, _ASCII_CLOSE, _CLOSE_CATS):
                problems.append(
                    f"D10 {rel}: inline {kind} `{shown}` is followed by {after!r}. docutils "
                    f"needs whitespace or closing punctuation after the closing {delim}, so "
                    f"it renders the markers literally and warns "
                    f"'start-string without end-string'."
                )
            if before and not nested_before and not _bounds(before, _ASCII_OPEN, _OPEN_CATS):
                problems.append(
                    f"D10 {rel}: inline {kind} `{shown}` is preceded by {before!r}. docutils "
                    f"never opens a marker that sits against a letter or a closing bracket, "
                    f"so the page shows the {delim} markers literally and the build stays "
                    f"silent about it."
                )
        # Mask what this pass saw so `**` is not re-read as two `*` markers.
        masked = pattern.sub(lambda m: " " * len(m.group(0)), masked)
    for match in _ROLE.finditer(masked):
        after = masked[match.end()] if match.end() < len(masked) else ""
        before = masked[match.start() - 1] if match.start() else ""
        if after and not _bounds(after, _ASCII_CLOSE, _CLOSE_CATS):
            problems.append(
                f"D10 {rel}: inline role `{match.group(0)[:40]}` is followed by {after!r}. "
                f"docutils needs whitespace or closing punctuation after the closing "
                f"backtick, so the role is not recognised, the markers render literally and "
                f"the build warns 'start-string without end-string'."
            )
        if before and not _bounds(before, _ASCII_OPEN, _OPEN_CATS):
            problems.append(
                f"D10 {rel}: inline role `{match.group(0)[:40]}` is preceded by {before!r}. "
                f"docutils then does not see a role: it reads the backticks as a bare "
                f"title reference and renders the literal text {match.group(1)!r} in front of "
                f"the emphasis, without a single warning from the build."
            )
    return problems


def _translated_markup(root: pathlib.Path, doc: dict) -> list[str]:
    """D10 applied to every rendered string: the .po translation or its fallback msgid."""
    failures: list[str] = []
    directory = root / str(doc.get("locales") or "")
    if not directory.is_dir():
        return failures
    for po in sorted(directory.rglob("*.po")):
        entries = _po_entries(po.read_text(encoding="utf-8"))
        rel = po.relative_to(root).as_posix()
        for index, (msgid, msgstr) in enumerate(entries.items()):
            where = f"{rel} entry {index + 1}"
            if msgstr.strip():
                failures.extend(_nesting_problems(msgid, f"{where} source"))
                failures.extend(_inline_markup_problems(msgstr, where))
            else:
                failures.extend(_inline_markup_problems(msgid, where))
    return failures


def _calibration(root: pathlib.Path, doc: dict) -> list[str]:
    """D12: the version a rule was measured on is the version the build installs."""
    entries = doc.get("calibration")
    if not entries:
        return []
    failures: list[str] = []
    source = pathlib.Path(__file__).read_text(encoding="utf-8")
    for item in entries:
        library = str(item.get("library") or "")
        version = str(item.get("version") or "")
        installer = str(item.get("installer") or "")
        if not (library and version and installer):
            failures.append(
                f"D12 calibration entry {item!r} needs a library, a version and an installer"
            )
            continue
        path = root / installer
        try:
            text = path.read_text(encoding="utf-8")
        except OSError:
            failures.append(f"D12 {installer} cannot be read, so nothing pins {library}")
            continue
        want = f"{library}=={version}"
        if want not in text:
            failures.append(
                f"D12 {installer} does not install {want}. The rule was measured on "
                f"{library} {version}; without the pin the build resolves whatever the range "
                f"allows, and a rule is only right on the version it was measured against."
            )
        for rule in item.get("used_by") or []:
            # The rule id must still appear as a failure prefix or in the docstring, or the
            # calibration describes a rule somebody deleted.
            if f'"{rule} ' not in source and re.search(rf"^  {rule} ", source, re.M) is None:
                failures.append(
                    f"D12 calibration names rule {rule!r}, which this gate no longer states. "
                    f"Delete the entry so the declaration keeps meaning."
                )
    return failures


SECOND_LANGUAGE = ("中文", "Chinese")


def _bilingual_cells(source: pathlib.Path) -> set[str]:
    """msgids a bilingual table already answers, so translating them would be wrong.

    A glossary row carries the English term, its Chinese translation and the definition. Only
    the definition needs a catalog entry; the two term cells are the translation. Counting them
    as untranslated prose is not a conservative estimate, it is a wrong one: it reported the
    glossary at 39% while every definition on the page was translated.

    Detection is by structure rather than by page name: a `list-table` whose header row names a
    `中文` column is bilingual, and the cells of that column plus the first column of the same
    table are exempt. A page is exempt only where the reader can see the second language, which
    is the property that makes the exemption honest.

    The header is answered in either spelling. It used to be the literal `中文`, which worked
    only while the source said so: renaming it to `Chinese` for the English manual -- where a
    Chinese column heading is a small thing to hand a reader who asked for English -- stopped
    the detection, and five glossary terms became "untranslated prose" without a word changing
    in the catalog. The property is that the column *names* the second language, not that it
    names it in the second language.
    """
    try:
        text = source.read_text(encoding="utf-8")
    except OSError:
        return set()
    exempt: set[str] = set()
    tables = text.split(".. list-table::")[1:]
    for table in tables:
        rows = re.findall(r"(?ms)^\s*\* - (.*?)(?=^\s*\* - |\Z)", table)
        if not rows:
            continue
        header = [_flat(re.sub(r"^\s*- ", "", line))
                  for line in rows[0].splitlines() if line.strip()]
        mark = next((name for name in SECOND_LANGUAGE if name in header), None)
        if mark is None:
            continue
        cn = header.index(mark)
        # The column header itself names the second language, so it is the same string in
        # every catalog; translating "中文" would be inventing a synonym for a language name.
        exempt.add(header[cn])
        for row in rows[1:]:
            cells = [_flat(re.sub(r"^\s*- ", "", line))
                     for line in row.splitlines() if line.strip()]
            for index in (0, cn):
                if index < len(cells) and cells[index]:
                    exempt.add(cells[index])
    return exempt


_INLINE = re.compile(r"``.*?``|:[a-z:]+:`.*?`|\*\*|`[^`]+`")


def _is_prose(text: str) -> bool:
    """Whether an entry is a sentence someone must translate.

    An entry that is only an identifier, a number or an inline literal is not prose: the
    benchmark table's case names and its ns values need no Chinese, and demanding one invites
    a translator to invent a synonym for ``rule_pipeline_1``. Masking the inline literals first
    is what separates "``Fallback``" (a term, stays) from "Fallback is the safe answer" (prose,
    must be translated) -- the same masking D7 already relies on to tell a literal from prose.

    """
    masked = _INLINE.sub("", text)
    return bool(re.search(r"[^\W\d_]", masked, re.UNICODE))


def _is_sentence(text: str) -> bool:
    """Whether an entry is a sentence rather than a name, a unit or a ``path:line``.

    A stricter reading than `_is_prose`, used by the one rule that fails rather than reports.
    A product name (``Conan``, ``CMake``), a licence (``MIT``, ``BSD-3-Clause``), a unit
    (``°C``, ``16 KiB``) and a bare ``path:line`` each have zero or one word-shaped token, and
    none of them is translation work. Counting them would let one real untranslated sentence
    hide behind nineteen names, because the allowance is a single number per page.

    `_is_prose` keeps the looser reading because D11's percentage is a report over everything
    a catalog extracted, and narrowing its denominator would quietly change a number people
    have been reading.
    """
    masked = _INLINE.sub("", text)
    words = [t for t in masked.split() if re.search(r"[^\W\d_]{2,}", t, re.UNICODE)]
    return len(words) >= 2


def _catalogs(root: pathlib.Path, doc: dict):
    """(key, entries, countable) per catalog, in path order.

    `countable` is the prose a translator is responsible for: identifiers, numbers and the
    cells a bilingual table already answers are removed, because demanding Chinese for
    ``rule_pipeline_1`` or for a column that is Chinese already invites invented work.
    """
    directory = root / str(doc.get("locales") or "")
    # Keyed by catalog path, not by page key: `directory` is the locales root, so a page key
    # computed against it carries the `zh_CN/LC_MESSAGES/` layer that the pairing does not.
    sources = {po.resolve(): src for _key, src, po in _pages_with_catalogs(root, doc)}
    if not directory.is_dir():
        return
    for po in sorted(directory.rglob("*.po")):
        key = po.relative_to(directory).with_suffix("").as_posix()
        entries = _po_entries(po.read_text(encoding="utf-8"))
        src = sources.get(po.resolve())
        exempt = _bilingual_cells(src) if src is not None else set()
        countable = {k: v for k, v in entries.items()
                     if _flat(k) not in exempt and _is_prose(k)}
        yield key, entries, countable


def _coverage(root: pathlib.Path, doc: dict) -> list[tuple[str, int, int, int]]:
    """(page, entries, translated, exempt) for every catalog, in path order.

    `entries` and `translated` both exclude the cells a bilingual table already answers, so
    the percentage is over prose that a translator is actually responsible for.
    """
    return [
        (key, len(countable), sum(1 for v in countable.values() if v.strip()),
         len(entries) - len(countable))
        for key, entries, countable in _catalogs(root, doc)
    ]


def _vacuous_catalogs(root: pathlib.Path, doc: dict) -> list[str]:
    """D11: an empty catalog renders the source language and says nothing about it."""
    failures = []
    for page, entries, translated, _exempt in _coverage(root, doc):
        if translated:
            continue
        failures.append(
            f"D11 {page}.po translates none of its {entries} entr"
            f"{'y' if entries == 1 else 'ies'}. An empty catalog is not a translation: the "
            f"page renders in the source language and every other rule here stays green, "
            f"because they check what the catalog contains and it contains nothing. "
            f"Translate it, or delete the .po so the page is not listed as translated."
        )
    return failures


def _catalog_drift(po: pathlib.Path) -> list[str]:
    mo = po.with_suffix(".mo")
    if not mo.is_file():
        return [f"D6 {mo.name} is missing; compile it from the .po"]
    try:
        catalog = gettext.GNUTranslations(mo.open("rb"))
    except Exception as exc:  # noqa: BLE001 - the message is the verdict
        return [f"D6 {mo.name} is not a readable catalog: {exc}"]

    problems = []
    for key, want in _po_entries(po.read_text(encoding="utf-8")).items():
        # An untranslated entry must fall back to the msgid, not to an empty string.
        expected = want if want.strip() else key
        got = catalog.gettext(key)
        if got != expected:
            problems.append(
                f"D6 {mo.name} serves {got[:40]!r} for {key[:40]!r}, but the .po says "
                f"{expected[:40]!r}; recompile it"
            )
    return problems


PO_REF = re.compile(r"^#:\s+(\S+?):(\d+)", re.M)


def _po_sources(text: str) -> list[tuple[str, int, str]]:
    """(source path, line, msgid) for every live entry that names where it came from."""
    out = []
    for block in re.split(r"\n\s*\n", _live_po(text)):
        if "#, fuzzy" in block:
            continue
        ref = PO_REF.search(block)
        if not ref:
            continue
        key = _po_strings("msgid", block)
        if key:
            out.append((ref.group(1), int(ref.group(2)), key))
    return out


def _flat(text: str) -> str:
    """Whitespace-collapsed form: sphinx wraps a paragraph, the msgid carries the join."""
    return re.sub(r"\s+", " ", text).strip()


def _stale_translations(root: pathlib.Path, doc: dict) -> list[str]:
    """D7: a .po entry whose msgid the source no longer contains.

    D6 compares the catalog against the .po, so a .po that was never regenerated after a
    source edit passes both rules while serving a retired sentence to translated readers.
    The msgid carries its own provenance -- `#: ../../source/path.rst:NN` -- so the sentence
    can be looked for in the file it claims to come from, with no gettext tooling and no
    build (I20).
    """
    locales = root / str(doc.get("locales") or "docs/sphinx/locales")
    source_root = root / str(doc.get("source_root") or "docs/sphinx/source")
    if not locales.is_dir() or not source_root.is_dir():
        return []

    problems = []
    for po in sorted(locales.rglob("*.po")):
        for ref, line, msgid in _po_sources(po.read_text(encoding="utf-8")):
            rel = ref.split("../../source/", 1)[-1]
            src = source_root / rel
            if not src.is_file():
                problems.append(
                    f"D7 {po.relative_to(root)}:{line} cites {rel}, which does not exist; "
                    "the entry outlived its source"
                )
                continue
            if _flat(msgid) not in _flat(src.read_text(encoding="utf-8")):
                problems.append(
                    f"D7 {po.relative_to(root)}:{line} still translates {msgid[:50]!r}, "
                    f"which {rel} no longer says; regenerate the catalog and translate the new sentence"
                )
    return problems


# A section title is the one thing Sphinx is guaranteed to extract as a message: the text
# line, and the underline beneath it. That makes it the cheapest honest test of "was this
# catalog generated from this page", and it needs no extractor, no sphinx and no babel.
_TITLE_UNDERLINE = re.compile(r"^([=\-~^\"'+*#`:._])\1{2,}\s*$")
_INLINE_LITERAL_ANY = re.compile(r"``.+?``")
_ROLE_TARGET = re.compile(r":[a-z:]+:`[^`]*`")


def _pages_with_catalogs(root: pathlib.Path, doc: dict) -> list[tuple[str, pathlib.Path, pathlib.Path]]:
    """(page key, source page, catalog) for every catalog whose page is in this tree."""
    locales = root / str(doc.get("locales") or "docs/sphinx/locales")
    source_root = root / str(doc.get("source_root") or "docs/sphinx/source")
    out = []
    if not locales.is_dir() or not source_root.is_dir():
        return out
    for po in sorted(locales.rglob("*.po")):
        # The catalog lives under `<locales>/<language>/LC_MESSAGES/`, mirroring `source/`.
        # Anchoring on LC_MESSAGES rather than on the locales root keeps a second language
        # adding no path arithmetic of its own; a tree without that layer (a fixture, an
        # unusual layout) falls back to the locales root and is still resolved.
        anchor = locales
        for parent in po.parents:
            if parent.name == "LC_MESSAGES":
                anchor = parent
                break
        rel = po.relative_to(anchor).with_suffix("").as_posix()
        src = source_root / f"{rel}.rst"
        if src.is_file():
            out.append((rel, src, po))
    return out


def _titles(text: str) -> list[tuple[int, str]]:
    """(line number, title) for every section title -- text followed by an underline."""
    lines = text.splitlines()
    out = []
    for i in range(1, len(lines)):
        if _TITLE_UNDERLINE.match(lines[i]) and lines[i - 1].strip() and not _TITLE_UNDERLINE.match(lines[i - 1]):
            out.append((i + 1, lines[i - 1].strip()))
    return out


def _prose_weight(text: str) -> int:
    """How many letters survive masking the parts that are *supposed* to stay untranslated.

    Inline literals and `:role:` targets are identifiers: ```` ``program`` / ``program_name`` ````
    is correctly identical in both languages, and a rule that demanded a difference there would
    be red on 19 correct entries. What is left after masking is prose.
    """
    masked = _ROLE_TARGET.sub(" ", _INLINE_LITERAL_ANY.sub(" ", text))
    masked = re.sub(r"[`*_|/(){}\[\],.]+", " ", masked)
    return len(re.sub(r"\s+", "", masked))


_MATH_DIRECTIVE = re.compile(r"^(\s*)\.\.\s+math::\s*$")


def _math_bodies(text: str) -> set[str]:
    """The body of every ``.. math::`` directive in a page, whitespace-collapsed.

    D13 refuses a translated entry that is byte-identical to its msgid, because an English
    sentence wearing a translation's clothes still renders English. A formula has no sentence
    to translate: `q_k = \\alpha_{c,k} / \\sum_j \\alpha_{c,j}` says the same thing in every
    language, so the only correct msgstr is the formula itself. The rule could not tell the
    two apart and read every block as an untranslated paragraph -- measured on
    `bayesian/mathematics` when it gained a catalog: eleven blocks, eleven reports, none of
    them prose.

    Read from the directive rather than guessed from the msgid: a formula is whatever follows
    `.. math::` once its options are dropped, which stays exact on a page that mixes formulas
    with prose that happens to look like one.
    """
    blocks: set[str] = set()

    def flush() -> None:
        joined = re.sub(r"\s+", " ", " ".join(body)).strip()
        if joined:
            blocks.add(joined)

    indent: int | None = None
    body: list[str] = []
    for line in text.splitlines():
        match = _MATH_DIRECTIVE.match(line)
        if match:
            if indent is not None:
                flush()
            indent, body = len(match.group(1)), []
            continue
        if indent is None:
            continue
        if not line.strip():
            continue
        if len(line) - len(line.lstrip()) <= indent:
            flush()
            indent, body = None, []
            continue
        stripped = line.strip()
        if stripped.startswith(":"):
            continue  # a directive option (`:label:`), not the formula
        body.append(stripped)
    if indent is not None:
        flush()
    return blocks


def _catalog_coverage(root: pathlib.Path, doc: dict) -> list[str]:
    """D13: a catalog has to cover its page, not merely contain entries.

    D7 reads the catalog in one direction: no entry may translate a sentence the source no
    longer says. It cannot see the other direction -- a sentence the source gained and the
    catalog never learned, which renders in English on the translated site and reports as
    nothing (I20). D11 counts that as partial coverage but is forbidden from gating it,
    because how much must be translated is a product decision.

    Three things are decidable without an extractor, and each is exact rather than heuristic:

      * a **section title** is always extracted by Sphinx, so every title of a page with a
        catalog must be a msgid in that catalog. A new section cannot therefore render in
        English in silence. Measured when this rule landed: 91 titles across 19 pages, 0
        missing;
      * an entry whose msgid is **prose** and whose msgstr is identical to it is not a
        translation -- it is the English sentence wearing a translation's clothes. Inline
        literals and role targets are masked first, because those are correctly identical.
        Measured when this rule landed: 575 translated entries, 19 identical, all 19
        literals or link targets, 0 prose;
      * a catalog's `#:` reference must name **its own page**. A catalog copied from another
        page serves that page's sentences under a different page's name.

    What this does not prove, and cannot without running Sphinx: that a paragraph added
    inside an existing section has an entry. The exact check is `sphinx-intl update`
    reporting zero new entries, which the docs job already runs and nobody reads; making it
    fail belongs there, where the tooling exists, not here where it would have to be guessed.
    """
    failures = []
    titles_seen = 0
    identical_prose = 0
    for page, src, po in _pages_with_catalogs(root, doc):
        text = po.read_text(encoding="utf-8")
        entries = _po_entries(text)
        flat = {re.sub(r"\s+", " ", key).strip() for key in entries}
        formulas = _math_bodies(src.read_text(encoding="utf-8"))
        for line, title in _titles(src.read_text(encoding="utf-8")):
            titles_seen += 1
            if re.sub(r"\s+", " ", title).strip() not in flat:
                failures.append(
                    f"D13 {page}: the section title {title!r} ({src.name}:{line}) has no entry in "
                    f"{po.relative_to(root)}; the page gained a section the catalog never learned, "
                    f"so a translated reader sees it in English and no rule says so"
                )
        for key, value in entries.items():
            if re.sub(r"\s+", " ", key).strip() in formulas:
                continue  # a formula is not prose: the identical string is the translation
            if value.strip() and re.sub(r"\s+", " ", value).strip() == re.sub(r"\s+", " ", key).strip():
                if _prose_weight(key) >= 20:
                    identical_prose += 1
                    failures.append(
                        f"D13 {po.relative_to(root)}: {key[:60]!r} is prose and its translation is "
                        f"byte-identical to it; an entry that copies the source sentence counts as "
                        f"translated and renders English"
                    )
        for ref, line, _ in _po_sources(text):
            rel = ref.split("../../source/", 1)[-1]
            if not rel.endswith(f"{page}.rst"):
                failures.append(
                    f"D13 {po.relative_to(root)}:{line} cites {rel}, which is not this catalog's page "
                    f"({page}.rst); a catalog that carries another page's sentences translates the "
                    f"wrong document"
                )
    _catalog_coverage.titles = titles_seen
    _catalog_coverage.identical = identical_prose
    return failures


_catalog_coverage.titles = 0
_catalog_coverage.identical = 0


# The glossary calls itself the single authoritative definition of every xpert term, and a
# term there is a promise: the concept exists, and this is what it means. A term written as
# an inline literal is being named as an entity, so it has to exist somewhere in the code --
# unless it is one of the handful of concepts the project talks about without owning:
# test tiers, external tools, evidence levels. Those are declared in `glossary_external`
# with a reason each, the same shape as `heavy_checks` and `waivers`, so an exception is a
# decision someone made rather than a silence. Measured when the rule landed: 38 terms, 37
# identifier-shaped, 6 declared external, 1 real defect (`BayesEngine`, a type the glossary
# defined and the repository does not have -- the Bayesian side is a split interface).
_GLOSSARY_ROW = re.compile(
    r"^\s*\* - ``(?P<term>[^`]+)``\s*\n\s*- (?P<zh>[^\n]*)\n\s*- (?P<def>[^\n]*)",
    re.M,
)
_IDENT_TERM = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*\Z")


def _declared_in_code(root: pathlib.Path, term: str, cache: dict) -> bool:
    if "text" not in cache:
        chunks = []
        for base in ("include", "src"):
            directory = root / base
            if directory.is_dir():
                for path in directory.rglob("*"):
                    if path.suffix in (".hpp", ".h", ".cpp", ".c") and path.is_file():
                        chunks.append(path.read_text(encoding="utf-8", errors="replace"))
        cache["text"] = "\n".join(chunks)
    return re.search(rf"\b{re.escape(term)}\b", cache["text"]) is not None


def _glossary_terms(root: pathlib.Path, doc: dict) -> list[str]:
    """D14: a term the glossary defines must be a term the project has.

    The page opens by claiming to be "the single authoritative definition of every xpert
    term". Two things follow, and both are cheap to check: a term defined twice is not
    authoritative, and an identifier-shaped term that appears nowhere in `include/` or `src/`
    is a definition of something this repository does not have. `BayesEngine` was exactly
    that -- the glossary defined an engine, while `interfaces.json` had already recorded that
    the Bayesian side is a split interface with no such type (I15). Concepts the project talks
    about without owning (SiL/MiL/HiL, KAT, QEMU, Renode) are declared in `glossary_external`.
    """
    page = root / str(doc.get("source_root") or doc.get("source") or "docs/sphinx/source") / "framework" / "glossary.rst"
    if not page.is_file():
        return []
    external = doc.get("glossary_external") or {}
    rows = _GLOSSARY_ROW.findall(page.read_text(encoding="utf-8"))
    failures = []
    seen: dict[str, int] = {}
    cache: dict = {}
    for term, zh, definition in rows:
        seen[term] = seen.get(term, 0) + 1
        if seen[term] > 1:
            failures.append(
                f"D14 {term!r} is defined {seen[term]} times; a page that is the single "
                f"authoritative definition cannot define one word twice"
            )
            continue
        if not zh.strip() or not definition.strip():
            failures.append(f"D14 {term!r} has an empty 中文 or definition cell")
        if not _IDENT_TERM.match(term):
            continue  # prose term: nothing to look up
        if term in external:
            continue
        if not _declared_in_code(root, term, cache):
            failures.append(
                f"D14 {term!r} is defined here as an entity and appears nowhere in include/ or src/; "
                f"either the repository renamed it and this page did not follow, or it is not a "
                f"code term and belongs in docs' glossary_external with a reason"
            )
    _glossary_terms.count = len(rows)
    return failures


_glossary_terms.count = 0


# A placeholder is `<name>`. That shape is everywhere in this documentation and almost
# never a template: ``Modal<Value>`` is C++ template syntax, ``<cmath>`` is a header, and a
# toctree entry is `Title <target>`. Only two positions mean "fill this in": a directive
# argument (`.. domain-banner:: <domain>`) and a section title. The first version of this
# rule matched the raw shape and produced four false positives, which is how a gate gets
# switched off instead of trusted.
_PLACEHOLDER = re.compile(r"<([A-Za-z][A-Za-z0-9_ -]*)>")
_DIRECTIVE_ARG = re.compile(r"^\s*\.\.\s+([\w-]+)::\s*(.*)$")
_UNDERLINE = re.compile(r"^([=\-~^\"'+*#`:._]{3,})\s*$")
# `Modal values ``Modal<T>``` is a title whose only angle brackets are inside an inline
# literal -- C++ template syntax quoted for the reader, not a slot to fill in.
_INLINE_LITERAL = re.compile(r"``.+?``")


def _placeholder_pages(root: pathlib.Path, doc: dict) -> list[str]:
    """D8: an unfilled `<placeholder>` marks a template, and templates must not be built."""
    failures: list[str] = []
    conf = root / str(doc.get("conf") or "")
    if not conf.is_file():
        return [f"D8 {doc.get('conf')!r} is missing, so the build's exclusions cannot be read"]
    text = conf.read_text(encoding="utf-8")
    match = re.search(r"exclude_patterns\s*=\s*\[(.*?)\]", text, re.S)
    # An empty list is legitimate: most trees have no template page. The per-page check below
    # is what carries the rule, and it reads an absent list as "nothing is excluded".
    excluded = set(re.findall(r"['\"]([^'\"]+)['\"]", match.group(1))) if match else set()

    source = root / str(doc.get("source") or "")
    for path in sorted(source.rglob("*.rst")):
        rel = path.relative_to(source).as_posix()
        lines = path.read_text(encoding="utf-8").splitlines()
        hits: list[tuple[int, str]] = []
        for index, line in enumerate(lines):
            candidates: list[str] = []
            directive = _DIRECTIVE_ARG.match(line)
            if directive:
                # group(2): the argument. group(1) became the directive name when D9 needed it,
                # and reading the wrong group silently turned D8 into a rule about directive
                # names -- it passed every page and the fixture below caught it.
                candidates.append(directive.group(2))
            elif index + 1 < len(lines) and _UNDERLINE.match(lines[index + 1]) and line.strip():
                candidates.append(line)
            for candidate in candidates:
                for found in _PLACEHOLDER.finditer(_INLINE_LITERAL.sub("", candidate)):
                    hits.append((index + 1, found.group(0)))
        if hits and rel not in excluded:
            lineno, token = hits[0]
            failures.append(
                f"D8 {rel}:{lineno} carries the unfilled placeholder {token!r} in a directive "
                f"argument or a title but is not in exclude_patterns; Sphinx reads every .rst "
                f"under source/, so a template is built as a page and the build fails on "
                f"whatever fills the placeholder"
            )
    return failures


def _directive_packs(root: pathlib.Path, doc: dict) -> list[str]:
    """D9: a directive that names a domain must name one the mirror has."""
    failures: list[str] = []
    spec = doc.get("directive_packs") or {}
    if not spec:
        return ["D9 docs are checked for domain directives but no `directive_packs` is declared"]
    mirror_dir = root / str(doc.get("mirror") or "") / "packs"
    ids: set[str] = set()
    if mirror_dir.is_dir():
        for path in mirror_dir.glob("*.yml"):
            for line in path.read_text(encoding="utf-8").splitlines():
                if line.startswith("id:"):
                    ids.add(line.split(":", 1)[1].strip())
    if not ids:
        return [f"D9 no pack id in {mirror_dir.relative_to(root)}; no domain directive can resolve"]

    source = root / str(doc.get("source") or "")
    for path in sorted(source.rglob("*.rst")):
        rel = path.relative_to(source).as_posix()
        for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = _DIRECTIVE_ARG.match(line)
            if not match:
                continue
            name, _, argument = match.group(1), None, match.group(2).strip()
            if name not in spec:
                continue
            if not argument or _PLACEHOLDER.search(argument):
                continue  # D8 owns the unfilled case
            first = argument.split()[0].strip('"\'')
            if first not in ids:
                failures.append(
                    f"D9 {rel}:{lineno} `{name}:: {first}` names no pack in the mirror "
                    f"({', '.join(sorted(ids))}); the extension raises MissingMirror and the "
                    f"build fails on a typo instead of here"
                )
    return failures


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

    # D6: a translated page is translated. Two rules, both about a .mo that lies:
    #   * a fuzzy entry is one the translator has not confirmed; it renders as English in
    #     the middle of a Chinese page, and the header's own `#, fuzzy` is the standard
    #     sphinx-intl artefact, so only non-header entries count;
    #   * a .mo serves a sentence its .po no longer states.
    locales = root / str(doc.get("locales") or "docs/sphinx/locales")
    if locales.is_dir():
        for po in sorted(locales.rglob("*.po")):
            for block in re.split(r"\n\s*\n", _live_po(po.read_text(encoding="utf-8"))):
                if "#, fuzzy" not in block:
                    continue
                # The msgid is joined, not read off one line: `sphinx-intl update` wraps a
                # long msgid over several `""` continuations, so a one-line regex sees the
                # empty first fragment and skips the entry. That is why the Chinese front
                # page kept saying "washing_machine and dryer" for seven more domains -- the
                # entry was correctly marked fuzzy and this rule could not see it.
                key = _po_strings("msgid", block)
                if key:
                    failures.append(
                        f"D6 {po.relative_to(root)}: fuzzy translation for {key[:45]!r}"
                    )
            # The .mo must serve exactly what the .po declares. mtime cannot be the test:
            # git does not preserve it, so a fresh checkout gives every file the same
            # timestamp and a real CI run would compare nothing meaningful.
            failures.extend(_catalog_drift(po))

    # D7: a translation is only as current as the .po it lives in. D6 proves the catalog
    # agrees with the .po; it cannot see a .po that was never regenerated after a source
    # edit, and that is how three Chinese pages kept announcing ">=61,172" and "the other 9
    # domains" long after the English had been corrected (I20).
    failures.extend(_stale_translations(root, doc))

    # D10: inline markup must end at a boundary, checked where the build sees it.
    failures.extend(_translated_markup(root, doc))

    # D11: a catalog with nothing in it is a placeholder, not a translation.
    failures.extend(_vacuous_catalogs(root, doc))

    # D12: a rule that encodes a library's behaviour pins the version it measured.
    failures.extend(_calibration(root, doc))

    # D13: a catalog has to cover its page, not merely contain entries.
    failures.extend(_catalog_coverage(root, doc))
    failures.extend(_prose_debt(root, doc))

    # D14: a term the glossary defines must be a term the project has.
    failures.extend(_glossary_terms(root, doc))

    # D8: a template is not a page. D9: a filled-in one names a real pack.
    failures.extend(_placeholder_pages(root, doc))
    failures.extend(_directive_packs(root, doc))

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
             extension=None, sources=("src.hpp",), sphinx_pages=None, exclude=None,
             calibration=None, installer=None):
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

    sphinx = root / "sphinx"
    sphinx.mkdir(parents=True, exist_ok=True)
    (sphinx / "conf.py").write_text(
        "exclude_patterns = [\n"
        + "".join(f"    '{e}',\n" for e in (exclude or []))
        + "]\n",
        encoding="utf-8")
    for rel, body in (sphinx_pages or {"index.rst": "Index\n=====\n"}).items():
        path = sphinx / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(body, encoding="utf-8")

    (project / DATA).write_text(json.dumps({
        "schema": 1,
        "mirror": "mirror",
        "generator": ".github/project/docs/compliance.py",
        "sources": list(sources),
        "required_mirror_files": ["standards.yml", "packs", "sources", "provenance.json"],
        "extension": "ext.py",
        "industries": ["appliance", "industrial"],
        "packs": ["p"] if (packs is None or packs) else [],
        "source": "sphinx",
        "conf": "sphinx/conf.py",
        "directive_packs": {"domain-banner": "packs"},
    }, indent=2), encoding="utf-8")
    if calibration is not None:
        data = json.loads((project / DATA).read_text(encoding="utf-8"))
        data["calibration"] = calibration
        (project / DATA).write_text(json.dumps(data, indent=2), encoding="utf-8")
        wf = root / ".github" / "workflows"
        wf.mkdir(parents=True, exist_ok=True)
        (wf / "docs.yml").write_text(
            installer if installer is not None else "run: pip install docutils==0.20.1\n",
            encoding="utf-8")
    return root


def _fixture_extra_provenance(root: pathlib.Path):
    """Provenance that also pins a file nobody declared as a source."""
    _fixture(root)
    prov = root / "mirror" / "provenance.json"
    data = json.loads(prov.read_text(encoding="utf-8"))
    data["source_sha256"]["other.hpp"] = "0" * 64
    prov.write_text(json.dumps(data), encoding="utf-8")
    return root


def _po2mo():
    """The tree's own .po compiler, so a fixture catalog is a real one."""
    import importlib.util

    path = pathlib.Path(__file__).resolve().parent / "docs" / "po2mo.py"
    spec = importlib.util.spec_from_file_location("po2mo", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


REF_HEADER = 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n'
HEADER = 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n'
HELLO = 'msgid "Hello"\nmsgstr "你好"\n'


def _fixture_locale(root: pathlib.Path, *, po_body=None, mo_body=None, mo_keep_empty=False, source=None):
    """A locale tree with one .po and the .mo compiled from it.

    `mo_body` says what the catalog actually serves; leaving it out means the .mo agrees
    with the .po, which is the only state the gate accepts.
    """
    _fixture(root)
    loc = root / "locale" / "zh_CN" / "LC_MESSAGES"
    loc.mkdir(parents=True, exist_ok=True)
    po = loc / "page.po"
    po.write_text(po_body if po_body is not None else HEADER + "\n" + HELLO, encoding="utf-8")
    po2mo = _po2mo()
    servable = po_body if mo_body is None else mo_body
    entries = po2mo.parse_po(servable)
    if not any(key == "" for key, _ in entries):
        entries.insert(0, ("", "Content-Type: text/plain; charset=UTF-8\n"))
    po.with_suffix(".mo").write_bytes(po2mo.compile_mo(entries, keep_empty=mo_keep_empty))
    # D7 compares the msgid against the file its `#:` reference names, so a locale fixture
    # needs the page too -- a fixture without one would prove nothing about D7.
    page = root / "src" / "page.rst"
    page.parent.mkdir(parents=True, exist_ok=True)
    page.write_text(source if source is not None else "Hello\n", encoding="utf-8")

    manifest = root / PROJECT / DATA
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["locales"] = "locale"
    data["source_root"] = "src"
    data["source"] = "src"
    manifest.write_text(json.dumps(data, indent=2), encoding="utf-8")
    return root


CATALOG = "zh_CN/LC_MESSAGES/page"
# A sentence, not a word: D15 counts sentences, so a one-word fixture would prove nothing.
UNTRANSLATED = HEADER + '\nmsgid "Hello there"\nmsgstr ""\n'


def _fixture_debt(root: pathlib.Path, *, po_body=None, debt=None):
    """A locale tree plus a `translation-debt.json`, so D15 can be exercised in both directions."""
    root = _fixture_locale(root, po_body=UNTRANSLATED if po_body is None else po_body)
    claim = root / DEBT
    claim.parent.mkdir(parents=True, exist_ok=True)
    claim.write_text(json.dumps({"debt": debt or {}}, indent=2), encoding="utf-8")
    return root


def _fixture_glossary(root: pathlib.Path, *, rows, external=None):
    """A one-page glossary, so D14 can be exercised without the real 45-row table."""
    body = "Glossary\n========\n\n.. list-table:: Terms\n   :header-rows: 1\n\n"
    body += "   * - Term\n     - 中文\n     - Definition\n"
    for term, zh, definition in rows:
        body += f"   * - ``{term}``\n     - {zh}\n     - {definition}\n"
    _fixture(root, sphinx_pages={"framework/glossary.rst": body})
    manifest = root / PROJECT / DATA
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["source_root"] = "sphinx"
    data["source"] = "sphinx"
    if external is not None:
        data["glossary_external"] = external
    manifest.write_text(json.dumps(data, indent=2), encoding="utf-8")
    # D14 looks the term up in the code, so the fixture needs a header to find it in.
    inc = root / "include"
    inc.mkdir(exist_ok=True)
    (inc / "a.hpp").write_text("struct Observation {};\nstruct Decision {};\n", encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="docsurface-"))
    try:
        builder(tmp)
        failures = check(tmp)
    except _CoverageMismatch as exc:
        failures = [str(exc)]
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


class _CoverageMismatch(Exception):
    """A coverage case that disagrees with its expected numbers."""


def _expect_coverage(root: pathlib.Path, *, entries: int, translated: int, exempt: int,
                     extra: str = "", untranslated: int = 0,
                     header: str = "\u4e2d\u6587") -> None:
    """Build a page with a bilingual table, then read `_coverage` the way `main()` does.

    The exemption rules exist because a percentage is a claim about work left to do. A page
    whose second language is already in the table has none -- and a page with a real English
    sentence beside those cells still does, which is what the third case proves. Without that
    case the exemption would be a hole hiding untranslated prose behind a narrower denominator.

    Cell entries are in the catalog on purpose: a cell that was never extracted is invisible to
    every rule here, so a fixture without them would prove nothing about the accounting.

    `untranslated` is what these fixtures leave for D15 to find. A coverage fixture holds one
    untranslated sentence on purpose, so without a matching declaration every "passes" case here
    would fail for a reason it is not testing.
    """
    cells = (
        '\n#: ../../source/page.rst:5 c1\nmsgid "Term"\nmsgstr "\u672f\u8bed"\n'
        f'\n#: ../../source/page.rst:6 c2\nmsgid "{header}"\n'
        f'msgstr "{"" if header == "\u4e2d\u6587" else "\u4e2d\u6587"}"\n'
        '\n#: ../../source/page.rst:7 c3\nmsgid "Definition"\nmsgstr "\u5b9a\u4e49"\n'
        '\n#: ../../source/page.rst:9 c4\nmsgid "``Observation``"\nmsgstr ""\n'
        '\n#: ../../source/page.rst:10 c5\nmsgid "\u89c2\u6d4b"\nmsgstr ""\n'
    )
    _fixture_locale(
        root,
        po_body=HEADER
        + '\n#: ../../source/page.rst:1 abc\nmsgid "Glossary"\nmsgstr "\u672f\u8bed\u8868"\n'
        + cells
        + '\n#: ../../source/page.rst:11 d1\nmsgid "the modal input of one decision"\nmsgstr ""\n'
        + extra,
        source=(
            "Glossary\n========\n\n"
            ".. list-table:: Terms\n   :header-rows: 1\n\n"
            f"   * - Term\n     - {header}\n     - Definition\n"
            "   * - ``Observation``\n     - \u89c2\u6d4b\n"
            "     - the modal input of one decision\n"
        ),
    )
    if untranslated:
        claim = root / DEBT
        claim.parent.mkdir(parents=True, exist_ok=True)
        claim.write_text(
            json.dumps({"debt": {CATALOG: {"allowed": untranslated,
                                           "why": "this fixture keeps one sentence in English",
                                           "exit": "never -- the fixture is the point"}}},
                       indent=2),
            encoding="utf-8",
        )
    doc, _ = _load(root)
    _page, got_entries, got_translated, got_exempt = _coverage(root, doc)[0]
    # The green case proves the accounting; the others exist so a change in either direction
    # becomes a failed fixture instead of a slightly different percentage.
    got = (got_entries, got_translated, got_exempt)
    want = (entries, translated, exempt)
    if got != want:
        # A mismatch has to read as a failed fixture, not as a traceback: a case that dies
        # before `_expect` prints an [ok]/[MISSED] line leaves the reader without a verdict.
        raise _CoverageMismatch(f"wanted (entries, translated, exempt)={want}, got {got}")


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
            "D6 a non-header fuzzy entry fails",
            "fuzzy translation",
            lambda t: _fixture_locale(t, po_body=HEADER + '\n#, fuzzy\nmsgid "Hello"\nmsgstr "你好"\n'),
        ),
        (
            "D6 a fuzzy header is allowed",
            "",
            lambda t: _fixture_locale(
                t, po_body="#, fuzzy\n" + HEADER + "\n" + HELLO
            ),
        ),
        (
            "D6 a fuzzy entry whose msgid is wrapped over several lines still fails",
            "fuzzy translation",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\n#, fuzzy\nmsgid ""\n"The washing machine and the dryer are "\n"the two delivered domains."\nmsgstr "\u6d17\u8863\u673a\u548c\u5e72\u8863\u673a\u662f\u4e24\u4e2a\u5df2\u4ea4\u4ed8\u7684\u57df\u3002"\n',
            ),
        ),
        (
            "D6 a .mo serving the sentence the .po dropped fails",
            "recompile it",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\nmsgid "Hello"\nmsgstr "你好，世界"\n',
                mo_body=HEADER + "\n" + HELLO,
            ),
        ),
        (
            "D6 a retired #~ entry is not compared",
            "",
            lambda t: _fixture_locale(
                t, po_body=HEADER + "\n" + HELLO + '\n#~ msgid "Gone"\n#~ msgstr "没了"\n'
            ),
        ),
        (
            "D6 an escaped msgid is compared unescaped",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\nmsgid "**Asked:** \\"Which SIL?\\""\nmsgstr "**Asked：** 「哪个 SIL？」"\n',
            ),
        ),
        (
            "D6 an untranslated entry must fall back to its msgid",
            "recompile it",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\nmsgid "Hello"\nmsgstr ""\n',
                mo_keep_empty=True,
            ),
        ),
        (
            "D7 a translation the source no longer says fails",
            "no longer says",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello, world"\nmsgstr "\u4f60\u597d\uff0c\u4e16\u754c"\n',
                source="Hello, there\n",
            ),
        ),
        (
            "D7 a translation the source still says passes",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello, world"\nmsgstr "\u4f60\u597d\uff0c\u4e16\u754c"\n',
                source="Hello, world\n",
            ),
        ),
        (
            "D7 a wrapped source line still matches",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid ""\n"Hello, world and goodbye"\nmsgstr "x"\n',
                source="Hello, world and\ngoodbye\n",
            ),
        ),
        (
            "D7 an entry whose source is gone fails",
            "outlived its source",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\n#: ../../source/gone.rst:1 abc\nmsgid "Hello"\nmsgstr "x"\n',
            ),
        ),
        (
            "D7 an entry with no reference is not compared",
            "",
            lambda t: _fixture_locale(t, po_body=HEADER + '\nmsgid "Hello"\nmsgstr "x"\n', source="nothing\n"),
        ),
        (
            "D9 a directive naming a pack the mirror does not have fails",
            "names no pack in the mirror",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "x.rst": ".. domain-banner:: washer\n",
                },
            ),
        ),
        (
            "D9 a directive naming a real pack passes",
            "",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "x.rst": ".. domain-banner:: p\n",
                },
            ),
        ),
        (
            "D9 an unfilled directive argument belongs to D8, not D9",
            "carries the unfilled placeholder",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "x.rst": ".. domain-banner:: <domain>\n",
                },
            ),
        ),
        (
            "D8 a template page that is not excluded fails",
            "carries the unfilled placeholder",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "tpl.rst": "<Title>: an example\n====================\n",
                },
            ),
        ),
        (
            "D8 the same page excluded from the build passes",
            "",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "tpl.rst": "<Title>: an example\n====================\n",
                },
                exclude=["tpl.rst"],
            ),
        ),
        (
            "D8 an inline literal in a title is not a placeholder",
            "",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": "Index\n=====\n",
                    "x.rst": "Modal values ``Modal<T>``\n------------------------\n",
                },
            ),
        ),
        (
            "D8 C++ template syntax and toctree entries are not placeholders",
            "",
            lambda t: _fixture(
                t,
                sphinx_pages={
                    "index.rst": (
                        "Index\n=====\n\n"
                        ".. toctree::\n\n   Fidelity levels <fidelity>\n\n"
                        "Fields map a name to a ``Modal<Value>``.\n"
                    ),
                    "hdr.rst": "It no longer includes ``<cmath>``.\n",
                },
            ),
        ),
        (
            "D10 a marker whose closing run meets a CJK letter fails",
            "needs whitespace or closing punctuation after the closing",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u5728 **\u6837\u4f8b**\u4e0a\u96f6\u5dee\u5f02"\n',
            ),
        ),
        (
            "D10 a marker whose opening run meets a CJK letter fails",
            "never opens a marker that sits against a letter",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u5224\u636e**\u5148\u4e8e** \u6d4b\u91cf"\n',
            ),
        ),
        (
            "D10 a marker whose closing run meets an ASCII letter fails",
            "needs whitespace or closing punctuation after the closing",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "x **bold**tail"\n',
            ),
        ),
        (
            "D10 emphasis obeys the same rule as strong",
            "inline emphasis",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u5173\u4e8e*\u90a3\u53f0*\u673a\u5668"\n',
            ),
        ),
        (
            "D10 a full-width boundary is a boundary",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u505a\u5f97\u6700\u5b8c\u5584\u7684\u57df\uff1a**\u5165\u5e93**\uff0c\u7136\u540e\u3002"\n',
            ),
        ),
        (
            "D10 an inline literal is not markup",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "x ``**bold**tail`` y"\n',
            ),
        ),
        (
            "D10 the fallback msgid is checked when the entry is untranslated",
            "needs whitespace or closing punctuation after the closing",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "x **bold**tail"\nmsgstr ""\n',
                source="x **bold**tail\n",
            ),
        ),
        (
            "D10 an opening bracket after a closing run fails",
            "is followed by",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u662f **\u6846\u67b6**\uff08x\uff09"\n',
            ),
        ),
        (
            "D10 a closing bracket after a closing run is a boundary",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u662f\uff08**\u6846\u67b6**\uff09x"\n',
            ),
        ),
        (
            "D10 a literal inside a strong run is reported once, not as three boundary errors",
            "puts a literal inside a strong run",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "**``origin``** \u2014\u2014 x"\n',
            ),
        ),
        (
            "D10 a marker glued to a letter on the opening side is silent but still wrong",
            "never opens a marker",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u636e**\u5148\u4e8e** x"\n',
            ),
        ),
        (
            "D10 the role form is the same rule, and catalogs use it",
            "inline role",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u89c4\u5219\u5f15\u64ce\u662f :strong:`F1 \u5bf9\u9f50`\uff08\u5df2\u9a8c\u8bc1\uff09"\n',
            ),
        ),
        (
            "D10 a role glued to a following CJK letter fails",
            "inline role",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u8fd9\u6761\u57fa\u7ebf:strong:`\u4e0d\u652f\u6301`\u4efb\u4f55\u58f0\u660e"\n',
            ),
        ),
        (
            "D10 a role needs a boundary on the opening side too",
            "is preceded by",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u800c\u4e14\u5b83\u4eec:strong:`\u4e0d\u662f\u76ee\u6807\u677f\u6570\u5b57`\u3002"\n',
            ),
        ),
        (
            "D10 a full-width colon opens a role",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u5982\u4e0b\uff1a:strong:`\u4e0d\u652f\u6301` x"\n',
            ),
        ),
        (
            "D10 a full-width comma still closes a role",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u4e0e :strong:`F1`\uff0c\u5e76\u4e14 x"\n',
            ),
        ),
        (
            "D12 a rule whose measured library is not pinned fails",
            "does not install docutils==0.20.1",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "version": "0.20.1",
                              "used_by": ["D10"], "installer": ".github/workflows/docs.yml"}],
                installer="run: pip install docutils\n",
            ),
        ),
        (
            "D12 a pin at a different version fails",
            "does not install docutils==0.20.1",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "version": "0.20.1",
                              "used_by": ["D10"], "installer": ".github/workflows/docs.yml"}],
                installer="run: pip install docutils==0.21\n",
            ),
        ),
        (
            "D12 a calibration naming a rule that is gone fails",
            "which this gate no longer states",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "version": "0.20.1",
                              "used_by": ["D99"], "installer": ".github/workflows/docs.yml"}],
            ),
        ),
        (
            "D12 an installer that cannot be read fails",
            "cannot be read",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "version": "0.20.1",
                              "used_by": ["D10"], "installer": ".github/workflows/gone.yml"}],
            ),
        ),
        (
            "D12 an incomplete entry fails",
            "needs a library, a version and an installer",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "installer": ".github/workflows/docs.yml"}],
            ),
        ),
        (
            "D12 a matching pin passes",
            "",
            lambda t: _fixture(
                t,
                calibration=[{"library": "docutils", "version": "0.20.1",
                              "used_by": ["D10"], "installer": ".github/workflows/docs.yml"}],
            ),
        ),
        (
            "D11 a catalog with no translated entry fails",
            "translates none of its",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr ""\n',
            ),
        ),
        (
            "D11 a catalog with one translated entry passes",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u4f60\u597d"\n',
            ),
        ),
        (
            "D13 a section title with no catalog entry fails",
            "has no entry in",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u4f60\u597d"\n',
                source="Chapter\n=======\n\nHello\n",
            ),
        ),
        (
            "D13 a catalog that covers its titles passes",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Chapter"\nmsgstr "\u7ae0"\n'
                + '\n#: ../../source/page.rst:3 def\nmsgid "Hello"\nmsgstr "\u4f60\u597d"\n',
                source="Chapter\n=======\n\nHello\n",
            ),
        ),
        (
            "D13 prose that is copied into msgstr counts as untranslated",
            "byte-identical",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Chapter"\nmsgstr "\u7ae0"\n'
                + '\n#: ../../source/page.rst:3 def\n'
                + 'msgid "the rule engine answers deterministically and allocates nothing"\n'
                + 'msgstr "the rule engine answers deterministically and allocates nothing"\n',
                source="Chapter\n=======\n\nthe rule engine answers deterministically and allocates nothing\n",
            ),
        ),
        (
            "D13 an inline literal is allowed to be identical in both languages",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Chapter"\nmsgstr "\u7ae0"\n'
                + '\n#: ../../source/page.rst:3 def\n'
                + 'msgid "``program`` / ``program_name``"\nmsgstr "``program`` / ``program_name``"\n',
                source="Chapter\n=======\n\n``program`` / ``program_name``\n",
            ),
        ),
        (
            "D13 a formula is allowed to be identical: math has no language",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Chapter"\nmsgstr "\u7ae0"\n'
                + '\n#: ../../source/page.rst:5 m1\n'
                + 'msgid "q_k \\\\;=\\\\; \\\\frac{\\\\alpha_{c,k}}{\\\\sum_{j} \\\\alpha_{c,j}} ."\n'
                + 'msgstr "q_k \\\\;=\\\\; \\\\frac{\\\\alpha_{c,k}}{\\\\sum_{j} \\\\alpha_{c,j}} ."\n',
                source="Chapter\n=======\n\n.. math::\n   :label: eq\n\n"
                "   q_k \\;=\\; \\frac{\\alpha_{c,k}}{\\sum_{j} \\alpha_{c,j}} .\n",
            ),
        ),
        (
            "D13 a catalog carrying another page's sentences fails",
            "is not this catalog's page",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Chapter"\nmsgstr "\u7ae0"\n'
                + '\n#: ../../source/other.rst:1 def\nmsgid "Hello"\nmsgstr "\u4f60\u597d"\n',
                source="Chapter\n=======\n\nHello\n",
            ),
        ),
        (
            "D14 an identifier term the code does not have fails",
            "appears nowhere in include/ or src/",
            lambda t: _fixture_glossary(
                t,
                rows=[("Observation", "\u89c2\u6d4b", "the modal input"), ("BayesEngine", "\u8d1d\u53f6\u65af", "an engine")],
            ),
        ),
        (
            "D14 a declared external term is allowed",
            "",
            lambda t: _fixture_glossary(
                t,
                rows=[("Observation", "\u89c2\u6d4b", "the modal input"), ("QEMU", "\u6a21\u62df\u5668", "a simulator")],
                external={"QEMU": "an external simulator, named by test_package/qemu"},
            ),
        ),
        (
            "D14 a term defined twice fails",
            "is defined 2 times",
            lambda t: _fixture_glossary(
                t,
                rows=[("Observation", "\u89c2\u6d4b", "the modal input"),
                      ("Observation", "\u89c2\u6d4b", "the same word again")],
            ),
        ),
        (
            "D14 a term with an empty definition cell fails",
            "empty",
            lambda t: _fixture_glossary(t, rows=[("Observation", "\u89c2\u6d4b", "")]),
        ),
        (
            "D14 a prose term is not looked up in the code",
            "",
            lambda t: _fixture_glossary(t, rows=[("Domain Pack", "\u57df\u5305", "one domain's definition")]),
        ),
        (
            "D11 a partially translated catalog is not a failure",
            "",
            lambda t: _fixture_debt(
                t,
                po_body=HEADER
                + '\n#: ../../source/page.rst:1 abc\nmsgid "Hello"\nmsgstr "\u4f60\u597d"\n'
                + '\nmsgid "Bye for now"\nmsgstr ""\n',
                debt={CATALOG: {"allowed": 1, "why": "one sentence still in English",
                                "exit": "never -- the fixture is the point"}},
            ),
        ),
        (
            "D11 an empty catalog counts as zero entries, not as complete",
            "translates none of its",
            lambda t: _fixture_locale(t, po_body=HEADER),
        ),
        (
            "D11 a bilingual table's cells are neither translated nor missing",
            "",
            lambda t: _expect_coverage(t, entries=4, translated=3, exempt=3, untranslated=1),
        ),
        (
            "D11 the same table headed Chinese is exempt the same way",
            "",
            lambda t: _expect_coverage(t, entries=4, translated=3, exempt=3, untranslated=1,
                                       header="Chinese"),
        ),
        (
            "D11 an identifier and a number need no translation",
            "",
            lambda t: _expect_coverage(t, entries=4, translated=3, exempt=5,
                                       extra='\nmsgid "``rule_pipeline_1``"\nmsgstr ""\n'
                                             '\nmsgid "46"\nmsgstr ""\n', untranslated=1),
        ),
        (
            "D11 a sentence beside those exemptions is still counted as missing",
            "",
            lambda t: _expect_coverage(t, entries=5, translated=3, exempt=4,
                                       extra='\nmsgid "``rule_pipeline_1``"\nmsgstr ""\n'
                                             '\nmsgid "the cascade answers in constant time"\n'
                                             'msgstr ""\n', untranslated=2),
        ),
        (
            "D15 untranslated prose with no declaration fails",
            "declares no allowance",
            lambda t: _fixture_debt(t),
        ),
        (
            "D15 a declaration the page outgrew fails",
            "grew past its declared debt",
            lambda t: _fixture_debt(
                t,
                po_body=HEADER + '\nmsgid "Hello there"\nmsgstr ""\n'
                                   '\nmsgid "Bye now"\nmsgstr ""\n',
                debt={CATALOG: {"allowed": 1, "why": "a rewrite is in flight", "exit": "when it lands"}},
            ),
        ),
        (
            "D15 a name and a unit are not sentences and need no allowance",
            "",
            lambda t: _fixture_locale(
                t,
                po_body=HEADER
                # One translated sentence keeps D11 off this fixture's back: the question
                # here is what D15 counts, not whether the catalog is empty.
                + '\nmsgid "Hello there"\nmsgstr "你好"\n'
                + '\nmsgid "Conan"\nmsgstr ""\n'
                + '\nmsgid "``docsurface_gate.py:11``"\nmsgstr ""\n'
                + '\nmsgid "16 KiB"\nmsgstr ""\n',
            ),
        ),
        (
            "D15 a declaration that outlived its debt fails",
            "outlived the debt",
            lambda t: _fixture_debt(
                t,
                po_body=HEADER + '\n' + HELLO,
                debt={CATALOG: {"allowed": 4, "why": "a rewrite", "exit": "when it lands"}},
            ),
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


def _missing_entries(root: pathlib.Path, doc: dict) -> dict[str, list[str]]:
    """page -> the prose entries that still render in the source language."""
    directory = root / str(doc.get("locales") or "")
    sources = {po.resolve(): src for _key, src, po in _pages_with_catalogs(root, doc)}
    out: dict[str, list[str]] = {}
    if not directory.is_dir():
        return out
    for po in sorted(directory.rglob("*.po")):
        page = po.relative_to(directory).with_suffix("").as_posix()
        entries = _po_entries(po.read_text(encoding="utf-8"))
        src = sources.get(po.resolve())
        exempt = _bilingual_cells(src) if src is not None else set()
        gone = [_flat(k) for k, v in entries.items()
                if not v.strip() and _flat(k) not in exempt and _is_prose(k)]
        if gone:
            out[page] = gone
    return out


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
    rows = _coverage(root, doc)
    if rows:
        whole = [r for r in rows if r[2] == r[1]]
        partial = [r for r in rows if r[2] != r[1]]
        print(
            f"[docsurface] {len(whole)} of {len(rows)} translation catalog(s) are complete; "
            f"the rest render their untranslated sentences in the source language"
        )
        missing = _missing_entries(root, doc)
        for page, entries, translated, _exempt in sorted(partial, key=lambda r: (r[2] / max(r[1], 1), r[0])):
            print(f"[docsurface]   {page}: {translated}/{entries} ({100 * translated // max(entries, 1)}%)")
            # A percentage alone cannot be judged. Naming what is missing turns "68%" into a
            # fact a reader can act on -- here the three package names of the licence table.
            if missing.get(page):
                shown = ", ".join(repr(m) for m in missing[page][:3])
                print(f"[docsurface]     not translated: {shown}")
        exempt = sum(r[3] for r in rows)
        if exempt:
            print(
                f"[docsurface] {exempt} entr{'y' if exempt == 1 else 'ies'} across "
                f"{len(rows)} catalog(s) need no translation -- a bilingual table already "
                f"carries both languages, an identifier is not a sentence, a number is not a "
                f"sentence. They leave both sides of every ratio above and are counted here "
                f"rather than dropped quietly"
            )
    return 0


if __name__ == "__main__":
    sys.exit(main())
