#!/usr/bin/env python3
"""xpert doxygen-examples gate — the manual's Examples pages, checked.

The Doxygen manual had one example page, for one of the ten domains, and its text was
Chinese in both language builds: `docs/build.py` assigns a paragraph to a language by the
`[en]`/`[zh]` marker on it, and that page carried none, so an English reader met Chinese
prose and no rule was red about it. Nothing checked the page's program either -- the
example could have been the same kind of transcript the Sphinx pages used to carry, code
that does not compile shown beside output no run ever produced.

The pages now cover both engines and the C surface, and each one is held to what it shows:

  D1 every `@example` names a program beside it (`<stem>.cxx` or `<stem>.c`) and a
     transcript beside that (`<stem>.expected`). A page whose code is unreachable, or
     whose output nobody recorded, is the shape this gate exists to refuse
  D2 every tutorial is bilingual (carries both `[en]` and `[zh]`) and lives under a
     `demos/` directory, which is where `docs/build.py` requires it. A tutorial with one
     language is a page half the manual's readers cannot read
  D3 each program compiles and its stdout equals the committed transcript, character for
     character. Abstention is PER FILE, decided by whether the source includes a project
     header, exactly as the Sphinx examples gate abstains: a program that includes no
     project header still compiles on a runner without ETL, and a gate that abstained
     globally would let its own selftest pass by refusing to look
  D4 no orphan: every program under `demos/` is named by exactly one tutorial, and every
     transcript belongs to a program. A file no page shows is a file that drifts unwatched

The transcript is included on the page with `@include`, so the reader sees the output the
page promises without building anything -- and D3 is what keeps the two identical.
"""

from __future__ import annotations

import importlib.util
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
DOX = "docs/doxygen/dox"
DEMOS = "demos"
EXAMPLE = re.compile(r"@example\s+(\S+)")
INCLUDE = re.compile(r"@include\s+(\S+)")
LANG = re.compile(r"\[(en|zh)\]")
PROGRAM_SUFFIXES = (".cxx", ".c")


def _load_sibling(name: str):
    """Load the Sphinx examples gate for its ETL lookup and translation-unit list.

    Those two answers are facts about this repository, not about that gate, and a second
    copy of them would be a second thing to keep in step with `conanfile.py`.
    """
    path = pathlib.Path(__file__).with_name(name)
    spec = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)  # module-level constants only; nothing runs here
    return module


def _tutorials(root: pathlib.Path) -> list[pathlib.Path]:
    found = []
    for path in sorted((root / DOX).rglob("*.dox")):
        text = path.read_text(encoding="utf-8")
        if EXAMPLE.search(text):
            found.append(path)
    return found


def _programs(root: pathlib.Path) -> list[pathlib.Path]:
    folder = root / DOX / DEMOS
    if not folder.is_dir():
        return []
    return sorted(
        p for p in folder.iterdir() if p.is_file() and p.suffix in PROGRAM_SUFFIXES
    )


