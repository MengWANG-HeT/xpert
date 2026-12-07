#!/usr/bin/env python3
"""xpert KAT gate — the board's vectors have to be the PC's vectors.

The SiL chain and the host parity chain are two compilations of one rule engine. The
target asserts `kRuleKatCases[]`; the host asserts `parity_cases.sample.csv`. Both were
anchored to the Python oracle, so both were *individually* correct — and that is exactly
how a gap hides: `board == PC` was never true by construction, and nothing noticed.

Measured before this gate existed: of the 12 frozen vectors, **6 did not appear in the
corpus at all** — the two protective-wash bands (20/30 C), the denim branch, and all three
non-recommendation statuses. Those are the interesting ones. Two of the remaining six were
byte-identical to each other, so "12 vectors" was really 11.

The fix is a construction, not a comparison: `emit_rule_kat.py` now reads the corpus and
copies both the inputs and the expected outputs out of the same row. This gate re-derives
that property from the two committed files, so it cannot drift back:

  K1  every vector's input appears in the corpus. A vector the host chain never runs is
      coverage the board claims and the PC cannot confirm.
  K2  every vector's expected outputs equal that corpus row's outputs. Without this the
      two sides compare against different numbers and K1 alone proves nothing.
  K3  every program id and status code the corpus contains is exercised by some vector,
      so the board is not quietly testing a subset of the branches.
  K4  no two vectors share an input. A duplicate inflates the count and hides the fact
      that a branch was meant to be added.
  K5  the host test really runs this table: it includes the shared comparison header and
      asserts the vector count. A shared table nobody on the host side reads is a file.

What this does not prove: that the target *executed* those vectors. That is what the SiL
runs answer, and they need a cross toolchain and an emulator. The two are complementary —
K5 makes the table shared, the SiL run makes it executed — and neither alone is
"board == PC".
"""

from __future__ import annotations

import csv
import json
import pathlib
import re
import shutil
import struct
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "kat.json"

CASE_LINE = re.compile(
    r"^\s*\{(?P<n>\d), \{\{(?P<i1>[^}]*)\}, \{(?P<i2>[^}]*)\}\}, "
    r"(?P<strat>\d+), (?P<group>-?\d+), (?P<status>\d+), (?P<program>\d+), "
    r"(?P<temp>-?\d+), (?P<spin>-?\d+), (?P<dur>-?\d+), (?P<rinse>-?\d+)\},"
)
ITEM_FIELDS = ("materials", "category", "dry_weight_g", "soil_level", "lint_giver",
               "lint_taker", "constructions", "bulk_or_fill", "special_finish", "stain_type")


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except (OSError, json.JSONDecodeError) as exc:
        return None, f"{PROJECT / CONFIG} cannot be read: {exc}"


def _f32(text: str) -> float:
    """Round to float32, because the header stores a float and the corpus stores a decimal."""
    return struct.unpack("f", struct.pack("f", float(text)))[0]


def _item(text: str) -> tuple:
    """One `RuleKatItem` initializer -> comparable tuple."""
    parts = [p.strip() for p in text.split(",")]
    if len(parts) != len(ITEM_FIELDS):
        raise ValueError(f"item has {len(parts)} field(s), expected {len(ITEM_FIELDS)}: {text!r}")
    weight = parts[2]
    if weight.startswith("__builtin_nanf"):
        weight_value = None
    else:
        weight_value = _f32(weight.rstrip("fF"))
    return (int(parts[0].rstrip("uU")), int(parts[1]), weight_value, int(parts[3]),
            int(parts[4]), int(parts[5]), int(parts[6].rstrip("uU")), int(parts[7]),
            int(parts[8].rstrip("uU")), int(parts[9].rstrip("uU")))


