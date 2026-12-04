#!/usr/bin/env python3
"""xpert tool-version gate — a printed version is a log line; a compared one is a gate.

Q7 asks for two things: the versions the gates run under must be printed **and** compared
against a pin, and every conditional-compilation branch must belong to a declared platform.
This file owns the first half.

The state it was written against: `gates.py` printed `clang-format 23.1.0` and
`clang-tidy ...` at the top of every run and compared neither against anything. One of them
had nothing to be compared against — it was installed with `apt-get install -y clang-tidy`,
so a clang-tidy release could change the check set, `WarningsAsErrors` could turn a new check
into a red build, and no commit in this repository would have changed.

Three pin forms, because they are genuinely different situations rather than one rule with
exceptions:

  exact     a literal the installer must contain. T1 reds when it is deleted, T4 reds when
            the binary on PATH disagrees, T5 reds when another install line omits it
  metadata  the pin lives in metadata.json because conan consumes it there, so there is no
            installer line to annotate
  null      no pin. That is a debt, not a policy: T2 requires `why` and `exit`, and every
            run prints the list. A silent float is the thing this gate exists to refuse

The rules:

  T1  every declared pin is still enforced where the declaration says it is
  T2  every unpinned tool says why, and what would close it; the run prints them
  T3  every tool the template's gate runner names through `_require(...)` is declared here,
      so adding a tool without describing its version situation is red in the same commit
  T4  when a pinned tool is on PATH, its `--version` must contain the pin. When it is not,
      the tool is counted and named as not compared, so "compared" is never inferred from
      silence. This rule has a precondition -- the pinned binary has to be the one on PATH --
      and that precondition belongs to whoever runs the gates: `provision.py` installs
      `<id>==<pin>` from tools.json before the checks, and SKIPs with a count where it cannot
  T5  a pinned tool's pin cannot be skipped by a second install site: any workflow line that
      installs it must carry the pin, discovered rather than declared
  T6  a config value declares no comment. YAML folds `Key: >` into one string, so a `#` line
      written inside the block becomes a pattern that matches nothing -- which is how
      bugprone-* was off for the life of `.clang-tidy` while the file read as if it were on
  T7  the version a gate *prints* is the version it compared. T4 reads the tool's own
      output; T7 reads the line `gates.py` puts in the log, because that line is what a
      reader cites as evidence that the pinned binary ran. `_version()` returned
      `lines[0]`, and clang-tidy's first line is "LLVM (http://llvm.org/):", so the tidy
      gate logged a banner where the version belongs (I26)

`compare: "none"` exists for a pin that is not about the PATH binary -- metadata.json's cmake
is a conan build_require, so the pinned 4.2.3 lives in the cache while the cmake on PATH is
the distribution's 3.28.3. The first run of this gate compared those two and reported a
correct machine as broken, which is the one failure mode a version gate must not have.

T4 is where honesty costs something. This file used to claim that the project-gates job is a
bare runner where none of these tools exist; it is not. `ubuntu-latest` ships clang-format and
clang-tidy 21.1.8, so the first real run of these gates reddened on a version nobody had
installed -- the rule was right, the document was wrong. `provision.py` now puts the pinned
build on PATH, and where it cannot (no pip) this gate counts and names what it did not
compare instead of returning a green tick. A gate that reported "versions ok" having compared
nothing would be the false green the whole directory exists to prevent.
"""

from __future__ import annotations

import importlib.util
import json
import pathlib
import re
import shutil
import subprocess
import sys

PROJECT = pathlib.Path(".github") / "project"
CONFIG = "tools.json"

PIN_FORMS = ("exact", "metadata", None)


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


def _read(root: pathlib.Path, rel: str) -> tuple[str | None, str | None]:
    try:
        return (root / rel).read_text(encoding="utf-8"), None
    except OSError as exc:
        return None, f"{rel} cannot be read: {exc}"


