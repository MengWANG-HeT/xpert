#!/usr/bin/env python3
"""xpert interface gate — the trait covers what the project says it covers.

`is_expert_system_v` is five members: decide / adapt / export_state / import_state /
manifest. The README said the rule packs implement it. No pack does. `rule::RuleEngine<
RulePack>` does, on the pack's behalf, and the pack supplies four static hooks plus the
five-piece schema (pack.hpp's own `is_rule_pack_v`). The only type that ever satisfied the
trait was `FullSystem`, assembled inside the test that asserts it.

So the honest statement is a split, and a split has to be written down and kept true:

  V1  each engine names where its interface lives (a class, or the free functions that
      replace it), and that file still contains it; an engine that does not implement the
      trait is only coherent when `mode` is `split`
  V2  each engine's declared pack shape equals the members its own trait tests, read out of
      `pack.hpp` -- "five-piece" is a claim about `void_t<>`, so the gate reads `void_t<>`
  V3  every `TypeList` in the domain list belongs to a declared engine, so a third engine
      cannot appear without an entry here
  V4  `mode` decides what a probe may assert: under `split`, no tracked test may apply the
      trait to a registered pack (that assertion cannot compile); under `unified`, every
      registered pack must have one
  V5  every surface still states what `mode` states

V4 is the rule that would have caught the accident at its source: the claim lived in
prose, the trait was exercised only on a toy, and nothing connected the two.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "interfaces.json"

TYPE = re.compile(r"^\s*(?:using\s+)?(?P<name>\w+)\s*=\s*TypeList<(?P<members>[^;]*)>", re.M)
VOID_T = re.compile(r"struct\s+(?P<trait>\w+)\s*<\s*Pack\s*,\s*std::void_t<(?P<body>.*?)>>", re.S)
SHAPE_MEMBER = re.compile(r"Pack::(\w+)")
# A negated assertion is how the split is *documented*: `!is_expert_system_v<DryerBayesPack>`
# is the compiler-checked statement that this pack is not an ExpertSystem. Only a positive
# assertion can claim the trait, so only a positive one is a V4 violation.
# The negation binds to the whole qualified name, so `!xpert::is_expert_system_v<...>` is a
# negated assertion just as much as `!is_expert_system_v<...>` is.
# Negation arrives in two spellings: a leading `!` in a static_assert, and a gtest
# EXPECT_FALSE/ASSERT_FALSE wrapper. Both assert the pack does *not* satisfy the trait,
# which is how the split is documented; treating the second as a claim was a false
# positive that only showed up when a real test file started using it.
PROBE = re.compile(
    r"(?P<neg>!|\b(?:EXPECT|ASSERT)_FALSE\s*\(\s*)?\s*(?:\w+::)*is_expert_system_v\s*<\s*"
    r"(?P<type>[\w:]+)\s*>"
)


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


def _struct_name(trait: str) -> str:
    """`is_rule_pack_v` -> `IsRulePack`: the trait's own detecting struct."""
    base = trait.removeprefix("is_").removesuffix("_v")
    return "Is" + "".join(part.capitalize() for part in base.split("_"))


def _lists(text: str) -> dict[str, list[str]]:
    out = {}
    for match in TYPE.finditer(text):
        members = [m.strip().split("::")[-1] for m in match.group("members").split(",") if m.strip()]
        out[match.group("name")] = members
    return out


