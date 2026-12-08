#!/usr/bin/env python3
"""xpert bounds gate — a fixed capacity is a contract, not a comment.

Q4 of the contract: every fixed-capacity container needs an upper-bound rejection path and
a `Bounds` test that proves the rejection. Six containers are declared in `include/xpert`.
Five of them had neither, and two were memory corruption, measured before a rule was
written:

  * `Observation::set` called `fields_.push_back` with no size check. An ASan build fed 72
    fields reported `WRITE of size 64` past the stack object.
  * `WashingRulePack::evaluate` looped `i < req.item_count` over `items[32]`, and `parse`
    cast the observation's int to `uint8_t` unchecked. `item_count = 40` reported
    `READ of size 1` past the array -- while the rejection channel it already returned,
    `Expected<WashRequest>`, had never once been given `fail(...)`.

The sixth, `output-fields`, used to be capped but not rejected: the excess was dropped and
`Decision` had no channel to say so, so it stayed `defective` on purpose -- the gate is not
allowed to upgrade a truncation because the other five became rejections. That is no longer
its state: `rule.hpp` now refuses a count it cannot fit (`if (n > buffer_.size())`) and the
washing-machine pack refuses before writing a field it has no room for, so the entry is
`guarded` with a two-sided guard and a test. The paragraph stays because the reason for the
rule is still the reason: a declared gap is allowed, a silently upgraded one is not, and this
file recorded the difference before the code caught up.

A gate that merely reported the defects would have been a wall of red nobody can ship, and a
gate that accepted them silently would be the false green this directory exists to prevent.
So the state is declared, and the declaration is what the gate holds:

  B1  every declaration is still true -- the file exists and still declares that capacity,
      as a named constant with that value or as a literal array extent. Loosening `32` to
      `64` is red until the declaration is edited, so the number cannot drift quietly
  B2  a container claimed `guarded` still has its guard, and the guard still contains the
      fragments that make it executable. Prose about the bound is not a guard
  B3  no third state: `guarded` requires both a guard and a test; `defective` requires a
      reason and a trigger and must not carry either claim
  B4  no seventh container appears in the scanned roots undeclared. This is the rule that
      keeps the inventory honest going forward: a new `T name[N]` is red in the commit that
      adds it, before it has a chance to overflow in production
  B5  a `guarded` container's test still names its capacity symbol, so the boundary
      assertion cannot be deleted while the declaration still claims coverage
  B7  a guard that declares `expects_error` must have that code in its test. Capping and
      refusing look identical to a length assertion -- "the span is 64" holds either way --
      so a guard claiming a refusal has to name the code the refusal returns

Every run prints the defective ids. A declared gap is a fact; a silent one is a lie.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "bounds.json"

STATES = ("guarded", "defective")

# Declaration shapes B4 recognises: a fixed-capacity vector/array template argument, or a
# plain C array member. Both take the capacity from a symbol or a literal.
TEMPLATE = re.compile(r"(?:etl::vector|std::array)\s*<\s*(?P<elem>[^,;>]+?)\s*,\s*(?P<cap>[A-Za-z_]\w*|\d+)\s*>")
ARRAY = re.compile(r"\b(?P<type>[A-Za-z_]\w*)\s+(?P<name>[A-Za-z_]\w*)\s*\[\s*(?P<cap>[A-Za-z_]\w*|\d+)\s*\](?=\s*[{;,)=])")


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


def _read(root: pathlib.Path, rel: str) -> tuple[str | None, str | None]:
    try:
        return (root / rel).read_text(encoding="utf-8"), None
    except OSError as exc:
        return None, f"{rel} cannot be read: {exc}"


_STRING = re.compile(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'')


def _blank_strings(line: str) -> str:
    """Replace string-literal contents with spaces, preserving offsets and length.

    A declaration cannot live inside a string, but a diagnostic message can quote one:
    `"... returns support[0], which is not conservative"` matched ARRAY as `returns support[0]`.
    The character positions are preserved so reported line numbers stay exact.
    """

    def blank(match: "re.Match[str]") -> str:
        body = match.group(0)
        keep = body[0] + body[-1] if len(body) >= 2 else body
        return keep[0] + " " * (len(body) - 2) + keep[-1] if len(body) >= 2 else body

    return _STRING.sub(blank, line)


def _code_lines(text: str) -> list[str]:
    """Lines that are not comments, with string contents blanked.

    A mention of a bound in a comment or in a message is not a declaration; only the code
    that would actually size storage counts.
    """
    out = []
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith(("//", "*", "/*")):
            continue
        out.append(_blank_strings(line))
    return out


def _norm(text: str) -> str:
    """Whitespace-insensitive form, so reformatting a declaration is not a finding."""
    return re.sub(r"\s+", " ", text).strip()


def _guard_parts(guard) -> list[dict]:
    """A guard may be one file or a list of files; normalise to a list."""
    if not guard:
        return []
    if isinstance(guard, dict):
        return [guard]
    return [part for part in guard if isinstance(part, dict)]


def _test_body(text: str, name: str) -> str | None:
    """The body of `TEST(Suite, name)`, brace-matched; None if the test is not there.

    A whole-file search is not enough: another test in the same file can mention the code
    for a different reason, and the guard would read as proven while its own test never
    checks it.
    """
    marker = re.search(rf"\bTEST\s*\(\s*\w+\s*,\s*{re.escape(name)}\s*\)", text)
    if not marker:
        return None
    start = text.find("{", marker.end())
    if start < 0:
        return None
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start : index + 1]
    return None


def _declared(root: pathlib.Path, rel: str, cap: dict, entry_container: str = "") -> str | None:
    """Why the declaration is no longer what the inventory says, or None."""
    text, err = _read(root, rel)
    if err:
        return err
    symbol, value, form = cap.get("symbol"), cap.get("value"), cap.get("form")
    code = "\n".join(_code_lines(text))
    if form == "constant":
        if not symbol:
            return f"declares {rel} as 'constant' with no symbol"
        pattern = rf"\b{re.escape(str(symbol))}\s*=\s*{re.escape(str(value))}\b"
        if not re.search(pattern, code):
            return f"{rel} no longer declares `{symbol} = {value}`"
        if not re.search(rf"etl::vector\s*<[^,;>]+,\s*{re.escape(str(symbol))}\s*>", code) and not re.search(
            rf"std::array\s*<[^,;>]+,\s*{re.escape(str(symbol))}\s*>", code
        ):
            return f"{rel} declares {symbol} but nothing sizes a container with it"
        return None
    if form == "literal":
        want = _norm(entry_container)
        if not want:
            return "declares a literal capacity with no container text, so nothing can be matched"
        for match in ARRAY.finditer(code):
            if _norm(match.group(0)) == want:
                return None
        return f"{rel} no longer declares {entry_container!r}"
    if form == "derived":
        # The C++ side of a C ABI bound. One container, one bound: the symbol must be
        # defined from the macro, the macro must still hold the declared value, and the
        # container must be sized with the symbol -- not with a copy of the number.
        via = str(cap.get("via") or "")
        if not symbol or not via:
            return "declares a derived capacity with no symbol or no via"
        # The alias may be defined in a shared header while the container lives elsewhere.
        symbol_file = str(cap.get("symbol_file") or rel)
        symbol_text, symbol_err = _read(root, symbol_file)
        if symbol_err:
            return symbol_err
        if not re.search(
            rf"\b{re.escape(str(symbol))}\s*=\s*{re.escape(via)}\s*;",
            "\n".join(_code_lines(symbol_text)),
        ):
            return f"{symbol_file} no longer defines {symbol} as {via}"
        macro, macro_err = _read(root, str(cap.get("via_file") or ""))
        if macro_err:
            return macro_err
        if not re.search(
            rf"#\s*define\s+{re.escape(via)}\s+{re.escape(str(value))}\b", macro
        ):
            return f"{cap.get('via_file')} no longer defines {via} as {value}"
        if not re.search(
            rf"(?:etl::vector|std::array)\s*<[^,;>]+,\s*{re.escape(str(symbol))}\s*>", code
        ) and not re.search(rf"\[\s*{re.escape(str(symbol))}\s*\]", code):
            return f"{rel} declares {symbol} but nothing is sized with it"
        return None
    return f"capacity form {form!r} is neither 'constant', 'literal' nor 'derived'"


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    failures: list[str] = []
    containers = doc.get("containers") or []
    if not containers:
        failures.append("containers is empty: an inventory that lists nothing proves nothing")

    seen = set()
    for entry in containers:
        cid = str(entry.get("id") or "")
        if not cid:
            failures.append("an entry has no id")
            continue
        if cid in seen:
            failures.append(f"{cid}: declared twice")
        seen.add(cid)

        # B1: the declaration the inventory describes is still in the tree.
        problem = _declared(
            root,
            str(entry.get("declares") or ""),
            entry.get("capacity") or {},
            str(entry.get("container") or ""),
        )
        if problem:
            failures.append(f"B1 {cid}: {problem}")

        state = str(entry.get("state") or "")
        guard = entry.get("guard")
        test = entry.get("test")

        # B3: two states, and each one carries exactly what it claims.
        if state not in STATES:
            failures.append(f"B3 {cid}: state {state!r} is not one of {list(STATES)}")
            continue
        if state == "guarded":
            if not guard:
                failures.append(f"B3 {cid}: claims 'guarded' with no guard declared")
            if not test:
                failures.append(f"B3 {cid}: claims 'guarded' with no test declared")
        else:
            for field in ("why", "trigger"):
                if not str(entry.get(field) or "").strip():
                    failures.append(f"B3 {cid}: 'defective' with no {field}; a gap must say why and when it closes")
            if _guard_parts(guard) or test:
                failures.append(
                    f"B3 {cid}: marked 'defective' but declares a {'guard' if _guard_parts(guard) else 'test'}; "
                    "flip the state when the guard lands"
                )

        # B2: a guard is executable code that is still there, not a sentence about a bound.
        # A rejection can span two files -- the engine refuses the count it is told, and the
        # pack refuses before writing -- so a guard may name more than one. Checking only the
        # first would let the pack revert to writing before it looks, which is the very order
        # that turns a check into an after-the-fact note.
        for part in _guard_parts(guard):
            rel = str(part.get("file") or "")
            text, err = _read(root, rel)
            if err:
                failures.append(f"B2 {cid}: {err}")
                continue
            code = "\n".join(_code_lines(text))
            for fragment in part.get("must_contain") or []:
                if fragment not in code:
                    failures.append(f"B2 {cid}: {rel} no longer contains {fragment!r}")

        # B5: the test still pins the bound this declaration names.
        if test:
            rel = str(test.get("file") or "")
            text, err = _read(root, rel)
            if err:
                failures.append(f"B5 {cid}: {err}")
            else:
                for fragment in test.get("must_contain") or [f"kMax{cid}"]:
                    if fragment not in text:
                        failures.append(f"B5 {cid}: {rel} no longer names {fragment!r}")

                # B7: a guard claims the container *refuses*, not that it *caps*. The
                # difference is invisible to a length assertion -- "the span is 64" is true
                # both when the excess was dropped and when it was refused -- so a guard that
                # says it tests a refusal must name the code *inside the test that proves it*.
                # Searching the whole file would let a neighbouring test satisfy it.
                code = str(test.get("expects_error") or "")
                test_name = str(test.get("asserts_in") or "")
                if code:
                    if not test_name:
                        failures.append(
                            f"B7 {cid}: expects_error is declared but asserts_in names no test, "
                            "so the code could come from anywhere in the file"
                        )
                    else:
                        body = _test_body(text, test_name)
                        if body is None:
                            failures.append(f"B7 {cid}: {rel} has no test named {test_name!r}")
                        elif code not in body:
                            failures.append(
                                f"B7 {cid}: {test_name} never names {code!r}; a length assertion "
                                "proves capping, not refusing, so this guard's claim is unproven"
                            )

    # B6: one container, one bound. A capacity reached through a symbol must not also
    # exist as a bare extent for the same element type -- that is the two-bounds shape
    # which let a guard protect a macro while the copy filled a literal array (I19).
    for entry in containers:
        cap = entry.get("capacity") or {}
        if cap.get("form") != "derived":
            continue
        cid = str(entry.get("id"))
        element = re.sub(r"\s+", " ", str(entry.get("container") or "")).split(" ")[0]
        value = str(cap.get("value"))
        if not element or not element.isidentifier():
            failures.append(f"B6 {cid}: container text gives no element type to look for")
            continue
        for scope in doc.get("scan") or ["include/xpert"]:
            base = root / scope
            if not base.is_dir():
                continue
            for path in sorted(base.rglob("*")):
                if not path.is_file() or path.suffix not in (".hpp", ".h", ".c", ".cpp"):
                    continue
                code = "\n".join(_code_lines(path.read_text(encoding="utf-8", errors="ignore")))
                for match in ARRAY.finditer(code):
                    if match.group("type") != element or match.group("cap") != value:
                        continue
                    line = code[: match.start()].count("\n") + 1
                    failures.append(
                        f"B6 {cid}: {path.relative_to(root).as_posix()}:{line} declares "
                        f"{match.group(0).strip()!r} for the same element type and value; size it with "
                        f"{cap.get('symbol')} so the C and C++ bounds cannot drift apart"
                    )

    # B4: the inventory cannot grow by accident. Every fixed-capacity declaration in the
    # scanned roots must belong to a declared container.
    # A literal container is matched by its declaration text, and the text is consumed:
    # two structurally identical declarations in different structs read the same, so the
    # count is what separates "the declared one" from "a copy nobody declared".
    declared = {}
    for entry in containers:
        text = _norm(str(entry.get("container") or ""))
        if text and (entry.get("capacity") or {}).get("form") == "literal":
            declared[text] = declared.get(text, 0) + 1
    for scope in doc.get("scan") or ["include/xpert"]:
        base = root / scope
        if not base.is_dir():
            failures.append(f"B4 the scanned root {scope!r} is absent, so undeclared containers cannot be found")
            continue
        for path in sorted(base.rglob("*")):
            if not path.is_file() or path.suffix not in (".hpp", ".h", ".c", ".cpp"):
                continue
            rel = path.relative_to(root).as_posix()
            code = "\n".join(_code_lines(path.read_text(encoding="utf-8", errors="ignore")))
            for match in list(TEMPLATE.finditer(code)) + list(ARRAY.finditer(code)):
                cap = match.group("cap")
                if not cap.isdigit():
                    continue  # a symbolic capacity is declared through its constant
                text = _norm(match.group(0))
                if declared.get(text):
                    declared[text] -= 1
                    continue
                line = code[: match.start()].count("\n") + 1
                failures.append(
                    f"B4 {rel}:{line}: fixed-capacity {match.group(0).strip()!r} is not declared in "
                    f"{CONFIG}; a container without a declared bound has no rejection path by construction"
                )

    return failures


# --- selftest -------------------------------------------------------------

HEADER = """#pragma once
#include <array>
#include <etl/vector.h>
inline constexpr std::size_t kMaxWidgets = 8;

