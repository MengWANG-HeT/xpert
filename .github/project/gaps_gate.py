#!/usr/bin/env python3
"""xpert gaps gate — every cited number has a ledger row, or the skip is counted.

Code and docs cite plan gates as `G-<n>` (they mean G0..G21). The ledger that says
what each one actually proves lives in `workspace/qa/gaps.md`, which is gitignored, so a
clean checkout has no copy of it. Two rules follow:

  G1  every `G-<n>` cited on the tracked surface must have a row in the ledger
  G2  the ledger's rows must be well formed (a status, and an explicit "not proved")
  G3  a row that defers part of its claim to another row names a row that exists (G3a), and
      does not defer to one that has since been closed (G3b) -- an excuse that outlives its
      target is worse than no excuse, because it is read as still-open work

And the rule that keeps this from rotting into a green tick: when the ledger is absent,
print the reason and **the number of citations that went unchecked**, then return 0.
A silent pass on a clean clone would be a false green (contract 6.6, INV-6).
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

LEDGER = pathlib.Path("workspace") / "qa" / "gaps.md"
PROJECT = pathlib.Path(".github") / "project"
CONFIG = "gaps.json"
CITATION = re.compile(r"\bG([0-9]{1,2})\b")
# A row may defer part of its claim to another row ("见 I20"). Those deferrals were never
# validated: the only citation check looked at code scopes and only knew `G<n>`, so a renamed
# or mistyped target read as an excuse nobody could follow up on.
DEFERRAL = re.compile(r"见\s*((?:G|I)[0-9]{1,2})\b")
ROW = re.compile(r"^\|\s*(G[0-9]{1,2}|I[0-9]{1,2})\s*\|")

STATUSES = ("已完成", "部分完成", "未完成", "待修", "已登记债务")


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


def citations(root: pathlib.Path, scopes) -> tuple[list[tuple[str, int, str]], str | None]:
    pattern = "|".join(rf"\bG[0-9]{{1,2}}\b" for _ in [0])
    done = subprocess.run(
        ["git", "grep", "-n", "-I", "-E", pattern, "--", *scopes],
        cwd=root,
        capture_output=True,
        text=True,
        check=False,
    )
    if done.returncode not in (0, 1):
        # Counting 0 here would be a silent pass on a tree git cannot read.
        return [], f"git grep failed ({done.stderr.strip() or done.returncode}), so citations cannot be counted"
    found = []
    for line in done.stdout.splitlines():
        rel, _, rest = line.partition(":")
        lineno, _, content = rest.partition(":")
        if not lineno.isdigit():
            continue
        found.append((rel, int(lineno), content))
    return found, None


def rows(root: pathlib.Path) -> dict[str, dict]:
    try:
        text = (root / LEDGER).read_text(encoding="utf-8")
    except OSError:
        return {}
    out = {}
    for line in text.splitlines():
        match = ROW.match(line)
        if not match:
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        out[match.group(1)] = {
            "cells": cells,
            "status": cells[-1] if cells else "",
        }
    return out


def check(root: pathlib.Path) -> tuple[list[str], str | None]:
    """Return (failures, skip_reason). A skip is not a pass: the caller prints it."""
    doc, err = _load(root)
    if err:
        return [err], None

    scopes = doc.get("scopes") or ["include", "src"]
    cites, cite_err = citations(root, scopes)
    ledger = rows(root)
    if not ledger:
        if cite_err:
            return [], f"{LEDGER.as_posix()} is absent and {cite_err}"
        return [], (
            f"{LEDGER.as_posix()} is absent (workspace/ is gitignored); "
            f"{len(cites)} citation(s) in {len(scopes)} scope(s) were NOT checked"
        )

    failures: list[str] = []
    allowed = set(doc.get("statuses") or STATUSES)

    # G2: a row is a claim about what we proved and what we did not.
    for rid, row in sorted(ledger.items()):
        cells = row["cells"]
        if len(cells) != 6:
            # `!=`, not `<`. A row with a seventh cell is a row whose table renders wrong, and it
            # gets that way the honest way: someone quotes command output containing a pipe, or
            # writes four content sections where three belong. `< 6` let four such rows sit in
            # this ledger -- I24, I40 and I42 each shipped with 7 to 14 cells and read as a wall
            # of text in every renderer (I44).
            failures.append(
                f"G2 {rid}: row has {len(cells)} cells, need exactly 6 "
                f"(id/statement/proved/not-proved/evidence/status); a literal `|` inside a cell "
                f"must be written as `│` so the table keeps its shape"
            )
            continue
        if not cells[3].strip():
            failures.append(f"G2 {rid}: has no 'not proved' cell")
        if cells[-1] not in allowed:
            failures.append(f"G2 {rid}: status {cells[-1]!r} is not one of {sorted(allowed)}")

    # G3: the ledger's own cross-references. "见 I20" is a deferral, and nothing read it.
    for rid, row in sorted(ledger.items()):
        cells = row["cells"]
        if len(cells) < 4:
            continue
        not_proved = cells[3]
        for ref in DEFERRAL.findall(not_proved):
            target = ledger.get(ref)
            if target is None:
                failures.append(
                    f"G3a {rid}: defers to {ref}, which is not a row in {LEDGER.as_posix()}; "
                    "a renamed or mistyped target is an excuse nobody can follow"
                )
            elif target["status"] == "已完成":
                failures.append(
                    f"G3b {rid}: still defers to {ref} for something unproved, but {ref} is 已完成; "
                    "the excuse outlived the work it was waiting for"
                )

    # G1: a citation resolves, or it is a dangling label.
    if cite_err:
        failures.append(f"G1 {cite_err}")
    for rel, lineno, content in cites:
        for num in CITATION.findall(content):
            cid = f"G{num}"
            if cid not in ledger:
                failures.append(f"G1 {rel}:{lineno}: cites {cid}, which the ledger does not define")

    return failures, None


# --- selftest -------------------------------------------------------------

LEDGER_OK = """| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |
|---|---|---|---|---|---|
| G1 | build | done | not windows | ci | 已完成 |
| G7 | quality | ho | no local tool | ci | 部分完成 |
"""

# The shape I24, I40 and I42 really shipped in: a quoted command line carried a literal `|`
# and split its cell in three. The table read as a wall of text, and `< 6` let it through.
LEDGER_WIDE = """| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |
|---|---|---|---|---|---|
| G1 | build | done: `RESULT|case|ns` observed | not windows | ci | 已完成 |
| G7 | quality | ho | no local tool | ci | 部分完成 |
"""


def _fixture(root: pathlib.Path, *, ledger=LEDGER_OK, files=None, scopes=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(
        json.dumps({"schema": 1, "scopes": scopes if scopes is not None else ["include"]}, ensure_ascii=False),
        encoding="utf-8",
    )
    if ledger is not None:
        path = root / LEDGER
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(ledger, encoding="utf-8")
    for rel, text in (files if files is not None else {"include/a.hpp": "// fine\n"}).items():
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=root, check=False)
    subprocess.run(["git", "add", "-A"], cwd=root, check=False)
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="gaps-"))
    try:
        builder(tmp)
        failures, skip = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if marker == "SKIP":
        hit = skip is not None and "NOT checked" in skip
        detail = skip
    else:
        hit = any(marker in f for f in failures) if marker else not failures and skip is None
        detail = None
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        if detail:
            print(f"        got skip: {detail}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def selftest() -> int:
    print("gaps_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "G2 a literal pipe in a cell is a wrong cell count",
            "need exactly 6",
            lambda t: _fixture(t, ledger=LEDGER_WIDE),
        ),
        (
            "G2 a row with a seventh cell fails even when the first six are fine",
            "need exactly 6",
            lambda t: _fixture(t, ledger=LEDGER_OK.replace(
                "| G1 | build | done | not windows | ci | 已完成 |",
                "| G1 | build | done | not windows | ci | 已完成 | extra |")),
        ),
        (
            "G1 a dangling citation fails",
            "which the ledger does not define",
            lambda t: _fixture(t, files={"include/a.hpp": "// see G19\n"}),
        ),
        (
            "G1 a defined citation passes",
            "",
            lambda t: _fixture(t, files={"include/a.hpp": "// see G7\n"}),
        ),
        (
            "G2 a row without a not-proved cell fails",
            "no 'not proved' cell",
            lambda t: _fixture(
                t,
                ledger="| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |\n"
                "|---|---|---|---|---|---|\n"
                "| G1 | x | y |  | z | 已完成 |\n",
            ),
        ),
        (
            "G2 an unknown status fails",
            "is not one of",
            lambda t: _fixture(
                t,
                ledger="| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |\n"
                "|---|---|---|---|---|---|\n"
                "| G1 | x | y | no | z | 大概完成 |\n",
            ),
        ),
        (
            "G3a a deferral to a row that does not exist fails",
            "is not a row in",
            lambda t: _fixture(
                t,
                ledger="| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |\n"
                "|---|---|---|---|---|---|\n"
                "| G1 | x | y | 另一半**见 I99** | z | 部分完成 |\n",
            ),
        ),
        (
            "G3b a deferral to a closed row fails",
            "the excuse outlived the work",
            lambda t: _fixture(
                t,
                ledger="| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |\n"
                "|---|---|---|---|---|---|\n"
                "| G1 | x | y | 另一半**见 I2** | z | 部分完成 |\n"
                "| I2 | a | b | c | d | 已完成 |\n",
            ),
        ),
        (
            "G3 a deferral to an open row passes",
            "",
            lambda t: _fixture(
                t,
                ledger="| id | 断言 | 证明了什么 | **没证什么** | 证据 | 状态 |\n"
                "|---|---|---|---|---|---|\n"
                "| G1 | x | y | 另一半**见 I2** | z | 部分完成 |\n"
                "| I2 | a | b | c | d | 部分完成 |\n",
            ),
        ),
        (
            "absent ledger skips with a count",
            "SKIP",
            lambda t: _fixture(t, ledger=None, files={"include/a.hpp": "// G1 G2 G3\n"}),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, skip = check(root)
    if failures:
        print(f"[gaps] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    if skip:
        print(f"[gaps] SKIP {skip}")
        return 0

    ledger = rows(root)
    statuses = {}
    blocked = {}
    for row in ledger.values():
        statuses[row["status"]] = statuses.get(row["status"], 0) + 1
        # A row that says what blocks it can be planned around; one that just says "not done"
        # cannot. This is a tally, not a rule -- there is no defensible threshold for "too many".
        #
        # The marker has to be bolded at the start of the cell. Matching it anywhere would have
        # counted G10, whose prose happens to contain "未做过全仓 TODO 扫描" -- and a tally that
        # counts accidents is worse than no tally, because it reads as a classification.
        if row["status"] != "已完成" and len(row["cells"]) > 3:
            for tag in ("环境阻塞", "需授权", "未做"):
                if row["cells"][3].startswith(f"**{tag}**"):
                    blocked[tag] = blocked.get(tag, 0) + 1
                    break
    summary = ", ".join(f"{k}={v}" for k, v in sorted(statuses.items()))
    print(f"[gaps] ok {len(ledger)} row(s): {summary}")
    if blocked:
        detail = ", ".join(f"{k}={v}" for k, v in sorted(blocked.items()))
        print(f"[gaps] open row(s) that name their blocker: {detail}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
