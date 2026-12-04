#!/usr/bin/env python3
"""xpert compliance generator — project-owned, runs on a clean checkout.

Moved out of workspace/ (gitignored) because a gate that only exists there is a gate
that never runs: on a clean clone the mirror was absent, the Sphinx extension degraded
to a notice, and the docs build stayed green (I10).

The mirror is now **tracked** at docs/sphinx/source/_data/compliance, so:
  * the Sphinx build never degrades — the data it renders is in the repository;
  * `--check` compares the tracked mirror against the single source (PackManifest);
  * `provenance.json` records the sha256 of every header the mirror was derived from,
    so a pack edit that was not re-mirrored is red even where ETL is unavailable and
    the C++ dump cannot be compiled.

Generates the tracked mirror from the single source of truth (PackManifest, in code)
plus the eight-industry registry fixed in plan §7.5.3:

  docs/sphinx/source/_data/compliance/standards.yml      # 8 industry x standard x position
  docs/sphinx/source/_data/compliance/packs/<pack>.yml   # per-pack manifest
  docs/sphinx/source/_data/compliance/sources/<pack>.yml # per-pack provenance
  docs/sphinx/source/_data/compliance/provenance.json    # sha256 of the headers it came from

The manifest side is extracted by compiling and running docs/dump_manifest.cpp next to this file
(header-only inputs, no Bayesian link). `--check` is the generator's own precondition: the mirror
exists, all eight industries are present, every pack file has a `claims:` and a `sources:` section,
each pinned header still hashes to what is recorded, and no blacklisted phrase (over-claim) appears
in the docs.

What this file does **not** do, and used to claim in this paragraph: parse the entries. It looked
for the section headings, so a claim with an empty artifact satisfied it, and the sentence above
said otherwise until G11/G16 were closed. Whether a claim's artifact resolves, is read, and carries
the number the claim states is `../provenance_gate.py` (P1-P5) — the gate with fixtures, which is
where a rule that must be able to fail belongs.

Usage:
  python3 .github/project/docs/compliance.py            # generate and commit the mirror
  python3 .github/project/docs/compliance.py --check    # what ci.sh runs
"""

from __future__ import annotations

import hashlib
import json
import re
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]
MIRROR = ROOT / "docs" / "sphinx" / "source" / "_data" / "compliance"
DOCS_SOURCE = ROOT / "docs" / "sphinx" / "source"
DUMP_CPP = ROOT / ".github" / "project" / "docs" / "dump_manifest.cpp"
CACHE = ROOT / "workspace" / "qa" / ".cache"

# Eight-industry registry (authoritative: plan §7.5.3). Order is fixed.
INDUSTRIES = [
    {"id": "appliance", "industry": "家电 (Appliance)", "standard": "IEC 60730-1:2022 Annex H / IEC 60335-1",
     "position": "recommender = Class A; limits enforced in the control layer"},
    {"id": "industrial", "industry": "工业 (Industrial)", "standard": "IEC 61508-3:2010",
     "position": "no SIL claimed; coverage / mutation evidence provided"},
    {"id": "automotive", "industry": "汽车 (Automotive)", "standard": "ISO 26262",
     "position": "no ASIL claimed; delivered in SEooC shape"},
    {"id": "machinery", "industry": "机械 (Machinery)", "standard": "ISO 13849-1:2023",
     "position": "takes no part in PL calculation"},
    {"id": "medical", "industry": "医疗 (Medical)", "standard": "IEC 62304:2006+A1:2015",
     "position": "no class declared; triage example is explicitly non-medical"},
    {"id": "railway", "industry": "轨道 (Railway)", "standard": "EN 50716:2023",
     "position": "reproducibility only, no independence"},
    {"id": "aviation", "industry": "航空 (Aviation)", "standard": "DO-178C",
     "position": "not pursued; explicitly out of scope"},
    {"id": "ai_governance", "industry": "AI 治理 (AI governance)",
     "standard": "NIST AI RMF 1.0 / ISO/IEC 42001:2023 / EU AI Act Art. 50 / ISO/IEC 25059",
     "position": "no learning by default; no AI capability claimed"},
]

