#!/usr/bin/env python3
"""provision -- install the pinned binaries the gates compare against.

`toolver_gate.py` T4 compares the `--version` of each tool on PATH against the pin in
`tools.json`. That rule has a precondition: the pinned binary has to be installed
somewhere the gate runs. On the first real run of these gates it was not, and T4 reddened
correctly:

    T4 clang-format: on PATH reports 'Ubuntu clang-format version 21.1.8 (6ubuntu1)',
                     but tools.json pins '23.1.0'
    T4 clang-tidy:   on PATH reports 'Ubuntu LLVM version 21.1.8', but tools.json pins '23.1.6'

The gate's own docstring had claimed the opposite -- that the project-gates job runs on a
bare runner where none of these are installed. `ubuntu-latest` ships clang-format and
clang-tidy 21.1.8, so the document was wrong and the rule was right. A gate whose stated
premise is false is one step away from a gate whose verdict is false.

The fix belongs here rather than in the workflow: `ci.sh` is the single hook, and the hook
that runs the gates is the natural place to fulfil their preconditions. Installing from the
inventory means the version is never restated -- this file contains no version literal, and
if someone adds one, T4 compares the consequence against the pin and reds.

Three outcomes, all printed:

  ok         the binary on PATH already matches; nothing is installed
  installed  it did not match, pip put the pinned build on PATH, and the re-check passed
  SKIP       there is no route (no pip), and the reason is printed so `ci.sh` can count it

`SKIP` is not a green tick: T4 will then report the tool as NOT compared, with a count. A
gate that says "compared 0 of 5" is honest; one that says "versions ok" having compared
nothing is the false green this directory exists to prevent.

Only tools that declare `provision: "pip"` are installed. The others are named, so a tool
added to the inventory without a route shows up in every run instead of nowhere.

Usage:
  provision.py [--root DIR] [--dry-run]

Exit: 0 nothing to do, everything provisioned, or nothing provisionable; 1 an install was
attempted and the binary still does not match -- the real cause of the T4 red that follows.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
CONFIG = "tools.json"
INSTALL_TIMEOUT_S = 240
PROBE_TIMEOUT_S = 60


def _load(root: pathlib.Path) -> dict:
    path = root / ".github" / "project" / CONFIG
    if not path.is_file():
        raise SystemExit(f"provision: missing {path}")
    return json.loads(path.read_text(encoding="utf-8"))


def _reported_version(tool_id: str, version_arg: str) -> str | None:
    """The whole `--version` output, or None when the binary is not on PATH."""
    exe = shutil.which(tool_id)
    if exe is None:
        return None
    try:
        proc = subprocess.run(
            [exe, *version_arg.split()], capture_output=True, text=True, timeout=PROBE_TIMEOUT_S
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if proc.returncode != 0:
        return None
    return f"{proc.stdout}\n{proc.stderr}"


def _pip_command() -> list[str] | None:
    """A pip invocation that works here, or None. The runner has pip on the interpreter;
    a developer machine may have neither, and that is a SKIP, not a failure."""
    candidates = [[sys.executable, "-m", "pip"], ["pip3"], ["pip"]]
    for cmd in candidates:
        if cmd[0] != sys.executable and shutil.which(cmd[0]) is None:
            continue
        try:
            probe = subprocess.run(
                [*cmd, "--version"], capture_output=True, text=True, timeout=PROBE_TIMEOUT_S
            )
        except (OSError, subprocess.SubprocessError):
            continue
        if probe.returncode == 0:
            return cmd
    return None


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="install the pinned gate binaries")
    parser.add_argument("--root", default=str(HERE.parent.parent))
    parser.add_argument("--dry-run", action="store_true", help="report, install nothing")
    args = parser.parse_args(argv)

    root = pathlib.Path(args.root)
    doc = _load(root)
    tools = doc.get("tools") or []
    if not tools:
        print("[provision] SKIP the inventory declares no tools")
        return 0

    pip_cmd: list[str] | None = None
    failures: list[str] = []
    installed: list[str] = []
    matched: list[str] = []
    unrouted: list[str] = []

    for tool in tools:
        tool_id = str(tool.get("id") or "")
        pin = tool.get("pin")
        manager = tool.get("provision")
        version_arg = str(tool.get("version_arg") or "--version")
        if not tool_id:
            continue

        if manager != "pip":
            # Named, not silent: a new *pinned* tool without a route is visible on every run.
            # A tool declared unpinned is T2's business -- it already says why and what closes it.
            if pin is not None:
                unrouted.append(tool_id)
            continue
        if pin is None:
            failures.append(
                f"{tool_id}: provision is 'pip' but there is no pin, so 'pip install {tool_id}' "
                f"would install whatever is newest"
            )
            continue

        pin = str(pin)
        current = _reported_version(tool_id, version_arg)
        if current is not None and pin in current:
            matched.append(tool_id)
            continue

        if args.dry_run:
            unrut = "" if current is None else f" (on PATH: {current.strip().splitlines()[0]})"
            print(f"[provision] would install {tool_id}=={pin}{unrut}")
            continue

        if pip_cmd is None:
            pip_cmd = _pip_command()
        if pip_cmd is None:
            # Two different situations, and the difference is what T4 will report: no binary
            # at all is "not compared", a wrong binary is a red. Say which one this is.
            state = (
                "no binary on PATH"
                if current is None
                else f"on PATH: {current.strip().splitlines()[0]!r}, which is not the pin"
            )
            print(f"[provision] SKIP {tool_id}: no pip on this machine to fix it; {state}")
            continue

        spec = f"{tool_id}=={pin}"
        before = "absent" if current is None else current.strip().splitlines()[0]
        try:
            proc = subprocess.run(
                [*pip_cmd, "install", "--only-binary", ":all:", "--disable-pip-version-check", spec],
                capture_output=True,
                text=True,
                timeout=INSTALL_TIMEOUT_S,
            )
        except subprocess.SubprocessError as exc:
            failures.append(f"{tool_id}: pip install {spec} did not finish ({exc.__class__.__name__})")
            continue
        if proc.returncode != 0:
            tail = (proc.stderr or proc.stdout or "").strip().splitlines()
            failures.append(f"{tool_id}: pip install {spec} failed: {tail[-1] if tail else 'no output'}")
            continue

        after = _reported_version(tool_id, version_arg)
        if after is None or pin not in after:
            got = "still absent" if after is None else after.strip().splitlines()[0]
            failures.append(
                f"{tool_id}: pip installed {spec} but the binary on PATH reports {got!r}; the pin "
                f"is not in effect (an older system copy may be shadowing it)"
            )
            continue
        installed.append(tool_id)
        print(f"[provision] installed {tool_id}=={pin} (was {before})")

    for tool_id in matched:
        print(f"[provision] ok {tool_id} already matches its pin")
    for tool_id in unrouted:
        # Deliberately not `SKIP`: nothing was left undone that this file could have done.
        # `SKIP` is reserved for a gap in this environment, because `ci.sh` counts those.
        print(
            f"[provision] no-route {tool_id}: no `provision` entry in "
            f".github/project/{CONFIG}; T4 still compares it wherever it is installed"
        )

    for failure in failures:
        print(f"[provision] FAIL {failure}")
    if failures:
        print(f"[provision] {len(failures)} problem(s)")
        return 1
    print(
        f"[provision] done: {len(matched)} already pinned, {len(installed)} installed, "
        f"{len(unrouted)} without a route"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
