#!/usr/bin/env python3
"""xpert scaffold gate — the template contract, with forks that are actually reproducible.

The template ships `.github/misc/scaffold_check.py`, and it cannot accept a declared
fork: `compare_tree()` reports every difference and `check_tolerated()` only appends to
that list, so the first honest edit keeps the job red forever. This project therefore
owns the contract instead, and makes the fork reproducible rather than merely declared:

  S1  every tolerated entry carries path / patch / why / exit, and names a pinned path
  S2  a tolerated path really differs from upstream — an entry that already matches is
      stale and must be deleted, or it silences the next real drift
  S3  the patch reproduces the local file: reverse-applying it to the local copy yields
      bytes whose sha256 equals the pin. A patch that no longer applies, or applies to
      something else, is a fork nobody can rebuild
  S4  tolerated count <= tolerated_budget
  S5  every pinned path exists and matches its pin, unless tolerated — this is the rule
      that turns silent template drift into a named failure

`--pin DIR` regenerates the hashes from a clean upstream checkout (`DIR` is the tree at
the pinned tag), so a deliberate template upgrade is one reviewable commit.
"""

from __future__ import annotations

import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

PROJECT = pathlib.Path(".github") / "project"
DATA = "scaffold.json"
PATHS_FILE = ".github/misc/scaffold-paths.txt"
PATCH_DIR = "patches"


def _load(root: pathlib.Path):
    path = root / PROJECT / DATA
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / DATA} is missing"
    except json.JSONDecodeError as exc:
        return None, f"{PROJECT / DATA} does not parse: {exc}"
    except OSError as exc:
        return None, f"{PROJECT / DATA} cannot be read: {exc}"