def _probes(root: pathlib.Path, scopes) -> list[tuple[str, str]]:
    """Every `is_expert_system_v<...>` in the declared scopes, as (file, type)."""
    found = []
    for scope in scopes:
        base = root / scope
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if not path.is_file() or path.suffix not in (".cpp", ".hpp", ".h", ".txt"):
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            for match in PROBE.finditer(text):
                if match.group("neg"):
                    continue  # documents the split, does not claim the trait
                found.append((path.relative_to(root).as_posix(), match.group("type")))
    return found


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    failures: list[str] = []
    mode = str(doc.get("mode") or "")
    if mode not in ("split", "unified"):
        failures.append(f"mode {mode!r} is neither 'split' nor 'unified'")

    source, read_err = _read(root, str(doc.get("source") or ""))
    if read_err:
        return [read_err]
    lists = _lists(source)
    if not lists:
        failures.append(f"V3 {doc.get('source')}: declares no TypeList, so no pack is registered")

    declared_lists = set()
    for engine in doc.get("engines") or []:
        kind = str(engine.get("kind") or "?")
        list_name = str(engine.get("packs") or "")
        declared_lists.add(list_name)

        # V3: the engine names a list the domain file still declares.
        if list_name not in lists:
            failures.append(f"V3 engine {kind!r} names {list_name!r}, which {doc.get('source')} does not declare")

        # V1: the interface has somewhere to live, and a 'does not implement' claim only
        # holds in split mode.
        impl = engine.get("interface") or {}
        rel = str(impl.get("file") or "")
        text, err = _read(root, rel)
        if err:
            failures.append(f"V1 engine {kind!r}: {err}")
        else:
            symbol = str(impl.get("symbol") or "")
            if not symbol:
                failures.append(f"V1 engine {kind!r}: interface.symbol is empty, so nothing is proven to exist")
            elif symbol not in text:
                failures.append(f"V1 engine {kind!r}: {rel} no longer contains {symbol!r}")
        if engine.get("implements") is False and mode != "split":
            failures.append(
                f"V1 engine {kind!r} declares it does not implement the trait, "
                f"but mode is {mode!r}: declare the split or make the claim true"
            )

        # V2: the declared shape is the shape the trait tests.
        shape = engine.get("shape") or {}
        trait_file = str(shape.get("file") or "")
        trait_name = str(shape.get("trait") or "")
        shape_text, shape_err = _read(root, trait_file)
        if shape_err:
            failures.append(f"V2 engine {kind!r}: {shape_err}")
            continue
        tested = None
        expected_struct = _struct_name(trait_name)
        for match in VOID_T.finditer(shape_text):
            if match.group("trait") == expected_struct:
                tested = SHAPE_MEMBER.findall(match.group("body"))
                break
        if tested is None:
            # Fall back to matching on the members themselves so a renamed trait is visible.
            failures.append(
                f"V2 engine {kind!r}: {trait_file} has no trait for {trait_name!r}; "
                f"declared members are {sorted(shape.get('members') or [])}"
            )
            continue
        want, got = set(shape.get("members") or []), set(tested)
        only_want = sorted(want - got)
        only_got = sorted(got - want)
        if only_want:
            failures.append(
                f"V2 engine {kind!r}: declares member(s) {only_want} that {trait_name} does not test"
            )
        if only_got:
            failures.append(
                f"V2 engine {kind!r}: {trait_name} tests {only_got}, which the declaration omits"
            )

    for name in sorted(set(lists) - declared_lists):
        failures.append(f"V3 {name} is declared in {doc.get('source')} but no engine names it")

    # V4: the mode decides which assertions are allowed to exist.
    registered = {m for members in lists.values() for m in members}
    probes = _probes(root, doc.get("probe_scopes") or ["test_package/test"])
    hits = [(rel, typ) for rel, typ in probes if typ.split("::")[-1] in registered]
    if mode == "split":
        for rel, typ in hits:
            failures.append(
                f"V4 {rel}: asserts is_expert_system_v<{typ}>, but mode is 'split' -- "
                "that assertion cannot compile, so the tree is claiming what it does not build"
            )
    elif mode == "unified":
        covered = {typ.split("::")[-1] for _, typ in hits}
        for pack in sorted(registered - covered):
            failures.append(f"V4 {pack} is registered and mode is 'unified', but no test asserts the trait for it")

    # V5: the prose still says what the mode says.
    for surface in doc.get("surfaces") or []:
        rel = str(surface.get("path") or "")
        text, surface_err = _read(root, rel)
        if surface_err:
            failures.append(f"V5 {surface_err}")
            continue
        for want in surface.get("must_contain") or []:
            if want not in text:
                failures.append(f"V5 {rel}: no longer says {want!r}; mode is {mode!r}")

    return failures


# --- selftest -------------------------------------------------------------

SOURCE = """#pragma once
namespace xpert {
using RulePackList = TypeList<examples::WashingRulePack, examples::DryerRulePack>;
using BayesPackList = TypeList<examples::DryerBayesPack>;
} // namespace xpert
"""

