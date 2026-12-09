#!/usr/bin/env python3
"""xpert heap gate — the rule path allocates nothing and answers the same way twice.

Q5 exists because the project's own one-line description depends on it: the README calls the
rule engine `a deterministic rule engine` with `no allocation on the rule path`, and
`rule.hpp` repeats it. Both were prose. Nothing measured it, and `claim-basis.json` had no
claim behind it, so the sentence sat on the tracked surface as an unbacked tick (I40).

  H1  the probe compiles. A probe that does not build measures nothing, and silence is not
      a pass -- a missing compiler is H5's business, a rejected program is a failure
  H2  `nm -uC` on the object holds no allocation entry point. This half is static: it sees
      every instantiation in the object, whether or not the code runs, so an allocation on
      an error path nobody exercises is still caught
  H3  the symbol table is not empty and the probe says what it instantiated. An object with
      no undefined symbols, or a program that describes a stub, would satisfy H2 by
      measuring nothing at all
  H4  the same input produces the same bytes twice -- within one process, and across two
      processes. Both directions, because the first catches state that leaked between calls
      and the second catches an address or a timestamp in the output
  H5  when the toolchain or etl is absent, the gate prints the count of checks it did not
      run. A clean clone has no etl; the honest answer is a number, not a tick

The probe measures two sections, and that is deliberate. `decide()` is the ExpertSystem
interface, and the washing-machine pack's `parse` reads only `item_count`, so the garment
array cannot be expressed and this path always returns the conservative RetryInput.
`evaluate()` is what the C ABI calls and it reaches program selection. A gate that measured
only `decide()` would be asserting determinism about a fallback branch.
"""

from __future__ import annotations

import glob
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "heap.json"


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


def _etl_version(root: pathlib.Path, doc: dict) -> str | None:
    """The etl version the build already declares, read rather than restated."""
    rel = (doc.get("etl") or {}).get("conandata")
    if not rel:
        return None
    text = ""
    try:
        text = (root / rel).read_text(encoding="utf-8")
    except OSError:
        return None
    match = re.search(r'"?etl/([0-9][^"\\s]*)"?', text)
    return match.group(1) if match else None


def _resolve_etl(root: pathlib.Path, doc: dict) -> tuple[pathlib.Path | None, str]:
    """Where etl's headers are, and which rung of the ladder answered."""
    spec = doc.get("etl") or {}

    env = str(spec.get("env") or "ETL_INC")
    import os

    given = os.environ.get(env)
    if given and (pathlib.Path(given) / "etl" / "span.h").is_file():
        return pathlib.Path(given), f"{env} from the environment"

    pattern = str(spec.get("conan_glob") or "")
    if pattern:
        for candidate in sorted(glob.glob(str(pathlib.Path(pattern).expanduser()))):
            if (pathlib.Path(candidate) / "etl" / "span.h").is_file():
                return pathlib.Path(candidate), "a conan cache copy"

    version = _etl_version(root, doc)
    cache = str(spec.get("cache") or "")
    if version and cache:
        cached = pathlib.Path(cache) / f"etl-{version}" / "include"
        if (cached / "etl" / "span.h").is_file():
            return cached, f"the cache at {cache}"
        archive = str(spec.get("archive") or "").format(version=version)
        if archive:
            try:
                pathlib.Path(cache).mkdir(parents=True, exist_ok=True)
                with urllib.request.urlopen(archive, timeout=120) as response:
                    payload = response.read()
                zpath = pathlib.Path(cache) / f"etl-{version}.zip"
                zpath.write_bytes(payload)
                with zipfile.ZipFile(zpath) as bundle:
                    bundle.extractall(pathlib.Path(cache))
                zpath.unlink(missing_ok=True)
            except Exception:  # noqa: BLE001 - the verdict is the message below
                return None, f"etl {version} could not be fetched"
            if (cached / "etl" / "span.h").is_file():
                return cached, f"etl {version} fetched from conandata.yml"

    return None, "no etl headers could be found or fetched"


def _run(cmd: list[str], cwd: pathlib.Path) -> tuple[int, str]:
    try:
        done = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=300)
    except (OSError, subprocess.TimeoutExpired) as exc:
        return 127, f"{cmd[0]} did not run ({exc.__class__.__name__})"
    return done.returncode, f"{done.stdout}{done.stderr}".strip()


def _sections(output: str) -> dict[str, list[str]]:
    """`SECTION|<name>` starts a block; every following non-empty line belongs to it."""
    blocks: dict[str, list[str]] = {}
    current = None
    for line in output.splitlines():
        if line.startswith("SECTION|"):
            current = line.split("|", 1)[1].strip()
            blocks[current] = []
            continue
        if current is not None and line.strip():
            blocks[current].append(line)
    return blocks