def _version_output(root: pathlib.Path, tool: dict, which=shutil.which) -> str | None:
    """The whole `<tool> <version_arg>` output, or None when the tool is not on PATH.

    The whole output, not its first line. `clang-tidy --version` opens with
    "LLVM (http://llvm.org/):" and puts "LLVM version 23.1.6" on the second line, so a
    first-line comparison would have called a correctly pinned machine broken -- the one
    failure mode a version gate must not have.
    """
    exe = which(str(tool.get("id") or ""))
    if not exe:
        return None
    arg = str(tool.get("version_arg") or "--version")
    try:
        out = subprocess.run([exe, arg], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return None
    text = ((out.stdout or "") + (out.stderr or "")).strip()
    return text or None


def _pin_matches(output: str, pin: str) -> bool:
    """Does `output` state `pin` as a whole version, anywhere in it?

    Boundaries matter: "23.1.6" must not be satisfied by "23.1.60".
    """
    return re.search(rf"(?<![\w.]){re.escape(str(pin))}(?![\w.])", output) is not None


def _first_line(text: str) -> str:
    return text.strip().splitlines()[0] if text.strip() else ""


def _install_lines(root: pathlib.Path, tool_id: str, verbs: list[str]) -> list[tuple[str, int, str]]:
    """Every workflow line that installs `tool_id`, as (file, line, text)."""
    found = []
    for wf in sorted((root / ".github" / "workflows").glob("*.yml")):
        try:
            text = wf.read_text(encoding="utf-8")
        except OSError:
            continue
        for index, line in enumerate(text.splitlines(), 1):
            if tool_id not in line:
                continue
            if not any(verb in line for verb in verbs):
                continue
            found.append((wf.relative_to(root).as_posix(), index, line.strip()))
    return found


def _config_scalars(root: pathlib.Path, rel: str, key: str) -> list[tuple[int, str]]:
    """Every scalar value declared for `key`, as (line, joined text).

    YAML's `>`/`|` forms fold the indented block into one string, and a `#` line inside that
    block is content, not a comment. A parser that stopped at the first line would report a
    config as clean while most of its value was an unusable token.
    """
    text, err = _read(root, rel)
    if err:
        return []
    lines = text.splitlines()
    values = []
    for index, line in enumerate(lines):
        head = re.match(rf"^{re.escape(key)}\s*:\s*([>|][-+]?)?\s*(.*)$", line)
        if not head:
            continue
        marker, inline = head.group(1), head.group(2).strip()
        if not marker:
            values.append((index + 1, inline))
            continue
        block = []
        for follow in lines[index + 1 :]:
            if follow.strip() and not follow.startswith((" ", "\t")):
                break
            block.append(follow.strip())
        values.append((index + 1, " ".join(part for part in block if part)))
    return values


def check(root: pathlib.Path, notes: dict | None = None, which=shutil.which) -> list[str]:
    """Every static rule's findings.

    `notes` is an optional out-parameter for counts that are not findings: T7 compares two
    things (the tool's own output, and the line the gate prints from it) and *neither*
    comparison can be made for a tool that is not installed here. T4 reports that gap; T7
    used to discard it, so a run that compared one tool out of three looked exactly like a
    run that compared all three (I27). A count that only appears when it is interesting is
    a count nobody can trust, so main() prints it unconditionally.
    """
    doc, err = _load(root)
    if err:
        return [err]

    failures: list[str] = []
    tools = doc.get("tools") or []
    if not tools:
        failures.append("tools is empty: an inventory that lists nothing proves nothing")

    verbs = [str(v) for v in (doc.get("install_verbs") or ["apt-get install", "pip install"])]
    seen = set()
    for tool in tools:
        tid = str(tool.get("id") or "")
        if not tid:
            failures.append("a tool entry has no id")
            continue
        if tid in seen:
            failures.append(f"{tid}: declared twice")
        seen.add(tid)

        form = tool.get("pin_form")
        pin = tool.get("pin")

        # T2: an unpinned tool is a declared debt, not a policy.
        if pin is None:
            for field in ("why", "exit"):
                if not str(tool.get(field) or "").strip():
                    failures.append(f"T2 {tid}: no pin and no {field}; a floating version must say so")
            if form is not None:
                failures.append(f"T2 {tid}: pin is null but pin_form is {form!r}; the two disagree")
            continue

        if form not in PIN_FORMS or form is None:
            failures.append(f"T1 {tid}: pin_form {form!r} is not one of {[f for f in PIN_FORMS if f]}")
            continue

        # T1: the pin is still enforced where the declaration says.
        installs = tool.get("installs") or []
        if not installs:
            failures.append(f"T1 {tid}: pinned to {pin!r} but names no install site, so nothing holds it")
        for site in installs:
            rel = str(site.get("file") or "")
            fragment = str(site.get("must_contain") or "")
            text, read_err = _read(root, rel)
            if read_err:
                failures.append(f"T1 {tid}: {read_err}")
            elif not fragment:
                failures.append(f"T1 {tid}: install site {rel} names no fragment")
            elif fragment not in text:
                failures.append(
                    f"T1 {tid}: {rel} no longer contains {fragment!r}; the pin is declared but not enforced"
                )

        # T2b: declining to compare is allowed, but it has to say why.
        if str(tool.get("compare") or "path") == "none" and not str(tool.get("compare_why") or "").strip():
            failures.append(f"T2 {tid}: compare is 'none' with no compare_why; an uncompared pin is a claim")

        # T5: no second install site may skip the pin.
        for rel, line, text in _install_lines(root, tid, verbs):
            if str(pin) not in text:
                failures.append(
                    f"T5 {tid}: {rel}:{line} installs it without the pin {pin!r} ({text[:60]!r}); "
                    "a second site is a second version"
                )

    # T6: a config value must not contain a comment. `Checks: >` folds its block into one
    # string, so a `# Generic` line written "for readability" becomes a check pattern that
    # matches nothing while the check it describes stays off -- and nothing compares what the
    # config says against what it does (I22). This is decidable without the tool, so it runs
    # on a clean clone.
    for config in doc.get("configs") or []:
        rel = str(config.get("file") or "")
        key = str(config.get("key") or "")
        if not rel or not key:
            failures.append("T6 a configs entry needs both `file` and `key`")
            continue
        values = _config_scalars(root, rel, key)
        if not values:
            failures.append(f"T6 {rel}: declares no `{key}:` value at all")
            continue
        for line, value in values:
            tokens = [token.strip() for token in value.split(",")]
            swallowed = [token for token in tokens if token.startswith("#")]
            if swallowed:
                failures.append(
                    f"T6 {rel}:{line} `{key}` contains {swallowed[0]!r} as content, not a comment; "
                    "the lines after it are dead patterns, so the checks they name never run -- "
                    "move the explanation above the key"
                )

    # T7: the printed line must be the compared version.
    printed_failures, printed_compared, printed_absent = printer_failures(root, doc, which=which)
    failures.extend(printed_failures)
    if notes is not None:
        notes["t7_compared"] = printed_compared
        notes["t7_absent"] = printed_absent

    # T3: discovery -- a tool the template's runner needs must be described here.
    invoker = doc.get("invoker") or {}
    rel = str(invoker.get("file") or "")
    pattern = str(invoker.get("pattern") or "")
    if rel and pattern:
        text, read_err = _read(root, rel)
        if read_err:
            failures.append(f"T3 {read_err}")
        else:
            for name in sorted(set(re.findall(pattern, text))):
                if name not in seen:
                    failures.append(
                        f"T3 {invoker.get('file')} needs {name!r} but {CONFIG} does not describe it; "
                        "declare the pin, or declare why there is none"
                    )

    return failures


def _load_printer(root: pathlib.Path, rel: str):
    """The function the gate runner prints a tool's version with, or (None, why not).

    T7 has to call the real printer. The defect it exists for is a printer that returns the
    wrong *line* of output that is otherwise correct, and no amount of reading the tool's
    own output reveals which line the log will show. Importing the template's runner is the
    narrowest way to test it; a re-implementation here would test this file instead.
    """
    path = root / rel
    if not rel:
        return None, "tools.json names no invoker.file, so nothing prints a version"
    if not path.is_file():
        return None, f"{rel} is missing, so nothing prints a version"
    spec = importlib.util.spec_from_file_location("_xpert_gate_printer", path)
    if spec is None or spec.loader is None:
        return None, f"{rel} cannot be loaded as a module"
    module = importlib.util.module_from_spec(spec)
    try:
        spec.loader.exec_module(module)
    except Exception as exc:  # noqa: BLE001 - any import failure is the same finding
        return None, f"{rel} did not import ({exc.__class__.__name__}: {exc})"
    printer = getattr(module, "_version", None)
    if not callable(printer):
        return None, f"{rel} has no callable `_version`; the printed version cannot be checked"
    return printer, None


def printer_failures(
    root: pathlib.Path, doc: dict, which=shutil.which
) -> tuple[list[str], list[str], list[str]]:
    """(T7 failures, ids compared, ids that could not be printed here)."""
    failures: list[str] = []
    compared: list[str] = []
    not_compared: list[str] = []
    rel = str((doc.get("invoker") or {}).get("file") or "")
    printer, err = _load_printer(root, rel)
    if err:
        # Not a skip: an unverifiable printer is the state that let I26 live in a green build.
        failures.append(f"T7 {err}")
        return failures, compared, not_compared

    for tool in doc.get("tools") or []:
        tid = str(tool.get("id") or "")
        pin = tool.get("pin")
        if not tid or pin is None:
            continue
        if str(tool.get("compare") or "path") == "none":
            continue
        exe = which(tid)
        if not exe:
            not_compared.append(tid)
            continue
        try:
            printed = str(printer(exe))
        except Exception as exc:  # noqa: BLE001 - a printer that raises prints nothing
            failures.append(f"T7 {tid}: printing the version raised {exc.__class__.__name__}: {exc}")
            continue
        compared.append(tid)
        if not _pin_matches(printed, str(pin)):
            failures.append(
                f"T7 {tid}: the gate prints {printed!r}, which does not state the pin {pin!r}; "
                "the line a reader consults cannot confirm which binary ran"
            )
    return failures, compared, not_compared


def compare(root: pathlib.Path, doc: dict,
            which=shutil.which) -> tuple[list[str], list[str], list[str], list[str]]:
    """(mismatches, compared ids, not-on-PATH ids, not-comparable ids)."""
    mismatches, compared, absent, skipped = [], [], [], []
    for tool in doc.get("tools") or []:
        tid = str(tool.get("id") or "")
        if not tid:
            continue
        # `compare: "none"` is for a pin that is not about the PATH binary. metadata.json's
        # cmake is a conan build_require: the pinned 4.2.3 lives in the conan cache and the
        # cmake on PATH is the distribution's 3.28.3. Comparing the wrong binary would have
        # reported a real machine as broken -- this gate did exactly that on its first run.
        if str(tool.get("compare") or "path") == "none":
            skipped.append(tid)
            continue
        output = _version_output(root, tool, which=which)
        if output is None:
            absent.append(tid)
            continue
        compared.append(tid)
        pin = tool.get("pin")
        if pin is not None and not _pin_matches(output, str(pin)):
            mismatches.append(
                f"T4 {tid}: on PATH reports {_first_line(output)!r}, but {CONFIG} pins {pin!r}; "
                "formatting or warnings from a different binary make a clean tree look dirty"
            )
    return mismatches, compared, absent, skipped


# --- selftest -------------------------------------------------------------

WORKFLOW = """name: ci
jobs:
  linters:
    steps:
      - run: |
          sudo apt-get install -y clang-tidy $DEPS
          python3 -m pip install --only-binary :all: clang-format==23.1.0
          curl -sSL -o /tmp/g.tar.gz https://example/gitleaks_8.18.4_linux_x64.tar.gz
"""

GATES = """import re
import subprocess

VERSION_LIKE = re.compile(r'\\d+\\.\\d+')


def _version(exe):
    out = subprocess.run([exe, '--version'], capture_output=True, text=True)
    lines = [l.strip() for l in (out.stdout or out.stderr).splitlines() if l.strip()]
    if not lines:
        return 'unknown'
    for line in lines:
        if VERSION_LIKE.search(line):
            return line
    return lines[0]


def cmd_format():
    exe = _require('clang-format', 'install it')

def cmd_tidy():
    exe = _require('clang-tidy', 'install it')
"""


def _data(**patch):
    base = {
        "schema": 1,
        "invoker": {"file": "gates.py", "pattern": "_require\\('([a-z0-9-]+)'"},
        "install_verbs": ["apt-get install", "pip install"],
        "configs": [{"file": ".clang-tidy", "key": "Checks"}],
        "tools": [
            {
                "id": "clang-format",
                "pin": "23.1.0",
                "pin_form": "exact",
                "version_arg": "--version",
                "installs": [
                    {"file": ".github/workflows/ci.yml", "must_contain": "clang-format==23.1.0"}
                ],
            },
            {
                "id": "clang-tidy",
                "pin": None,
                "version_arg": "--version",
                "why": "apt float",
                "exit": "pin it",
            },
            # Not invoked by gates.py in the fixture, so T3 stays quiet about it.
            {
                "id": "gitleaks",
                "pin": "8.18.4",
                "pin_form": "exact",
                "installs": [{"file": ".github/workflows/ci.yml", "must_contain": "gitleaks_8.18.4"}],
            },
        ],
    }
    base.update(patch)
    return base


TIDY_CLEAN = """---
# explain the disabled checks out here, where YAML reads a comment
Checks: >
  -*,
  performance-*,
  cppcoreguidelines-macro-usage
"""

TIDY_SWALLOWED = """---
Checks: >
  -*,
  # Generic
  bugprone-*,
  performance-*
"""


def _fixture(root: pathlib.Path, *, workflow=WORKFLOW, gates=GATES, doc=None, no_workflow=False, tidy=TIDY_CLEAN):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    (project / CONFIG).write_text(json.dumps(doc if doc is not None else _data(), ensure_ascii=False), encoding="utf-8")
    (root / "gates.py").write_text(gates, encoding="utf-8")
    (root / ".clang-tidy").write_text(tidy, encoding="utf-8")
    if not no_workflow:
        wf = root / ".github" / "workflows" / "ci.yml"
        wf.parent.mkdir(parents=True, exist_ok=True)
        wf.write_text(workflow, encoding="utf-8")
    return root


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(__import__("tempfile").mkdtemp(prefix="toolver-"))
    try:
        builder(tmp)
        # Nothing is on PATH inside a fixture. The first version let `check` ask the host, and
        # the `green fixture passes` case began failing the moment gitleaks was installed here:
        # a fixture whose verdict depends on which tools the machine happens to have is not a
        # fixture, it is a report about the machine (I42).
        failures = check(tmp, which=lambda _: None)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    hit = any(marker in f for f in failures) if marker else not failures
    print(f"  [{'ok' if hit else 'MISSED'}] {name}")
    if not hit:
        print(f"        expected {'no failure' if not marker else repr(marker)}")
        for f in failures:
            print(f"        got: {f}")
    return hit


def _with(**patch):
    return lambda t: _fixture(t, doc=_data(**{k: v for k, v in patch.items()}))


def _expect_matching() -> tuple[int, int]:
    """T4's matcher: the version may be on any line, and must match as a whole version."""
    cases = [
        ("a version on the second line still matches", "LLVM (http://llvm.org/):\n  LLVM version 23.1.6", "23.1.6", True),
        ("a longer version does not match a shorter pin", "tool 23.1.60", "23.1.6", False),
        ("a different version does not match", "clang-format version 23.1.5", "23.1.6", False),
    ]
    ok = 0
    for name, output, pin, expected in cases:
        got = _pin_matches(output, pin)
        hit = got == expected
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        expected {expected}, got {got} for {output!r} vs {pin!r}")
        ok += hit
    return ok, len(cases)


PRINTER_BUGGY = """import subprocess


def _version(exe):
    out = subprocess.run([exe, '--version'], capture_output=True, text=True)
    lines = (out.stdout or out.stderr).strip().splitlines()
    return lines[0] if lines else 'unknown'
"""

PRINTER_FIXED = """import re
import subprocess

VERSION_LIKE = re.compile(r'\\d+\\.\\d+')
FORMS = ('--version', 'version')


def _version(exe):
    banner = ''
    for form in FORMS:
        out = subprocess.run([exe, form], capture_output=True, text=True)
        lines = [l.strip() for l in (out.stdout or out.stderr).splitlines() if l.strip()]
        for line in lines:
            if VERSION_LIKE.search(line):
                return line
        if not banner and lines:
            banner = lines[0]
    return banner + ' (no version number in the output)' if banner else 'unknown'
"""

# The other half of the same question: `--version` is a convention, not a law, and a tool that
# answers a subcommand replies to the flag form with an error. Asking one way while the
# inventory declares the other is how gitleaks reported "no version number in the output"
# locally the moment it was installed -- the message described a titleless banner when the
# truth was that nobody had asked the question the tool answers (I42).
PRINTER_FLAG_ONLY = """import re
import subprocess

VERSION_LIKE = re.compile(r'\\d+\\.\\d+')


def _version(exe):
    out = subprocess.run([exe, '--version'], capture_output=True, text=True)
    lines = [l.strip() for l in (out.stdout or out.stderr).splitlines() if l.strip()]
    if not lines:
        return 'unknown'
    for line in lines:
        if VERSION_LIKE.search(line):
            return line
    return lines[0] + ' (no version number in the output)'
"""

# The shapes the two real builds actually print. Debian's clang-tidy is one line; the pip
# wheel opens with a banner. A fixture that used only the one-line shape would have passed
# with the bug in place, which is the trap the first version of the S7 fixtures fell into.
LLVM_MULTILINE = "LLVM (http://llvm.org/):\n  LLVM version 23.1.6\n  Optimized build.\n"
DEBIAN_ONE_LINE = "Ubuntu LLVM version 23.1.6\n"
BANNER_ONLY = "LLVM (http://llvm.org/):\n"


def _expect_printer() -> tuple[int, int]:
    """T7's fixtures: a fake binary, a printer, and what the printed line may claim."""
    import tempfile

    cases = [
        ("T7 a multi-line version logged from line one fails",
         "does not state the pin", PRINTER_BUGGY, LLVM_MULTILINE, [23, 1, 6]),
        ("T7 the version line is found in multi-line output",
         "", PRINTER_FIXED, LLVM_MULTILINE, [23, 1, 6]),
        ("T7 a one-line version still passes with either printer",
         "", PRINTER_BUGGY, DEBIAN_ONE_LINE, [23, 1, 6]),
        ("T7 output with no version number fails rather than reading as a version",
         "does not state the pin", PRINTER_FIXED, BANNER_ONLY, [23, 1, 6]),
        ("T7 a missing printer fails",
         "no callable `_version`", None, LLVM_MULTILINE, [23, 1, 6]),
        # gitleaks is the tool that made this necessary: `tools.json` says its version comes
        # from the `version` subcommand, `gates.py` asked `--version`, and the disagreement was
        # invisible while the binary was absent.
        ("T7 a subcommand-style tool is read by asking that subcommand",
         "", PRINTER_FIXED, ("unknown flag: --version\n", "8.18.4\n"), [8, 18, 4]),
        ("T7 asking only the flag form cannot see a subcommand-style tool",
         "does not state the pin", PRINTER_FLAG_ONLY, ("unknown flag: --version\n", "8.18.4\n"),
         [8, 18, 4]),
    ]
    ok = 0
    for name, marker, printer, output, pin_parts in cases:
        tmp = pathlib.Path(tempfile.mkdtemp(prefix="toolver-t7-"))
        try:
            (tmp / "gates.py").write_text(printer if printer is not None else "x = 1\n",
                                          encoding="utf-8")
            exe = tmp / "fake-tool"
            if isinstance(output, tuple):
                # A tool that answers a subcommand and rejects the flag. Two different strings
                # for two different questions, because a fake that printed the same thing for
                # both could not tell the two printers apart.
                flag_output, sub_output = output
                exe.write_text(
                    "#!/bin/sh\n"
                    'case "$1" in\n'
                    f"  --version) cat <<'EOF'\n{flag_output}EOF\n  ;;\n"
                    f"  *) cat <<'EOF'\n{sub_output}EOF\n  ;;\n"
                    "esac\n",
                    encoding="utf-8")
            else:
                exe.write_text(f"#!/bin/sh\ncat <<'EOF'\n{output}EOF\n", encoding="utf-8")
            exe.chmod(0o755)
            doc = {
                "invoker": {"file": "gates.py"},
                "tools": [{"id": "fake-tool", "pin": ".".join(str(n) for n in pin_parts),
                           "pin_form": "exact"}],
            }
            failures, _, _ = printer_failures(tmp, doc, which=lambda _: str(exe))
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        hit = any(marker in f for f in failures) if marker else not failures
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        expected {'no failure' if not marker else repr(marker)}")
            for f in failures:
                print(f"        got: {f}")
        ok += hit
    tally_pass, tally_total = _expect_t7_tally()
    notes_pass, notes_total = _expect_t7_notes()
    return (
        ok + tally_pass + notes_pass,
        len(cases) + tally_total + notes_total,
    )


def _expect_summary() -> tuple[int, int]:
    """The line a reader takes as "were the pins checked here?".

    The defect it holds shut: the summary read `5 pinned, 5 compared` on a machine where
    gitleaks had not been compared, because the unpinned git and python3 were counted into
    `compared`. Two adjacent fives answer the question with the wrong number (I43). The
    fixture states the case the CI log actually showed, not a tidier one.
    """
    doc = {
        "tools": [
            {"id": "a", "pin": "1.0"},
            {"id": "b", "pin": "2.0"},
            {"id": "git", "pin": None},
            {"id": "python3", "pin": None},
        ]
    }
    cases = [
        (
            "the pinned compared count excludes unpinned tools",
            summary_line(doc, ["a", "git", "python3"], ["b"], []) ==
            "[toolver] ok 2 pinned: 1 compared on this machine, 1 absent (b); 2 unpinned",
        ),
        (
            "an absent pin is named rather than folded into a total",
            "absent (b)" in summary_line(doc, ["a"], ["b"], []),
        ),
        (
            "not-comparable pins are named too",
            "not comparable (c)" in summary_line(doc, ["a"], [], ["c"]),
        ),
        (
            "a machine with nothing installed says zero rather than a plausible number",
            summary_line({"tools": [{"id": "a", "pin": "1.0"}]}, [], ["a"], []).startswith(
                "[toolver] ok 1 pinned: 0 compared"),
        ),
    ]
    ok = 0
    for name, hit in cases:
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        ok += hit
    return ok, len(cases)


def _expect_t7_notes() -> tuple[int, int]:
    """The wiring: `check()` must hand its tally to whoever reports.

    The rule was right and its count was computed -- and then thrown away, so the log of a
    run that compared 1 of 4 tools was byte-identical to a run that compared 4 of 4. A
    fixture on `printer_failures` alone cannot see that: the defect was one discarded
    return value away from it (I27).
    """
    import tempfile

    tmp = pathlib.Path(tempfile.mkdtemp(prefix="toolver-notes-"))
    try:
        (tmp / PROJECT).mkdir(parents=True, exist_ok=True)
        doc = {
            "invoker": {"file": "gates.py"},
            "tools": [
                {"id": "definitely-not-installed", "pin": "1.2.3", "pin_form": "exact"},
                {"id": "cache-only", "pin": "9.9.9", "pin_form": "metadata",
                 "compare": "none", "compare_why": "lives in a package cache"},
            ],
        }
        (tmp / PROJECT / CONFIG).write_text(json.dumps(doc), encoding="utf-8")
        (tmp / "gates.py").write_text(PRINTER_FIXED, encoding="utf-8")
        notes: dict = {}
        check(tmp, notes)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    # Both keys must exist even when they are empty: "compared 0 of 1" and "compared nothing
    # at all" are different facts, and only a present-but-empty list states the first.
    checks = [
        ("T7 check() hands back a compared list, even when it is empty",
         notes.get("t7_compared") == []),
        ("T7 check() names the tool it could not compare",
         notes.get("t7_absent") == ["definitely-not-installed"]),
        # Both keys must exist first: a check that reads `notes.get(k) or []` is satisfied
        # by the key being absent, which is exactly the state this fixture exists to catch.
        ("T7 check() keeps a compare:none pin out of the tally",
         "t7_compared" in notes and "t7_absent" in notes
         and "cache-only" not in notes["t7_compared"]
         and "cache-only" not in notes["t7_absent"]),
    ]
    ok = 0
    for name, hit in checks:
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        got notes = {notes}")
        ok += hit
    return ok, len(checks)


def _expect_t7_tally() -> tuple[int, int]:
    """The count must be reported, and must be the truth (I27).

    A gate that compares 1 of 4 tools and prints nothing about it is indistinguishable from
    one that compared all 4. These two fixtures hold the tally honest: an installed tool is
    counted as compared, an uninstalled one is named as not compared, and `compare: none` is
    in neither because that pin is not about the PATH binary.
    """
    import tempfile

    cases = [
        ("T7 counts an installed tool as compared and names the missing one",
         ["fake-tool"], 1, 1, ()),
        ("T7 a run that compared nothing says 0 rather than staying silent",
         [], 0, 2, ()),
        ("T7 compare:none is eligible for neither list",
         [], 0, 2, ("cache-only",)),
    ]
    ok = 0
    for index, (name, present, want_compared, want_absent, excluded) in enumerate(cases):
        tmp = pathlib.Path(tempfile.mkdtemp(prefix="toolver-tally-"))
        try:
            (tmp / "gates.py").write_text(PRINTER_FIXED, encoding="utf-8")
            exe = tmp / "fake-tool"
            exe.write_text(f"#!/bin/sh\ncat <<'EOF'\n{LLVM_MULTILINE}EOF\n", encoding="utf-8")
            exe.chmod(0o755)
            tools = [
                {"id": "fake-tool", "pin": "23.1.6", "pin_form": "exact"},
                {"id": "ghost-tool", "pin": "1.2.3", "pin_form": "exact"},
            ]
            if index == 2:
                tools.append({"id": "cache-only", "pin": "9.9.9", "pin_form": "metadata",
                              "compare": "none", "compare_why": "lives in a package cache"})
            doc = {"invoker": {"file": "gates.py"}, "tools": tools}
            failures, compared, absent = printer_failures(
                tmp, doc, which=lambda tid: str(exe) if tid in present else None
            )
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        got = (len(compared), len(absent))
        want = (want_compared, want_absent)
        # A missing binary is a count, not a finding: the rule must stay quiet while the
        # tally reports the gap. `compare: none` belongs to neither list, because that pin
        # is not about the PATH binary at all.
        leaked = [tid for tid in excluded if tid in compared or tid in absent]
        hit = got == want and not failures and not leaked
        print(f"  [{'ok' if hit else 'MISSED'}] {name}")
        if not hit:
            print(f"        expected compared/absent {want} with no failure and no {excluded}, "
                  f"got {got} / {failures} / leaked {leaked}")
        ok += hit
    return ok, len(cases)


def selftest() -> int:
    print("toolver_gate selftest")
    fmt = _data()["tools"][0]
    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "T1 a pin deleted from the installer fails",
            "the pin is declared but not enforced",
            lambda t: _fixture(t, workflow=WORKFLOW.replace("clang-format==23.1.0", "clang-format")),
        ),
        (
            "T1 a pinned tool with no install site fails",
            "names no install site",
            lambda t: _with(tools=[{**fmt, "installs": []}, _data()["tools"][1], _data()["tools"][2]])(t),
        ),
        (
            "T2 an unpinned tool with no exit fails",
            "must say so",
            lambda t: _with(
                tools=[fmt, {"id": "clang-tidy", "pin": None, "why": "apt float"}, _data()["tools"][2]]
            )(t),
        ),
        (
            "T2 a null pin with a pin_form fails",
            "the two disagree",
            lambda t: _with(
                tools=[
                    fmt,
                    {"id": "clang-tidy", "pin": None, "pin_form": "exact", "why": "w", "exit": "e"},
                    _data()["tools"][2],
                ]
            )(t),
        ),
        (
            "T3 a tool the runner needs but nobody described fails",
            "does not describe it",
            lambda t: _fixture(t, gates=GATES + "\ndef other():\n    _require('gcovr', 'install it')\n"),
        ),
        (
            "T2 compare:none without a reason fails",
            "an uncompared pin is a claim",
            lambda t: _with(
                tools=[
                    {**fmt, "compare": "none"},
                    _data()["tools"][1],
                    _data()["tools"][2],
                ]
            )(t),
        ),
        (
            "T5 a second install site without the pin fails",
            "a second site is a second version",
            lambda t: _fixture(
                t,
                workflow=WORKFLOW
                + '      - run: |\n          python3 -m pip install --only-binary :all: clang-format\n',
            ),
        ),
        (
            "T6 a comment swallowed into a folded scalar fails",
            "as content, not a comment",
            lambda t: _fixture(t, tidy=TIDY_SWALLOWED),
        ),
        (
            "T6 a comment above the key passes",
            "",
            lambda t: _fixture(t, tidy=TIDY_CLEAN),
        ),
        (
            "T6 a config with no such key fails",
            "declares no `Checks:` value",
            lambda t: _fixture(t, tidy="---\nCheckOptions: []\n"),
        ),
        ("an empty inventory fails", "lists nothing", _with(tools=[])),
        (
            "T1 an unknown pin_form fails",
            "is not one of",
            lambda t: _with(tools=[{**fmt, "pin_form": "loose"}, _data()["tools"][1], _data()["tools"][2]])(t),
        ),
        (
            "a tool declared twice fails",
            "declared twice",
            lambda t: _with(tools=[fmt, fmt, _data()["tools"][1], _data()["tools"][2]])(t),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    total = len(cases)
    # Each helper reports its own size. A hand-added total was correct until a fixture was
    # appended to one of them, at which point the line read `30/28` -- a count that cannot be
    # true, which is worse than no count at all.
    for helper in (_expect_matching, _expect_printer, _expect_summary):
        helper_pass, helper_total = helper()
        passed += helper_pass
        total += helper_total
    print(f"  {passed}/{total} fixtures behaved")
    return 0 if passed == total else 1


def summary_line(doc: dict, compared: list[str], absent: list[str],
                 skipped: list[str]) -> str:
    """The one line a reader takes as "were the pins checked here?".

    It used to read `5 pinned, 5 compared`, where the five compared included the *unpinned*
    git and python3 while gitleaks had not been compared at all. Two adjacent fives read as
    "every pin was checked", which is the only thing this line exists to say accurately.
    A pinned tool that is absent is a gap in the pin's evidence, so it is named as one
    instead of being folded into a total that looks complete (I43).
    """
    tools = doc.get("tools") or []
    pinned = [t for t in tools if t.get("pin") is not None]
    unpinned = [t for t in tools if t.get("pin") is None]
    pinned_ids = {str(t.get("id")) for t in pinned}
    pinned_compared = [tid for tid in compared if tid in pinned_ids]
    pinned_absent = [tid for tid in absent if tid in pinned_ids]
    gap = ""
    if pinned_absent:
        gap += f", {len(pinned_absent)} absent ({', '.join(pinned_absent)})"
    if skipped:
        gap += f", {len(skipped)} not comparable ({', '.join(skipped)})"
    return (
        f"[toolver] ok {len(pinned)} pinned: {len(pinned_compared)} compared on this machine"
        f"{gap}; {len(unpinned)} unpinned"
    )


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()

    root = pathlib.Path(".").resolve()
    notes: dict = {}
    failures = check(root, notes)
    doc, _ = _load(root)
    if doc:
        mismatches, compared, absent, skipped = compare(root, doc)
        failures = [*failures, *mismatches]
    else:
        compared, absent, skipped = [], [], []

    if failures:
        print(f"[toolver] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1

    unpinned = [t for t in (doc or {}).get("tools") or [] if t.get("pin") is None]
    print(summary_line(doc or {}, compared, absent, skipped))
    # T7's own tally, printed whether or not it is interesting. The rule compares two things
    # -- the tool's own output and the line the gate prints from it -- and a tool that is not
    # installed here gets neither. Saying "printed 1 of 3" is the difference between a check
    # that passed and a check that never ran (I27).
    t7_compared = notes.get("t7_compared") or []
    t7_absent = notes.get("t7_absent") or []
    t7_eligible = len(t7_compared) + len(t7_absent)
    if t7_eligible:
        print(
            f"[toolver] T7 compared the printed version of {len(t7_compared)} of "
            f"{t7_eligible} eligible tool(s)"
        )
    if t7_absent:
        print(
            f"[toolver] T7 could not print {len(t7_absent)} tool(s) that are not on PATH: "
            f"{', '.join(t7_absent)}"
        )
    if absent:
        print(
            f"[toolver] {len(absent)} tool(s) not on PATH, so their version was NOT compared: "
            f"{', '.join(absent)}"
        )
    if skipped:
        print(
            f"[toolver] {len(skipped)} pin(s) applied somewhere other than PATH, so it was NOT "
            f"compared here: {', '.join(skipped)}"
        )
    if unpinned:
        print(
            f"[toolver] {len(unpinned)} tool(s) declared unpinned, with an exit: "
            f"{', '.join(str(t.get('id')) for t in unpinned)}"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