PACK_HPP = """namespace xpert {
template <typename Pack, typename = void> struct IsRulePack : std::false_type {};
template <typename Pack>
struct IsRulePack<Pack, std::void_t<typename Pack::Vocabulary, typename Pack::Derivation,
                                    typename Pack::Policy, typename Pack::ThresholdRoles,
                                    typename Pack::Messages>> : std::true_type {};
template <typename Pack, typename = void> struct IsBayesPack : std::false_type {};
template <typename Pack>
struct IsBayesPack<Pack, std::void_t<typename Pack::Attributes, typename Pack::ConditionSchema,
                                     typename Pack::Support, typename Pack::Gate,
                                     typename Pack::Constraints, typename Pack::TopologyOrder,
                                     typename Pack::Shared>> : std::true_type {};
template <typename Pack> constexpr bool is_rule_pack_v = IsRulePack<Pack>::value;
template <typename Pack> constexpr bool is_bayes_pack_v = IsBayesPack<Pack>::value;
} // namespace xpert
"""

README = "`RuleEngine<RulePack>` 实现完整的 `ExpertSystem` 接口；两条接口是 split 的，不是同一个。\n"
CORE = "``RuleEngine`` implements it; the current Bayesian implementation exposes separate functions.\n"
ENGINES = "The rule and Bayesian implementations are separate. Availability varies by domain.\n"

DATA = {
    "schema": 1,
    "source": "include/xpert/pack/domain_list.hpp",
    "mode": "split",
    "probe_scopes": ["test_package/test"],
    "engines": [
        {
            "kind": "rule",
            "packs": "RulePackList",
            "implements": True,
            "interface": {"file": "include/xpert/engine/rule/rule.hpp", "symbol": "class RuleEngine"},
            "shape": {
                "trait": "is_rule_pack_v",
                "file": "include/xpert/pack/pack.hpp",
                "members": ["Vocabulary", "Derivation", "Policy", "ThresholdRoles", "Messages"],
            },
        },
        {
            "kind": "bayes",
            "packs": "BayesPackList",
            "implements": False,
            "interface": {"file": "include/xpert/engine/bayes/infer.hpp", "symbol": "infer("},
            "shape": {
                "trait": "is_bayes_pack_v",
                "file": "include/xpert/pack/pack.hpp",
                "members": [
                    "Attributes",
                    "ConditionSchema",
                    "Support",
                    "Gate",
                    "Constraints",
                    "TopologyOrder",
                    "Shared",
                ],
            },
        },
    ],
    "surfaces": [
        {
            "path": "README.md",
            "must_contain": [
                "`RuleEngine<RulePack>` 实现完整的 `ExpertSystem` 接口",
                "两条接口是 split 的，不是同一个",
            ],
        },
        {"path": "docs/sphinx/source/framework/core-abstractions.rst", "must_contain": ["``RuleEngine`` implements it"]},
        {
            "path": "docs/sphinx/source/framework/engines.rst",
            "must_contain": ["The rule and Bayesian implementations are separate."],
        },
    ],
}

FILES = {
    "include/xpert/pack/domain_list.hpp": SOURCE,
    "include/xpert/pack/pack.hpp": PACK_HPP,
    "include/xpert/engine/rule/rule.hpp": "namespace xpert::rule {\ntemplate <typename RulePack> class RuleEngine {\n};\n}\n",
    "include/xpert/engine/bayes/infer.hpp": "namespace xpert::bayes {\ninline int infer(int x) { return x; }\n}\n",
    "README.md": README,
    "docs/sphinx/source/framework/core-abstractions.rst": CORE,
    "docs/sphinx/source/framework/engines.rst": ENGINES,
    "test_package/test/unit/probe_test.cpp": "static_assert(xpert::is_expert_system_v<FullSystem>);\n",
}


def _fixture(root: pathlib.Path, *, files=None, doc=None, drop=()):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(doc if doc is not None else DATA, ensure_ascii=False), encoding="utf-8")
    for rel, text in (files if files is not None else FILES).items():
        if rel in drop:
            continue
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="interface-"))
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


