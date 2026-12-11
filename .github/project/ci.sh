#!/usr/bin/env bash
# xpert project-owned gates — the single hook the template reserves.
#
# ci-orchestrator.yml's `project-gates` job runs this file when it is executable and
# prints a notice when it is not, so a gate that is only listed in a local note is a
# gate that never runs. Every check prints its own verdict; one red check does not
# hide the verdict of the next.
#
# 模板预留的唯一项目门禁钩子。钩子存在时执行，不存在时只打印 notice ——
# 所以"只写在本地笔记里的门禁"等于没跑。
#
# Three rules this file must keep:
#   1. No check may be silent. A check that cannot run prints the reason and is
#      counted, because a silent pass is a false green (contract 6.6).
#   2. All checks run first, then all `--selftest`: a gate that cannot be shown to
#      fail is a gate nobody should trust (contract 3.3).
#   3. The template's own gates (format/tidy/guard/board) are NOT re-implemented here;
#      they run in security-linters.yml through `.github/misc/gates.py`. Rule 1 applies to
#      them too, so the summary names the ones this hook does not run. They are derived from
#      gates.py rather than listed, because a hand-kept list of "things we do not run" goes
#      stale in the one direction that matters -- it keeps claiming coverage that moved.

set -uo pipefail

cd "$(dirname "$0")/../.." || exit 1

status=0
skipped=0
skips=""

run_check() {
    local name=$1
    shift
    echo "--- ${name}"
    local log
    log=$(mktemp)
    if ! "$@" 2>&1 | tee "${log}"; then
        status=1
        echo "::error::${name} failed"
    fi
    # A gate that answers SKIP has not checked what the inventory says it checks. It
    # printed why and how much it left, and that must reach the summary too: on a clean
    # clone the ledger is absent, so "0 skipped" next to a silent skip is the false green
    # this file exists to prevent.
    local skip
    skip=$(grep -m1 -E '^\[[a-z0-9_.-]+\] SKIP ' "${log}" || true)
    if [ -n "${skip}" ]; then
        skipped=$((skipped + 1))
        skips="${skips}  - ${name}: ${skip#*] }
"
    fi
    rm -f "${log}"
}

skip_check() {
    local name=$1
    local why=$2
    skipped=$((skipped + 1))
    skips="${skips}  - ${name}: ${why}
"
    echo "--- ${name}"
    echo "[skip] ${why}"
}

# Every gate file in this directory is discovered, not listed. A gate added here is
# run, and `p3_gate.py` Q5 refuses one that no covered entry names — so discovery and
# the inventory cannot drift apart.
shopt -s nullglob
gates=(.github/project/*_gate.py)

# The pinned binaries T4 compares against have to exist where the gates run, and they did
# not: the project-gates job installs nothing and ubuntu-latest ships clang-format and
# clang-tidy 21.1.8, so the first real run of these gates reddened on a version nobody had
# put there (I25). Provisioning here rather than in the workflow keeps this file
# self-sufficient -- the hook that runs the gates also fulfils their preconditions -- and
# the versions come from tools.json, so no pin is restated in a second place.
run_check "provision pinned tools" python3 .github/project/provision.py

# Phase 1: every check.
for gate in "${gates[@]}"; do
    run_check "gate ${gate##*/}" python3 "${gate}"
done

# Compliance pages. The generator and its output are both tracked now, so this runs on a
# clean clone; there is no longer a workspace-resident dependency to skip (I10).
run_check "compliance (release-level)" python3 .github/project/docs/compliance.py --check

# Skills contract: canonical skills and every generated view agree.
run_check "skills contract" python3 .github/skills/_shared/skillkit/cli.py validate --strict

# The Sphinx extension's own code. `site_gate` S1 reads the extension as text, which catches a
# guard being removed but never runs the drawing code; this runs it. The test stubs docutils,
# so it holds on this runner and on one that has the docs dependencies installed -- a tests step
# that skips on the machine that runs the gates is a step nobody sees fail.
run_check "sphinx extension tests" python3 -m unittest discover -s docs/sphinx/tests -p "test_*.py"

