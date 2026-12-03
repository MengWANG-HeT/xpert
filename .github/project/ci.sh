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
#   3. The template's own gates (format/tidy/guard) are NOT re-implemented here;
#      they run in security-linters.yml through `.github/misc/gates.py`.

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

# Phase 2: every gate proves itself.
for gate in "${gates[@]}"; do
    run_check "gate ${gate##*/} --selftest" python3 "${gate}" --selftest
done

# The local runner is not a gate -- it is the entry point for the gates whose input is not
# in this repository -- but its fixtures still have to be exercised, or the runner drifts
# into a script nobody has run since it was written.
run_check "local runner --selftest" python3 .github/project/local.py --selftest

# Summary. The counts are printed on every run, green or red: "0 selftest(s)" is a
# fact the reader must see, not something to infer from silence.
echo "--- summary"
# Two selftest counts, not one: the gates prove themselves, and the local runner has its own
# fixtures. Reporting the gate count as "selftests" was right while those were the same
# number and became a small lie the moment a fourth kind of check joined.
echo "[ci] ${#gates[@]} gate file(s), $((${#gates[@]} + 1)) selftest(s) (${#gates[@]} gate + 1 local runner), ${skipped} skipped check(s)"
if [ -n "${skips}" ]; then
    echo "[ci] skipped, with reason:"
    printf '%s' "${skips}"
fi

if [ "${status}" -ne 0 ]; then
    echo "::error::one or more project-owned gates failed"
fi
exit "${status}"