# Over-claim phrases (plan §7.5.5): scanned at both CI and release level.
BLACKLIST = ["conforms to", "certified", "支持 Class", "supports Class"]

# DoD 7 says an F2 page carries no accuracy or efficacy claim, and the four phrases above cannot
# see the most likely way that happens: a page reporting a percentage accuracy for a domain
# nobody calibrated. These terms are legitimate only in a disclaimer ("no accuracy is claimed",
# "not verified accurate"), which is how every existing page uses them, so the rule is
# paragraph-level like C9: the term has to share a paragraph with a word that disclaims it. A
# qualifier list that accepted a bare "不" would pass almost any Chinese sentence, so the CJK
# side names whole disclaiming phrases instead.
QUALIFIED = ["accuracy", "accurate", "准确率", "命中率", "胜率", "efficacy"]
_DISCLAIM_EN = re.compile(r"\b(?:no|not|never|cannot|neither|nor|unsupported)\b|unverified|uncalibrated")
_DISCLAIM_CJK = ("未验证", "未标定", "不声称", "不声明", "不保证", "无法保证", "不承诺", "未证明")


def find_etl_include() -> str | None:
    cache = pathlib.Path.home() / ".conan2" / "p"
    if not cache.is_dir():
        return None
    for limits in cache.glob("**/include/etl/limits.h"):
        return str(limits.parents[1])  # .../include
    return None


def compile_dump(exe: pathlib.Path) -> None:
    etl = find_etl_include()
    if not etl:
        raise RuntimeError("ETL headers not found; run `conan create . --build=missing` first")
    cmd = ["g++", "-std=c++17", "-I", str(ROOT / "include"), "-isystem", etl,
           str(DUMP_CPP), "-o", str(exe)]
    cp = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if cp.returncode != 0:
        raise RuntimeError(f"dump_manifest compile failed:\n{cp.stderr}")


def run_dump(exe: pathlib.Path, *args: str) -> list[tuple[str, dict]]:
    out = subprocess.run([str(exe), *args], cwd=ROOT, capture_output=True, text=True)
    if out.returncode != 0:
        raise RuntimeError(f"dump_manifest run failed: {out.stderr}")
    rows = []
    for line in out.stdout.splitlines():
        if "\t" not in line:
            continue
        pack_id, _, payload = line.partition("\t")
        rows.append((pack_id, json.loads(payload)))
    return rows


def yaml_scalar(v: str) -> str:
    # Quote only when necessary (contains ':' or leading/trailing space).
    if any(ch in v for ch in (":", "#")) or v != v.strip():
        return json.dumps(v, ensure_ascii=False)
    return v


def emit_standards(dest: pathlib.Path) -> None:
    lines = ["# 8-industry standards registry (generated by gen_compliance.py; source: plan §7.5.3)",
             "industries:"]
    for ind in INDUSTRIES:
        lines.append(f"  - id: {ind['id']}")
        lines.append(f"    industry: {yaml_scalar(ind['industry'])}")
        lines.append(f"    standard: {yaml_scalar(ind['standard'])}")
        lines.append(f"    position: {yaml_scalar(ind['position'])}")
    dest.write_text("\n".join(lines) + "\n", encoding="utf-8")


CLAIM_BASIS = ROOT / ".github" / "project" / "claim-basis.json"