def parse_kat(path: pathlib.Path) -> list[dict]:
    out = []
    for line in path.read_text(encoding="utf-8").splitlines():
        m = CASE_LINE.match(line)
        if not m:
            continue
        n = int(m.group("n"))
        items = [_item(m.group("i1")), _item(m.group("i2"))]
        out.append({
            "n": n,
            "items": items,
            "strategy": int(m.group("strat")),
            "group": int(m.group("group")),
            "status": int(m.group("status")),
            "program": int(m.group("program")),
            # All six outputs, status and program included. Comparing only the four numbers
            # let a tampered `program` pass: the gate reported green while the vector said
            # program 7 and its corpus row said 1.
            "outputs": (int(m.group("status")), int(m.group("program")),
                        int(m.group("temp")), int(m.group("spin")),
                        int(m.group("dur")), int(m.group("rinse"))),
        })
    return out


def input_key(case: dict) -> tuple:
    return (case["n"], tuple(case["items"][:case["n"]]), case["strategy"], case["group"])


def load_corpus(path: pathlib.Path) -> list[dict]:
    with path.open(encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        rows = []
        for raw in reader:
            n = int(raw["item_count"])
            items = []
            for p in ("1", "2"):
                weight = float(raw[f"wt{p}"])
                items.append((
                    int(raw[f"mat{p}"]), int(raw[f"cat{p}"]),
                    None if weight < 0.0 else _f32(f"{weight}"),
                    int(raw[f"soil{p}"]), int(raw[f"lintg{p}"]), int(raw[f"lintt{p}"]),
                    int(raw[f"con{p}"]), int(raw[f"bulk{p}"]), int(raw[f"fin{p}"]),
                    int(raw[f"stain{p}"]),
                ))
            rows.append({
                "n": n,
                "items": items,
                "strategy": int(raw["strategy"]),
                "group": int(raw["color_group"]),
                "status": int(raw["status"]),
                "program": int(raw["program"]),
                "outputs": (int(raw["status"]), int(raw["program"]),
                            int(raw["temp"]), int(raw["spin"]),
                            int(raw["duration"]), int(raw["rinse"])),
            })
    return rows


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [f"K0 {err}"]
    failures: list[str] = []

    kat_path = root / str(doc.get("kat") or "test_package/resources/kat/rule_kat/rule_kat_cases.h")
    corpus_path = root / str(doc.get("corpus") or "test_package/resources/parity_cases.sample.csv")
    host_path = root / str(doc.get("host_test") or "test_package/test/unit/kat_shared_test.cpp")

    try:
        vectors = parse_kat(kat_path)
    except OSError as exc:
        return [f"K1 {kat_path.name} cannot be read: {exc}"]
    if not vectors:
        return [f"K1 {kat_path.name} declares no vector; every rule below would pass on nothing"]

    try:
        corpus = load_corpus(corpus_path)
    except OSError as exc:
        return [f"K1 {corpus_path.name} cannot be read: {exc}"]

    by_key = {}
    for row in corpus:
        by_key.setdefault(input_key(row), row)

    # K1 / K2: the vector is a corpus row, and its expectations are that row's outputs.
    for index, case in enumerate(vectors, 1):
        row = by_key.get(input_key(case))
        if row is None:
            failures.append(
                f"K1 vector {index} (program {case['program']}, status {case['status']}) does not "
                f"appear in {corpus_path.name}; the target would assert a case the PC chain never runs"
            )
            continue
        if case["outputs"] != row["outputs"]:
            failures.append(
                f"K2 vector {index} states (status, program, temp, spin, dur, rinse) "
                f"{case['outputs']} but its corpus row states {row['outputs']}; the two sides "
                f"would be compared against different numbers"
            )

    # K3: the board must exercise every branch the corpus knows about.
    corpus_programs = {row["program"] for row in corpus}
    corpus_statuses = {row["status"] for row in corpus}
    kat_programs = {case["program"] for case in vectors}
    kat_statuses = {case["status"] for case in vectors}
    for missing in sorted(corpus_programs - kat_programs):
        failures.append(
            f"K3 program id {missing} occurs in the corpus but no vector exercises it on target"
        )
    for missing in sorted(corpus_statuses - kat_statuses):
        failures.append(
            f"K3 status {missing} occurs in the corpus but no vector exercises it on target"
        )

    # K4: a duplicate input is a vector that was meant to be something else.
    seen: dict[tuple, int] = {}
    for index, case in enumerate(vectors, 1):
        key = input_key(case)
        if key in seen:
            failures.append(
                f"K4 vectors {seen[key]} and {index} have the same input; one of them was meant to "
                "be a different case, and the count is inflated by it"
            )
        else:
            seen[key] = index

    # K5: a shared table is only shared if the host side really reads it.
    try:
        host = host_path.read_text(encoding="utf-8")
    except OSError as exc:
        failures.append(f"K5 {host_path.name} cannot be read: {exc}")
    else:
        if "rule_kat_check.hpp" not in host:
            failures.append(
                f"K5 {host_path.name} does not include the comparison header the target uses, so "
                "the host is not running this table and the equality is unproven"
            )
        if "kRuleKatCount" not in host:
            failures.append(
                f"K5 {host_path.name} never mentions kRuleKatCount; an empty table would make every "
                "assertion in it vacuous"
            )

    return failures


def _fixture(root: pathlib.Path, *, kat=None, corpus=None, host=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(DATA), encoding="utf-8")
    files = {
        "test_package/resources/kat/rule_kat/rule_kat_cases.h": kat if kat is not None else KAT,
        "test_package/resources/parity_cases.sample.csv": corpus if corpus is not None else CORPUS,
        "test_package/test/unit/kat_shared_test.cpp": host if host is not None else HOST,
    }
    for rel, text in files.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="kat-"))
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


