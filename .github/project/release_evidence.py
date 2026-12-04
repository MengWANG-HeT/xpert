#!/usr/bin/env python3
"""Build the release evidence bundle (plan T-67).

The plan says a release must ship an evidence package, and "evidence" here means the things a
reader can check without trusting this repository's prose: what the gates said, what the claim
matrix covers, what the coverage numbers were, which pack manifests and standards the release
actually contains, and the frozen vectors the target-architecture runs replay.

The rule this script keeps, and the reason it is a script rather than a checklist: **a missing
input is printed as missing, never omitted**. A bundle that silently contains six of eight
sections looks complete and is not, which is the same defect as the audit report that drifted
inside a gitignored directory. Every section says whether it carries data or why it does not.

Contents (all optional, each reported):
  gates.txt            the project gates' own output for this commit
  claims.json          the claim matrix, generated from claim-basis.json + the pack mirror
  provenance.json      the provenance gate's verdict and counts
  coverage.json        the coverage summary the tests job produced (needs the artifact)
  packs.txt            every pack manifest the build registers, with fidelity and validity
  standards.txt        the eight-industry registry rendered from the mirror
  kat/                 the frozen KAT vectors and their checksums, so a replay can be compared
  EVIDENCE.md          the index: what is in here, what is not, and why

Usage:
    python3 .github/project/release_evidence.py --out dist [--coverage DIR] [--version X.Y.Z]
"""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
MIRROR = ROOT / "docs" / "sphinx" / "source" / "_data" / "compliance"
KAT = ROOT / "test_package" / "resources" / "kat"
PROJECT = ROOT / ".github" / "project"

SECTIONS = (
    "gates.txt",
    "claims.json",
    "provenance.json",
    "coverage.json",
    "packs.txt",
    "standards.txt",
    "kat/",
)


def _run(argv: list[str]) -> tuple[int, str]:
    try:
        proc = subprocess.run(argv, cwd=ROOT, capture_output=True, text=True, timeout=1800)
    except (OSError, subprocess.SubprocessError) as exc:
        return 2, f"could not run {' '.join(argv)}: {exc}"
    return proc.returncode, ((proc.stdout or "") + (proc.stderr or "")).strip()


def _sha256(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(65536), b""):
            digest.update(block)
    return digest.hexdigest()


def _packs() -> list[dict]:
    out = []
    for path in sorted((MIRROR / "packs").glob("*.yml")):
        entry: dict[str, str] = {"file": path.name}
        for line in path.read_text(encoding="utf-8").splitlines():
            for key in ("id", "version", "fidelity", "validity", "safety_class"):
                if line.startswith(f"{key}: "):
                    entry[key] = line.split(": ", 1)[1].strip()
        out.append(entry)
    return out


