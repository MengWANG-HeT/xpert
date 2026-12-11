#!/usr/bin/env python3
"""xpert citation gate — a `file:line` in prose is a hand-maintained pointer, and they rot.

The site cites source lines instead of restating code: ``bridge.cpp:263`` is how a page
says "look here". Nothing checked those pointers, and they have now gone stale three times:

  f45a77d  a `@file` block on twelve example headers moved every line below it, and 33
           citations had to be re-pointed in a single commit
  9bfdb3f  9 more, five of them caused by `f1cb36b` adding a block to `src/api/bridge.cpp`
           and shifting every function there down eleven lines in one commit
  and in the same batch, two citations that resolved correctly but pointed at the *wrong
  function* — ``xpert_bayes_adapt`` cited a comment inside ``xpert_bayes_infer_full``

The first two classes are mechanical, so this gate decides them. A citation is a promise
that the file is in the repository, that the line exists, that the line carries a statement
rather than whitespace or a lone closing brace, and — when the row names a function — that
the line is inside that function or inside one it calls.

Rules:

  C1  every `name.ext:NNN` in a `.rst` under `docs/sphinx/source` resolves to a file in the
      tree, and the number is within that file. A citation to a path that is gone, or to
      line 900 of a 200-line file, is a page telling the reader to look at nothing
  C2  the cited line can carry a claim: not blank, not a lone brace, not a bare `//`
      comment, not `#include`. A doc comment (`/** ... */`) passes on purpose — in this
      repository a `@warning` block *is* the contract, and citing it is correct; a `#define`
      passes because the value it defines is often exactly the fact being cited
  C3  when the citation's table row names a function (a cell that is a single backticked
      identifier ending in `()`), the cited line must lie inside that function or inside a
      function the body calls. This is what catches a pointer that still resolves but has
      slid into the neighbouring function — the failure C1 and C2 cannot see
  C4  the cited file is tracked by git. A citation that resolves only because an untracked
      file happens to sit in somebody's working tree is the same shape as an untracked
      `literalinclude`, which X1 already refuses
  C5  a shorthand ``:NNN`` borrows the file named by the last full citation before it in the
      same paragraph, and that line obeys C1 and C2 as well. Pages write
      `(``dryer.hpp:108``, which the branch assigns itself at ``:109``)`, and before this
      rule nothing read the `:109` at all: a translation that moved the first number left
      the second one pointing at a line nobody had looked at since. The shorthand must be
      written with double backticks, so that `10:30` in prose is not a citation
  C6  the same holds for a `path:line` written in a comment inside `include/` or `src/`,
      which is where this repository explains one header by pointing at another. Only the
      comment part of a line is read, so a citation in code is not one. Before this rule
      nothing outside the pages was checked: `conformance.hpp` cited `infer.hpp:929` for
      weeks after a translation moved that line to 1002, and every gate stayed green
  C7  the line a citation names still has the text `citations.json` records for it. C1, C2
      and C3 all ask about the line the number currently lands on, and a comment inserted
      above a cited statement satisfies all three while pointing the reader at the wrong
      sentence: on 2026-12-11 translating four headers moved about a hundred citations and
      every one of them resolved. The pin makes that movement an event rather than a
      silence: `--repin` rewrites it, and its diff is the list of what moved

The count is printed whether or not it is zero, and so is the number of rows C3 could not
check and the number of shorthands C5 validated, because "0 of 0 checked" and "0 findings"
must not look alike.

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = "docs/sphinx/source"
# C6 reads the same citation written in a comment here: one header explains itself by pointing
# at another, and nothing outside the pages was ever checked.
COMMENTED = ("include", "src")
# C7's pin. Keyed by `name:line`, valued by the SHA-1 of the cited line's text, so the same
# statement cited from three pages is one entry and the pin stays readable.
PIN = pathlib.Path(".github") / "project" / "citations.json"
CODE_SUFFIXES = (".hpp", ".h", ".cpp", ".c", ".cxx", ".cc")
# A citation is `name.ext:NNN` inside backticks or bare. The extension list is closed on
# purpose: a gate that matches any `word:123` would fire on `Step:3` and on prose.
# The directory prefix is optional and exists for one reason: `registry.hpp` names two files in
# this tree, and a page that means `core/registry.hpp` had no way to say so. Before this was
# accepted, every such citation was quietly checked against whichever candidate the glob listed
# first -- the docstring below promised "a name that exists twice is reported rather than guessed
# at" while the code guessed, and a citation into the wrong file passed C1 and C2 on luck.
CITATION = re.compile(
    r"`{0,2}((?:[A-Za-z0-9_.-]+/)*[A-Za-z0-9_][A-Za-z0-9_-]*\.(?:cpp|c|hpp|h|py|yml)):(\d+)`{0,2}"
)
# A row cell that is one backticked identifier: `xpert_bayes_adapt`. Whether it names a
# *function* is decided later, against the cited file's own definitions — a row may name a
# type or a constant, and demanding punctuation here would have guessed wrong.
ROW_FIRST_CELL = re.compile(r"^\s+\*\s+-\s+``([A-Za-z_][A-Za-z0-9_]*)(?:\(\))?``\s*$")
# A shorthand citation, ``:NNN``, which borrows its file from the last full citation before it in
# the same paragraph. The double backticks are required on purpose: a looser `:(\d+)` would read
# `10:30` in prose as a citation to line 30 of something.
SHORTHAND = re.compile(r"``:(\d+)``")
# A top-level definition: either `ret name(...)` or `extern "C" ret name(...)`.
DEFINITION = re.compile(
    r"^(?:extern\s+\"C\"\s+)?[\w:<>,\s*&]+?\b([A-Za-z_][A-Za-z0-9_]*)\s*\("
)


def _source_files(root: pathlib.Path) -> dict[str, list[pathlib.Path]]:
    """Every file a citation may name, keyed by basename.

    Keyed by name rather than by path because pages cite `bridge.cpp`, not
    `src/api/bridge.cpp`. A name that exists twice is reported rather than guessed at, and a page
    that means one of them writes the directory in front of the name (`core/registry.hpp`).
    """
    found: dict[str, list[pathlib.Path]] = {}
    for pattern in (
        "src/**/*",
        "include/**/*",
        ".github/**/*.py",
        ".github/**/*.yml",
        "docs/*.py",
    ):
        for path in root.glob(pattern):
            if path.is_file() and path.suffix in {
                ".c",
                ".cpp",
                ".h",
                ".hpp",
                ".py",
                ".yml",
            }:
                found.setdefault(path.name, []).append(path)
    return found


def _definitions(path: pathlib.Path) -> list[tuple[str, int, int]]:
    """`(name, first_line, last_line)` for each top-level definition in a C/C++ file.

    A definition starts at column 0 and its body ends at the matching `}` in column 0, which
    is what clang-format produces here. Good enough to answer "which function is line N in",
    which is the only question C3 asks.
    """
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    spans: list[tuple[str, int, int]] = []
    current: tuple[str, int] | None = None
    for i, line in enumerate(lines, start=1):
        if current is None:
            m = DEFINITION.match(line)
            # A declaration ends in `;`. A one-line definition — `void f() { body }` — closes on
            # its own line, and without this branch it stays open and swallows the next
            # function, which is how `xpert_bayes_free` came to own `xpert_bayes_infer`'s body.
            if m and not line.rstrip().endswith(";"):
                start = _doc_start(lines, i)
                if line.count("{") == line.count("}") and "{" in line:
                    spans.append((m.group(1), start, i))
                else:
                    current = (m.group(1), start)
        elif line.startswith("}"):
            spans.append((current[0], current[1], i))
            current = None
    if current is not None:
        spans.append((current[0], current[1], len(lines)))
    return spans


def _doc_start(lines: list[str], i: int) -> int:
    """The first line of the comment block sitting directly above line `i`, or `i`.

    A `@warning` block above a function *is* that function's contract, so a citation to it
    must not read as "no top-level function" in C3.
    """
    k = i - 1
    if k < 1:
        return i
    above = lines[k - 1].strip()
    if not (above.endswith("*/") or above.startswith("///")):
        return i
    while k >= 1:
        s = lines[k - 1].strip()
        if s.endswith("*/") or s.startswith(("*", "/**", "/*!", "///")):
            k -= 1
        else:
            break
    return k + 1


def _calls(path: pathlib.Path, name: str, span: tuple[int, int]) -> set[str]:
    """Names the function body calls, so one hop of delegation is allowed.

    `xpert_rule_shape` legitimately cites the `XPERT_ERR_RANGE` initialiser inside
    `dispatch_shape`, which it calls. Without this hop the gate would forbid the only honest
    citation for a delegating wrapper.
    """
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    body = "\n".join(lines[span[0] - 1 : span[1]])
    return set(re.findall(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*[(<]", body)) - {name}


ELSE_OPENER = re.compile(r"^(?:\}\s*)?else\s*(?:if\s*\(.*\)\s*)?\{\s*$")


def _can_carry(line: str) -> str | None:
    """Why this line cannot be what a citation is for, or None when it can."""
    s = line.strip()
    if not s:
        return "a blank line"
    if s.startswith("//"):
        return "a `//` comment"
    if s.startswith("#include"):
        return "an `#include`"
    if s in {"{", "}", "};"}:
        return "a lone brace"
    if ELSE_OPENER.match(s):
        # `} else {` opens a branch and states nothing. It became this rule because a translation
        # moved a cited doc block and left the citation on the next function's `else`: every gate
        # was green, and the comment was pointing at a line that says nothing about it.
        return "an `else` branch opening"
    return None


def _comment_part(line: str) -> str | None:
    """The comment on this line, or None when the line is code.

    A `path:line` in code is a string literal, not a citation: C6 asks what the *comment* claims.
    """
    mark = line.find("//")
    if mark != -1:
        return line[mark + 2 :]
    stripped = line.lstrip()
    if stripped.startswith(("/*", "*")):
        return stripped
    block = line.find("/*")
    if block != -1:
        return line[block + 2 :]
    return None


def _fingerprint(line: str) -> str:
    """What C7 pins: a hash of the line's text with its whitespace normalised.

    Normalised because re-indenting a block is not a change of statement, and movement is what
    the pin is for.
    """
    return hashlib.sha1(" ".join(line.split()).encode("utf-8")).hexdigest()


def _pin_path(root: pathlib.Path) -> pathlib.Path:
    return root / PIN


def _load_pin(root: pathlib.Path) -> dict[str, str]:
    path = _pin_path(root)
    if not path.is_file():
        return {}
    return {str(k): str(v) for k, v in (json.loads(path.read_text(encoding="utf-8")).get("citations") or {}).items()}


def _row_function_above(lines: list[str], index: int, defined: set[str]) -> str | None:
    """The function this citation's table row names, if its first cell names one.

    `defined` is the set of top-level definitions in the cited file, so a row naming a type
    or a constant stops here instead of demanding that the line sit inside a function that
    does not exist.
    """
    for j in range(index, max(-1, index - 12), -1):
        m = ROW_FIRST_CELL.match(lines[j])
        if m and m.group(1) in defined:
            return m.group(1)
        if lines[j].strip() and not lines[j].startswith(" "):
            break
    return None


def _pick(
    files: dict[str, list[pathlib.Path]], name: str
) -> tuple[pathlib.Path | None, str, list[pathlib.Path]]:
    """The one file a citation name means, plus why not and the candidates when it is not one.

    Shared by the full-citation pass and by C5, so a shorthand borrows exactly the file the
    full citation before it would have resolved to, ambiguity included.
    """
    candidates = files.get(name.rpartition("/")[2], [])
    if "/" in name:
        # A qualified citation picks its file by suffix; a prefix that matches nothing is
        # a name that is not in the tree, which is C1's finding rather than a fallback.
        candidates = [p for p in candidates if p.as_posix().endswith("/" + name)]
    if not candidates:
        return None, "missing", []
    if len(candidates) > 1:
        return None, "ambiguous", candidates
    return candidates[0], "", []


def _shorthands(
    root: pathlib.Path, files: dict[str, list[pathlib.Path]], rel: str, text: str
) -> tuple[list[str], int]:
    """C5: every ``:NNN`` borrows a file from the last full citation in its paragraph.

    A paragraph is the run of non-blank lines the shorthand sits in, which is what a reader
    sees as one block of prose: a table cell broken across three source lines is one
    paragraph, and the shorthand on its third line belongs to the citation on its second.
    """
    findings: list[str] = []
    count = 0
    lines = text.splitlines(keepends=True)
    starts = [0]
    for line in lines:
        starts.append(starts[-1] + len(line))
    for m in SHORTHAND.finditer(text):
        count += 1
        number = int(m.group(1))
        index = max(i for i, s in enumerate(starts) if s <= m.start())
        index = min(index, len(lines) - 1)
        first = index
        while first > 0 and lines[first - 1].strip():
            first -= 1
        before = text[starts[first] : m.start()]
        full = list(CITATION.finditer(before))
        if not full:
            findings.append(
                f"{rel}: `:{number}` does not say which file it means; no full citation comes "
                f"before it in its paragraph"
            )
            continue
        name = full[-1].group(1)
        path, why, _ = _pick(files, name)
        if path is None:
            findings.append(
                f"{rel}: `:{number}` borrows `{name}` from the citation before it, and that "
                f"name is {why}"
            )
            continue
        body = path.read_text(encoding="utf-8", errors="replace").splitlines()
        if not 0 < number <= len(body):
            findings.append(
                f"{rel}: `:{number}` borrows `{name}` from the citation before it, but that "
                f"file has fewer lines"
            )
            continue
        reason = _can_carry(body[number - 1])
        if reason:
            findings.append(
                f"{rel}: `:{number}` (borrowing `{name}`) points at {reason}; the shorthand "
                f"cannot be what the sentence is asking the reader to see"
            )
    return findings, count


def _findings(root: pathlib.Path) -> tuple[list[str], int, int, int, int, dict[str, str]]:
    """Return (findings, page_citations, rows_without_a_function, shorthands, commented, pins).

    `pins` is every citation's fingerprint as the tree currently answers it, which is what
    `--repin` writes and what C7 compares against.
    """
    files = _source_files(root)
    tracked: set[str] = set()
    try:
        out = subprocess.run(
            ["git", "ls-files"], cwd=root, capture_output=True, text=True, check=False
        )
        tracked = {line for line in out.stdout.splitlines() if line}
    except OSError:
        pass

    findings: list[str] = []
    checked = 0
    unnamed = 0
    shorthands = 0
    commented = 0
    pin = _load_pin(root)
    seen_pins: dict[str, str] = {}
    for page in sorted((root / SOURCE).rglob("*.rst")):
        rel = page.relative_to(root).as_posix()
        text = page.read_text(encoding="utf-8")
        lines = text.splitlines()
        for m in CITATION.finditer(text):
            name, number = m.group(1), int(m.group(2))
            checked += 1
            path, why, shared = _pick(files, name)
            if path is None and why == "missing":
                findings.append(
                    f"{rel}: cites `{name}:{number}` but `{name}` is not in the tree"
                )
                continue
            if path is None:
                # Reported rather than guessed at, which is what the docstring always claimed: the
                # first candidate used to win by glob order, so a page about `core/registry.hpp`
                # was checked against `pack/registry.hpp` and passed on luck.
                findings.append(
                    f"{rel}: cites `{name}:{number}` and {len(shared)} file(s) end with that name "
                    f"({', '.join(p.relative_to(root).as_posix() for p in shared)}); write the "
                    f"directory in front of the name so the citation says which one it means"
                )
                continue
            span_lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
            if not 0 < number <= len(span_lines):
                findings.append(
                    f"{rel}: cites `{name}:{number}` but that file has fewer lines"
                )
                continue
            rel_path = path.relative_to(root).as_posix()
            if tracked and rel_path not in tracked:
                findings.append(
                    f"{rel}: cites `{name}:{number}`, and `{rel_path}` is not tracked by git; the "
                    f"citation resolves on one machine only"
                )
            reason = _can_carry(span_lines[number - 1])
            if reason:
                findings.append(
                    f"{rel}: `{name}:{number}` points at {reason}; the citation cannot be what "
                    f"the sentence is asking the reader to see"
                )
                continue
            key = f"{name}:{number}"
            seen_pins[key] = _fingerprint(span_lines[number - 1])
            if key not in pin:
                findings.append(
                    f"{rel}: `{key}` is not pinned in {PIN}; run `citation_gate.py --repin` once you "
                    f"have checked the line says what the sentence claims"
                )
            elif pin[key] != seen_pins[key]:
                findings.append(
                    f"{rel}: `{key}` no longer has the text {PIN} records for it; something moved, and "
                    f"run `--repin` once you have checked the citation still says what the sentence claims"
                )

            # C3 needs the citation's own line to find the row it belongs to.
            offset = text[: m.start()].count("\n")
            spans = _definitions(path)
            wanted = _row_function_above(lines, offset, {s[0] for s in spans})
            if wanted is None:
                unnamed += 1
                continue
            inside = [s for s in spans if s[0] == wanted and s[1] <= number <= s[2]]
            if inside:
                continue
            delegated = False
            for name_, first, last in spans:
                if name_ != wanted:
                    continue
                for callee in _calls(path, wanted, (first, last)):
                    if any(s[0] == callee and s[1] <= number <= s[2] for s in spans):
                        delegated = True
            if not delegated:
                owner = next(
                    (s[0] for s in spans if s[1] <= number <= s[2]),
                    "no top-level function",
                )
                findings.append(
                    f"{rel}: `{name}:{number}` sits in `{owner}`, but the row it appears in names "
                    f"`{wanted}`; a citation that slid into the neighbouring function still resolves"
                )

        # C5 runs per page, over the shorthands the citation pass above cannot see at all.
        more, count = _shorthands(root, files, rel, text)
        findings.extend(more)
        shorthands += count

    # C6: the same citation written in a comment inside include/ or src/. C1, C2 and C4 apply
    # unchanged -- only C3 does not, because a comment has no table row to name a function.
    for base in COMMENTED:
        for path in sorted((root / base).rglob("*")):
            if not path.is_file() or path.suffix not in CODE_SUFFIXES:
                continue
            rel = path.relative_to(root).as_posix()
            for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
                comment = _comment_part(line)
                if not comment:
                    continue
                for m in CITATION.finditer(comment):
                    name, cited = m.group(1), int(m.group(2))
                    commented += 1
                    target, why, shared = _pick(files, name)
                    if target is None and why == "missing":
                        findings.append(f"{rel}:{number}: cites `{name}:{cited}` but `{name}` is not in the tree")
                        continue
                    if target is None:
                        findings.append(
                            f"{rel}:{number}: cites `{name}:{cited}` and {len(shared)} file(s) end with that "
                            f"name ({', '.join(x.relative_to(root).as_posix() for x in shared)}); write the "
                            f"directory in front of the name so the citation says which one it means"
                        )
                        continue
                    body = target.read_text(encoding="utf-8", errors="replace").splitlines()
                    if not 0 < cited <= len(body):
                        findings.append(f"{rel}:{number}: cites `{name}:{cited}` but that file has fewer lines")
                        continue
                    target_rel = target.relative_to(root).as_posix()
                    if tracked and target_rel not in tracked:
                        findings.append(
                            f"{rel}:{number}: cites `{name}:{cited}`, and `{target_rel}` is not tracked by git"
                        )
                    reason = _can_carry(body[cited - 1])
                    if reason:
                        findings.append(
                            f"{rel}:{number}: `{name}:{cited}` points at {reason}; the citation cannot be "
                            f"what the comment is asking the reader to see"
                        )
                        continue
                    key = f"{name}:{cited}"
                    seen_pins[key] = _fingerprint(body[cited - 1])
                    if key not in pin:
                        findings.append(
                            f"{rel}:{number}: `{key}` is not pinned in {PIN}; run `citation_gate.py "
                            f"--repin` once you have checked the line says what the comment claims"
                        )
                    elif pin[key] != seen_pins[key]:
                        findings.append(
                            f"{rel}:{number}: `{key}` no longer has the text {PIN} records for it; "
                            f"something moved, and run `--repin` once you have checked the citation still "
                            f"says what the comment claims"
                        )
    return findings, checked, unnamed, shorthands, commented, seen_pins


def check(root: pathlib.Path) -> int:
    findings, checked, unnamed, shorthands, commented, _ = _findings(root)
    if findings:
        print(f"[citation] {len(findings)} finding(s) over {checked} citation(s)")
        for f in findings:
            print(f"  - {f}")
        return 1
    print(f"[citation] ok {checked} citation(s) on the pages and {commented} in a comment under "
          f"{'/'.join(COMMENTED)}/, all resolving to a statement")
    print(
        f"[citation] {shorthands} shorthand(s) of the form ``:NNN`` borrowed a file from the "
        f"citation before them and were checked by C5"
    )
    print(
        f"[citation] {unnamed} citation(s) name no function in their row, so C3 could not check "
        f"them; they were checked by C1, C2, C4 and, where written as a shorthand, C5 and, inside a "
        f"comment, C6"
    )
    return 0


# ---------------------------------------------------------------------------
# selftest
# ---------------------------------------------------------------------------

_PAGE = """A page
======

