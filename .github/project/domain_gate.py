#!/usr/bin/env python3
"""xpert domain gate — one list of domains, and every surface that states it.

`include/xpert/pack/domain_list.hpp` registers the packs; the compliance mirror holds one
YAML per pack, generated from its manifest(). Nothing compared the two, and the prose
describing them was hand-written:

  * `compliance/packs.rst` said the F2 skeleton row covered "the other 9 domains (dual
    engine)" while three packs were registered and two domains were delivered (I12);
  * `README.md` read as though nine domains shipped, which is the same sentence with the
    tense removed.

  U1  both TypeLists are declared and hold at least one type, so deleting a list cannot
      read as "this method has no domains"
  U2  the mirror holds exactly one file per registered pack, both directions: a pack type
      with no mirror file is a generator that was not re-run, and a mirror file with no
      registered type is a pack that was removed but still documented
  U3  every declared surface still carries its sentence, with the counts filled from the
      source and the mirror -- a rewritten prose list is red until it is reconciled

U2 is the direction the docs gate cannot see. The docs gate pins the sha256 of each pack
header, but `domain_list.hpp` is not a pack header, so adding a type to it left both gates
green: the mirror simply described fewer domains than the code registered.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "domain.json"

TYPE = re.compile(r"^\s*(?:using\s+)?(?P<name>\w+)\s*=\s*TypeList<(?P<members>[^;]*)>", re.M)
IDENT = re.compile(r"[A-Za-z_]\w*\Z")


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


def _members(text: str, list_name: str) -> list[str] | None:
    """The type names in `using <list_name> = TypeList<...>`, or None if undeclared."""
    for match in TYPE.finditer(text):
        if match.group("name") != list_name:
            continue
        members = []
        for item in match.group("members").split(","):
            item = item.strip()
            if not item:
                continue
            if not IDENT.match(item.split("::")[-1]):
                return None
            members.append(item.split("::")[-1])
        return members
    return None


def _mirror(root: pathlib.Path, rel: str) -> list[dict]:
    """Every mirror file as {file, id, fidelity}, sorted by file name."""
    out = []
    directory = root / rel
    if not directory.is_dir():
        return out
    for path in sorted(directory.glob("*.yml")):
        row = {"file": path.name, "id": None, "fidelity": None}
        for line in path.read_text(encoding="utf-8").splitlines():
            key, _, value = line.partition(":")
            key, value = key.strip(), value.strip()
            if key in ("id", "fidelity") and value:
                row[key] = value
        out.append(row)
    return out


def _domain_of(pack_id: str, suffixes: list[str]) -> str:
    """The domain a pack belongs to, i.e. its id without the engine suffix.

    `dryer_rule` and `dryer_bayes` are one domain solved by two engines. The suffixes are
    declared in domain.json rather than hardcoded, because a rule that strips a suffix nobody
    declared would silently merge two unrelated domains.
    """
    for suffix in suffixes:
        if suffix and pack_id.endswith(suffix) and len(pack_id) > len(suffix):
            return pack_id[: -len(suffix)]
    return pack_id


def _pretty(pack_id: str) -> str:
    return pack_id.replace("_", " ")


def facts(root: pathlib.Path, doc: dict) -> tuple[dict | None, list[str]]:
    """The derived counts every surface is checked against, or the reasons it cannot be."""
    failures: list[str] = []
    source = root / str(doc.get("source") or "")
    try:
        text = source.read_text(encoding="utf-8")
    except OSError as exc:
        return None, [f"the domain list {doc.get('source')!r} cannot be read: {exc}"]

    lists = doc.get("lists") or {}
    counts = {}
    for kind, name in lists.items():
        members = _members(text, name)
        if members is None:
            failures.append(f"U1 {doc.get('source')}: `using {name} = TypeList<...>` is absent or unparsable")
            continue
        if not members:
            # An empty list would make every count below agree with zero domains.
            failures.append(f"U1 {name} is empty: a registered list must name at least one pack")
            continue
        counts[kind] = members
    if failures:
        return None, failures

    mirror = _mirror(root, str(doc.get("mirror") or ""))
    if not mirror:
        return None, [f"U2 the mirror {doc.get('mirror')!r} holds no pack file"]

    registered = sum(len(v) for v in counts.values())
    if len(mirror) != registered:
        failures.append(
            f"U2 the mirror holds {len(mirror)} pack file(s) but {registered} pack(s) are registered "
            f"({', '.join(f'{k}={len(v)}' for k, v in sorted(counts.items()))}); "
            "re-run python3 .github/project/docs/compliance.py"
        )

    ids = {row["id"] for row in mirror if row["id"]}
    if not ids:
        return None, failures + ["U2 no mirror file declares an id, so no domain can be counted"]

    # A pack id is an address: `xpert_pack_manifest_json` takes it and resolves rule packs
    # first, so two packs sharing one id leaves the second unreachable and nothing says so
    # (I28). The mirror file stem is the second address the same pack must answer to.
    duplicated = sorted({row["id"] for row in mirror if row["id"] and
                         sum(1 for r in mirror if r["id"] == row["id"]) > 1})
    if duplicated:
        failures.append(
            f"U2 {', '.join(duplicated)}: more than one mirror file declares this pack id; "
            "one id cannot address two packs, and the C ABI resolves the rule pack first"
        )
    for row in mirror:
        if row["id"] and row["file"] != f"{row['id']}.yml":
            failures.append(
                f"U2 {row['file']} declares id {row['id']!r}: the file stem and the pack id "
                "must agree, or the mirror has two names for one pack"
            )

    suffixes = [str(x) for x in (doc.get("engine_suffixes") or [])]
    domains = {_domain_of(i, suffixes) for i in ids}

    skeleton = sorted(_pretty(d) for d in domains
                      if any(r["fidelity"] == "Skeleton" for r in mirror
                             if _domain_of(str(r["id"]), suffixes) == d))
    frozen = sorted(_pretty(d) for d in domains
                    if any(r["fidelity"] == "Frozen" for r in mirror
                           if _domain_of(str(r["id"]), suffixes) == d))
    return {
        "domains": str(len(domains)),
        "packs": str(registered),
        "planned": str(doc.get("planned")),
        "skeleton": ", ".join(skeleton) or "(none declared)",
        "frozen": ", ".join(frozen) or "(none declared)",
    }, failures


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    facts_, failures = facts(root, doc)
    if facts_ is None:
        return [*failures]
    failures = list(failures)

    for surface in doc.get("surfaces") or []:
        rel = str(surface.get("path") or "")
        path = root / rel
        try:
            text = path.read_text(encoding="utf-8")
        except OSError as exc:
            failures.append(f"U3 {rel}: cannot be read: {exc}")
            continue
        for template in surface.get("must_contain") or []:
            want = template.format(**facts_)
            if want not in text:
                failures.append(f"U3 {rel}: no longer says {want!r}; the domain list is the source, this is the copy")

    return failures


# --- selftest -------------------------------------------------------------

SOURCE = """#pragma once
namespace xpert {
using RulePackList = TypeList<examples::washing_machine::WashingRulePack, examples::dryer::DryerRulePack>;
using BayesPackList = TypeList<examples::dryer::DryerBayesPack>;
} // namespace xpert
"""

# One pack id per file, matching the stem: three packs, two domains. The fixture used to
# model two files both declaring `id: dryer`, which was the shape of the defect (I28) -- a
# fixture built on the broken shape can only prove the gate accepts broken input.
MIRROR = {
    "dryer_bayes.yml": "id: dryer_bayes\nfidelity: Skeleton\n",
    "dryer_rule.yml": "id: dryer_rule\nfidelity: Skeleton\n",
    "washing_machine.yml": "id: washing_machine\nfidelity: Frozen\n",
}

README = (
    "- **Domain packs**: 已交付 2 个——洗衣机与烘干机；计划再交付 9 个 F2 域\n"
    "... the remaining 9 F2 domain packs ...\n"
)
PACKS_RST = (
    "   * - **F1 frozen**\n     - washing machine (rule engine)\n"
    "   * - **F2 skeleton**\n     - dryer (rule + Bayesian schema)\n"
)


def _fixture(root: pathlib.Path, *, source=SOURCE, mirror=None, readme=README, packs_rst=PACKS_RST, doc=None, drop=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    data = {
        "schema": 1,
        "source": "include/xpert/pack/domain_list.hpp",
        "lists": {"rule": "RulePackList", "bayes": "BayesPackList"},
        "engine_suffixes": ["_rule", "_bayes"],
        "mirror": "docs/sphinx/source/_data/compliance/packs",
        "planned": 9,
        "surfaces": [
            {
                "path": "README.md",
                "must_contain": [
                    "已交付 {domains} 个",
                    "计划再交付 {planned} 个 F2 域",
                    "the remaining {planned} F2 domain packs",
                ],
            },
            {
                "path": "docs/sphinx/source/compliance/packs.rst",
                "must_contain": ["{frozen} (rule engine)", "{skeleton} (rule + Bayesian schema)"],
            },
        ],
    }
    (project / CONFIG).write_text(json.dumps(doc if doc is not None else data, ensure_ascii=False), encoding="utf-8")

    src = root / "include/xpert/pack/domain_list.hpp"
    src.parent.mkdir(parents=True, exist_ok=True)
    src.write_text(source, encoding="utf-8")

    mirror_dir = root / "docs/sphinx/source/_data/compliance/packs"
    mirror_dir.mkdir(parents=True, exist_ok=True)
    for name, text in (mirror if mirror is not None else MIRROR).items():
        (mirror_dir / name).write_text(text, encoding="utf-8")

    (root / "README.md").write_text(readme, encoding="utf-8")
    rst = root / "docs/sphinx/source/compliance/packs.rst"
    rst.parent.mkdir(parents=True, exist_ok=True)
    rst.write_text(packs_rst, encoding="utf-8")
    if drop:
        (root / drop).unlink()
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="domain-"))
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
    print("domain_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "U2 two files declaring one pack id fail",
            "one id cannot address two packs",
            lambda t: _fixture(
                t,
                mirror={**MIRROR, "dryer_bayes.yml": "id: dryer_rule\nfidelity: Skeleton\n"},
            ),
        ),
        (
            "U2 a file stem that disagrees with its id fails",
            "two names for one pack",
            lambda t: _fixture(
                t,
                mirror={
                    **MIRROR,
                    "dryer_bayes.yml": "id: dryer_bayes\nfidelity: Skeleton\n",
                    "renamed.yml": "id: washing_machine\nfidelity: Skeleton\n",
                },
            ),
        ),
        (
            "two engines of one domain count as one domain",
            "",
            lambda t: _fixture(t),
        ),
        (
            "U1 an empty pack list fails",
            "must name at least one pack",
            lambda t: _fixture(
                t, source=SOURCE.replace("TypeList<examples::dryer::DryerBayesPack>", "TypeList<>")
            ),
        ),
        (
            "U1 a missing pack list fails",
            "is absent or unparsable",
            lambda t: _fixture(t, source=SOURCE.replace("BayesPackList =", "OtherList =")),
        ),
        (
            "U2 a registered pack with no mirror file fails",
            "re-run python3",
            lambda t: _fixture(t, mirror={k: v for k, v in MIRROR.items() if k != "dryer_bayes.yml"}),
        ),
        (
            "U2 a mirror file with no registered pack fails",
            "re-run python3",
            lambda t: _fixture(t, mirror={**MIRROR, "ghost.yml": "id: ghost\nfidelity: Skeleton\n"}),
        ),
        ("U2 an empty mirror fails", "holds no pack file", lambda t: _fixture(t, mirror={})),
        (
            "U3 README claiming nine delivered domains fails",
            "已交付 2 个",
            lambda t: _fixture(
                t,
                readme="- **Domain packs**: 已交付 9 个 F2 贯通域；the remaining 9 F2 domain packs\n",
            ),
        ),
        (
            "U3 a hand-written domain list in the fidelity table fails",
            "dryer (rule + Bayesian schema)",
            lambda t: _fixture(
                t, packs_rst=PACKS_RST.replace("dryer (rule + Bayesian schema)", "the other 9 domains")
            ),
        ),
        (
            "U3 a missing surface fails",
            "cannot be read",
            lambda t: _fixture(t, drop="docs/sphinx/source/compliance/packs.rst"),
        ),
        (
            "U3 the planned count is checked, not assumed",
            "计划再交付 9 个 F2 域",
            lambda t: _fixture(t, readme=README.replace("计划再交付 9 个", "计划再交付 8 个")),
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
        print(f"[domain] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    facts_, _ = facts(root, doc)
    print(
        f"[domain] ok {facts_['packs']} registered pack(s), {facts_['domains']} delivered domain(s), "
        f"{facts_['planned']} planned, {len(doc.get('surfaces') or [])} surface(s) reconciled"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