def build(out_dir: pathlib.Path, coverage_dir: pathlib.Path | None, version: str) -> tuple[pathlib.Path, list[tuple[str, str]]]:
    staging = out_dir / "evidence"
    if staging.exists():
        shutil.rmtree(staging)
    staging.mkdir(parents=True)

    notes: list[tuple[str, str]] = []

    # gates.txt: the project gates decide what "green" means for this commit.
    code, output = _run([sys.executable, str(PROJECT / "ci.sh")])
    (staging / "gates.txt").write_text(output + "\n", encoding="utf-8")
    notes.append(("gates.txt", "carried" if output else "empty: ci.sh printed nothing"))

    # claims.json: the matrix, with the verdict of the gate that polices it.
    code, output = _run([sys.executable, str(PROJECT / "claim_gate.py")])
    basis = json.loads((PROJECT / "claim-basis.json").read_text(encoding="utf-8"))
    (staging / "claims.json").write_text(
        json.dumps(
            {
                "gate_verdict": output.splitlines()[:1],
                "levels": basis.get("levels"),
                "claims": basis.get("claims"),
            },
            indent=2,
            ensure_ascii=False,
        ),
        encoding="utf-8",
    )
    notes.append(("claims.json", f"{len(basis.get('claims') or [])} claim(s)"))

    # provenance.json: what the artifacts are and what they rest on.
    code, output = _run([sys.executable, str(PROJECT / "provenance_gate.py")])
    (staging / "provenance.json").write_text(
        json.dumps({"verdict": output, "packs_in_mirror": len(_packs())}, indent=2, ensure_ascii=False),
        encoding="utf-8",
    )
    notes.append(("provenance.json", "carried with the gate's verdict"))

    # coverage.json: comes from the tests job, so it may genuinely be absent here.
    summary = None
    if coverage_dir is not None:
        for candidate in coverage_dir.rglob("coverage_summary.json"):
            summary = candidate
            break
    if summary is not None:
        shutil.copy2(summary, staging / "coverage.json")
        notes.append(("coverage.json", f"copied from {summary.relative_to(summary.parents[0]) if summary.parents else summary.name}"))
    else:
        notes.append(
            (
                "coverage.json",
                "NOT in this bundle: the coverage summary is produced by the tests job and was "
                "not passed to this one. The authoritative copy is the Coverage-report artifact "
                "of the same workflow run; the numbers are not restated here because a "
                "hand-copied figure is the thing this bundle exists to avoid.",
            )
        )

    packs = _packs()
    (staging / "packs.txt").write_text(
        "\n".join(
            f"{p.get('id', '?'):24s} {p.get('fidelity', '?'):10s} {p.get('validity', '?'):12s} "
            f"{p.get('safety_class', '?'):8s} {p.get('file')}"
            for p in packs
        )
        + "\n",
        encoding="utf-8",
    )
    notes.append(("packs.txt", f"{len(packs)} pack manifest(s)"))

    standards = MIRROR / "standards.yml"
    if standards.is_file():
        shutil.copy2(standards, staging / "standards.txt")
        notes.append(("standards.txt", "the eight-industry registry, copied verbatim"))
    else:
        notes.append(("standards.txt", "MISSING: the compliance mirror has no standards.yml"))

    if KAT.is_dir():
        target = staging / "kat"
        target.mkdir()
        checksums = []
        for source in sorted(KAT.rglob("*")):
            if not source.is_file():
                continue
            rel = source.relative_to(KAT)
            dest = target / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, dest)
            checksums.append(f"{_sha256(source)}  {rel.as_posix()}")
        (target / "SHA256SUMS").write_text("\n".join(checksums) + "\n", encoding="utf-8")
        notes.append(("kat/", f"{len(checksums)} frozen vector file(s) with checksums"))
    else:
        notes.append(("kat/", "MISSING: test_package/resources/kat is not in this tree"))

    index = [
        f"# xpert {version} — release evidence",
        "",
        "Generated by `.github/project/release_evidence.py` at release time. Every section below",
        "either carries data or says why it does not; nothing is omitted silently.",
        "",
        "| Section | Status |",
        "| --- | --- |",
    ]
    index += [f"| `{name}` | {status} |" for name, status in notes]
    index += [
        "",
        "## What this bundle does not claim",
        "",
        "- **No accuracy and no field performance.** Every pack is declared `Unverified`; the",
        "  coverage numbers are code coverage, not behavioural accuracy, and no board has run a",
        "  pack, so no latency or RAM figure appears here.",
        "- **No reproducibility beyond the committed inputs.** The full parity corpus (61,172 /",
        "  91,745 cases) is generated from reference implementations that stay out of the",
        "  delivered library, so a reader can replay the committed sample and the KAT vectors,",
        "  not the larger sweeps.",
        "- **No certification.** The safety class is rendered `Declared` because no board has",
        "  measured one; `claim_gate.py` refuses a higher rendering without a hardware instrument.",
        "",
        "## How to check it",
        "",
        "```sh",
        "python3 .github/project/ci.sh          # the gates, from a clean clone",
        "python3 .github/project/claim_gate.py  # the claim matrix",
        "python3 .github/project/provenance_gate.py",
        "```",
        "",
        "The KAT vectors replay with `test_package/qemu/build_kat.sh` + `run_kat.py`, which need",
        "cross toolchains and QEMU; their checksums are in `kat/SHA256SUMS`.",
        "",
    ]
    (staging / "EVIDENCE.md").write_text("\n".join(index), encoding="utf-8")
    notes.append(("EVIDENCE.md", "this index"))

    bundle = out_dir / f"xpert-{version}-evidence.zip"
    if bundle.exists():
        bundle.unlink()
    with zipfile.ZipFile(bundle, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(staging.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(out_dir))
    return bundle, notes


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default="dist", help="where to put the zip")
    parser.add_argument("--coverage", default=None, help="directory holding coverage_summary.json")
    parser.add_argument("--version", default=None, help="release version; defaults to metadata.json")
    args = parser.parse_args(argv)

    version = args.version or json.loads((ROOT / "metadata.json").read_text(encoding="utf-8"))["version"]
    out_dir = pathlib.Path(args.out)
    if not out_dir.is_absolute():
        out_dir = ROOT / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    coverage = pathlib.Path(args.coverage) if args.coverage else None
    if coverage is not None and not coverage.is_absolute():
        coverage = ROOT / coverage

    bundle, notes = build(out_dir, coverage, version)
    for name, status in notes:
        print(f"[release-evidence] {name:18s} {status}")
    print(f"[release-evidence] {bundle} ({bundle.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
