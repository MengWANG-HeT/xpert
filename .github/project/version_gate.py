#!/usr/bin/env python3
"""xpert version gate — one release number, and every surface that states it.

`metadata.json` says `0.1.0`. So did four other places, and nothing compared them. The failure
this gate exists for is not a typo; it is the shape of the release:

* `src/version.c` returns a literal, so the library reports a version derived from nothing.
  `xpert_api.h:11` carries a `@warning` saying exactly that, which is the documentation
  admitting the defect rather than a mechanism preventing it.
* `.github/misc/.releaserc.json` rewrites `metadata.json`'s `version` **and nothing else**, so
  the first `feat`/`fix` release moves one number and leaves the other three behind.
* `doc_versions` decides which directory the Doxygen manual is built into and which version
  `docs/sphinx/source/conf.py` names in the page title. With `version` ahead of it,
  `_allocate_doc_version` picks the nearest published entry at or below, so the site keeps
  announcing the old number while the library reports the new one.
* A repository with no tag at all has semantic-release force its first release to `1.0.0`,
  whatever `metadata.json` says (`.github/skills/het-release/SKILL.md`, Baseline Tag).

Measured on 2026-12-10, before this file: `git tag --list` was empty, `doc_versions` was
`["0.1.0"]`, `src/version.c` returned `"0.1.0"`, and no gate in this directory read any of it.

  V1  `version` is `X.Y.Z`; `doc_versions` is a non-empty list of the same shape; and the
      highest published entry **is** `version`. That last equality is what makes the Sphinx
      allocator's answer exact rather than approximate, and what keeps the Doxygen manual out
      of a directory named after a version nobody claims
  V2  the literal `xpert_version_string()` returns equals `version`. Read out of the source by
      pattern, so there is no second list to hold in step
  V3  every `@since` under `doc_doxygen_folders` is `X.Y.Z` and at or below the highest
      published entry. Eight blocks once said `@since 1.0` for a version never published; this
      rule is what would have said so
  V4  every hand-typed release claim equals `version`: the `--requires=xpert/<ver>` a reader is
      told to install, and the `version_string() == "<ver>"` an assertion pins. Both are found
      by pattern rather than by a declared list, and each pattern must still find something --
      a rule whose input has been deleted would otherwise report coverage it no longer has
  V5  with `workflow_triggers.release` on, a tag `v<version>` exists. A shallow clone abstains
      with the reason instead of claiming the tag is missing

What this gate deliberately does **not** couple: `include/xpert/examples/*.hpp` carry
`m.version = "0.1.0"`, which is a pack's own version and a different axis; binding it to the
library version would make a domain's identifier move whenever the library does. It is counted
in the output, not gated. `XPERT_ABI_VERSION` is a third axis with no stated derivation --
`100` reads as both `minor*100+patch` and `major*10000+minor*100+patch` -- so it is printed,
not guessed at.

The release automation is printed on every run, because it is the one hole this gate cannot
close without forking template surface: `prepareCmd` syncs `version` only, and the release
commit carries `[skip ci]`, so this gate sees the drift on the next push rather than in the
commit that caused it. `exit` for that print is written where it is printed.
"""

from __future__ import annotations

import json
import pathlib
import re
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "metadata.json"
RELEASERC = pathlib.Path(".github") / "misc" / ".releaserc.json"
VERSION_C = "src/version.c"
SEMVER = re.compile(r"^\d+\.\d+\.\d+$")
SINCE = re.compile(r"@since\s+(\S+)")
RETURNED = re.compile(r'xpert_version_string\s*\([^)]*\)\s*\{\s*return\s+"([^"]+)"')
CLAIMS = (
    ("install command", re.compile(r"--requires=xpert/(\d+\.\d+\.\d+)")),
    ("asserted string", re.compile(r'version_string\(\)\s*==\s*"(\d+\.\d+\.\d+)"')),
)


def _tuples(version: str) -> tuple:
    parts = [int(_) for _ in version.split(".")]
    return tuple(parts + [0] * (3 - len(parts)))


def _load(root: pathlib.Path):
    path = root / DATA
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{DATA} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{DATA} does not parse: {exc}"


def _tracked(root: pathlib.Path) -> tuple[list[str] | None, str]:
    """Tracked files only: a claim in an untracked scratch file is not a claim this repository makes."""
    done = subprocess.run(
        ["git", "ls-files", "-z"], cwd=root, capture_output=True, text=True, check=False
    )
    if done.returncode != 0:
        return (
            None,
            f"git ls-files failed in {root}: {(done.stderr or '').strip()[:160]}",
        )
    return [name for name in done.stdout.split("\0") if name], ""