def _sha(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _reverse_patch_sha(target: pathlib.Path, rel: str, patch: pathlib.Path, workdir: pathlib.Path):
    """Apply `patch` backwards to a copy of `target`; return the resulting sha or None.

    The copy keeps `rel`'s directory layout: a patch names the file by its repository
    path, so flattening it to a bare filename makes every nested fork look unreproducible.
    """
    scratch = workdir / "rev"
    if scratch.exists():
        shutil.rmtree(scratch)
    scratch.mkdir(parents=True)
    copy = scratch / rel
    copy.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(target, copy)
    for cmd in (["git", "init", "-q"], ["git", "add", "-A"]):
        done = subprocess.run(cmd, cwd=scratch, capture_output=True, text=True, check=False)
        if done.returncode != 0:
            return None
    done = subprocess.run(
        ["git", "apply", "-R", "--unsafe-paths", str(patch.resolve())],
        cwd=scratch,
        capture_output=True,
        text=True,
        check=False,
    )
    if done.returncode != 0:
        return None
    return _sha(copy)


def check(root: pathlib.Path) -> list[str]:
    doc, err = _load(root)
    if err:
        return [err]

    pinned = doc.get("pinned") or {}
    tolerated = doc.get("tolerated") or []
    budget = doc.get("tolerated_budget")
    failures: list[str] = []
    if not pinned:
        failures.append("S5 pinned is empty: a contract that pins nothing proves nothing")

    by_path: dict[str, dict] = {}
    for entry in tolerated:
        rel = str(entry.get("path") or "")
        if not rel:
            failures.append("S1 a tolerated entry has no `path`")
            continue
        for field in ("patch", "why", "exit"):
            if not entry.get(field):
                failures.append(f"S1 {rel}: missing `{field}`")
        if rel in by_path:
            failures.append(f"S1 {rel}: declared twice")
        by_path[rel] = entry
        if rel not in pinned:
            failures.append(f"S1 {rel}: tolerated, but not a pinned template path")

    with tempfile.TemporaryDirectory() as tmp:
        workdir = pathlib.Path(tmp)
        for rel, entry in sorted(by_path.items()):
            local = root / rel
            if rel not in pinned:
                continue
            if not local.is_file():
                failures.append(f"S5 {rel}: pinned path is missing locally")
                continue
            if _sha(local) == pinned[rel]:
                failures.append(f"S2 {rel}: tolerated but identical to upstream (stale entry)")
                continue
            patch = root / str(entry.get("patch") or "")
            if not patch.is_file():
                failures.append(f"S3 {rel}: patch {entry.get('patch')!r} does not exist")
                continue
            got = _reverse_patch_sha(local, rel, patch, workdir)
            if got is None:
                failures.append(f"S3 {rel}: {patch.name} does not reverse-apply to the local file")
            elif got != pinned[rel]:
                failures.append(
                    f"S3 {rel}: reversing {patch.name} yields {got[:12]}, pin is {pinned[rel][:12]}"
                    " — the fork is not reproducible from upstream plus this patch"
                )

    # S6: a patch file that no tolerated entry names is an unbounded exemption. neutral
    # skips this directory because a patch must contain the text it removes; S6 is what
    # keeps that skip from becoming a hiding place.
    patch_dir = root / PROJECT / PATCH_DIR
    declared_patches = {pathlib.PurePosixPath(str(e.get("patch") or "")).name for e in tolerated}
    if patch_dir.is_dir():
        for patch in sorted(patch_dir.glob("*")):
            if patch.is_file() and patch.name not in declared_patches:
                failures.append(f"S6 {PATCH_DIR}/{patch.name}: no tolerated entry names this patch")

    if isinstance(budget, int) and len(tolerated) > budget:
        failures.append(f"S4 tolerated is {len(tolerated)}, budget is {budget}")

    for rel, sha in sorted(pinned.items()):
        if rel in by_path:
            continue
        local = root / rel
        if not local.is_file():
            failures.append(f"S5 {rel}: pinned path is missing locally")
        elif _sha(local) != sha:
            failures.append(
                f"S5 {rel}: differs from upstream {doc.get('checked_upstream')} and is not declared"
            )

    return failures


# --- selftest -------------------------------------------------------------

def _fixture(root: pathlib.Path, *, upstream="line one\nline two\n", local=None, tolerated=None,
             budget=2, pinned=True):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    p = root / "template.txt"
    p.write_text(local if local is not None else upstream, encoding="utf-8")

    doc = {
        "schema": 1,
        "checked_upstream": "0.0.0",
        "tolerated_budget": budget,
        "tolerated": tolerated if tolerated is not None else [],
        "pinned": {"template.txt": hashlib.sha256(upstream.encode()).hexdigest()} if pinned else {},
    }
    (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")

    # build a patch that turns upstream into local, if they differ
    if local is not None and local != upstream:
        scratch = root / "_p"
        scratch.mkdir(exist_ok=True)
        base = scratch / "template.txt"
        base.write_text(upstream, encoding="utf-8")
        subprocess.run(["git", "init", "-q"], cwd=scratch, check=False)
        subprocess.run(["git", "add", "-A"], cwd=scratch, check=False)
        base.write_text(local, encoding="utf-8")
        diff = subprocess.run(["git", "diff", "--", "template.txt"], cwd=scratch,
                              capture_output=True, text=True, check=False).stdout
        patch = project / "forks.patch"
        patch.write_text(diff, encoding="utf-8")
        for entry in doc["tolerated"]:
            entry.setdefault("path", "template.txt")
            entry.setdefault("patch", f"{PROJECT.as_posix()}/forks.patch")
        (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="scaffold-"))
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
    print("scaffold_gate selftest")
    fork = {"path": "template.txt", "why": "w", "exit": "e"}
    cases = [
        ("clean instance passes", "", lambda t: _fixture(t)),
        (
            "S5 undeclared drift fails",
            "and is not declared",
            lambda t: _fixture(t, local="line one\nline CHANGED\n"),
        ),
        (
            "S1 tolerated without exit fails",
            "missing `exit`",
            lambda t: _fixture(t, local="line one\nline two\nline three\n",
                              tolerated=[{"path": "template.txt", "why": "w"}]),
        ),
        (
            "S2 stale tolerated entry fails",
            "identical to upstream",
            lambda t: _fixture(t, tolerated=[dict(fork)]),
        ),
        (
            "S3 a reproducible fork passes",
            "",
            lambda t: _fixture(t, local="line one\nline two\nline three\n", tolerated=[dict(fork)]),
        ),
        (
            "S3 a patch that does not apply fails",
            "does not reverse-apply",
            lambda t: _fixture_bad_patch(t),
        ),
        (
            "S3 a patch that applies but omits a change fails",
            "not reproducible",
            lambda t: _fixture_partial_patch(t),
        ),
        (
            "S3 a fork on a nested path is reproducible",
            "",
            lambda t: _fixture_nested(t),
        ),
        (
            "S6 an undeclared patch file fails",
            "no tolerated entry names this patch",
            lambda t: _fixture(t) and (t / PROJECT / "patches").mkdir(parents=True, exist_ok=True)
            or (t / PROJECT / "patches" / "orphan.patch").write_text("x\n", encoding="utf-8") or t,
        ),
        (
            "S4 over budget fails",
            "budget is",
            lambda t: _fixture(t, local="line one\nline two\nline three\n",
                              tolerated=[dict(fork)], budget=0),
        ),
        (
            "S5 empty pins fail",
            "pins nothing",
            lambda t: _fixture(t, pinned=False),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def _fixture_bad_patch(root: pathlib.Path):
    """A declared fork whose patch does not produce the local bytes."""
    _fixture(root, local="line one\nline two\nline three\n", tolerated=[dict(path="template.txt",
                                                                           why="w", exit="e")])
    # overwrite the generated patch with one that targets different content
    (root / PROJECT / "forks.patch").write_text(
        "--- a/template.txt\n+++ b/template.txt\n@@ -1,2 +1,3 @@\n line one\n-line two\n+line TWO\n"
        " line three\n",
        encoding="utf-8",
    )
    return root


def _fixture_nested(root: pathlib.Path):
    """A fork whose path has directories: a patch names it by that path, not a basename."""
    rel = ".github/config/thing.txt"
    upstream, local = "a\nb\n", "a\nB\n"
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    target = root / rel
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(local, encoding="utf-8")

    scratch = root / "_n"
    base = scratch / rel
    base.parent.mkdir(parents=True, exist_ok=True)
    base.write_text(upstream, encoding="utf-8")
    subprocess.run(["git", "init", "-q"], cwd=scratch, check=False)
    subprocess.run(["git", "add", "-A"], cwd=scratch, check=False)
    base.write_text(local, encoding="utf-8")
    diff = subprocess.run(["git", "diff", "--", rel], cwd=scratch,
                          capture_output=True, text=True, check=False).stdout
    (project / "nested.patch").write_text(diff, encoding="utf-8")

    doc = {
        "schema": 1,
        "checked_upstream": "0.0.0",
        "tolerated_budget": 1,
        "tolerated": [{"path": rel, "patch": f"{PROJECT.as_posix()}/nested.patch",
                       "why": "w", "exit": "e"}],
        "pinned": {rel: hashlib.sha256(upstream.encode()).hexdigest()},
    }
    (project / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2), encoding="utf-8")
    return root


def _fixture_partial_patch(root: pathlib.Path):
    """Two local changes, a patch that encodes only one: it applies, but to the wrong bytes."""
    upstream = "a\nb\nc\nd\ne\n"
    local = "a\nB\nc\nD\ne\n"
    _fixture(root, upstream=upstream, local=local, tolerated=[dict(path="template.txt",
                                                                  why="w", exit="e")])
    (root / PROJECT / "forks.patch").write_text(
        "--- a/template.txt\n+++ b/template.txt\n@@ -1,3 +1,3 @@\n a\n-b\n+B\n c\n",
        encoding="utf-8",
    )
    return root


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    if "--pin" in sys.argv:
        source = pathlib.Path(sys.argv[sys.argv.index("--pin") + 1])
        paths_file = pathlib.Path(PATHS_FILE)
        if not source.is_dir():
            print(f"[scaffold] --pin needs a directory, got {source}")
            return 1
        patterns = [l.strip() for l in paths_file.read_text(encoding="utf-8").splitlines()
                    if l.strip() and not l.startswith("#")]

        def owned(rel: str) -> bool:
            return any((p.endswith("/**") and rel.startswith(p[:-2])) or p == rel for p in patterns)

        pins = {}
        for path in sorted(source.rglob("*")):
            if not path.is_file():
                continue
            rel = path.relative_to(source).as_posix()
            if owned(rel):
                pins[rel] = _sha(path)
        root = pathlib.Path(".")
        doc, err = _load(root)
        if err:
            print(f"[scaffold] {err}")
            return 1
        doc["pinned"] = dict(sorted(pins.items()))
        (root / PROJECT / DATA).write_text(json.dumps(doc, ensure_ascii=False, indent=2) + "\n",
                                           encoding="utf-8")
        print(f"[scaffold] pinned {len(pins)} template path(s); review the diff before committing")
        return 0

    root = pathlib.Path(".").resolve()
    failures = check(root)
    if failures:
        print(f"[scaffold] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    doc, _ = _load(root)
    print(
        f"[scaffold] ok {len(doc.get('pinned') or {})} pinned path(s), "
        f"{len(doc.get('tolerated') or [])} declared fork(s) "
        f"of {doc.get('tolerated_budget')}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
