#!/usr/bin/env python3
"""xpert waiver gate — an exemption is a claim, and a claim needs a why and an exit.

clang-tidy is silenced by a comment. Nothing checked the comments, so this tree carried
four exemptions and one of them was bare:

    src/platform/clock.cpp:4  #define _POSIX_C_SOURCE 200809L // NOLINT(...)

The reason for that one is real and good -- POSIX requires the feature-test macro before
any system header -- but it lived in nobody's file, so the next person to read the line saw
an exemption with no argument behind it. Three of the four had a reason; one did not, and
no gate could tell the difference (I34).

  W1  every exemption carries a reason, and the reason is longer than the check it excuses.
      The rule is a length, not a semantic judgement: it catches the empty comment and the
      comment that only repeats the check name, which is the shape a rushed exemption takes
  W2  every check name in an exemption is one clang-tidy actually has. A misspelled check
      does not fail -- clang-tidy never suppresses it, the diagnostic still fires or the
      exemption silently does nothing -- so the typo is invisible exactly where it matters.
      Verified against `clang-tidy --list-checks`, and it abstains with a count when the
      binary is absent rather than guessing from a list that would rot. In CI the binary is
      there because `ci.sh` runs `provision.py` first and that script fails if its install
      does not land on PATH, so an abstention in the pipeline means the inventory lost its
      route, not that this rule is idle
  W3  every exemption is registered in waivers.json with a why and an exit. The exit is a
      condition, not a date: an exemption with no way out is a permanent hole
  W4  every registered waiver still names an exemption that exists. Deleting the code and
      keeping the registry is how a registry starts describing a tree that is not here
  W5  only tracked files are scanned, and the exemptions that were skipped are counted, so
      parking code under a gitignored path to escape this gate is a number and not silence

W2 is the one that pays for the gate. A wrong check name is a dud: the code looks guarded,
the reviewer reads a check name they recognise, and the diagnostic it was meant to silence
is still there -- or worse, the exemption was never doing anything and everyone believed it.
"""

from __future__ import annotations

import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "waivers.json"

# `NOLINT`, `NOLINTNEXTLINE`, `NOLINTBEGIN` and `NOLINTEND`, each optionally carrying a
# comma-separated list of check names. Everything after the list is the reason.
MARK = re.compile(r"NOLINT(?:NEXTLINE|BEGIN|END)?(?:\s*\(([^)]*)\))?(.*)")
# What may precede a reason before the prose starts: `:`, `-`, `--`, `//`.
REASON_LEAD = re.compile(r"^[\s:\-/*]+")
REASON_TAIL = re.compile(r"[\s*/\-]+$")
MIN_REASON = 10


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


def _tracked(root: pathlib.Path, suffixes: list[str]) -> tuple[list[str], str | None]:
    """Tracked files with a scanned suffix, plus the reason the list may be unavailable."""
    try:
        out = subprocess.run(
            ["git", "ls-files", "--cached", "--others", "--exclude-standard"],
            cwd=root, capture_output=True, text=True, check=True,
        ).stdout
    except (OSError, subprocess.CalledProcessError) as exc:
        return [], f"W5 `git ls-files` did not run ({exc.__class__.__name__}); nobody can say which files are shipped"
    files = [line for line in out.splitlines() if line.strip()]
    return [f for f in files if pathlib.Path(f).suffix in suffixes], None


def _all_sources(root: pathlib.Path, suffixes: list[str]) -> list[str]:
    """Every file on disk with a scanned suffix, tracked or not -- only for the count."""
    found = []
    for path in root.rglob("*"):
        if not path.is_file() or path.suffix not in suffixes:
            continue
        parts = set(path.relative_to(root).parts)
        if ".git" in parts or "__pycache__" in parts:
            continue
        found.append(path.relative_to(root).as_posix())
    return found


def _exemptions(text: str, rel: str, skip_paths: list[str]) -> list[dict]:
    """One record per exemption in a file: where, which checks, and what follows."""
    out = []
    for number, line in enumerate(text.splitlines(), 1):
        for match in MARK.finditer(line):
            if any(rel == skip or rel.startswith(skip.rstrip("/") + "/") for skip in skip_paths):
                continue
            names = [n.strip() for n in (match.group(1) or "").split(",") if n.strip()]
            out.append({
                "file": rel,
                "line": number,
                "checks": names,
                "reason": (match.group(2) or "").strip(),
                "text": line.strip(),
            })
    return out


def _clean_reason(reason: str) -> str:
    """The prose after the exemption, without the sigils that introduce it."""
    return REASON_TAIL.sub("", REASON_LEAD.sub("", reason)).strip()