def _doc_files(root: pathlib.Path, meta: dict) -> list[pathlib.Path]:
    suffixes = {"." + str(s).lstrip(".") for s in meta.get("doc_doxygen_suffix") or []}
    found = []
    for folder in meta.get("doc_doxygen_folders") or []:
        base = root / str(folder)
        if not base.is_dir():
            continue
        found.extend(
            p for p in sorted(base.rglob("*")) if p.is_file() and p.suffix in suffixes
        )
    return found


def _tag_state(root: pathlib.Path) -> tuple[set[str] | None, str]:
    shallow = subprocess.run(
        ["git", "rev-parse", "--is-shallow-repository"],
        cwd=root,
        capture_output=True,
        text=True,
        check=False,
    )
    if shallow.returncode == 0 and shallow.stdout.strip() == "true":
        return (
            None,
            "this clone is shallow, so its tag list says nothing about the remote",
        )
    done = subprocess.run(
        ["git", "tag", "--list"], cwd=root, capture_output=True, text=True, check=False
    )
    if done.returncode != 0:
        return None, f"git tag --list failed: {(done.stderr or '').strip()[:160]}"
    return {line.strip() for line in done.stdout.splitlines() if line.strip()}, ""


def check(root: pathlib.Path) -> tuple[list[str], list[str]]:
    failures: list[str] = []
    facts: list[str] = []
    meta, err = _load(root)
    if err:
        return [err], facts

    version = str(meta.get("version") or "")
    published = [str(_) for _ in meta.get("doc_versions") or []]

    # --- V1 -----------------------------------------------------------------
    if not SEMVER.match(version):
        failures.append(
            f"V1 {DATA} version {version!r} is not X.Y.Z, so no surface can agree with it"
        )
    if not published:
        failures.append(
            f"V1 {DATA} doc_versions is empty: the manual would be built for no version at all"
        )
    bad = [entry for entry in published if not SEMVER.match(entry)]
    if bad:
        failures.append(f"V1 doc_versions entries {bad} are not X.Y.Z")
    if (
        SEMVER.match(version)
        and published
        and not bad
        and max(published, key=_tuples) != version
    ):
        failures.append(
            f"V1 doc_versions publishes up to {max(published, key=_tuples)} while version is {version}: "
            f"the docs would be built into v{max(published, key=_tuples)} and the page title would name it, "
            f"because docs/sphinx/source/conf.py picks the nearest entry at or below the release"
        )

    # --- V2 -----------------------------------------------------------------
    source = root / VERSION_C
    if not source.is_file():
        failures.append(
            f"V2 {VERSION_C} is missing, so the library's own version claim is unchecked"
        )
    else:
        match = RETURNED.search(source.read_text(encoding="utf-8"))
        if match is None:
            failures.append(
                f'V2 {VERSION_C}: no `xpert_version_string(...) {{ return "..." }}` found, so the literal '
                f"the library reports could not be read -- rewrite this rule rather than loosening it"
            )
        elif match.group(1) != version:
            failures.append(
                f"V2 {VERSION_C}:{source.read_text(encoding='utf-8')[: match.start()].count(chr(10)) + 1} returns "
                f"{match.group(1)!r} while {DATA} says {version!r}: the library reports a version it is not"
            )

    # --- V3 -----------------------------------------------------------------
    doc_files = _doc_files(root, meta)
    if not doc_files:
        failures.append(
            "V3 no documentation source found, so no @since stamp was compared"
        )
    highest = max(published, key=_tuples) if published and not bad else version
    stamps = 0
    for path in doc_files:
        rel = path.relative_to(root).as_posix()
        for number, line in enumerate(
            path.read_text(encoding="utf-8", errors="ignore").splitlines(), 1
        ):
            stamp = SINCE.search(line)
            if stamp is None:
                continue
            stamps += 1
            value = stamp.group(1)
            if not SEMVER.match(value):
                failures.append(
                    f"V3 {rel}:{number} stamps @since {value!r}, which is not X.Y.Z"
                )
            elif SEMVER.match(highest) and _tuples(value) > _tuples(highest):
                failures.append(
                    f"V3 {rel}:{number} stamps @since {value} above the highest published version {highest}: "
                    f"the block claims a release that does not exist"
                )
    facts.append(f"V3 {stamps} @since stamp(s) compared against {highest}")

    # --- V4 -----------------------------------------------------------------
    tracked, why = _tracked(root)
    if tracked is None:
        failures.append(f"V4 the files to scan could not be listed: {why}")
    else:
        for label, pattern in CLAIMS:
            found = 0
            for rel in tracked:
                path = root / rel
                try:
                    text = path.read_text(encoding="utf-8", errors="ignore")
                except OSError:
                    continue
                for match in pattern.finditer(text):
                    found += 1
                    if match.group(1) != version:
                        line = text.count("\n", 0, match.start()) + 1
                        failures.append(
                            f"V4 {rel}:{line} states {match.group(1)!r} as the {label} while {DATA} says "
                            f"{version!r}: a reader following it gets a version this project did not publish"
                        )
            if found == 0:
                failures.append(
                    f"V4 no {label} found by {pattern.pattern!r}: this rule checked nothing, which reads as "
                    f"coverage that is not there"
                )
            else:
                facts.append(f"V4 {found} {label} claim(s) compared")

    # --- V5 -----------------------------------------------------------------
    if not (meta.get("workflow_triggers") or {}).get("release"):
        facts.append(
            "V5 release is switched off in workflow_triggers, so no baseline tag is required"
        )
    else:
        tags, why = _tag_state(root)
        if tags is None:
            facts.append(f"V5 SKIP the baseline tag was not checked: {why}")
        elif f"v{version}" not in tags:
            failures.append(
                f"V5 no tag v{version} for the declared version: with no tag at all semantic-release forces "
                f"its first release to 1.0.0 whatever {DATA} says, and a reader gets a tag that disagrees "
                f"with every surface this gate compares"
            )
        else:
            facts.append(f"V5 baseline tag v{version} exists")

    facts.extend(_not_gated(root, meta))
    return failures, facts