def check(root: pathlib.Path) -> tuple[list[str], list[str]]:
    """Return `(failures, facts)`; the facts are printed whether the run is green or red."""
    failures: list[str] = []
    facts: list[str] = []
    tutorials = _tutorials(root)
    programs = _programs(root)

    if not tutorials:
        failures.append(
            f"D1 no @example page under {DOX}: the manual teaches its own use nowhere"
        )
        return failures, facts

    named_program: dict[str, int] = {}
    named_transcript: dict[str, int] = {}

    for dox in tutorials:
        text = dox.read_text(encoding="utf-8")
        rel = dox.relative_to(root).as_posix()

        # D2: a tutorial outside demos/ is not where the manual's build looks for one, and a
        # tutorial in one language only is a page half the readers cannot read.
        if f"/{DEMOS}/" not in f"/{rel}":
            failures.append(f"D2 {rel}: the tutorial belongs in a {DEMOS}/ directory")
        langs = set(LANG.findall(text))
        for want in ("en", "zh"):
            if want not in langs:
                failures.append(
                    f"D2 {rel}: no [{want}] group, so that build shows the other language's prose"
                )

        refs = EXAMPLE.findall(text)
        for ref in refs:
            target = dox.parent / ref
            if not target.is_file():
                failures.append(
                    f"D1 {rel}: @example {ref} names no file beside the tutorial"
                )
                continue
            named_program[ref] = named_program.get(ref, 0) + 1

            transcript = target.with_suffix(".expected")
            if not transcript.is_file():
                failures.append(
                    f"D1 {rel}: no {transcript.name} beside {ref}; the page's output would be "
                    f"typed prose instead of a recorded run"
                )
                continue
            named_transcript[transcript.name] = (
                named_transcript.get(transcript.name, 0) + 1
            )

            # A `@include` of the transcript is what puts the output on the page. Without it
            # the file is recorded and never shown, which is the other half of the defect.
            if transcript.name not in INCLUDE.findall(text):
                failures.append(
                    f"D1 {rel}: the page does not @include {transcript.name}, so the reader "
                    f"never sees the output D3 checks"
                )

    # D4: neither kind of file may sit in demos/ unshown.
    for program in programs:
        seen = named_program.get(program.name, 0)
        if seen == 0:
            failures.append(
                f"D4 {program.name} is in {DEMOS}/ but no tutorial's @example names it"
            )
        elif seen > 1:
            failures.append(
                f"D4 {program.name} is named by {seen} tutorials; one example, one page"
            )
    for transcript in sorted((root / DOX / DEMOS).glob("*.expected")):
        if transcript.name not in named_transcript:
            failures.append(f"D4 {transcript.name} belongs to no named program")

    facts.append(
        f"D1/D2/D4 {len(tutorials)} tutorial(s), {len(programs)} program(s) accounted for"
    )

    # D3: the programs themselves.
    if not programs:
        return failures, facts
    sibling = _load_sibling("docsexamples_gate.py")
    etl, why = sibling._find_etl(dict(__import__("os").environ), pathlib.Path.home())
    compiler = shutil.which("g++") or shutil.which("c++")
    c_compiler = shutil.which("gcc") or shutil.which("cc")
    if compiler is None:
        facts.append("D3 SKIP no C++ compiler on PATH, so the programs were not run")
        return failures, facts

    work = pathlib.Path(tempfile.mkdtemp(prefix="doxexamples-"))
    matched, ran, skipped = 0, 0, []
    try:
        for program in programs:
            needs_project = bool(
                re.search(
                    r'#\s*include\s*[<"]xpert/', program.read_text(encoding="utf-8")
                )
            )
            if needs_project and etl is None:
                skipped.append(program.name)
                continue
            exe = work / program.stem
            is_c = program.suffix == ".c"
            if is_c and c_compiler is None:
                skipped.append(program.name)
                continue

            links = (
                [str(tu) for tu in sibling._library_tus(root)] if needs_project else []
            )
            includes = (
                ["-I", str(root / "include"), "-isystem", etl] if needs_project else []
            )

            if is_c:
                # Compiled as C and linked by the C++ driver, which is what the page tells
                # the reader to do and what keeps a `void *` conversion out of sight.
                obj = work / f"{program.stem}.o"
                build = subprocess.run(
                    [
                        c_compiler,
                        "-std=c11",
                        "-Wall",
                        "-Wextra",
                        "-Werror",
                        *includes,
                        "-c",
                        str(program),
                        "-o",
                        str(obj),
                    ],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                if build.returncode == 0:
                    build = subprocess.run(
                        [
                            compiler,
                            "-std=c++17",
                            str(obj),
                            *includes,
                            *links,
                            "-o",
                            str(exe),
                        ],
                        capture_output=True,
                        text=True,
                        check=False,
                    )
            else:
                build = subprocess.run(
                    [
                        compiler,
                        "-std=c++17",
                        "-Wall",
                        "-Wextra",
                        "-Werror",
                        *includes,
                        str(program),
                        *links,
                        "-o",
                        str(exe),
                    ],
                    capture_output=True,
                    text=True,
                    check=False,
                )

            if build.returncode != 0:
                first = " / ".join((build.stderr or "").strip().splitlines()[:2])
                failures.append(f"D3 {program.name} does not compile: {first}")
                continue

            run = subprocess.run(
                [str(exe)], capture_output=True, text=True, check=False
            )
            if run.returncode != 0:
                failures.append(
                    f"D3 {program.name} exited {run.returncode}: {(run.stderr or '').strip()[:160]}"
                )
                continue
            ran += 1
            transcript = program.with_suffix(".expected")
            if transcript.is_file() and run.stdout != transcript.read_text(
                encoding="utf-8"
            ):
                failures.append(
                    f"D3 {program.name} stdout differs from {transcript.name}; the page shows an "
                    f"output the program does not print -- regenerate the transcript from the program"
                )
                continue
            matched += 1
    finally:
        shutil.rmtree(work, ignore_errors=True)

    if skipped:
        facts.append(
            f"D3 {matched}/{ran} program(s) compiled and matched; {len(skipped)} need the project "
            f"headers and this runner has no ETL (looked at {why}) -- run `conan create .` once, "
            f"or set ETL_INC, to check them"
        )
    else:
        facts.append(
            f"D3 {matched}/{ran} program(s) compiled and matched their transcripts"
        )
    return failures, facts


# ---------------------------------------------------------------------------
# --selftest
# ---------------------------------------------------------------------------


def _tree(root: pathlib.Path, tutorial: str, name: str = "demo") -> None:
    folder = root / DOX / DEMOS
    folder.mkdir(parents=True, exist_ok=True)
    (folder / f"{name}.dox").write_text(tutorial, encoding="utf-8")
    (folder / f"{name}.cxx").write_text(
        '#include <cstdio>\nint main() { std::printf("x\\n"); }\n', encoding="utf-8"
    )
    (folder / f"{name}.expected").write_text("x\n", encoding="utf-8")


GOOD = """/** @example {name}.cxx
 * @par [en] English prose.
 * @par [zh] 中文段落。
 * @include {name}.expected
 */
"""


def _expect(name: str, marker: str | None, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="doxexamples-"))
    try:
        builder(tmp)
        failures, _ = check(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if marker is None else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def selftest() -> int:
    def green(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo"))

    def no_lang(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo").replace(" * @par [zh] 中文段落。\n", ""))

    def no_program(root: pathlib.Path) -> None:
        folder = root / DOX / DEMOS
        folder.mkdir(parents=True)
        (folder / "demo.dox").write_text(GOOD.format(name="demo"), encoding="utf-8")

    def no_transcript(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo"))
        (root / DOX / DEMOS / "demo.expected").unlink()

    def not_shown(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo").replace(" * @include demo.expected\n", ""))

    def outside_demos(root: pathlib.Path) -> None:
        folder = root / DOX
        folder.mkdir(parents=True)
        (folder / "demo.dox").write_text(GOOD.format(name="demo"), encoding="utf-8")
        (folder / "demo.cxx").write_text("int main() { return 0; }\n", encoding="utf-8")
        (folder / "demo.expected").write_text("", encoding="utf-8")

    def orphan_program(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo"))
        (root / DOX / DEMOS / "spare.cxx").write_text(
            "int main() { return 0; }\n", encoding="utf-8"
        )

    def stale_transcript(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo"))
        (root / DOX / DEMOS / "demo.expected").write_text("y\n", encoding="utf-8")

    def broken_program(root: pathlib.Path) -> None:
        _tree(root, GOOD.format(name="demo"))
        (root / DOX / DEMOS / "demo.cxx").write_text(
            "int main() { return nope; }\n", encoding="utf-8"
        )

    cases = [
        ("a well-formed page passes", None, green),
        ("a page with only one language fails", "D2", no_lang),
        ("a tutorial outside demos/ fails", "D2", outside_demos),
        ("an @example naming no file fails", "D1", no_program),
        ("a program with no transcript fails", "D1", no_transcript),
        ("a transcript the page never shows fails", "D1", not_shown),
        ("a program no tutorial names fails", "D4", orphan_program),
        ("a transcript the program no longer prints fails", "D3", stale_transcript),
        ("a program that does not compile fails", "D3", broken_program),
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
        print(f"[doxexamples] {fact}")
    if failures:
        print(f"[doxexamples] FAIL {len(failures)} problem(s)")
        for failure in failures:
            print(f"  - {failure}")
        return 1
    print("[doxexamples] ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