def _w1(records: list[dict]) -> list[str]:
    failures = []
    for rec in records:
        prose = _clean_reason(rec["reason"])
        # A reason that only repeats the check names is not a reason.
        residue = prose
        for name in rec["checks"]:
            residue = residue.replace(name, "")
        residue = re.sub(r"[\s,;:\-/*()`]+", "", residue)
        if len(residue) < MIN_REASON:
            failures.append(
                f"W1 {rec['file']}:{rec['line']} exempts "
                f"({', '.join(rec['checks']) or 'everything'}) with no reason: "
                f"{rec['text'][:70]!r}. Say why the rule does not apply, and what would "
                f"remove the exemption."
            )
    return failures


def _available_checks() -> tuple[set[str] | None, str | None]:
    """The check names clang-tidy really has, or None when no binary answers."""
    binary = shutil.which("clang-tidy")
    if binary is None:
        return None, "clang-tidy is not on PATH"
    try:
        out = subprocess.run(
            [binary, "--list-checks", "--checks=*"],
            capture_output=True, text=True, check=True, timeout=120,
        ).stdout
    except (OSError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as exc:
        return None, f"`clang-tidy --list-checks` did not answer ({exc.__class__.__name__})"
    names = {line.strip() for line in out.splitlines() if line.startswith("    ")}
    if not names:
        return None, "`clang-tidy --list-checks` printed no checks"
    return names, None


def _match(name: str, available: set[str], groups: set[str]) -> bool:
    """Does this NOLINT entry name something clang-tidy would recognise?"""
    if "*" in name:
        # A glob is fine as long as it reaches at least one real check.
        regex = re.compile("^" + re.escape(name).replace(r"\*", ".*") + "$")
        return any(regex.match(candidate) for candidate in available)
    return name in available or name in groups


def _w2(records: list[dict], doc: dict, available: set[str] | None) -> list[str]:
    if available is None:
        return []
    groups = {str(g) for g in (doc.get("check_names") or {}).get("groups") or []}
    failures = []
    for rec in records:
        for name in rec["checks"]:
            if not _match(name, available, groups):
                failures.append(
                    f"W2 {rec['file']}:{rec['line']} exempts {name!r}, which clang-tidy does "
                    f"not have. A misspelled check suppresses nothing and looks like it does."
                )
    return failures


def _key(file: str, check: str) -> tuple[str, str]:
    return (file, check)


def _w3(records: list[dict], waivers: list[dict]) -> list[str]:
    registered = {
        _key(str(w.get("file") or ""), str(c))
        for w in waivers
        for c in (w.get("checks") or [])
    }
    failures = []
    seen = set()
    for rec in records:
        for name in rec["checks"] or [""]:
            key = _key(rec["file"], name)
            if key in registered or key in seen:
                seen.add(key)
                continue
            seen.add(key)
            failures.append(
                f"W3 {rec['file']}:{rec['line']} exempts {name or 'everything'} but no "
                f"waivers.json entry names it. Register it with a why and an exit."
            )
    return failures


def _w4(records: list[dict], waivers: list[dict], root: pathlib.Path) -> list[str]:
    present = {_key(r["file"], c) for r in records for c in r["checks"] or [""]}
    failures = []
    for waiver in waivers:
        ident = str(waiver.get("id") or "?")
        rel = str(waiver.get("file") or "")
        checks = [str(c) for c in waiver.get("checks") or []]
        for field in ("why", "exit"):
            if not str(waiver.get(field) or "").strip():
                failures.append(f"W4 waiver {ident!r} has no {field!r}; an exemption with no way out is permanent")
        if not (root / rel).is_file():
            failures.append(f"W4 waiver {ident!r} names {rel!r}, which is not a file in the tree")
            continue
        if not checks:
            failures.append(f"W4 waiver {ident!r} names no check")
            continue
        for check in checks:
            if _key(rel, check) not in present:
                failures.append(
                    f"W4 waiver {ident!r} outlived its exemption: {rel} no longer exempts "
                    f"{check!r}. Delete the entry so the registry keeps meaning."
                )
    return failures


_AUTO = object()


def check(root: pathlib.Path, *, available=_AUTO) -> tuple[list[str], dict]:
    """Findings, plus the numbers the summary line reports.

    `available` is injectable so the selftest can exercise W2 without a clang-tidy binary.
    The first version of that fixture let `check` find its own binary, and on a machine
    without one it passed by testing nothing -- the fixture asserted on a rule that had
    abstained. A precondition that is not met makes the assertion true for the wrong reason.
    """
    doc, err = _load(root)
    if err:
        return [err], {}
    scan = doc.get("scan") or {}
    suffixes = [str(s) for s in scan.get("suffixes") or []]
    skip_paths = [str(p) for p in scan.get("skip_paths") or []]

    tracked, list_err = _tracked(root, suffixes)
    failures = [list_err] if list_err else []

    records: list[dict] = []
    for rel in tracked:
        try:
            text = (root / rel).read_text(encoding="utf-8", errors="replace")
        except OSError as exc:
            failures.append(f"W5 {rel}: cannot be read: {exc}")
            continue
        records.extend(_exemptions(text, rel, skip_paths))

    waivers = doc.get("waivers") or []
    failures.extend(_w1(records))
    if available is _AUTO:
        available, why_not = _available_checks()
    else:
        why_not = "injected by the caller" if available is None else ""
    failures.extend(_w2(records, doc, available))
    failures.extend(_w3(records, waivers))
    failures.extend(_w4(records, waivers, root))

    everything = _all_sources(root, suffixes)
    skipped = [rel for rel in everything if rel not in set(tracked)]
    notes = {
        "records": len(records),
        "waivers": len(waivers),
        "skipped": len(skipped),
        "w2": (
            f"check names compared against {len(available)} from clang-tidy --list-checks"
            if available is not None
            else f"ABSTAINED, W2 did not run ({why_not})"
        ),
        "w2_abstained": available is None,
    }
    return failures, notes


# --- selftest -------------------------------------------------------------

SOURCE = """\
#define VERSION 1 // NOLINT(cppcoreguidelines-macro-usage): C has no constexpr
int f() {
    return 1; // NOLINT(performance-enum-size): a C enum has no base type
}
"""

# The check names the fixtures compare against. Injected rather than discovered: a fixture
# that asks the machine for clang-tidy proves only that this machine has one.
_CHECKS = {
    "cppcoreguidelines-macro-usage",
    "performance-enum-size",
    "performance-inefficient-string-concatenation",
}

WAIVER = {
    "id": "version-macro",
    "file": "src/a.cpp",
    "checks": ["cppcoreguidelines-macro-usage"],
    "why": "C has no constexpr",
    "exit": "when the header stops being C",
}


def _fixture(root: pathlib.Path, *, source=SOURCE, waivers=None, doc=None, extra=None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    data = {
        "schema": 1,
        "scan": {"suffixes": [".c", ".cpp", ".h", ".hpp"], "skip_paths": ["workspace"]},
        "check_names": {"groups": ["cppcoreguidelines", "performance"]},
        "waivers": waivers if waivers is not None else [
            WAIVER,
            {
                "id": "enum-size",
                "file": "src/a.cpp",
                "checks": ["performance-enum-size"],
                "why": "a C enum has no base type",
                "exit": "when the floor reaches C23",
            },
        ],
    }
    if doc is not None:
        data.update(doc)
    (project / CONFIG).write_text(json.dumps(data, indent=2), encoding="utf-8")

    (root / "src").mkdir(parents=True, exist_ok=True)
    (root / "src" / "a.cpp").write_text(source, encoding="utf-8")
    if extra:
        for rel, body in extra.items():
            path = root / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding="utf-8")

    # `git ls-files --others --exclude-standard` needs a repository to answer; without one
    # W5 would fire on every fixture and hide the rule under test. The ignore rule matters
    # too: a file is outside the tracked set because something ignores it, and without one
    # `--others` lists it, the skip count stays 0, and the fixture models a tree where
    # workspace/ is tracked -- which is not this repository.
    (root / ".gitignore").write_text("workspace/\n", encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=root, check=True)
    return root


def _expect(name: str, marker: str, builder, available=_AUTO) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="waiver-"))
    try:
        builder(tmp)
        failures, notes = check(tmp, available=available)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if marker.startswith("skipped="):
        want = int(marker.split("=", 1)[1])
        hit = notes.get("skipped") == want and not failures
        if not hit:
            print(f"        got skipped={notes.get('skipped')!r}, failures={failures}")
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        return hit
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def selftest() -> int:
    print("waiver_gate selftest")
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "W1 an exemption with no reason fails",
            "with no reason",
            lambda t: _fixture(t, source="int x; // NOLINT(performance-enum-size)\n"),
        ),
        (
            "W1 a reason that only repeats the check name fails",
            "with no reason",
            lambda t: _fixture(
                t, source="int x; // NOLINT(performance-enum-size): performance-enum-size\n"
            ),
        ),
        (
            "W1 a bare NOLINT with no reason fails",
            "exempts everything",
            lambda t: _fixture(t, source="int x; // NOLINT\n"),
        ),
        (
            "W1 a bare NOLINT with a reason passes",
            "",
            lambda t: _fixture(
                t,
                source="int x; // NOLINT: the whole line is generated by a tool\n",
                waivers=[
                    {**WAIVER, "checks": [""]},
                ],
            ),
        ),
        (
            "W2 a misspelled check name fails",
            "clang-tidy does not have",
            lambda t: _fixture(
                t,
                source="int x; // NOLINT(performance-enum-sizee): a C enum has no base type\n",
                waivers=[{**WAIVER, "checks": ["performance-enum-sizee"]}],
            ),
            _CHECKS,
        ),
        (
            "W2 a real check name passes",
            "",
            lambda t: _fixture(t, source="int x; // NOLINT(performance-enum-size): a C enum has no base type\n",
                               waivers=[{**WAIVER, "checks": ["performance-enum-size"]}]),
            _CHECKS,
        ),
        (
            "W2 a glob reaching a real check is not a typo",
            "",
            lambda t: _fixture(
                t,
                source="int x; // NOLINT(performance-*): the generated header is not ours\n",
                waivers=[{**WAIVER, "checks": ["performance-*"]}],
            ),
            _CHECKS,
        ),
        (
            "W2 a glob reaching nothing is a typo",
            "clang-tidy does not have",
            lambda t: _fixture(
                t,
                source="int x; // NOLINT(performancez-*): the generated header is not ours\n",
                waivers=[{**WAIVER, "checks": ["performancez-*"]}],
            ),
            _CHECKS,
        ),
        (
            "W2 abstains rather than guessing when no binary answers",
            "",
            lambda t: _fixture(t),
            None,
        ),
        (
            "W3 an exemption nobody registered fails",
            "no waivers.json entry names it",
            lambda t: _fixture(t, waivers=[WAIVER]),
        ),
        (
            "W4 a waiver whose exemption is gone fails",
            "outlived its exemption",
            lambda t: _fixture(
                t,
                source="#define V 1 // NOLINT(cppcoreguidelines-macro-usage): C has no constexpr\n",
                waivers=[
                    WAIVER,
                    {
                        "id": "enum-size",
                        "file": "src/a.cpp",
                        "checks": ["performance-enum-size"],
                        "why": "a C enum has no base type",
                        "exit": "when the floor reaches C23",
                    },
                ],
            ),
        ),
        (
            "W4 a waiver naming a file that is not there fails",
            "is not a file in the tree",
            lambda t: _fixture(
                t,
                waivers=[WAIVER, {**WAIVER, "id": "ghost", "file": "src/gone.cpp"}],
            ),
        ),
        (
            "W4 a waiver with no exit fails",
            "an exemption with no way out is permanent",
            lambda t: _fixture(
                t,
                source="#define V 1 // NOLINT(cppcoreguidelines-macro-usage): C has no constexpr\n",
                waivers=[{**WAIVER, "exit": ""}],
            ),
        ),
        (
            "W5 an exemption under a skipped path is not scanned",
            "",
            lambda t: _fixture(
                t,
                extra={"workspace/vendor/lib.hpp": "int x; // NOLINT\n"},
            ),
        ),
        (
            "W5 a skipped file is still counted",
            "skipped=1",
            lambda t: _fixture(t, extra={"workspace/vendor/lib.hpp": "int x; // NOLINT\n"}),
        ),
        (
            "W2 a group name is not a typo",
            "",
            lambda t: _fixture(
                t,
                source="int x; // NOLINT(cppcoreguidelines): the generated header is not ours\n",
                waivers=[{**WAIVER, "checks": ["cppcoreguidelines"]}],
            ),
        ),
    ]
    results = [_expect(*case) for case in cases]
    # A file the suffix filter does not cover must not be read at all.
    results.append(
        _expect(
            "W5 a markdown file is not scanned",
            "",
            lambda t: _fixture(t, extra={"notes.md": "NOLINT\n"}),
        )
    )
    bad = len(results) - sum(results)
    print(f"{sum(results)}/{len(results)} fixtures behaved")
    return 1 if bad else 0


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, notes = check(root)
    if failures:
        print(f"[waiver] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    print(
        f"[waiver] ok {notes['records']} exemption(s) in tracked files, all registered, "
        f"{notes['waivers']} waiver(s) still reach their exemption; {notes['w2']}"
    )
    if notes["skipped"]:
        print(
            f"[waiver] {notes['skipped']} source file(s) outside the tracked set were not "
            f"scanned (gitignored vendor/workspace); this gate does not vouch for them"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