def _not_gated(root: pathlib.Path, meta: dict) -> list[str]:
    """The axes this gate prints rather than compares, so a reader knows what it did not check."""
    facts: list[str] = []
    types_header = root / "include" / "xpert" / "api" / "xpert_types.h"
    if types_header.is_file():
        abi = re.search(
            r"#define\s+XPERT_ABI_VERSION\s+(\S+)",
            types_header.read_text(encoding="utf-8"),
        )
        if abi:
            facts.append(
                f"not gated: XPERT_ABI_VERSION is {abi.group(1)}, a separate number whose derivation is "
                f"written down nowhere, so it is printed rather than guessed at"
            )
    version = str(meta.get("version") or "")
    packed = 0
    for path in sorted((root / "include" / "xpert" / "examples").rglob("*.hpp")):
        packed += len(
            re.findall(
                rf'version\s*=\s*"{re.escape(version)}"',
                path.read_text(encoding="utf-8", errors="ignore"),
            )
        )
    if packed:
        facts.append(
            f"not gated: {packed} pack manifest(s) set their own version to {version}; a pack's version is "
            f"its own axis and is not made to move with the library"
        )
    conf = RELEASERC
    if (root / conf).is_file():
        try:
            text = json.dumps(json.loads((root / conf).read_text(encoding="utf-8")))
        except (OSError, json.JSONDecodeError):
            text = ""
        if text and "doc_versions" not in text:
            facts.append(
                "not gated: the release automation rewrites metadata.json's version only -- doc_versions and "
                f"{VERSION_C} are synced by hand, and the release commit carries [skip ci], so this gate sees "
                "the drift on the next push rather than in the commit that caused it. exit: fork "
                f"{conf.as_posix()} so prepareCmd writes all three, which spends a tolerated budget slot"
            )
    return facts


# ---------------------------------------------------------------------------
# --selftest
# ---------------------------------------------------------------------------

SOURCE = 'const char *xpert_version_string(void) {{ return "{version}"; }}\n'
STAMPED = "/*! @file a.hpp\n * @since {stamp}\n */\n"
CLAIM = "conan install --requires=xpert/{claim}\n"