def safety_rendering(pack_id: str) -> str:
    """How the mirror may render this pack's safety class: `Verified` or `Declared`.

    `ClassA` is a statement about the role the recommender plays, not a certification, and the
    docs render it next to a fidelity banner. Left alone it reads as verified. A safety class
    becomes `Verified` only when some claim for this pack reaches level 4 -- runs on silicon --
    and naming a hardware instrument, which is what claim-basis.json means by level 4.

    Absent or unreadable basis is `Declared`: under-claiming is recoverable, over-claiming is
    what the blacklist and this field both exist to prevent.
    """
    try:
        doc = json.loads(CLAIM_BASIS.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return "Declared"
    for claim in doc.get("claims") or []:
        subject = claim.get("subject") or {}
        level = claim.get("level")
        if subject.get("pack") == pack_id and isinstance(level, int) and level >= 4:
            return "Verified"
    return "Declared"


def emit_pack(dest: pathlib.Path, pack_id: str, m: dict) -> None:
    lines = [f"# manifest mirror for pack '{pack_id}' (generated by gen_compliance.py)",
             f"id: {m['id']}",
             f"version: {yaml_scalar(m['version'])}",
             f"safety_class: {m['safety_class']}",
             f"fidelity: {m['fidelity']}",
             f"validity: {m['validity']}"]
    # Above the field it qualifies, and derived rather than written: claim_gate C8 refuses a
    # mirror whose stated rendering disagrees with the claims behind it.
    lines.append("evidence:")
    lines.append(f"  safety_class: {safety_rendering(str(m['id']))}")
    lines.append("standards:")
    for s in m.get("standards", []):
        lines.append(f"  - id: {s['id']}")
        lines.append(f"    title: {yaml_scalar(s['title'])}")
    lines.append("thresholds:")
    for t in m.get("thresholds", []):
        lines.append(f"  - name: {t['name']}")
        lines.append(f"    role: {t['role']}")
        lines.append(f"    learnable: {str(t['learnable']).lower()}")
    lines.append("claims:")
    for c in m.get("claims", []):
        lines.append(f"  - claim: {yaml_scalar(c['claim'])}")
        lines.append(f"    artifact: {c['artifact']}")
        lines.append(f"    falsifier: {yaml_scalar(c['falsifier'])}")
    lines.append("sources:")
    for s in m.get("sources", []):
        lines.append(f"  - id: {s['id']}")
        lines.append(f"    type: {s['type']}")
        lines.append(f"    title: {yaml_scalar(s['title'])}")
        # A vendor_manual with no address is a citation, not a source; provenance P4 refuses
        # it, and the refusal is only possible if the mirror carries the address at all.
        lines.append(f"    url: {yaml_scalar(s['url'])}")
        lines.append(f"    accessed_on: {yaml_scalar(s['accessed_on'])}")
        lines.append(f"    license_note: {yaml_scalar(s['license_note'])}")
        lines.append(f"    used_for: {yaml_scalar(s['used_for'])}")
        lines.append(f"    confidence: {s['confidence']}")
    dest.write_text("\n".join(lines) + "\n", encoding="utf-8")


def emit_sources(dest: pathlib.Path, pack_id: str, m: dict) -> None:
    lines = [f"# provenance for pack '{pack_id}' (generated by gen_compliance.py)", "sources:"]
    seen = set()
    for s in m.get("sources", []):
        if s["id"] in seen:
            continue
        seen.add(s["id"])
        lines.append(f"  - id: {s['id']}")
        lines.append(f"    type: {s['type']}")
        lines.append(f"    title: {yaml_scalar(s['title'])}")
        lines.append(f"    url: {yaml_scalar(s['url'])}")
        lines.append(f"    accessed_on: {yaml_scalar(s['accessed_on'])}")
        lines.append(f"    license_note: {yaml_scalar(s['license_note'])}")
        lines.append(f"    used_for: {yaml_scalar(s['used_for'])}")
        lines.append(f"    confidence: {s['confidence']}")
    dest.write_text("\n".join(lines) + "\n", encoding="utf-8")


def manifest_sources() -> tuple[str, ...]:
    """The pack headers, derived from the one place that registers packs.

    A second hand-kept list of headers is the accident `domain.json` exists to stop: it was
    hardcoded, so adding a domain meant remembering to edit a generator that nobody would
    notice was stale until P5 reported the mirror had drifted from a header it never pinned.
    `domain_list.hpp` already names every pack header; read it instead.
    """
    text = (ROOT / "include/xpert/pack/domain_list.hpp").read_text(encoding="utf-8")
    headers = re.findall(r'#include\s+"(xpert/examples/[^"]+)"', text)
    # manifest.hpp is not a pack, but a change to PackManifest moves every pack's fields and
    # has to invalidate the mirror too.
    return tuple(["include/xpert/pack/manifest.hpp"] + [f"include/{h}" for h in headers])


def emit_priors(dest: pathlib.Path, rows: list[tuple[str, dict]]) -> None:
    """Write the distributions the pages draw (B5).

    These numbers come from `dump_manifest --priors`, which calls the engine's own
    `infer_attribute` on an empty observation. Recomputing 1/K here would make the figure a
    second opinion about a value the engine already answers, and a page that disagrees with
    the engine is worse than no page: `conformance.hpp` asserts the same distribution is
    uniform, so a prior that drifts reds the test suite as well as this file.
    """
    doc = {"_comment": "generated by .github/project/docs/compliance.py; do not edit", "packs": {}}
    for pack_id, payload in rows:
        doc["packs"][pack_id] = payload
    dest.write_text(json.dumps(doc, indent=2, sort_keys=True, ensure_ascii=False) + "\n",
                    encoding="utf-8")


def emit_provenance(dest: pathlib.Path) -> None:
    """Record what the mirror was built from, so a pack edit that was not re-mirrored
    is detectable without a compiler (the C++ dump needs ETL; this does not)."""
    hashes = {}
    for rel in manifest_sources():
        hashes[rel] = hashlib.sha256((ROOT / rel).read_bytes()).hexdigest()
    dest.write_text(json.dumps({"source_sha256": hashes}, indent=2, sort_keys=True) + "\n",
                    encoding="utf-8")


def provenance_drift() -> list[str]:
    path = MIRROR / "provenance.json"
    if not path.is_file():
        return ["provenance.json is missing: the mirror cannot be traced to its source"]
    try:
        recorded = json.loads(path.read_text(encoding="utf-8")).get("source_sha256") or {}
    except json.JSONDecodeError as exc:
        return [f"provenance.json does not parse: {exc}"]
    problems = []
    for rel in manifest_sources():
        want = recorded.get(rel)
        if not want:
            problems.append(f"provenance.json does not record {rel}")
            continue
        if not (ROOT / rel).is_file():
            problems.append(f"{rel} is missing")
            continue
        got = hashlib.sha256((ROOT / rel).read_bytes()).hexdigest()
        if got != want:
            problems.append(
                f"{rel} changed since the mirror was generated; run "
                "`python3 .github/project/docs/compliance.py` and commit the mirror"
            )
    return problems


def generate() -> int:
    MIRROR.mkdir(parents=True, exist_ok=True)
    CACHE.mkdir(parents=True, exist_ok=True)
    exe = CACHE / "dump_manifest"
    compile_dump(exe)
    rows = run_dump(exe)

    emit_standards(MIRROR / "standards.yml")
    packs_dir = MIRROR / "packs"
    sources_dir = MIRROR / "sources"
    packs_dir.mkdir(exist_ok=True)
    sources_dir.mkdir(exist_ok=True)
    for pack_id, m in rows:
        emit_pack(packs_dir / f"{pack_id}.yml", pack_id, m)
        emit_sources(sources_dir / f"{pack_id}.yml", pack_id, m)

    emit_priors(MIRROR / "priors.json", run_dump(exe, "--priors"))

    emit_provenance(MIRROR / "provenance.json")

    print(f"compliance mirror generated: {len(rows)} pack(s), {len(INDUSTRIES)} industries")
    for pack_id, _ in rows:
        print(f"  - packs/{pack_id}.yml")
    return 0


def scan_blacklist() -> list[str]:
    hits = []
    for path in sorted(DOCS_SOURCE.rglob("*.rst")):
        text = path.read_text(encoding="utf-8")
        # Paragraph-level scan: a paragraph that demonstrates "may not say"
        # deliberately quotes the forbidden phrases, so it is not an over-claim.
        _demo_markers = ("may not say", "may not claim", "never say", "never says", "may not be said", "must not say")
        for para in text.split("\n\n"):
            low = para.lower()
            if any(k in low for k in _demo_markers):
                continue
            for phrase in BLACKLIST:
                if phrase.lower() in low:
                    hits.append(f"{path.relative_to(ROOT)}: {phrase}")
            disclaimed = bool(_DISCLAIM_EN.search(low)) or any(k in para for k in _DISCLAIM_CJK)
            if not disclaimed:
                for term in QUALIFIED:
                    if term.lower() in low:
                        hits.append(
                            f"{path.relative_to(ROOT)}: {term!r} with no disclaimer in its paragraph "
                            f"(DoD 7: an uncalibrated domain may not report accuracy)"
                        )
    return hits


def check() -> int:
    failures = []
    if not (MIRROR / "standards.yml").is_file():
        failures.append(
            f"{MIRROR.relative_to(ROOT)}/standards.yml is missing; "
            "run python3 .github/project/docs/compliance.py"
        )
    else:
        text = (MIRROR / "standards.yml").read_text(encoding="utf-8")
        for ind in INDUSTRIES:
            if f"id: {ind['id']}" not in text:
                failures.append(f"standards.yml missing industry '{ind['id']}'")

    packs_dir = MIRROR / "packs"
    if not packs_dir.is_dir():
        failures.append(f"{packs_dir.relative_to(ROOT)} is missing")
    else:
        if not list(packs_dir.glob("*.yml")):
            failures.append(f"{packs_dir.relative_to(ROOT)} has no pack mirror")
        for pack_yml in sorted(packs_dir.glob("*.yml")):
            text = pack_yml.read_text(encoding="utf-8")
            if "claims:" not in text:
                failures.append(f"{pack_yml.name}: no claims section")
            if "sources:" not in text:
                failures.append(f"{pack_yml.name}: no sources section")

    failures.extend(provenance_drift())

    priors_path = MIRROR / "priors.json"
    if not priors_path.is_file():
        failures.append(
            f"{priors_path.relative_to(ROOT)} is missing; the F2 pages draw their prior figure "
            "from it (B5), and a page without data is a page that guesses"
        )
    else:
        try:
            priors = (json.loads(priors_path.read_text(encoding="utf-8")).get("packs") or {})
        except json.JSONDecodeError as exc:
            failures.append(f"priors.json does not parse: {exc}")
            priors = {}
        for pack_yml in sorted((MIRROR / "packs").glob("*_bayes.yml")):
            pack_id = pack_yml.stem
            if pack_id not in priors:
                failures.append(
                    f"priors.json has no entry for {pack_id}; the page would draw an empty figure"
                )
                continue
            for attribute in priors[pack_id].get("attributes") or []:
                values = attribute.get("values") or []
                probs = attribute.get("probs") or []
                if len(values) != len(probs) or not values:
                    failures.append(
                        f"priors.json {pack_id}:{attribute.get('target')}: values and probs differ in length"
                    )

    bl = scan_blacklist()
    if bl:
        failures.extend(f"blacklisted phrase: {b}" for b in bl)

    if failures:
        print("[compliance] release-level check FAIL")
        for f in failures:
            print(f"  - {f}")
        return 1
    print("[compliance] release-level check OK")
    return 0


def main() -> int:
    if "--check" in sys.argv:
        return check()
    return generate()


if __name__ == "__main__":
    sys.exit(main())