def selftest() -> int:
    print("interface_gate selftest")

    def with_doc(**patch):
        return lambda t: _fixture(t, doc={**DATA, **patch})

    def replace(key, old, new):
        return lambda t: _fixture(t, files={**FILES, key: FILES[key].replace(old, new)})

    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "V1 a missing interface file fails",
            "cannot be read",
            lambda t: _fixture(t, drop=("include/xpert/engine/rule/rule.hpp",)),
        ),
        (
            "V1 a missing symbol fails",
            "no longer contains",
            lambda t: replace(
                "include/xpert/engine/rule/rule.hpp", "class RuleEngine", "class SomethingElse"
            )(t),
        ),
        (
            "V1 'does not implement' under unified mode fails",
            "declare the split",
            with_doc(mode="unified"),
        ),
        (
            "V2 a declared member the trait does not test fails",
            "does not test",
            with_doc(
                engines=[{**DATA["engines"][0], "shape": {**DATA["engines"][0]["shape"], "members": ["Vocabulary", "DryerOnly"]}}, DATA["engines"][1]]
            ),
        ),
        (
            "V2 a trait member the declaration omits fails",
            "which the declaration omits",
            with_doc(
                engines=[{**DATA["engines"][0], "shape": {**DATA["engines"][0]["shape"], "members": ["Vocabulary"]}}, DATA["engines"][1]]
            ),
        ),
        (
            "V2 an unknown trait fails",
            "has no trait",
            with_doc(
                engines=[{**DATA["engines"][0], "shape": {**DATA["engines"][0]["shape"], "trait": "is_ghost_pack_v"}}, DATA["engines"][1]]
            ),
        ),
        (
            "V3 a new pack list no engine names fails",
            "but no engine names it",
            lambda t: _fixture(
                t, files={**FILES, "include/xpert/pack/domain_list.hpp": SOURCE.replace(
                    "using BayesPackList", "using GhostPackList = TypeList<G>;\nusing BayesPackList")}
            ),
        ),
        (
            "V3 an engine naming an undeclared list fails",
            "does not declare",
            with_doc(engines=[DATA["engines"][0], {**DATA["engines"][1], "packs": "GhostPackList"}]),
        ),
        (
            "V4 a probe on a registered pack under split fails",
            "cannot compile",
            lambda t: _fixture(
                t,
                files={
                    **FILES,
                    "test_package/test/unit/probe_test.cpp": "static_assert(xpert::is_expert_system_v<xpert::DryerBayesPack>);\n",
                },
            ),
        ),
        (
            "V4 a negated assertion documents the split and is allowed",
            "",
            lambda t: _fixture(
                t,
                files={
                    **FILES,
                    "test_package/test/unit/probe_test.cpp":
                        "static_assert(!xpert::is_expert_system_v<xpert::DryerBayesPack>);\n"
                        "static_assert(xpert::is_expert_system_v<FullSystem>);\n",
                },
            ),
        ),
        (
            "V4 EXPECT_FALSE is a negation, not a claim",
            "",
            lambda t: _fixture(
                t,
                files={
                    **FILES,
                    "test_package/test/unit/probe_test.cpp":
                        "TEST(X, Y) {\n"
                        "    EXPECT_FALSE(xpert::is_expert_system_v<xpert::DryerBayesPack>);\n"
                        "    ASSERT_FALSE(xpert::is_expert_system_v<xpert::DryerBayesPack>);\n"
                        "}\n",
                },
            ),
        ),
        (
            "V4 a registered pack with no probe under unified fails",
            "no test asserts",
            with_doc(mode="unified"),
        ),
        (
            "V5 a surface that stopped stating the split fails",
            "no longer says",
            lambda t: _fixture(
                t, files={**FILES, "README.md": "规则包实现完整的 ExpertSystem 接口。\n"}
            ),
        ),
        (
            "V5 a missing surface fails",
            "cannot be read",
            lambda t: _fixture(t, drop=("docs/sphinx/source/framework/engines.rst",)),
        ),
        ("an unknown mode fails", "neither", with_doc(mode="both")),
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
        print(f"[interface] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    engines = doc.get("engines") or []
    print(
        f"[interface] ok mode={doc.get('mode')} ({len(engines)} engine(s), "
        f"{len(doc.get('surfaces') or [])} surface(s) reconciled)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
