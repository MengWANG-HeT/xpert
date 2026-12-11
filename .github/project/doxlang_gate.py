#!/usr/bin/env python3
"""xpert docs-language gate — a doc block the language filter cannot see.

`docs/build.py` writes one mirror per language by reading an `[en]` or `[zh]` marker on a doc
comment. A block with no marker matches neither language, so the filter keeps it verbatim and
it lands in the English build unchanged. That is how a Chinese manual page reached a reader of
the English one, and nothing was red about it: the build exited 0 and every gate passed.

Measured on 2026-12-10, before any of this existed: 131 of the manual's English pages carried
CJK, and the manual's own Examples page for the C surface carried 46 characters -- the briefs of
`xpert_rule_shape` and `xpert_version_string`, quoted from `xpert_api.h`, whose doc comments
were Chinese-only. Making the two API headers bilingual took that page to zero and the tree to
125 pages; the 9699 characters left came from the 38 headers `doxlang.json` used to list, and all
237 of their blocks were translated between 2026-12-10 and 2026-12-11, file by file, until the
ledger held nothing.

  L1  nothing under a `clean_roots` path carries CJK unless the line says `[zh]`. This is the
      rule the C surface meets: its briefs are what an example page renders, so a reader
      pointed at the API cannot be handed a language they did not ask for. Plain `//` and
      `/* */` comments count as well as doc blocks, because the filter cannot split those at
      all -- a marker inside them would be printed literally
  L2  everywhere else, the number of untagged-CJK doc blocks per file equals what
      `doxlang.json` records. More is red (a new leak), and fewer is red too: the file became
      readable and the ledger still says otherwise, which is a stale declaration and reads as
      coverage (bounds.json's B1 idiom)
  L3  a file with an untagged block that is neither under `clean_roots` nor carried is red, so
      a new header cannot join the debt without being named
  L4  a line of CJK inside a plain `//` or `/* */` comment is red. This was a printed count
      until 2026-12-11, when the last one was translated and the number reached zero: a comment
      cannot carry a marker, so its language is the language of both builds, and a count nobody
      refuses is how 57 of them had been sitting in five files that every other rule called
      finished. A string literal is not counted, so a domain's answer vocabulary -- "未推荐",
      "可推荐" -- stays data rather than prose that a translator would break parity on
  L5  a register id (`G12`, `D-09`, `Q-09`, `I14`, `§5.6`) inside a doc block is red. Those
      blocks are the manual: Doxygen prints them on the public class and file pages, while the
      registers they name live in `workspace/`, which this project does not publish -- so the
      reader is handed a number that resolves for nobody. On 2026-12-11 three ids were lost
      from comments while translating and nothing noticed; the first fix put them back in both
      languages, which was the wrong invariant, because `Q-09` put back into a `@brief`
      reached `classxpert_1_1platform_1_1ResponsePacing.html` and every other rule stayed
      green. The rule is zero, and a `//` comment on the same line keeps the trace for whoever
      reads `*_source.html`

What is printed whether the run is green or red: the carried total, the number of CJK lines
inside plain comments outside `clean_roots`, and the number of register ids inside doc blocks.
All three are zero today. They are printed even at zero because "0 carried, 0 in comments, 0 in
the manual" is the fact that this work is done, and a silent run would make it look like a rule
that never fired.

`--selftest` builds one tree per rule that must go red.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "doxlang.json"
CJK = re.compile(r"[\u3000-\u303f\u4e00-\u9fff\uff01-\uff60]")
# L5's ids: the design and gap registers this repository cites by name.
LABEL = re.compile(r"\b(?:G\d{1,2}|D-\d{2}|I-\d|E\d|H\d|Q-\d{2}|S-\d|§[\d.]+)")
MARKER = re.compile(r"\[(?:en|zh)\]")


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{PROJECT / CONFIG} does not parse: {exc}"


def _sources(root: pathlib.Path, scan: dict) -> list[pathlib.Path]:
    suffixes = {"." + str(s).lstrip(".") for s in scan.get("suffixes") or []}
    found = []
    for rel in scan.get("roots") or []:
        base = root / str(rel)
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if path.is_file() and path.suffix in suffixes:
                found.append(path)
    return found


def _doc_blocks(text: str) -> list[list[str]]:
    """Every `/** ... */` and `/*! ... */` block, as lists of lines."""
    blocks, current = [], None
    for line in text.splitlines():
        stripped = line.lstrip()
        if current is None and (
            stripped.startswith("/**") or stripped.startswith("/*!")
        ):
            current = [line]
            if "*/" in stripped[2:]:
                blocks.append(current)
                current = None
            continue
        if current is not None:
            current.append(line)
            if "*/" in line:
                blocks.append(current)
                current = None
    return blocks


def _untagged(blocks: list[list[str]]) -> int:
    return sum(
        1
        for block in blocks
        if CJK.search("\n".join(block)) and not MARKER.search("\n".join(block))
    )


def _plain_cjk(text: str) -> int:
    """CJK on a line inside a `//` or `/* */` comment, which the filter cannot split at all.

    A string literal is not counted. `"未推荐"` is the washing machine's answer vocabulary:
    it reaches the English manual as data, translating it would break the parity reference,
    and counting it here would invite exactly that. `docs/sphinx/examples/` was added to the
    scan on 2026-12-10 and made the difference visible -- the count had been reporting it as
    a comment.
    """
    total = 0
    in_block = False
    for line in text.splitlines():
        opens = line.find("/*")
        closes = line.find("*/")
        starts_in_block = in_block
        if opens != -1 and (closes == -1 or closes < opens):
            in_block = True
        if starts_in_block and closes != -1:
            in_block = False
        if not CJK.search(line) or MARKER.search(line):
            continue
        stripped = line.lstrip()
        if stripped.startswith(("/**", "/*!", "*")):
            continue  # a doc block; L1/L2 own it
        if starts_in_block or "//" in line or opens != -1:
            total += 1
    return total


def _doc_ids(text: str) -> list[tuple[int, list[str]]]:
    """Register ids on a line inside a doc block, which Doxygen prints on a public page."""
    out = []
    inside = False
    for number, line in enumerate(text.splitlines(), 1):
        stripped = line.lstrip()
        if not inside and stripped.startswith(("/**", "/*!")):
            inside = "*/" not in stripped[2:]
            found = LABEL.findall(line)
            if found:
                out.append((number, found))
            continue
        if inside:
            found = LABEL.findall(line)
            if found:
                out.append((number, found))
            if "*/" in line:
                inside = False
    return out


def check(root: pathlib.Path) -> tuple[list[str], list[str]]:
    doc, err = _load(root)
    if err:
        return [err], []
    failures: list[str] = []
    facts: list[str] = []
    clean_roots = [str(p) for p in doc.get("clean_roots") or []]
    carried = {str(k): int(v) for k, v in (doc.get("carried") or {}).items()}
    sources = _sources(root, doc.get("scan") or {})
    if not sources:
        return [
            "the scan found no source file: roots/suffixes in doxlang.json match nothing"
        ], facts

    plain_outside = 0
    rendered = 0
    seen: set[str] = set()
    for path in sources:
        rel = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="ignore")
        in_clean = any(rel.startswith(prefix) for prefix in clean_roots)

        # L5 runs for every file, clean root or not, and before the split: a block Doxygen prints
        # is printed whatever directory the header lives in.
        for number, found in _doc_ids(text):
            rendered += 1
            failures.append(
                f"L5 {rel}:{number} puts {found} inside a doc block, which Doxygen prints on a public "
                f"page; the register it names is in workspace/, which this project does not publish, so "
                f"the reader is given a number that resolves for nobody -- write the referent, or keep "
                f"the id in a `//` comment, where it reaches the source page and no reader of the manual"
            )

        # L1 is line-based and stricter than L2: inside a clean root, a language marker is the
        # only way CJK may appear at all.
        if in_clean:
            for number, line in enumerate(text.splitlines(), 1):
                if CJK.search(line) and not MARKER.search(line):
                    failures.append(
                        f"L1 {rel}:{number} carries CJK with no [zh] marker; the English manual renders "
                        f"this file's prose, and a plain comment cannot be split at all"
                    )
            continue

        blocks = _untagged(_doc_blocks(text))
        plain = _plain_cjk(text)
        plain_outside += plain
        # L4 gates what used to be only counted. A `//` or `/* */` comment cannot carry a marker at
        # all, so its language is the language of both builds; the count reached zero on 2026-12-11
        # and the number is only worth printing if something refuses to let it grow again.
        if plain:
            failures.append(
                f"L4 {rel} carries {plain} line(s) of CJK in a plain comment; a comment cannot be split "
                f"by language, so it reaches the English manual whatever it says -- write it in English"
            )

        # L3 runs before L2 so a new file is named as new rather than as a mismatch against 0.
        if blocks and rel not in carried:
            failures.append(
                f"L3 {rel} has {blocks} untagged doc block(s) and is not carried in {PROJECT / CONFIG}; "
                f"give them [en]/[zh] markers, or declare the file with a count"
            )
            continue
        if rel in carried:
            seen.add(rel)
            if blocks != carried[rel]:
                direction = "grew" if blocks > carried[rel] else "shrank"
                failures.append(
                    f"L2 {rel} has {blocks} untagged doc block(s), {PROJECT / CONFIG} records {carried[rel]} "
                    f"and the count {direction}; a declaration that no longer matches is either a new leak "
                    f"or a stale entry -- edit one of the two"
                )

    for rel, recorded in carried.items():
        if rel not in seen:
            if not (root / rel).is_file():
                failures.append(
                    f"L2 {rel} is carried in {PROJECT / CONFIG} but the file is gone"
                )
            elif any(rel.startswith(prefix) for prefix in clean_roots):
                failures.append(
                    f"L2 {rel} is carried and also under a clean root; the ledger contradicts L1"
                )
            else:
                failures.append(
                    f"L2 {rel} is carried with {recorded} untagged block(s) but none was found; delete the "
                    f"entry, because a green run against a ledger that still lists the file reads as debt "
                    f"that is really paid"
                )

    total = sum(carried.values())
    facts.append(
        f"L2 {total} untagged doc block(s) carried in {len(carried)} file(s); "
        f"clean roots: {', '.join(clean_roots) or '(none)'}"
    )
    facts.append(
        f"{rendered} register id(s) sit inside a doc block -- gated at zero by L5 "
        f"(a doc block is the manual, and the registers are not published)"
    )
    facts.append(
        f"outside the clean roots, {plain_outside} CJK line(s) sit in `//` and `/* */` comments "
        f"-- gated at zero by L4 "
        f"(they reach a reader only through Doxygen's source pages)"
    )
    return failures, facts


# ---------------------------------------------------------------------------
# --selftest
# ---------------------------------------------------------------------------

GOOD_DOC = """/**
 * @brief [en] What it does.
 * @brief [zh] 它做什么。
 */