# Phase 2: every gate proves itself.
for gate in "${gates[@]}"; do
    run_check "gate ${gate##*/} --selftest" python3 "${gate}" --selftest
done

# The local runner is not a gate -- it is the entry point for the gates whose input is not
# in this repository -- but its fixtures still have to be exercised, or the runner drifts
# into a script nobody has run since it was written.
run_check "local runner --selftest" python3 .github/project/local.py --selftest

# The release step is not a gate either -- it writes, it does not judge -- but `version_gate` V6
# only proves that it is named and that it names every claim file. Whether it actually moves them
# is a question only its own fixtures answer, and a script whose fixtures nothing runs is the
# same silence this file exists to refuse.
run_check "release step --selftest" python3 .github/project/release_sync.py --selftest

# Summary. The counts are printed on every run, green or red: "0 selftest(s)" is a
# fact the reader must see, not something to infer from silence.
# The template's gates live in `.github/misc/gates.py` and are wired into security-linters.yml,
# not into this file -- contract 3.1 says not to re-implement them. But a green `ci.sh` that
# silently omits them invites the reader to conclude the tree is fully checked, which is rule 1's
# false green wearing a different hat. So: name the ones this hook does not run.
#
# Both sides are derived. The subcommand list comes from gates.py itself. Whether a subcommand
# has a project-side counterpart is read from the covered entries of p3-gates.json rather than
# from a filename that happens to exist: an empty `format_gate.py` would otherwise let this line
# claim coverage that does not exist, which is the failure mode this whole directory refuses.
template_checks() {
    python3 - <<'PYTHON'
import contextlib, importlib.util, io, pathlib, re, sys

spec = importlib.util.spec_from_file_location("gates", ".github/misc/gates.py")
module = importlib.util.module_from_spec(spec)
buffer = io.StringIO()
argv = sys.argv
try:
    with contextlib.redirect_stdout(buffer), contextlib.redirect_stderr(buffer):
        sys.argv = ["gates.py", "--help"]
        spec.loader.exec_module(module)
        try:
            module.main()
        except SystemExit:
            pass
finally:
    sys.argv = argv

match = re.search(r"\{([a-z,]+)\}", buffer.getvalue())
if not match:
    print("[ci] the template's gate subcommands could not be read; nothing is claimed about them")
    raise SystemExit(0)

import json

project = pathlib.Path(".github/project")
try:
    inventory = json.loads((project / "p3-gates.json").read_text(encoding="utf-8"))
    declared = " ".join(
        str(entry.get("by") or "")
        for entry in inventory.get("entries") or []
        if entry.get("status") == "covered"
    )
except (OSError, json.JSONDecodeError):
    declared = ""

uncovered, covered = [], []
for name in match.group(1).split(","):
    if name == "all":  # an aggregate of others, not a check of its own
        continue
    gate = f"{name}_gate.py"
    if gate in declared:
        covered.append(f"{name} ({gate})")
    else:
        uncovered.append(name)

if covered:
    print(f"[ci] template subcommand(s) with a project-side gate: {', '.join(covered)}")
if uncovered:
    joined = ", ".join(uncovered)
    print(f"[ci] NOT run by this hook: {joined} -- they live in .github/misc/gates.py and run in")
    print(f"     security-linters.yml; run them here with `python3 .github/misc/gates.py <name>`")
PYTHON
}

echo "--- summary"
# Two selftest counts, not one: the gates prove themselves, and the local runner has its own
# fixtures. Reporting the gate count as "selftests" was right while those were the same
# number and became a small lie the moment a fourth kind of check joined.
echo "[ci] ${#gates[@]} gate file(s), $((${#gates[@]} + 2)) selftest(s) (${#gates[@]} gate + 1 local runner + 1 release step), ${skipped} skipped check(s)"
if [ -n "${skips}" ]; then
    echo "[ci] skipped, with reason:"
    printf '%s' "${skips}"
fi
template_checks

if [ "${status}" -ne 0 ]; then
    echo "::error::one or more project-owned gates failed"
fi
exit "${status}"