class Widgets {
  public:
    bool add(int w) {
        if (items_.size() >= kMaxWidgets) {
            return false;
        }
        items_.push_back(w);
        return true;
    }

  private:
    etl::vector<int, kMaxWidgets> items_{};
};

struct Slots {
    int slots[4]{};
};

inline constexpr std::size_t kMaxSlots = MAX_SLOTS;

struct Load {
    Slot slots[kMaxSlots]{};
};
"""

ABI = """#pragma once
#define MAX_SLOTS 4
"""

SLOT_HEADER = """#pragma once
#include <cstddef>
#include "abi.h"

struct Slot {
    int x;
};

inline constexpr std::size_t kMaxSlots = MAX_SLOTS;

struct Load {
    Slot slots[kMaxSlots]{};
};
"""

GUARD = "if (items_.size() >= kMaxWidgets) {\n            return false;\n        }"
TEST = """TEST(Bounds, WidgetsRefuseTheNinth) {
    Widgets w;
    for (std::size_t i = 0; i < kMaxWidgets; ++i) EXPECT_TRUE(w.add(1));
    const auto r = w.add(1);
    ASSERT_FALSE(r.has_value());
    EXPECT_EQ(r.error(), XPERT_ERR_RANGE);
}
"""

# The code appears in the file, but in a different test: a whole-file search would call the
# guard proven while the test that is supposed to prove it asserts only a length.
LENIENT_TEST = """TEST(Bounds, WidgetsRefuseTheNinth) {
    Widgets w;
    for (std::size_t i = 0; i < kMaxWidgets; ++i) EXPECT_TRUE(w.add(1));
    EXPECT_FALSE(w.add(1));
}