int f();
"""

BAD_DOC = """/** 中文说明。 */
int f();
"""

CONFIG_TEMPLATE = {
    "schema": 1,
    "clean_roots": ["include/xpert/api/"],
    "scan": {"roots": ["include"], "suffixes": ["h"]},
    "why": "fixture",
    "exit": "fixture",
    "carried": {},
}


def _tree(
    root: pathlib.Path, files: dict[str, str], carried: dict[str, int] | None = None
) -> None:
    for rel, text in files.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    doc = json.loads(json.dumps(CONFIG_TEMPLATE))
    doc["carried"] = carried or {}
    (root / PROJECT).mkdir(parents=True, exist_ok=True)
    (root / PROJECT / CONFIG).write_text(json.dumps(doc, indent=2), encoding="utf-8")


def _expect(name: str, marker: str | None, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="doxlang-"))
    try:
        builder(tmp)
        failures, _ = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if marker is None else repr(marker)}")
        for failure in failures:
            print(f"        got: {failure}")
    return hit


def selftest() -> int:
    def bilingual_api(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/api/a.h": GOOD_DOC})

    def untagged_api(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/api/a.h": BAD_DOC})

    def plain_comment_in_api(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/api/a.h": "// 中文行内注释\nint f();\n"})

    def plain_comment_outside_api(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/pack/p.h": "// 中文行内注释\nint f();\n"})

    def string_literal(root: pathlib.Path) -> None:
        # A domain's answer vocabulary is data. Counting it as prose is how a translator ends up
        # breaking the parity reference, so L4 has to look past the quotes.
        _tree(root, {"include/xpert/pack/p.h": 'inline constexpr Name k = "未推荐";\n'})

    def id_in_doc_block(root: pathlib.Path) -> None:
        # The 2026-12-11 leak itself: `Q-09` in a `@brief` reached the rendered class page.
        _tree(
            root,
            {
                "include/xpert/pack/p.h": (
                    "/**\n * @brief [en] The frozen defaults (Q-09).\n"
                    " * @brief [zh] 冻结的默认值。\n */\nint f();\n"
                )
            },
        )

    def id_in_line_comment(root: pathlib.Path) -> None:
        _tree(
            root,
            {
                "include/xpert/pack/p.h": (
                    "/**\n * @brief [en] The frozen defaults.\n"
                    " * @brief [zh] 冻结的默认值。\n */\n"
                    "int f(); // frozen by Q-09\n"
                )
            },
        )

    def carried_match(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/pack/p.h": BAD_DOC}, {"include/xpert/pack/p.h": 1})

    def carried_grew(root: pathlib.Path) -> None:
        _tree(
            root,
            {"include/xpert/pack/p.h": BAD_DOC + BAD_DOC},
            {"include/xpert/pack/p.h": 1},
        )

    def carried_shrank(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/pack/p.h": GOOD_DOC}, {"include/xpert/pack/p.h": 1})

    def undeclared_file(root: pathlib.Path) -> None:
        _tree(root, {"include/xpert/pack/p.h": BAD_DOC})

    def declared_file_removed(root: pathlib.Path) -> None:
        _tree(
            root,
            {"include/xpert/pack/other.h": GOOD_DOC},
            {"include/xpert/pack/p.h": 3},
        )

    cases = [
        ("a bilingual file under a clean root passes", None, bilingual_api),
        ("untagged CJK under a clean root fails", "L1", untagged_api),
        (
            "a plain comment with CJK under a clean root fails",
            "L1",
            plain_comment_in_api,
        ),
        ("a carried file at its recorded count passes", None, carried_match),
        ("a carried file that grew a block fails", "L2", carried_grew),
        ("a carried file that became clean fails", "L2", carried_shrank),
        ("an undeclared file with untagged blocks fails", "L3", undeclared_file),
        ("a plain comment outside the clean roots fails", "L4", plain_comment_outside_api),
        ("a Chinese string literal is data, not prose", None, string_literal),
        ("a register id in a doc block fails", "L5", id_in_doc_block),
        ("the same id in a line comment passes", None, id_in_line_comment),
        ("a carried file that no longer exists fails", "L2", declared_file_removed),
    ]
    passed = sum(1 for name, marker, builder in cases if _expect(name, marker, builder))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, facts = check(root)
    for fact in facts:
        print(f"[doxlang] {fact}")
    if failures:
        print(f"[doxlang] FAIL {len(failures)} problem(s)")
        for failure in failures:
            print(f"  - {failure}")
        return 1
    print("[doxlang] ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