def _fixture(
    root: pathlib.Path,
    version="0.1.0",
    published=("0.1.0",),
    stamp="0.1.0",
    claim="0.1.0",
    returned=None,
    tags=("v0.1.0",),
    release=True,
    shallow=False,
):
    meta = {
        "version": version,
        "doc_versions": list(published),
        "doc_doxygen_folders": ["include"],
        "doc_doxygen_suffix": ["hpp"],
        "workflow_triggers": {"release": release},
    }
    (root / ".github" / "misc").mkdir(parents=True, exist_ok=True)
    (root / ".github" / "project").mkdir(parents=True, exist_ok=True)
    (root / "src").mkdir(parents=True, exist_ok=True)
    (root / "include").mkdir(parents=True, exist_ok=True)
    (root / "docs" / "sphinx" / "source").mkdir(parents=True, exist_ok=True)
    (root / "metadata.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    (root / ".github" / "misc" / ".releaserc.json").write_text(
        json.dumps(
            {
                "plugins": [
                    ["@semantic-release/exec", {"prepareCmd": 'node -e "version"'}]
                ]
            }
        ),
        encoding="utf-8",
    )
    (root / "src" / "version.c").write_text(
        SOURCE.format(version=version if returned is None else returned),
        encoding="utf-8",
    )
    (root / "include" / "a.hpp").write_text(
        STAMPED.format(stamp=stamp), encoding="utf-8"
    )
    (root / "docs" / "sphinx" / "source" / "install.rst").write_text(
        CLAIM.format(claim=claim), encoding="utf-8"
    )
    (root / "test_package").mkdir(parents=True, exist_ok=True)
    (root / "test_package" / "binding_test.py").write_text(
        f'assert xpert.version_string() == "{version}"\n', encoding="utf-8"
    )
    subprocess.run(["git", "init", "-q"], cwd=root, check=False)
    subprocess.run(["git", "add", "-A"], cwd=root, capture_output=True, check=False)
    # A tag needs a commit to point at; without one `git tag` fails and the clean fixture would
    # report the tag missing, which is the fixture's bug rather than the rule's finding.
    subprocess.run(
        [
            "git",
            "-c",
            "user.name=t",
            "-c",
            "user.email=t@t",
            "commit",
            "-qm",
            "fixture",
        ],
        cwd=root,
        capture_output=True,
        check=False,
    )
    for tag in tags:
        subprocess.run(
            ["git", "-c", "user.name=t", "-c", "user.email=t@t", "tag", tag],
            cwd=root,
            capture_output=True,
            check=False,
        )
    if shallow:
        (root / ".git" / "shallow").write_text("0" * 40 + "\n", encoding="utf-8")


def _expect(name: str, marker: str | None, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="version-"))
    try:
        builder(tmp)
        failures, _ = check(tmp)
    finally:
        import shutil

        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if marker is None else repr(marker)}")
        for failure in failures:
            print(f"        got: {failure}")
    return hit


def selftest() -> int:
    cases = [
        ("a tree where all five surfaces agree passes", None, lambda r: _fixture(r)),
        (
            "a bare version is not X.Y.Z fails",
            "V1",
            lambda r: _fixture(r, version="0.1"),
        ),
        ("an empty doc_versions fails", "V1", lambda r: _fixture(r, published=())),
        (
            "doc_versions behind version fails",
            "V1",
            lambda r: _fixture(
                r, version="0.2.0", published=("0.1.0",), stamp="0.1.0", claim="0.2.0"
            ),
        ),
        (
            "the library reporting another version fails",
            "V2",
            lambda r: _fixture(r, returned="0.0.9"),
        ),
        (
            "a missing version.c fails",
            "V2",
            lambda r: (_fixture(r), (r / "src" / "version.c").unlink()),
        ),
        (
            "@since above the published set fails",
            "V3",
            lambda r: _fixture(r, stamp="1.0"),
        ),
        ("@since that is not X.Y.Z fails", "V3", lambda r: _fixture(r, stamp="0.1")),
        ("a stale install command fails", "V4", lambda r: _fixture(r, claim="0.0.9")),
        (
            "an install command that vanished fails",
            "V4",
            lambda r: (
                _fixture(r),
                (r / "docs" / "sphinx" / "source" / "install.rst").write_text(
                    "", encoding="utf-8"
                ),
            ),
        ),
        ("a missing baseline tag fails", "V5", lambda r: _fixture(r, tags=())),
        (
            "a shallow clone abstains instead of failing",
            None,
            lambda r: _fixture(r, tags=(), shallow=True),
        ),
        (
            "release off needs no tag",
            None,
            lambda r: _fixture(r, tags=(), release=False),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, facts = check(root)
    for fact in facts:
        print(f"[version] {fact}")
    if failures:
        print(f"[version] FAIL {len(failures)} problem(s)")
        for failure in failures:
            print(f"  - {failure}")
        return 1
    print("[version] ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