# Fixtures are generated from one list so the two sides cannot drift by hand. A hand-written
# pair is how the real repository got a KAT that covered cases the corpus did not.
CASE_N = 1
CASE_ITEM1 = "1u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u"
CASE_ITEM1_SOIL2 = "1u, 0, 1000.0f, 2, 1, 1, 1u, 0, 0u, 1u"
CASE_ITEM2_EMPTY = "0u, 0, 0.0f, 0, 0, 0, 0u, 0, 0u, 0u"
CASE_ITEM_NAN = '0u, 0, __builtin_nanf(""), 0, 1, 1, 0u, 0, 0u, 0u'

# (n, item1, item2, strategy, group, status, program, temp, spin, dur, rinse)
BASE = [
    (1, CASE_ITEM1, CASE_ITEM2_EMPTY, 1, -1, 0, 1, 30, 1000, 51, 2),
    (1, CASE_ITEM1_SOIL2, CASE_ITEM2_EMPTY, 1, -1, 0, 2, 40, 1000, 90, 2),
    (0, CASE_ITEM_NAN, CASE_ITEM_NAN, 1, -1, 3, 0, -2, -1, -1, -1),
]


def _kat(cases=BASE) -> str:
    body = "".join(
        f"    {{{c[0]}, {{{{{c[1]}}}, {{{c[2]}}}}}, {c[3]}, {c[4]}, {c[5]}, {c[6]}, "
        f"{c[7]}, {c[8]}, {c[9]}, {c[10]}}},\n"
        for c in cases
    )
    return ("// fixture\nstatic const RuleKatCase kRuleKatCases[] = {\n" + body + "};\n"
            "static const uint32_t kRuleKatCount = "
            "sizeof(kRuleKatCases) / sizeof(kRuleKatCases[0]);\n")


HEADER = ("item_count,mat1,cat1,wt1,soil1,lintg1,lintt1,con1,bulk1,fin1,stain1,"
          "mat2,cat2,wt2,soil2,lintg2,lintt2,con2,bulk2,fin2,stain2,"
          "strategy,color_group,status,program,temp,spin,duration,rinse,split,retry,reload\n")