def check(root: pathlib.Path) -> tuple[list[str], dict]:
    """Findings, plus the notes the summary prints."""
    doc, err = _load(root)
    if err:
        return [err], {}

    cc = str(doc.get("cc") or "g++")
    if shutil.which(cc) is None:
        return [], {"skipped": f"no `{cc}` on PATH", "ran": 0}
    if shutil.which("nm") is None:
        return [], {"skipped": "no `nm` on PATH", "ran": 0}

    etl, how = _resolve_etl(root, doc)
    if etl is None:
        return [], {"skipped": how, "ran": 0}

    probe = root / str(doc.get("probe") or "")
    if not probe.is_file():
        return [f"H1 the probe {doc.get('probe')!r} does not exist"], {}

    work = pathlib.Path(tempfile.mkdtemp(prefix="heap-"))
    try:
        obj = work / "probe.o"
        build = [
            cc, *[str(f) for f in doc.get("cxx_flags") or []],
            *[f"-I{root / inc}" for inc in doc.get("includes") or []],
            f"-I{etl}",
            "-c", str(probe), "-o", str(obj),
        ]
        code, output = _run(build, root)
        if code != 0 or not obj.is_file():
            return [f"H1 the probe does not compile (exit {code}):\n{output[-1200:]}"], {}

        code, symbols = _run(["nm", "-uC", str(obj)], root)
        if code != 0:
            return [f"H3 `nm` failed on the object (exit {code}): {symbols[-400:]}"], {}
        lines = [line for line in symbols.splitlines() if line.strip()]
        failures: list[str] = []
        if not lines:
            failures.append(
                "H3 the object has no undefined symbols at all. That is not a zero-heap "
                "result, it is an object that did not build what this gate thinks it did."
            )
        forbidden = [re.compile(str(p)) for p in doc.get("forbidden") or []]
        hits = sorted({line.strip() for line in lines if any(p.search(line) for p in forbidden)})
        if hits:
            failures.append(
                "H2 the rule path reaches the heap: " + "; ".join(hits) +
                ". The engine is compiled into one translation unit with no allocator in it, "
                "so a `new` or a `malloc` here is a rule that allocates."
            )

        binary = work / "probe"
        code, output = _run([cc, *[str(f) for f in doc.get("cxx_flags") or []],
                             *[f"-I{root / inc}" for inc in doc.get("includes") or []],
                             f"-I{etl}", str(probe), "-o", str(binary)], root)
        if code != 0:
            failures.append(f"H1 the probe does not link (exit {code}):\n{output[-1200:]}")
            return failures, {}

        code, described = _run([str(binary), "--describe"], root)
        marker = str(doc.get("marker") or "")
        if code != 0 or marker not in described:
            failures.append(
                f"H3 the probe does not describe {marker!r} (exit {code}): {described[:200]!r}. "
                f"A program whose symbol table is clean because it instantiates nothing would "
                f"pass H2 for the wrong reason."
            )

        runs = []
        for _ in range(2):
            code, out = _run([str(binary)], root)
            if code != 0:
                failures.append(f"H4 the probe exited {code}: {out[-600:]}")
                return failures, {}
            runs.append(out)

        blocks = [_sections(out) for out in runs]
        minimum = int(doc.get("min_repeats") or 2)
        for name in doc.get("sections") or []:
            first = blocks[0].get(name)
            if not first:
                failures.append(f"H4 the probe printed no {name!r} section; the measurement is missing")
                continue
            if len(first) < minimum:
                failures.append(
                    f"H4 the {name!r} section printed {len(first)} result(s), fewer than the "
                    f"{minimum} the comparison needs"
                )
            if len(set(first)) != 1:
                distinct = len(set(first))
                failures.append(
                    f"H4 the {name!r} section answered {distinct} different ways for identical "
                    f"input inside one process; a rule engine that depends on call order is not "
                    f"deterministic"
                )
        if runs[0] != runs[1]:
            failures.append(
                "H4 two runs of the same binary disagreed. The engine is deterministic, so the "
                "difference is an address, a timestamp or uninitialised memory reaching the output"
            )
        return failures, {"ran": 1, "etl": how, "lines": len(lines)}
    finally:
        shutil.rmtree(work, ignore_errors=True)


# --- selftest -------------------------------------------------------------

# A probe that satisfies every rule: no allocator, describes itself, answers twice the same.
CLEAN = """\
#include <cstdio>
#include <string_view>
int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--describe") {
        std::printf("engine=RuleEngine<WashingRulePack>\\n");
        return 0;
    }
    std::printf("SECTION|decide\\n");
    for (int i = 0; i < 3; ++i) { std::printf("OK|1\\n"); }
    std::printf("SECTION|evaluate\\n");
    for (int i = 0; i < 3; ++i) { std::printf("R|0|1\\n"); }
    return 0;
}
"""

