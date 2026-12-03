#!/usr/bin/env python3
"""bench_gate -- a benchmark that cannot fail is a benchmark that cannot be trusted.

The benchmark core published a performance number for cases that had failed, and reported
success for runs whose cases had failed. Both were invisible to `$?` and to log parsing.

Four rules, one of which compiles and runs the core, because an exit code cannot be read out
of source:

  B1  bench_run_all returns an aggregate of every case, not the last case's status
  B2  the RESULT line is emitted only for a case that succeeded
  B3  behavioural: with one case forced to fail, the process exits non-zero and prints no
      RESULT for that case
  B4  README states what a non-zero exit means and that a failed case prints no RESULT

B1 and B2 are shape checks and can be satisfied by writing different code that is still wrong;
B3 is the rule that actually holds the line. B1/B2 stay because they name the defect at the
line that caused it, while B3 only says "something is wrong".

Usage:
  bench_gate.py [--check | --selftest] [--root DIR]

Exit: 0 clean, 1 findings, 2 cannot run.
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONFIG = HERE / "bench.json"

# A minimal host so the core can be linked without the C++ entry point. The case table lives in
# C++ for the real target; here it is two cases, the first of which fails.
HARNESS = """\
#include "core/het_bench_core.h"
#include <stdio.h>

static void host_write(const char *data, uint32_t len) { (void)fwrite(data, 1U, len, stdout); }
static uint32_t host_ticks(void) {
  static uint32_t t = 0U;
  t += 100000U;
  return t;
}
static int case_fails(const void *ctx) { (void)ctx; return 0; }
static int case_passes(const void *ctx) { (void)ctx; return 1; }

static const Case g_cases[2] = {
    BENCHMARK_CASE_IMPLEMENTATION("probe_failing", 0, case_fails, 100U),
    BENCHMARK_CASE_IMPLEMENTATION("probe_passing", 0, case_passes, 100U),
};

int main(void) {
  const HostInterface host = {host_ticks, host_write};
  bench_set_host_api(&host);
  const Manifest manifest = {"probe", g_cases, 2U};
  return bench_run_all(&manifest) ? 0 : 1;
}
"""

FAILURE_GUARD = re.compile(r"^if\s*\(\s*!\s*([A-Za-z_]\w*)\s*\)$")
SUCCESS_GUARD = re.compile(r"^if\s*\(\s*([A-Za-z_]\w*)\s*\)$")


def _strip_comments(text: str) -> str:
    """Blank out comments while preserving offsets, so line numbers stay honest."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        elif text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        else:
            i += 1
    return "".join(out)


def _brace_pairs(text: str) -> list[tuple[int, int]]:
    stack: list[int] = []
    pairs: list[tuple[int, int]] = []
    for i, ch in enumerate(text):
        if ch == "{":
            stack.append(i)
        elif ch == "}" and stack:
            pairs.append((stack.pop(), i))
    return pairs


def _block_header(text: str, open_idx: int) -> str:
    """Header of the block opening at `open_idx`, parens balanced so `for(...)` survives."""
    j = open_idx - 1
    depth = 0
    while j >= 0:
        ch = text[j]
        if ch == ")":
            depth += 1
        elif ch == "(":
            depth -= 1
        elif depth == 0 and ch in ";{}":
            break
        j -= 1
    return " ".join(text[j + 1 : open_idx].split())


def _enclosing(text: str, pairs: list[tuple[int, int]], pos: int) -> list[str]:
    return [_block_header(text, open_) for open_, close in pairs if open_ < pos < close]