TEST(Bounds, SomethingElseChecksTheCode) {
    Widgets w;
    for (std::size_t i = 0; i < kMaxWidgets; ++i) EXPECT_TRUE(w.add(1));
    EXPECT_EQ(w.add(1).error(), XPERT_ERR_RANGE);
}
"""


def _data(**patch):
    base = {
        "schema": 1,
        "scan": ["include"],
        "containers": [
            {
                "id": "widgets",
                "declares": "include/widgets.hpp",
                "container": "etl::vector<int, kMaxWidgets>",
                "capacity": {"symbol": "kMaxWidgets", "value": 8, "form": "constant"},
                "state": "guarded",
                "guard": {"file": "include/widgets.hpp", "must_contain": [GUARD]},
                "test": {
                    "file": "test/widgets_test.cpp",
                    "must_contain": ["kMaxWidgets"],
                    "expects_error": "XPERT_ERR_RANGE",
                    "asserts_in": "WidgetsRefuseTheNinth",
                },
            },
            {
                "id": "load",
                "declares": "include/widgets.hpp",
                "container": "Slot slots[kMaxSlots]",
                "capacity": {
                    "symbol": "kMaxSlots",
                    "value": 4,
                    "form": "derived",
                    "via": "MAX_SLOTS",
                    "via_file": "include/abi.h",
                    "symbol_file": "include/widgets.hpp",
                },
                "state": "defective",
                "why": "nothing range-checks the count",
                "trigger": "when the parser refuses more than kMaxSlots",
            },
            {
                "id": "slots",
                "declares": "include/widgets.hpp",
                "container": "int slots[4]",
                "capacity": {"symbol": None, "value": 4, "form": "literal"},
                "state": "defective",
                "why": "nothing checks the extent",
                "trigger": "when add() refuses the fifth slot",
            },
        ],
    }
    base.update(patch)
    return base


def _fixture(root: pathlib.Path, *, header=HEADER, test=TEST, doc=None, drop=(), abi=ABI):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(doc if doc is not None else _data(), ensure_ascii=False), encoding="utf-8")
    files = {"include/widgets.hpp": header, "include/abi.h": abi}
    if test is not None:
        files["test/widgets_test.cpp"] = test
    for rel, text in files.items():
        if rel in drop:
            continue
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="bounds-"))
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


def _with(containers):
    return lambda t: _fixture(t, doc=_data(containers=containers))


def _slots_doc():
    """The two-container inventory the derived fixtures use, without the widgets entry."""
    return _data(containers=[c for c in _data()["containers"] if c["id"] == "load"])


def selftest() -> int:
    print("bounds_gate selftest")
    widgets = _data()["containers"][0]
    slots = next(c for c in _data()["containers"] if c["id"] == "slots")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "green fixture with a derived capacity passes",
            "",
            lambda t: _fixture(t, header=SLOT_HEADER, doc=_slots_doc()),
        ),
        (
            "B6 a literal copy of a derived bound fails",
            "size it with kMaxSlots so the C and C++ bounds cannot drift apart",
            lambda t: _fixture(
                t,
                header=SLOT_HEADER.replace("Slot slots[kMaxSlots]", "Slot slots[4]"),
                doc=_slots_doc(),
            ),
        ),
        (
            "B6 an alias defined from the wrong macro fails",
            "no longer defines kMaxSlots as MAX_SLOTS",
            lambda t: _fixture(
                t,
                header=SLOT_HEADER.replace("= MAX_SLOTS", "= 4"),
                doc=_slots_doc(),
            ),
        ),
        (
            "B6 a macro that stopped holding the declared value fails",
            "no longer defines MAX_SLOTS as 4",
            lambda t: _fixture(t, abi=ABI.replace("MAX_SLOTS 4", "MAX_SLOTS 8"), doc=_slots_doc()),
        ),
        (
            "B1 a loosened capacity symbol fails",
            "no longer declares",
            lambda t: _fixture(t, header=HEADER.replace("kMaxWidgets = 8", "kMaxWidgets = 64")),
        ),
        (
            "B1 a changed array extent fails",
            "no longer declares 'int slots[4]'",
            lambda t: _fixture(t, header=HEADER.replace("int slots[4]", "int slots[8]")),
        ),
        (
            "B1 a capacity symbol that sizes nothing fails",
            "nothing sizes a container with it",
            lambda t: _fixture(
                t, header=HEADER.replace("etl::vector<int, kMaxWidgets>", "etl::vector<int, 8>")
            ),
        ),
        (
            "B2 a deleted guard fails",
            "no longer contains",
            lambda t: _fixture(t, header=HEADER.replace(GUARD, "items_.push_back(w);")),
        ),
        (
            "B2 a guard spanning two files catches the second one",
            "no longer contains 'if (slots_full()) {'",
            lambda t: _fixture(
                t,
                test=TEST.replace("XPERT_ERR_RANGE", "XPERT_ERR_RANGE"),
                doc=_data(
                    containers=[
                        {
                            **widgets,
                            "guard": [
                                {"file": "include/widgets.hpp", "must_contain": [GUARD]},
                                # Deliberately absent: if only the first part were read, this
                                # guard would pass while half of it was never looked at.
                                {"file": "include/widgets.hpp", "must_contain": ["if (slots_full()) {"]},
                            ],
                        },
                        slots,
                    ]
                ),
            ),
        ),
        (
            "B2 a guard reduced to a comment fails",
            "no longer contains",
            lambda t: _fixture(
                t,
                header=HEADER.replace(GUARD, "// if (items_.size() >= kMaxWidgets) { return false; }"),
            ),
        ),
        (
            "B3 'guarded' with no test fails",
            "no test declared",
            _with([{**widgets, "test": None}, slots]),
        ),
        (
            "B3 'defective' with no trigger fails",
            "no trigger",
            _with([widgets, {**slots, "trigger": ""}]),
        ),
        (
            "B3 'defective' that also declares a guard fails",
            "flip the state when the guard lands",
            _with([widgets, {**slots, "guard": {"file": "include/widgets.hpp", "must_contain": [GUARD]}}]),
        ),
        (
            "B3 an unknown state fails",
            "is not one of",
            _with([widgets, {**slots, "state": "later"}]),
        ),
        (
            "B4 an undeclared fixed-capacity array fails",
            "is not declared in bounds.json",
            lambda t: _fixture(t, header=HEADER + "\nstruct Extra {\n    int more[9]{};\n};\n"),
        ),
        (
            "B4 an undeclared fixed-capacity vector fails",
            "is not declared in bounds.json",
            lambda t: _fixture(t, header=HEADER + "\nstruct Extra {\n    etl::vector<int, 16> v{};\n};\n"),
        ),
        (
            "B4 a second array of the same extent in a declared file fails",
            "is not declared in bounds.json",
            lambda t: _fixture(t, header=HEADER + "\nstruct Extra {\n    int slots[4]{};\n};\n"),
        ),
        (
            "B4 a symbolic capacity is not mistaken for a literal",
            "",
            lambda t: _fixture(t, header=HEADER + "\nstruct Extra {\n    etl::vector<int, kMaxWidgets> v{};\n};\n"),
        ),
        (
            "B4 a bound named inside a string literal is not a declaration",
            "",
            lambda t: _fixture(
                t,
                header=HEADER
                + '\nstatic const char* kMsg = "the fallback returns support[0], not conservative";\n',
            ),
        ),
        (
            "B4 a missing scanned root fails",
            "cannot be found",
            lambda t: _fixture(t, doc=_data(scan=["include", "src"])),
        ),
        (
            "B5 a deleted boundary assertion fails",
            "no longer names",
            lambda t: _fixture(t, test="TEST(Bounds, Nothing) {}\n"),
        ),
        (
            "B5 a deleted test file fails",
            "cannot be read",
            lambda t: _fixture(t, drop=("test/widgets_test.cpp",)),
        ),
        (
            "B7 a guard claiming a refusal without the code fails",
            "proves capping, not refusing",
            lambda t: _fixture(t, test=LENIENT_TEST),
        ),
        (
            "B7 an expects_error with no test named fails",
            "asserts_in names no test",
            lambda t: _fixture(
                t,
                doc=_data(
                    containers=[
                        {
                            **widgets,
                            "test": {
                                "file": "test/widgets_test.cpp",
                                "must_contain": ["kMaxWidgets"],
                                "expects_error": "XPERT_ERR_RANGE",
                            },
                        },
                        slots,
                    ]
                ),
            ),
        ),
        (
            "B7 a named test that does not exist fails",
            "has no test named",
            lambda t: _fixture(
                t,
                doc=_data(
                    containers=[
                        {
                            **widgets,
                            "test": {
                                "file": "test/widgets_test.cpp",
                                "must_contain": ["kMaxWidgets"],
                                "expects_error": "XPERT_ERR_RANGE",
                                "asserts_in": "WidgetsDoesNotExist",
                            },
                        },
                        slots,
                    ]
                ),
            ),
        ),
        (
            "B7 a guard with no expects_error is not asked for a code",
            "",
            lambda t: _fixture(
                t,
                test=LENIENT_TEST,
                doc=_data(
                    containers=[
                        {**widgets, "test": {"file": "test/widgets_test.cpp", "must_contain": ["kMaxWidgets"]}},
                        slots,
                    ]
                ),
            ),
        ),
        ("an empty inventory fails", "lists nothing", _with([])),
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
        print(f"[bounds] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    containers = doc.get("containers") or []
    guarded = [c for c in containers if c.get("state") == "guarded"]
    defective = [c for c in containers if c.get("state") == "defective"]
    print(f"[bounds] ok {len(containers)} fixed-capacity container(s): {len(guarded)} guarded")
    if defective:
        ids = ", ".join(str(c.get("id")) for c in defective)
        print(f"[bounds] {len(defective)} defective, no rejection path and no Bounds test: {ids}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