ALLOCATING = """\
#include <cstdio>
#include <cstdlib>
int main() {
    int* p = new int(7);
    std::printf("SECTION|decide\\n%d\\n", *p);
    delete p;
    return 0;
}
"""

UNSTABLE = """\
#include <cstdio>
#include <string_view>
int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--describe") {
        std::printf("engine=RuleEngine<WashingRulePack>\\n");
        return 0;
    }
    static int counter = 0;
    std::printf("SECTION|decide\\n");
    for (int i = 0; i < 3; ++i) { std::printf("OK|%d\\n", ++counter); }
    return 0;
}
"""

SILENT = """\
int main() { return 0; }
"""

BROKEN = """\
this is not C++;
"""


def _fixture(root: pathlib.Path, source: str, *, doc=None) -> pathlib.Path:
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    probe = project / "probe.cpp"
    probe.write_text(source, encoding="utf-8")
    (root / "include").mkdir(exist_ok=True)

    # The fixture supplies its own headers so the suite needs no etl: the ladder's first rung
    # is an environment variable, and pointing it at an empty directory that carries the one
    # header the resolver looks for keeps the suite offline and fast.
    fake = root / "fake-etl"
    (fake / "etl").mkdir(parents=True, exist_ok=True)
    (fake / "etl" / "span.h").write_text("", encoding="utf-8")

    data = {
        "schema": 1,
        "probe": f"{PROJECT.as_posix()}/probe.cpp",
        "cc": "g++",
        "cxx_flags": ["-std=c++17", "-O0"],
        "includes": ["include"],
        "etl": {"env": "XPERT_TEST_ETL", "conandata": None, "conan_glob": "", "cache": ""},
        "forbidden": ["operator new", "operator new\\[", "\\bmalloc\\b", "\\bcalloc\\b",
                      "\\brealloc\\b", "aligned_alloc", "posix_memalign"],
        "marker": "engine=RuleEngine<WashingRulePack>",
        "sections": ["decide", "evaluate"],
        "min_repeats": 2,
    }
    if doc:
        data.update(doc)
    (project / CONFIG).write_text(json.dumps(data, indent=2), encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder, env=None) -> bool:
    import os

    tmp = pathlib.Path(tempfile.mkdtemp(prefix="heapfix-"))
    saved = {k: os.environ.get(k) for k in (env or {})}
    try:
        builder(tmp)
        for key, value in (env or {}).items():
            os.environ[key] = value.format(root=str(tmp))
        failures, notes = check(tmp)
        hit = any(marker in f for f in failures) if marker else not failures
        if marker == "SKIP" and not failures:
            hit = bool(notes.get("skipped"))
            if hit:
                print(f"        skipped: {notes['skipped']}")
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        expected {marker or 'no failure'}")
            for f in failures:
                print(f"        got: {f[:200]}")
    finally:
        for key, value in saved.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        shutil.rmtree(tmp, ignore_errors=True)
    return hit


def selftest() -> int:
    print("heap_gate selftest")
    etl = {"XPERT_TEST_ETL": "{root}/fake-etl"}
    cases = [
        ("green probe passes", "", lambda t: _fixture(t, CLEAN), etl),
        ("H1 a probe that does not compile fails", "does not compile",
         lambda t: _fixture(t, BROKEN), etl),
        ("H2 a probe that allocates fails", "reaches the heap",
         lambda t: _fixture(t, ALLOCATING), etl),
        ("H3 a probe that describes the wrong engine fails", "does not describe",
         lambda t: _fixture(t, CLEAN, doc={"marker": "engine=SomeOtherEngine"}), etl),
        ("H4 a probe that answers differently each call fails", "different ways",
         lambda t: _fixture(t, UNSTABLE, doc={"sections": ["decide"]}), etl),
        ("H4 a probe that prints no section fails", "printed no",
         lambda t: _fixture(t, SILENT), etl),
        ("H5 with no etl the gate says it skipped", "SKIP",
         lambda t: _fixture(t, CLEAN), {"XPERT_TEST_ETL": "{root}/absent"}),
        ("H1 a missing probe fails", "does not exist",
         lambda t: _fixture(t, CLEAN, doc={"probe": ".github/project/gone.cpp"}), etl),
    ]
    results = [_expect(*case) for case in cases]
    bad = len(results) - sum(results)
    print(f"{sum(results)}/{len(results)} fixtures behaved")
    return 1 if bad else 0


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    failures, notes = check(root)
    if failures:
        print(f"[heap] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    if notes.get("skipped"):
        print(
            f"[heap] SKIP {notes['skipped']}; H2 and H4 were NOT checked, so the zero-heap "
            f"and determinism claims are unmeasured on this host"
        )
        return 0
    print(
        f"[heap] ok the rule path allocates nothing ({notes['lines']} undefined symbol(s), no "
        f"allocator among them) and answered identically twice; etl from {notes['etl']}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