def _function_span(text: str, name: str) -> tuple[int, int] | None:
    match = re.search(rf"\b{re.escape(name)}\s*\([^;]*?\)\s*\{{", text)
    if match is None:
        return None
    open_idx = match.end() - 1
    depth = 0
    for i in range(open_idx, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return open_idx, i
    return None


def _line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def rule_b1(text: str, cfg: dict) -> list[dict]:
    """The return value must aggregate every case."""
    findings: list[dict] = []
    span = _function_span(text, "bench_run_all")
    if span is None:
        return [_f("B1", "bench_run_all() not found in the core")]
    start, end = span
    body = text[start:end]
    pairs = _brace_pairs(text)
    returns = list(re.finditer(r"\breturn\s+([A-Za-z_]\w*)\s*;", body))
    if not returns:
        return [_f("B1", "bench_run_all() has no `return <symbol>;`")]
    symbol = returns[-1].group(1)
    pos = start + returns[-1].start()

    run_assign = re.findall(r"([A-Za-z_]\w*)\s*=\s*\w+\s*->\s*run\s*\(", body)
    if symbol in run_assign:
        return [
            _f(
                "B1",
                f"bench_run_all() returns `{symbol}`, which is the per-case status: the exit "
                f"code is then whatever the last case reported (line {_line_of(text, pos)})",
            )
        ]

    # The aggregate is assigned *inside* a failure guard, so the block closes before the
    # `return`; containment of the guard around the return is the wrong test.
    guarded = False
    for open_, close in pairs:
        if not (start <= open_ and close <= end):
            continue
        guard = FAILURE_GUARD.match(_block_header(text, open_))
        if guard is None:
            continue
        if re.search(rf"\b{re.escape(symbol)}\s*=\s*[^=]", text[open_:close]):
            guarded = True
            break
    if not guarded:
        findings.append(
            _f(
                "B1",
                f"bench_run_all() returns `{symbol}` but never assigns it under a "
                f"`if (!<status>)` guard, so nothing aggregates the cases "
                f"(line {_line_of(text, pos)})",
            )
        )
    return findings


def rule_b2(text: str, cfg: dict) -> list[dict]:
    """RESULT may only be printed for a case that succeeded."""
    findings: list[dict] = []
    printer = cfg["rules"]["result_print"]
    span = _function_span(text, "bench_run_all")
    if span is None:
        return [_f("B2", "bench_run_all() not found in the core")]
    start, end = span
    body = text[start:end]
    pairs = _brace_pairs(text)

    call = re.search(rf"\b{re.escape(printer)}\s*\(", body)
    if call is None:
        return [_f("B2", f"`{printer}` is never called from bench_run_all(); cannot verify")]
    pos = start + call.start()

    run_assign = re.findall(r"([A-Za-z_]\w*)\s*=\s*\w+\s*->\s*run\s*\(", body)
    guarded = False
    for open_, close in pairs:
        if not (start <= open_ < pos < close <= end):
            continue
        guard = SUCCESS_GUARD.match(_block_header(text, open_))
        if guard is not None and guard.group(1) in run_assign:
            guarded = True
            break
    if not guarded:
        findings.append(
            _f(
                "B2",
                f"`{printer}` is called without an `if (<case status>)` guard around it, so a "
                f"failed case still publishes a performance value (line {_line_of(text, pos)})",
            )
        )
    return findings


def rule_b3(root: Path, cfg: dict) -> tuple[list[dict], list[dict]]:
    """Compile the core with one failing case and read the process exit code."""
    runner = cfg["runner"]
    cc = shutil.which(runner["cc"])
    if cc is None:
        return [], [_f("B3", f"no `{runner['cc']}` on PATH; behavioural check not run")]

    core = root / cfg["core"]
    if not core.is_file():
        return [_f("B3", f"missing {cfg['core']}")], []
    source = core.read_text(encoding="utf-8")

    fake = runner.get("fake_failure")
    if fake:
        if fake["from"] not in source:
            return [
                _f(
                    "B3",
                    f"cannot inject a failure: {fake['from']!r} not found in {cfg['core']}, so "
                    f"the exit code is unverified",
                )
            ], []
        source = source.replace(fake["from"], fake["to"])
        source = source.replace('#include "het_bench_core.h"', '#include "core/het_bench_core.h"')

    with tempfile.TemporaryDirectory(prefix="bench_gate_") as tmp_name:
        tmp = Path(tmp_name)
        (tmp / "core").mkdir()
        (tmp / "core" / "het_bench_core.c").write_text(source, encoding="utf-8")
        header = root / cfg["harness_header"]
        if not header.is_file():
            return [_f("B3", f"missing {cfg['harness_header']}")], []
        shutil.copyfile(header, tmp / "core" / "het_bench_core.h")
        (tmp / "harness.c").write_text(HARNESS, encoding="utf-8")

        includes: list[str] = []
        for rel in runner["include_dirs"]:
            includes += ["-I", str(root / rel)]
        build = subprocess.run(
            [cc, *runner["c_flags"], *includes, "-o", "probe", "harness.c", "core/het_bench_core.c"],
            cwd=tmp,
            capture_output=True,
            text=True,
            timeout=180,
        )
        if build.returncode != 0:
            first = (build.stderr or "").strip().splitlines()
            return [_f("B3", f"probe did not compile: {first[0] if first else 'no output'}")], []

        run = subprocess.run(
            [str(tmp / "probe")], cwd=tmp, capture_output=True, text=True, timeout=120
        )

    findings: list[dict] = []
    if run.returncode == 0:
        findings.append(
            _f(
                "B3",
                "one of two cases fails yet the process exits 0 (a green build over a broken "
                "benchmark)",
            )
        )
    # Positivity: if the core never announced a failure, the probe proves nothing about how a
    # failure is handled, so an empty green would be a lie.
    if re.search(rf"^{re.escape(cfg['rules']['failed_print'])}", run.stdout, re.M) is None:
        findings.append(
            _f("B3", "the probe never reported a failing case; the check is not acting")
        )
    if re.search(r"^RESULT\|probe_failing\|", run.stdout, re.M) is not None:
        findings.append(
            _f(
                "B3",
                "the failing case published `RESULT|probe_failing|<n>`: a performance value for "
                "work that did not complete",
            )
        )
    return findings, []


def rule_b4(root: Path, cfg: dict) -> list[dict]:
    findings: list[dict] = []
    for entry in cfg.get("documented_in", []):
        path = root / entry["file"]
        if not path.is_file():
            findings.append(_f("B4", f"missing {entry['file']}"))
            continue
        text = path.read_text(encoding="utf-8")
        for needle in entry["must_contain"]:
            if needle not in text:
                findings.append(
                    _f("B4", f"{entry['file']} does not state {needle!r}; the exit-code contract "
                             f"is undocumented")
                )
    return findings


def _f(rule: str, detail: str) -> dict:
    return {"rule": rule, "detail": detail}


def analyse(root: Path, cfg: dict, behavioural: bool = True) -> tuple[list[dict], list[dict]]:
    core_path = root / cfg["core"]
    findings: list[dict] = []
    skipped: list[dict] = []
    if core_path.is_file():
        text = _strip_comments(core_path.read_text(encoding="utf-8"))
        findings += rule_b1(text, cfg)
        findings += rule_b2(text, cfg)
    else:
        findings.append(_f("B1", f"missing {cfg['core']}"))
    if behavioural:
        found, skip = rule_b3(root, cfg)
        findings += found
        skipped += skip
    findings += rule_b4(root, cfg)
    return findings, skipped


# --- selftest fixtures -------------------------------------------------------------------
#
# Each fixture is a core plus a README. They are deliberately small: a selftest has to prove the
# rule can go red, not re-verify the repository.

_CORE_OK = """\
#include "core/het_bench_core.h"
static const HostInterface *g_host;
void bench_set_host_api(const HostInterface *host_api) { g_host = host_api; }
static void __print_result(const char *name, uint32_t ns) {
  uint32_t len = 0U;
  while (name[len] != '\\0') {
    ++len;
  }
  g_host->write("RESULT|", 7U);
  g_host->write(name, len);
  g_host->write("|", 1U);
  (void)ns;
}
int bench_run_all(const Manifest *const pManifest) {
  int all_passed = 1;
  for (uint32_t i = 0U; i < pManifest->caseCount; ++i) {
    const Case *pCase = &pManifest->table[i];
    int status = 0;
    status = pCase->run(pCase->ctx);
    if (!status) {
      g_host->write("CASE_ERROR| \\r\\n", 14U);
      all_passed = 0;
    }
    if (status) {
      __print_result(pCase->name, 1U);
    }
  }
  return all_passed;
}
"""

_CORE_LAST_STATUS = """\
#include "core/het_bench_core.h"
static const HostInterface *g_host;
void bench_set_host_api(const HostInterface *host_api) { g_host = host_api; }
static void __print_result(const char *name, uint32_t ns) {
  uint32_t len = 0U;
  while (name[len] != '\\0') {
    ++len;
  }
  g_host->write("RESULT|", 7U);
  g_host->write(name, len);
  g_host->write("|", 1U);
  (void)ns;
}
int bench_run_all(const Manifest *const pManifest) {
  int status = 0;
  for (uint32_t i = 0U; i < pManifest->caseCount; ++i) {
    const Case *pCase = &pManifest->table[i];
    status = pCase->run(pCase->ctx);
    if (!status) {
      g_host->write("CASE_ERROR| \\r\\n", 14U);
    }
    __print_result(pCase->name, 1U);
  }
  return status;
}
"""

_CORE_UNGUARDED_RESULT = """\
#include "core/het_bench_core.h"
static const HostInterface *g_host;
void bench_set_host_api(const HostInterface *host_api) { g_host = host_api; }
static void __print_result(const char *name, uint32_t ns) {
  uint32_t len = 0U;
  while (name[len] != '\\0') {
    ++len;
  }
  g_host->write("RESULT|", 7U);
  g_host->write(name, len);
  g_host->write("|", 1U);
  (void)ns;
}
int bench_run_all(const Manifest *const pManifest) {
  int all_passed = 1;
  for (uint32_t i = 0U; i < pManifest->caseCount; ++i) {
    const Case *pCase = &pManifest->table[i];
    int status = 0;
    status = pCase->run(pCase->ctx);
    if (!status) {
      g_host->write("CASE_ERROR| \\r\\n", 14U);
      all_passed = 0;
    }
    __print_result(pCase->name, 1U);
  }
  return all_passed;
}
"""

_README_OK = "退出码：非 0 表示至少一个用例失败。用例失败时不输出 RESULT。\n"
_README_SILENT = "Some benchmark notes.\n"


def _fixture(tmp: Path, core: str, readme: str, cfg: dict) -> dict:
    root = tmp / "root"
    (root / "benchmark" / "core").mkdir(parents=True)
    (root / cfg["core"]).write_text(core, encoding="utf-8")
    (root / cfg["harness_header"]).write_text(
        (HERE.parent.parent / cfg["harness_header"]).read_text(encoding="utf-8"), encoding="utf-8"
    )
    # Every documented page is created, because B4 walks a list: a fixture that writes only
    # README.md reports the other page as missing and never reaches the rule it is testing.
    for entry in cfg.get("documented_in") or []:
        rel = entry["file"]
        body = readme if rel == "benchmark/README.md" else " ".join(entry["must_contain"]) + "\n"
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        (root / rel).write_text(body, encoding="utf-8")
    return cfg


def selftest() -> int:
    cfg = json.loads(CONFIG.read_text(encoding="utf-8"))
    cfg = {k: v for k, v in cfg.items() if not k.startswith("_")}
    # Fixtures bring their own failing case, so no patch is needed.
    cfg["runner"] = dict(cfg["runner"])
    cfg["runner"].pop("fake_failure", None)

    cases = [
        ("B1+B2+B3: last status returned, RESULT unconditional, silent README", _CORE_LAST_STATUS,
         _README_SILENT, {"B1", "B2", "B3", "B4"}),
        ("B1+B2+B4: same core, README fixed", _CORE_LAST_STATUS, _README_OK,
         {"B1", "B2", "B3"}),
        ("B2: aggregate kept but RESULT unconditional", _CORE_UNGUARDED_RESULT, _README_OK,
         {"B2", "B3"}),
        ("clean: aggregate, guarded RESULT, documented", _CORE_OK, _README_OK, set()),
    ]

    failures = 0
    for label, core, readme, expected_rules in cases:
        with tempfile.TemporaryDirectory(prefix="bench_fixture_") as tmp_name:
            tmp = Path(tmp_name)
            root = tmp / "root"
            _fixture(tmp, core, readme, cfg)
            found, skipped = analyse(root, cfg)
            got = {f["rule"] for f in found}
            skipped_rules = {s["rule"] for s in skipped}
            got |= skipped_rules & expected_rules
            ok = got == expected_rules
            if not ok:
                failures += 1
                print(f"  FAIL {label}\n       expected {sorted(expected_rules)} "
                      f"got {sorted(got)}")
                for f in found:
                    print(f"       {f['rule']}: {f['detail']}")
            else:
                print(f"  ok   {label} -> {sorted(got)}")

    # One fixture that must be clean, plus the reverse direction for B4 alone.
    with tempfile.TemporaryDirectory(prefix="bench_fixture_") as tmp_name:
        tmp = Path(tmp_name)
        root = tmp / "root"
        _fixture(tmp, _CORE_OK, _README_SILENT, cfg)
        found, _ = analyse(root, cfg)
        got = {f["rule"] for f in found}
        ok = got == {"B4"}
        print(f"  {'ok  ' if ok else 'FAIL'} B4 only: core clean, README silent -> {sorted(got)}")
        failures += 0 if ok else 1

    if failures:
        print(f"bench_gate selftest: {failures} fixture(s) behaved unexpectedly")
        return 1
    print("bench_gate selftest: all fixtures behaved as required")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="benchmark contract gate")
    parser.add_argument("--check", action="store_true", help="check the repository")
    parser.add_argument("--selftest", action="store_true", help="prove every rule can fail")
    parser.add_argument("--root", default=str(HERE.parent.parent))
    parser.add_argument("--no-behavioural", action="store_true", help="skip B3 (no toolchain)")
    args = parser.parse_args(argv)

    # No mode flag means --check: `ci.sh` discovers gates and calls them with no arguments, so a
    # gate that only ran when asked by name would be a gate that never runs in CI.
    if args.selftest:
        return selftest()

    if not CONFIG.is_file():
        print(f"bench_gate: missing {CONFIG.name}", file=sys.stderr)
        return 2
    cfg = json.loads(CONFIG.read_text(encoding="utf-8"))
    cfg = {k: v for k, v in cfg.items() if not k.startswith("_")}

    root = Path(args.root)
    findings, skipped = analyse(root, cfg, behavioural=not args.no_behavioural)

    for item in findings:
        print(f"BENCH {item['rule']}: {item['detail']}")
    for item in skipped:
        print(f"BENCH SKIP {item['rule']}: {item['detail']}")
    if findings:
        print(f"bench_gate: {len(findings)} finding(s)")
        return 1
    print(f"bench_gate: clean ({len(skipped)} skipped)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