.. list-table::
   :header-rows: 1

   * - Entry
     - Returns
     - Fails with
   * - ``wrapped()``
     - a number
     - ``XPERT_ERR_RANGE`` for a bad id (``doc.cpp:5``)
"""

_CXX = """int helper(int v) { return v; }

/** the bound */
int wrapped() {
    return helper(1);
}

int other() {
    return 2;
}
"""


_WORKFLOW = """name: CI
on:
  push:
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - run: echo build
  test:
    runs-on: ubuntu-latest
"""
_WORKFLOW_PAGE = """A page
======

The build leg covers three OS legs (``ci-build-legs.yml:4``) and the test leg
covers two.
"""


def _fixture(
    page: str = _PAGE,
    cxx: str = _CXX,
    staged: bool = True,
    workflow: str | None = None,
    header: str | None = None,
    stray: str | None = None,
) -> pathlib.Path:
    root = pathlib.Path(tempfile.mkdtemp())
    src = root / SOURCE / "ref"
    src.mkdir(parents=True, exist_ok=True)
    (src / "page.rst").write_text(page, encoding="utf-8")
    (root / "src").mkdir(parents=True, exist_ok=True)
    (root / "src" / "doc.cpp").write_text(cxx, encoding="utf-8")
    if header is not None:
        include = root / "include"
        include.mkdir(parents=True, exist_ok=True)
        (include / "hdr.hpp").write_text(header, encoding="utf-8")
    if workflow is not None:
        wf = root / ".github" / "workflows"
        wf.mkdir(parents=True, exist_ok=True)
        (wf / "ci-build-legs.yml").write_text(workflow, encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=root, capture_output=True, check=False)
    if staged:
        subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)
    else:
        # The page must stay tracked, or C4's `if tracked` guard disables the whole rule.
        subprocess.run(
            ["git", "add", "docs"], cwd=root, capture_output=True, check=False
        )
    if stray is not None:
        # Written after staging on purpose: C4 is about a file in the working tree that git does
        # not carry, so a fixture that stages it would be testing nothing.
        include = root / "include"
        include.mkdir(parents=True, exist_ok=True)
        (include / "stray.hpp").write_text(stray, encoding="utf-8")
    return root


def _verdict(root: pathlib.Path, expect: str) -> tuple[bool, str]:
    # Pin the tree as it stands: otherwise every fixture would fail on C7 rather than on the rule
    # it is about. A fixture that wants C7 uses `_verdict_after_move` below.
    _write_pin(root, _findings(root)[5])
    findings, _, _, _, _, _ = _findings(root)
    if expect == "clean":
        return (not findings), "; ".join(findings)[:110]
    return (any(expect in f for f in findings)), "; ".join(findings)[:110]


def _verdict_after_insert(root: pathlib.Path, expect: str) -> tuple[bool, str]:
    """Pin the tree, insert a comment above the cited statement, then judge C7."""
    _write_pin(root, _findings(root)[5])
    target = root / "src" / "doc.cpp"
    text = target.read_text(encoding="utf-8")
    target.write_text("// one line that moves everything below it\n" + text, encoding="utf-8")
    findings, _, _, _, _, _ = _findings(root)
    return (any(expect in f for f in findings)), "; ".join(findings)[:110]


def selftest() -> int:
    cases: list[tuple[str, callable]] = []

    # The unbroken fixture must pass, or every red below proves nothing.
    cases.append(
        ("C0 the well-formed page passes", lambda: _verdict(_fixture(), "clean"))
    )

    cases.append(
        (
            "C1 a citation to a file that is gone fails",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("doc.cpp:5", "missing.cpp:6")),
                "is not in the tree",
            ),
        )
    )
    cases.append(
        (
            "C1 a line past the end of the file fails",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("doc.cpp:5", "doc.cpp:900")), "fewer lines"
            ),
        )
    )
    cases.append(
        (
            "C2 a blank line fails",
            lambda: _verdict(
                _fixture(
                    cxx=_CXX.replace("    return helper(1);", ""),
                    page=_PAGE.replace("doc.cpp:5", "doc.cpp:5"),
                ),
                "a blank line",
            ),
        )
    )

    def _ambiguous(root: pathlib.Path) -> None:
        """Two files share a basename: a bare citation to it must be reported, not guessed at."""
        (root / "include" / "a").mkdir(parents=True, exist_ok=True)
        (root / "include" / "b").mkdir(parents=True, exist_ok=True)
        (root / "include" / "a" / "same.hpp").write_text("int a();\n", encoding="utf-8")
        (root / "include" / "b" / "same.hpp").write_text("int b();\n", encoding="utf-8")
        subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)

    cases.append(
        (
            "C1 a bare name shared by two files is reported instead of guessed at",
            lambda: (
                lambda root: (
                    _ambiguous(root),
                    _verdict(root, "2 file(s) end with that name"),
                )[1]
            )(_fixture(page=_PAGE.replace("doc.cpp:5", "same.hpp:1"))),
        )
    )
    cases.append(
        (
            "C1 a qualified name resolves to the file the page means",
            lambda: (
                lambda root: (
                    _ambiguous(root),
                    _verdict(root, "clean"),
                )[1]
            )(_fixture(page=_PAGE.replace("doc.cpp:5", "a/same.hpp:1"))),
        )
    )
    cases.append(
        (
            "C2 a lone closing brace fails",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("doc.cpp:5", "doc.cpp:6")), "a lone brace"
            ),
        )
    )
    cases.append(
        (
            "C2 a `//` comment fails",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace("doc.cpp:5", "doc.cpp:8"),
                    cxx=_CXX.replace("int other() {", "// a note\nint other() {"),
                ),
                "a `//` comment",
            ),
        )
    )
    cases.append(
        (
            "C2 a doc comment passes, because a @warning block is the contract",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace("doc.cpp:5", "doc.cpp:3"),
                    cxx=_CXX,
                ),
                "clean",
            ),
        )
    )
    cases.append(
        (
            "C4 a citation to an untracked file fails",
            lambda: _verdict(
                _fixture(
                    cxx=_CXX.replace("int other()", "int untracked()"), staged=False
                ),
                "is not tracked by git",
            ),
        )
    )
    # C3: the row names `wrapped()`, and line 7 is inside `other()` — the failure that a
    # resolving, non-blank citation still hides.
    cases.append(
        (
            "C3 a citation that slid into the neighbouring function fails",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("doc.cpp:5", "doc.cpp:9")),
                "sits in `other`",
            ),
        )
    )
    cases.append(
        (
            "C3 one hop of delegation is allowed",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("doc.cpp:5", "doc.cpp:1")), "clean"
            ),
        )
    )
    # A hyphenated filename could not be named at all until 2026-12-08: the pattern took
    # `[A-Za-z0-9_]+` before the extension, so `ci-build-test.yml:29` was read as
    # `test.yml:29` and failed as "not in the tree". Every workflow file in this repository
    # has a hyphen, so no page could cite the one artifact that says what CI runs.
    cases.append(
        (
            "C1 a hyphenated filename resolves",
            lambda: _verdict(
                _fixture(page=_WORKFLOW_PAGE, workflow=_WORKFLOW), "clean"
            ),
        )
    )
    cases.append(
        (
            "C1 a hyphenated filename still has to be a real file",
            lambda: _verdict(_fixture(page=_WORKFLOW_PAGE), "is not in the tree"),
        )
    )

    # C5: the ``:NNN`` shorthand. `_PAGE` ends its cell with a full citation, so the base page
    # gains a shorthand by rewriting that cell's tail. Nothing read these before 2026-12-10:
    # a translation that moved `doc.cpp:5` left the shorthand beside it pointing at whatever
    # line the new numbering put there.
    cases.append(
        (
            "C5 a shorthand borrows the citation before it",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace(
                        "(``doc.cpp:5``)", "(``doc.cpp:5``, and ``:1`` for the bound)"
                    )
                ),
                "clean",
            ),
        )
    )
    cases.append(
        (
            "C5 a shorthand with no citation before it fails",
            lambda: _verdict(
                _fixture(page=_PAGE.replace("(``doc.cpp:5``)", "(``:5``)")),
                "no full citation comes before it",
            ),
        )
    )
    cases.append(
        (
            "C5 a shorthand past the end of the borrowed file fails",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace("(``doc.cpp:5``)", "(``doc.cpp:5``, then ``:99``)")
                ),
                "that file has fewer lines",
            ),
        )
    )
    cases.append(
        (
            "C5 a shorthand on a line that cannot carry a claim fails",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace("(``doc.cpp:5``)", "(``doc.cpp:5``, then ``:2``)")
                ),
                "points at a blank line",
            ),
        )
    )
    # A paragraph is the run of non-blank lines, so a shorthand in the next one has no file to
    # borrow: borrowing across the blank line would be guessing.
    cases.append(
        (
            "C5 a shorthand does not borrow across a blank line",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace(
                        "(``doc.cpp:5``)", "(``doc.cpp:5``)\n\nA second paragraph (``:1``)."
                    )
                ),
                "no full citation comes before it",
            ),
        )
    )
    # The double backticks are load-bearing: without them a time in prose is a citation.
    cases.append(
        (
            "C5 prose that looks like a line number is not a citation",
            lambda: _verdict(
                _fixture(
                    page=_PAGE.replace(
                        "(``doc.cpp:5``)", "(``doc.cpp:5``), at 10:30 by the clock"
                    )
                ),
                "clean",
            ),
        )
    )

    # C6: the same citation in a comment under include/, which is where one header explains itself
    # by pointing at another. Nothing outside the pages was checked before 2026-12-11, and
    # `conformance.hpp` cited `infer.hpp:929` for weeks after a translation moved that line.
    def _header_comment(body: str) -> str:
        return "// a header, explaining itself\n// " + body + "\nint f() { return 1; }\n"

    cases.append(
        (
            "C6 a citation in a header comment resolves",
            lambda: _verdict(_fixture(header=_header_comment("see ``doc.cpp:5``")), "clean"),
        )
    )
    cases.append(
        (
            "C6 a citation in a header comment to a missing file fails",
            lambda: _verdict(
                _fixture(header=_header_comment("see ``gone.cpp:5``")), "is not in the tree"
            ),
        )
    )
    cases.append(
        (
            "C6 a citation in a header comment past the end fails",
            lambda: _verdict(
                _fixture(header=_header_comment("see ``doc.cpp:99``")), "fewer lines"
            ),
        )
    )
    cases.append(
        (
            "C6 a citation in a header comment that lands on an else branch fails",
            lambda: _verdict(
                _fixture(
                    cxx="int a() {\n    return 1;\n} else {\n    return 2;\n}\n",
                    header=_header_comment("see ``doc.cpp:3``"),
                ),
                "an `else` branch opening",
            ),
        )
    )
    # Only the comment part of a line is read: a `path:line` in code is a string literal, and a
    # gate that read it would fire on this repository's own fixture data.
    cases.append(
        (
            "C6 a citation in a string literal is not a citation",
            lambda: _verdict(
                _fixture(header='const char* s = "gone.cpp:5";\nint f() { return 1; }\n'),
                "clean",
            ),
        )
    )
    cases.append(
        (
            "C7 a citation whose statement moved fails",
            lambda: _verdict_after_insert(_fixture(), "no longer has the text"),
        )
    )
    # The other direction: after a move, `--repin` has to make it green again, or the pin is a
    # rule with no way out.
    def _repin_recovers(root: pathlib.Path) -> tuple[bool, str]:
        _write_pin(root, _findings(root)[5])
        target = root / "src" / "doc.cpp"
        target.write_text("// inserted\n" + target.read_text(encoding="utf-8"), encoding="utf-8")
        before = _findings(root)[0]
        _write_pin(root, _findings(root)[5])
        after = _findings(root)[0]
        return (bool(before) and not after), f"before={before[:1]} after={after[:1]}"

    cases.append(
        ("C7 re-pinning after a move makes the tree green again", lambda: _repin_recovers(_fixture()))
    )
    cases.append(
        (
            "C6 a citation in a comment to an untracked file fails",
            lambda: _verdict(
                _fixture(
                    header=_header_comment(
                        "see ``doc.cpp:5`` and ``stray.hpp:1``"
                    ),
                    stray="int g() {\n    return 0;\n}\n",
                ),
                "not tracked by git",
            ),
        )
    )

    behaved = 0
    for label, run in cases:
        try:
            good, detail = run()
        except (
            Exception
        ) as exc:  # a fixture that cannot run is a fixture that proved nothing
            good, detail = False, f"{type(exc).__name__}: {exc}"
        behaved += 1 if good else 0
        print(
            f"  [{'ok' if good else 'FAIL'}] {label}"
            + ("" if good else f"  -> {detail}")
        )
    print(f"{behaved}/{len(cases)} fixtures behaved")
    return 0 if behaved == len(cases) else 1


def _write_pin(root: pathlib.Path, pins: dict[str, str], count: int | None = None) -> None:
    body = {
        "_comment": [
            "C7's pin: the SHA-1 of each cited line's text, whitespace normalised, keyed by",
            "`name:line`. It exists because C1, C2 and C3 all ask about the line the number",
            "lands on, so a comment inserted above a cited statement satisfies every one of them",
            "while pointing the reader somewhere else. `citation_gate.py --repin` rewrites this",
            "file; its diff is the list of citations that moved, which is the review.",
        ],
        "schema": 1,
        "count": len(pins) if count is None else count,
        "citations": dict(sorted(pins.items())),
    }
    path = _pin_path(root)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(body, indent=1) + "\n", encoding="utf-8")


def repin(root: pathlib.Path) -> int:
    """Rewrite the pin from the tree, and print how many entries moved.

    Deliberately blunt: it does not decide whether a moved citation still makes sense, which is
    the one thing a human has to look at. It only makes that decision unavoidable.
    """
    _, _, _, _, _, pins = _findings(root)
    old = _load_pin(root)
    moved = sorted(k for k in pins if k in old and old[k] != pins[k])
    added = sorted(k for k in pins if k not in old)
    gone = sorted(k for k in old if k not in pins)
    _write_pin(root, pins)
    print(f"[citation] re-pinned {len(pins)} citation(s): {len(added)} new, {len(moved)} moved, {len(gone)} gone")
    for key in moved[:40]:
        print(f"  moved {key}")
    if len(moved) > 40:
        print(f"  ... and {len(moved) - 40} more")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--selftest", action="store_true", help="run the fixture suite")
    ap.add_argument("--repin", action="store_true", help="rewrite the C7 pin from the tree")
    ap.add_argument("--root", default=str(ROOT), help="repository root")
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    if args.repin:
        return repin(pathlib.Path(args.root))
    return check(pathlib.Path(args.root))


if __name__ == "__main__":
    sys.exit(main())