def _csv_row(case) -> str:
    n, i1, i2, strategy, group, status, program, temp, spin, dur, rinse = case

    def cells(item):
        parts = [v.strip() for v in item.split(",")]
        weight = parts[2]
        if weight.startswith("__builtin_nanf"):
            weight = "-1.0"
        else:
            weight = weight.rstrip("fF")
        return [parts[0].rstrip("uU"), parts[1], weight, parts[3], parts[4], parts[5],
                parts[6].rstrip("uU"), parts[7], parts[8].rstrip("uU"), parts[9].rstrip("uU")]

    a, b = cells(i1), cells(i2)
    return ",".join([str(n), *a, *b, str(strategy), str(group), str(status), str(program),
                     str(temp), str(spin), str(dur), str(rinse), "0", "0", "0"]) + "\n"


def _corpus(cases=BASE, extra=()) -> str:
    return HEADER + "".join(_csv_row(c) for c in list(cases) + list(extra))


HOST = (
    '#include "../../resources/kat/rule_kat/rule_kat_check.hpp"\n'
    'TEST(KatShared, Count) { EXPECT_EQ(kRuleKatCount, 3u); }\n'
)

KAT = _kat()
CORPUS = _corpus()

DATA = {
    "schema": 1,
    "kat": "test_package/resources/kat/rule_kat/rule_kat_cases.h",
    "corpus": "test_package/resources/parity_cases.sample.csv",
    "host_test": "test_package/test/unit/kat_shared_test.cpp",
    "rules": ["K1", "K2", "K3", "K4", "K5"],
}


def selftest() -> int:
    print("kat_gate selftest")

    def with_kat(cases):
        return lambda t: _fixture(t, kat=_kat(cases))

    def with_corpus(cases, extra=()):
        return lambda t: _fixture(t, corpus=_corpus(cases, extra))

    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "K1 a vector the corpus does not contain fails",
            "the PC chain never runs",
            with_kat(BASE + [(1, "4u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u", CASE_ITEM2_EMPTY,
                              1, -1, 0, 3, 30, 600, 52, 2)]),
        ),
        (
            "K2 a vector whose expectation disagrees with its corpus row fails",
            "compared against different numbers",
            with_kat([BASE[0], (1, CASE_ITEM1_SOIL2, CASE_ITEM2_EMPTY, 1, -1, 0, 2,
                                40, 1000, 90, 3), BASE[2]]),
        ),
        (
            "K3 a program the corpus contains but no vector exercises fails",
            "no vector exercises it on target",
            with_corpus(BASE, extra=[(1, "4u, 0, 1000.0f, 0, 1, 1, 1u, 0, 0u, 1u",
                                      CASE_ITEM2_EMPTY, 1, -1, 0, 3, 30, 600, 52, 2)]),
        ),
        (
            "K4 two vectors with the same input fail",
            "have the same input",
            with_kat([BASE[0], BASE[0], BASE[1], BASE[2]]),
        ),
        (
            "K5 a host test that does not include the shared header fails",
            "does not include the comparison header",
            lambda t: _fixture(t, host="TEST(X, Y) { EXPECT_TRUE(true); }\n"),
        ),
        (
            "K5 a host test that never names the count fails",
            "never mentions kRuleKatCount",
            lambda t: _fixture(
                t,
                host='#include "../../resources/kat/rule_kat/rule_kat_check.hpp"\n'
                     "TEST(X, Y) { EXPECT_EQ(check_cases(), 0u); }\n",
            ),
        ),
        (
            "K1 an empty table fails rather than passing on nothing",
            "declares no vector",
            lambda t: _fixture(t, kat=_kat([])),
        ),
        (
            "K0 a declaration that is not there fails",
            "is missing",
            lambda t: _fixture(t) and (t / PROJECT / CONFIG).unlink(),
        ),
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
        print(f"[kat] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    doc, _ = _load(root)
    vectors = parse_kat(root / str(doc["kat"]))
    corpus = load_corpus(root / str(doc["corpus"]))
    print(
        f"[kat] ok {len(vectors)} vector(s), all present in the {len(corpus)}-row corpus with "
        f"matching outputs; programs {sorted({v['program'] for v in vectors})}, "
        f"statuses {sorted({v['status'] for v in vectors})}"
    )
    print(
        "[kat] this proves the table is shared; that the target executed it is the SiL run's "
        "answer, which needs a cross toolchain and an emulator"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
