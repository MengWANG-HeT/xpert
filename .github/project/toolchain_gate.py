#!/usr/bin/env python3
"""xpert toolchain gate — a pinned toolchain that quietly unpins itself is not pinned.

The release decision is that the cross compilers come from `workspace/toolchains/`, whose
artifact is pinned by the sha256 in its own recipe. Measured before this gate existed: the
resolver *preferred* that directory and then fell back to PATH and `/opt/tools` with a
warning. Remove `dist/` and the build still succeeded — on `/usr/bin/arm-none-eabi-g++`
13.2.1 instead of Arm 14.3.Rel1 — so an SiL report could say "the pinned toolchain" while
a different compiler produced the numbers. A pin that only holds while nobody moves the
directory is a preference.

    C1  a version the provisioner asks for is a version the recipe pins. Inventing a
        version here would send the download at a URL whose sha256 nobody wrote down.
    C2  no build script restates a version. The pin lives in the recipe and reaches the
        build through MANIFEST.json; a second copy is a thing that drifts.
    C3  every provisioned artifact matches the sha256 its recipe pins. This is the check
        that makes "provisioned" mean something; it abstains when nothing is provisioned.
    C4  an absent toolchain is refused, and only an explicit opt-in restores the fallback.
        This is a behavioural probe, not a grep: it runs the resolver against an empty
        root and against an empty root plus the opt-in, and reads the exit codes.
    C5  a declaration names the same recipes the provisioner materialises. `toolchains.json`
        says which toolchain produced a SiL number; a name that no recipe can satisfy is a
        claim about an artifact that does not exist.
    C6  the run reports its own provenance. Both build scripts must call the report, and
        the resolver must record a source label for each executable — otherwise "which
        compiler ran" is answered by memory.

C1, C3 and C5 read `workspace/toolchains/`, which is gitignored, so they SKIP with a count
on a clean clone and decide on a workstation; C2, C4 and C6 read tracked files and always
run. That split is printed rather than implied, because a gate that silently checks less
is the defect this directory exists to refuse.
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
CONFIG = "toolchain.json"

# `("arm", "14.3.rel1", "arm-none-eabi")` in the provisioner's WANTED list.
WANTED = re.compile(r'\("(arm|rv)",\s*"([^"]+)",\s*"([^"]+)"\)')
# A version literal that belongs in a recipe, not in a build script.
VERSION_LITERAL = re.compile(
    r"\d+\.\d+\.rel\d+"            # Arm train, e.g. 14.3.rel1
    r"|\d+\.\d+\.\d+-\d"           # xpack release, e.g. 15.2.0-1
    r"|xpack-[a-z0-9-]+-gcc-\d"    # an xpack directory name with the version baked in
)
RECIPE_FOR = {"arm-toolchain": "arm", "rv-toolchain": "rv"}


def _load(root: pathlib.Path):
    path = root / PROJECT / CONFIG
    try:
        return json.loads(path.read_text(encoding="utf-8")), None
    except FileNotFoundError:
        return None, f"{PROJECT / CONFIG} is missing"
    except (OSError, json.JSONDecodeError) as exc:
        return None, f"{PROJECT / CONFIG} cannot be read: {exc}"


def parse_recipe(path: pathlib.Path) -> dict[str, dict[str, dict[str, str]]]:
    """conandata.yml -> {version: {triplet: {field: value}}}.

    Hand-parsed on purpose: the gate has to run in CI where PyYAML is not a declared
    dependency, and the file's shape is fixed (two-space version key, four-space triplet
    key, six-space scalars). Matching the key with a regex rather than testing for a
    trailing colon is not pedantry: the RISC-V recipe annotates its version lines
    (`"15.3.rel1":   # GCC 15 train ...`), and a colon test silently parsed nothing there --
    the first run of this gate reported every pin missing while the file was correct.
    """
    out: dict[str, dict[str, dict[str, str]]] = {}
    version = triplet = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        indent = len(line) - len(line.lstrip())
        body = line.strip()
        if indent == 2:
            match = re.match(r'"([^"]+)":', body)
            if match:
                version = match.group(1)
                out[version] = {}
                triplet = None
        elif indent == 4:
            match = re.match(r'"([^"]+)":', body) or re.match(r"([A-Za-z0-9_.-]+):", body)
            if match and version:
                triplet = match.group(1)
                out[version][triplet] = {}
        elif indent == 6 and version and triplet:
            key, _, raw = body.partition(":")
            value = raw.split("#")[0].strip().strip('"')
            out[version][triplet][key.strip()] = value
    return out


def provisioned_wanted(path: pathlib.Path) -> list[tuple[str, str, str]]:
    return WANTED.findall(path.read_text(encoding="utf-8"))


def code_lines(path: pathlib.Path):
    """Yield (lineno, text) for lines that are not whole-line comments.

    Whole-line only: a shell trailing `#` cannot be stripped reliably (`echo "a#b"`), and a
    rule that misfires on a string is a rule people switch off. The scripts keep comment
    lines comment-only, which this gate also enforces indirectly — a version literal moved
    into a trailing comment would still be found, and that is the safe direction.
    """
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if line.lstrip().startswith("#"):
            continue
        yield number, line


def probe_resolver(root: pathlib.Path, resolver: pathlib.Path) -> tuple[list[str], list[str]]:
    """C4: run the resolver and read exit codes.

    Two questions, because one is not enough. Without the opt-in it must *fail* even though
    a compiler is on PATH — otherwise the pin is a preference. With the opt-in it must
    succeed and say so — otherwise the escape hatch does not exist and the first person who
    needs it will edit the resolver instead.
    """
    failures: list[str] = []
    notes: list[str] = []
    # 不在仓库根下建临时目录：platform_gate 用 `git ls-files --others` 枚举未跟踪文件，
    # 一个活在仓库里的临时目录会被它看见。顺序执行时一般来不及碰上，但「一般」不是保证，
    # 而这条探针本来也不需要待在仓库里——它只需要一个没有 provision.py 的目录。
    empty = pathlib.Path(tempfile.mkdtemp(prefix="xpert-tc-empty-"))
    # 两步都要跑：xp_toolchain_cc 决定成败，xpert_toolchain_report 才是打 WARNING 的地方。
    # 只调前者会把「回退但不告警」判成通过，那正是这条规则要抓的东西。
    script = (
        'set -u; . "%s"; '
        'if r=$(xp_toolchain_cc arm-none-eabi arm-none-eabi-g++ ""); then '
        'printf "RESOLVED=%%s\\n" "$r"; rc=0; else rc=1; fi; '
        'xpert_toolchain_report >/dev/null; exit $rc' % resolver.resolve()
    )
    try:
        env = {"XPERT_TC_ROOT": str(empty), "PATH": "/usr/bin:/bin"}
        strict = subprocess.run(["bash", "-c", script], capture_output=True, text=True,
                                env=env, timeout=120)
        if strict.returncode == 0:
            failures.append(
                "C4 the resolver accepted a compiler outside workspace/toolchains with no opt-in "
                f"(resolved {strict.stdout.strip()!r}); an absent pin would go unnoticed"
            )

        env["XPERT_TC_ALLOW_PATH"] = "1"
        lenient = subprocess.run(["bash", "-c", script], capture_output=True, text=True,
                                 env=env, timeout=120)
        if lenient.returncode != 0:
            notes.append("C4 the opt-in XPERT_TC_ALLOW_PATH=1 did not resolve a compiler; "
                         "no distribution compiler is installed here, so only the strict half ran")
        elif "WARNING" not in lenient.stderr:
            failures.append(
                "C4 the opt-in resolved a compiler but did not print a WARNING; a fallback "
                "that reads like a normal resolution is the false green this rule refuses"
            )
    finally:
        shutil.rmtree(empty, ignore_errors=True)
    return failures, notes


def check(root: pathlib.Path) -> tuple[list[str], list[str], list[str], list[str]]:
    """Returns (failures, decided, abstained, notes).

    `decided` and `abstained` are rule ids, not input paths. The distinction matters: on a
    clean clone C2/C6 still decide while C1/C3/C5 cannot, and a summary that reports "ok 6
    rule(s)" would claim six verdicts where two exist. `notes` is not a pass either -- it
    records a rule that ran but could only answer half its question.
    """
    doc, err = _load(root)
    if err:
        return [f"C0 {err}"], [], [], []
    failures: list[str] = []
    decided: list[str] = []
    abstained: list[str] = []
    notes: list[str] = []
    absent: list[str] = []
    skips_absent: list[str] = []

    recipes_cfg = doc.get("recipes") or {}
    provisioner = root / str(doc.get("provisioner") or "workspace/toolchains/provision.py")
    manifest_path = root / str(doc.get("manifest") or "workspace/toolchains/dist/MANIFEST.json")
    resolver = root / str(doc.get("resolver") or "test_package/toolchain.sh")
    declaration = root / str(doc.get("declarations") or PROJECT / "toolchains.json")

    # Recipes are gitignored; parse them when they are here, and say so when they are not.
    parsed: dict[str, dict] = {}
    for kind, rel in recipes_cfg.items():
        path = root / str(rel)
        if not path.is_file():
            absent.append(str(path.relative_to(root)))
            continue
        try:
            parsed[kind] = parse_recipe(path)
        except OSError as exc:
            failures.append(f"C1 {rel} cannot be read: {exc}")

    # C1: every requested (kind, version, triplet) is pinned by that kind's recipe.
    wanted: list[tuple[str, str, str]] = []
    if provisioner.is_file():
        try:
            wanted = provisioned_wanted(provisioner)
        except OSError as exc:
            failures.append(f"C1 {provisioner} cannot be read: {exc}")
        if not wanted:
            failures.append(
                f"C1 {provisioner.relative_to(root)} declares no WANTED entry; the gate would "
                "then verify nothing and report green"
            )
        else:
            decided.append("C1")
        for kind, version, triplet in wanted:
            if kind not in parsed:
                continue  # already counted as a skip
            node = parsed[kind].get(version, {}).get(triplet, {})
            if not node.get("sha256"):
                failures.append(
                    f"C1 the provisioner asks for {kind}/{version}/{triplet}, which "
                    f"{recipes_cfg[kind]} does not pin with a sha256"
                )
    else:
        abstained.append("C1")
        skips_absent.append(f"{provisioner.relative_to(root)} is absent (workspace/ is gitignored)")

    # C2: no build script restates a version. Reads tracked files, so it always decides.
    decided.append("C2")
    for rel in doc.get("build_scripts") or []:
        path = root / str(rel)
        if not path.is_file():
            failures.append(f"C2 build script {rel} is missing")
            continue
        try:
            for number, line in code_lines(path):
                match = VERSION_LITERAL.search(line)
                if match:
                    failures.append(
                        f"C2 {rel}:{number} restates the version {match.group(0)!r}; the pin "
                        "belongs in the recipe and reaches the build through MANIFEST.json"
                    )
        except OSError as exc:
            failures.append(f"C2 {rel} cannot be read: {exc}")

    # C3: what is provisioned is what the recipe pins.
    if not manifest_path.is_file():
        abstained.append("C3")
        absent.append(str(manifest_path.relative_to(root)))
    else:
        try:
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            failures.append(f"C3 {manifest_path.relative_to(root)} cannot be read: {exc}")
            manifest = {}
        decided.append("C3")
        entries = manifest.get("toolchains") or {}
        if not entries:
            failures.append(
                f"C3 {manifest_path.relative_to(root)} lists no toolchain; a manifest that "
                "records nothing makes every downstream claim unchecked"
            )
        for key, item in sorted(entries.items()):
            version = str(item.get("conan_version") or "")
            triplet = str(item.get("triplet") or "")
            recorded = str(item.get("sha256") or "")
            kind = next((k for k, recipe in parsed.items()
                         if version in recipe and triplet in recipe[version]), None)
            if kind is None:
                if parsed:
                    failures.append(
                        f"C3 manifest entry {key} names {triplet}/{version}, which no recipe pins"
                    )
                continue
            pinned = parsed[kind][version][triplet].get("sha256", "")
            if recorded != pinned:
                failures.append(
                    f"C3 manifest entry {key} records sha256 {recorded[:16]}…, but the recipe "
                    f"pins {pinned[:16]}…; the artifact and the pin disagree"
                )

    # C5: the declaration names recipes the provisioner can materialise. Without a parsed
    # recipe there is nothing to compare the names against, so it abstains rather than
    # deciding the shapes it happens to be able to see.
    if declaration.is_file() and parsed:
        decided.append("C5")
        try:
            declared = json.loads(declaration.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            failures.append(f"C5 {declaration.relative_to(root)} cannot be read: {exc}")
            declared = {}
        wanted_pairs = {(kind, version) for kind, version, _ in wanted}
        for entry in declared.get("heavy_checks") or []:
            names = entry.get("toolchains")
            if names is None:
                continue
            for name in names:
                recipe, _, version = str(name).partition("/")
                kind = RECIPE_FOR.get(recipe)
                if kind is None:
                    failures.append(
                        f"C5 {entry.get('id')} names {name!r}, which is not one of "
                        f"{sorted(RECIPE_FOR)}"
                    )
                    continue
                if kind in parsed and version not in parsed[kind]:
                    failures.append(
                        f"C5 {entry.get('id')} names {name}, which {recipes_cfg[kind]} does "
                        "not pin"
                    )
                if wanted and (kind, version) not in wanted_pairs:
                    failures.append(
                        f"C5 {entry.get('id')} names {name}, but the provisioner materialises "
                        f"{sorted(f'{k}/{v}' for k, v in wanted_pairs)}; the declaration would "
                        "credit an artifact nobody installs"
                    )
    else:
        # 没有 declaration 或没有可解析的 recipe：C5 弃权而不是「消失」。少了这一支，
        # 汇总会出现 decided+abstained 之和小于分母的缺口——一条规则凭空不见了，
        # 而它看起来还是绿的。
        abstained.append("C5")

    # C4: the fallback is refused unless asked for. Behavioural, so it needs bash.
    if not resolver.is_file():
        failures.append(f"C4 resolver {resolver.relative_to(root)} is missing")
    elif shutil.which("bash") is None:
        notes.append("C4 bash is not installed here, so the resolver was not probed")
    else:
        decided.append("C4")
        probe_failures, probe_notes = probe_resolver(root, resolver)
        failures.extend(probe_failures)
        notes.extend(probe_notes)

    # C6: the run says which compiler it used.
    try:
        resolver_text = resolver.read_text(encoding="utf-8")
    except OSError:
        resolver_text = ""
    decided.append("C6")
    if resolver_text:
        if "xpert_toolchain_report" not in resolver_text:
            failures.append(
                "C6 the resolver defines no xpert_toolchain_report, so a build cannot print "
                "where each compiler came from"
            )
        if "workspace/toolchains" not in resolver_text:
            failures.append(
                "C6 the resolver never names workspace/toolchains, so its source labels cannot "
                "distinguish the pinned artifact from a fallback"
            )
    for rel in doc.get("build_scripts") or []:
        path = root / str(rel)
        if path.is_file():
            try:
                text = path.read_text(encoding="utf-8")
            except OSError:
                continue
            if "xpert_toolchain_report" not in text:
                failures.append(
                    f"C6 {rel} never calls xpert_toolchain_report; the SiL log would not record "
                    "which compiler produced the numbers"
                )

    # C0: 声明的规则必须都有归属——决定或弃权，不能有第三种状态。
    # 这条自检是真的抓到过一次：给 C5 加 else 分支时把它的主体吞进了弃权路径，
    # 于是 C5 在「recipe 在场」时既不决定也不弃权，汇总成了 3 decided + 2 abstained
    # 却分母是 6，而所有 fixture 仍然全绿。计数缺口必须自己变红。
    declared_rules = set(doc.get("rules") or [])
    covered = set(decided) | set(abstained)
    for missing in sorted(declared_rules - covered):
        failures.append(
            f"C0 {missing} is declared in {PROJECT / CONFIG} but neither decided nor abstained; "
            "a rule that answers nothing reads as a rule that passed"
        )
    for extra in sorted(covered - declared_rules):
        failures.append(
            f"C0 {extra} produced a verdict but is not declared in {PROJECT / CONFIG}"
        )
    overlap = set(decided) & set(abstained)
    for both in sorted(overlap):
        failures.append(f"C0 {both} is recorded as both decided and abstained")

    if absent:
        notes.append("absent here: " + ", ".join(sorted(set(absent))))
    return failures, decided, abstained, notes


def _fixture(root: pathlib.Path, *, overrides: dict[str, str | None] | None = None):
    project = root / PROJECT
    project.mkdir(parents=True, exist_ok=True)
    data = {
        "schema": 1,
        "provisioner": "workspace/toolchains/provision.py",
        "manifest": "workspace/toolchains/dist/MANIFEST.json",
        "recipes": {
            "arm": "workspace/toolchains/arm-toolchain/conandata.yml",
            "rv": "workspace/toolchains/rv-toolchain/conandata.yml",
        },
        "resolver": "test_package/toolchain.sh",
        "build_scripts": ["test_package/qemu/build_kat.sh"],
        "declarations": PROJECT.as_posix() + "/toolchains.json",
        "rules": ["C1", "C2", "C3", "C4", "C5", "C6"],
    }
    (project / CONFIG).write_text(json.dumps(data), encoding="utf-8")

    files = {
        "workspace/toolchains/provision.py":
            'WANTED = [("arm", "1.0.rel1", "arm-none-eabi")]\n',
        "workspace/toolchains/arm-toolchain/conandata.yml":
            'sources:\n  "1.0.rel1":\n    arm-none-eabi:\n'
            '      sha256: "aa"\n',
        "workspace/toolchains/rv-toolchain/conandata.yml":
            'sources:\n  "2.0.rel1":\n    riscv-none-elf:\n'
            '      sha256: "bb"\n',
        "workspace/toolchains/dist/MANIFEST.json": json.dumps(
            {"toolchains": {"arm-none-eabi/1.0.rel1": {
                "triplet": "arm-none-eabi", "conan_version": "1.0.rel1", "sha256": "aa"}}}
        ),
        "test_package/toolchain.sh": RESOLVER_FIXTURE,
        "test_package/qemu/build_kat.sh":
            "#!/usr/bin/env bash\n. test_package/toolchain.sh\nxpert_toolchain_report\n",
        (PROJECT.as_posix() + "/toolchains.json"): json.dumps(
            {"heavy_checks": [{"id": "sil", "toolchains": ["arm-toolchain/1.0.rel1"]}]}
        ),
    }
    if overrides:
        for rel, text in overrides.items():
            if text is None:
                files.pop(rel, None)
            else:
                files[rel] = text
    for rel, text in files.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return root


# A resolver with the shape the gate requires: opt-in only, and it reports its sources.
RESOLVER_FIXTURE = """#!/usr/bin/env bash
XPERT_TOOLCHAIN_SH_LOADED=1
xp_toolchain_cc() {
    if [ "${XPERT_TC_ALLOW_PATH:-0}" = "1" ]; then
        echo "[toolchain] WARNING fallback" >&2
        printf '%s' "/usr/bin/fixture-g++"
        return 0
    fi
    echo "[toolchain] ERROR no toolchain in workspace/toolchains" >&2
    return 1
}
xpert_toolchain_report() { :; }
"""


def _expect(name: str, marker: str, builder) -> bool:
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="tc-"))
    try:
        builder(tmp)
        failures, _, _, _ = check(tmp)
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
    print("toolchain_gate selftest")

    def recipe(sha: str) -> str:
        return ('sources:\n  "1.0.rel1":\n    arm-none-eabi:\n'
                f'      sha256: "{sha}"\n')

    cases = [
        ("green fixture passes", "", lambda t: _fixture(t)),
        (
            "C1 a version the recipe does not pin fails",
            "does not pin with a sha256",
            lambda t: _fixture(t, overrides={
                "workspace/toolchains/provision.py":
                    'WANTED = [("arm", "9.9.rel9", "arm-none-eabi")]\n'}),
        ),
        (
            "C1 a provisioner with no entry fails rather than verifying nothing",
            "declares no WANTED entry",
            lambda t: _fixture(t, overrides={
                "workspace/toolchains/provision.py": "WANTED = []\n"}),
        ),
        (
            "C2 a build script restating the version fails",
            "restates the version",
            lambda t: _fixture(t, overrides={
                "test_package/qemu/build_kat.sh":
                    "#!/usr/bin/env bash\nX=14.3.rel1\nxpert_toolchain_report\n"}),
        ),
        (
            "C2 a comment mentioning the version is not a restatement",
            "",
            lambda t: _fixture(t, overrides={
                "test_package/qemu/build_kat.sh":
                    "#!/usr/bin/env bash\n# pinned at 14.3.rel1\nxpert_toolchain_report\n"}),
        ),
        (
            "C3 a manifest sha256 that disagrees with the recipe fails",
            "the artifact and the pin disagree",
            lambda t: _fixture(t, overrides={
                "workspace/toolchains/arm-toolchain/conandata.yml": recipe("cc"),
            }),
        ),
        (
            "C3 a manifest naming a triplet no recipe pins fails",
            "which no recipe pins",
            lambda t: _fixture(t, overrides={
                "workspace/toolchains/dist/MANIFEST.json": json.dumps(
                    {"toolchains": {"x": {"triplet": "mips", "conan_version": "1.0.rel1",
                                          "sha256": "aa"}}}),
            }),
        ),
        (
            "C4 a resolver that falls back without an opt-in fails",
            "with no opt-in",
            lambda t: _fixture(t, overrides={"test_package/toolchain.sh": RESOLVER_FIXTURE.replace(
                'if [ "${XPERT_TC_ALLOW_PATH:-0}" = "1" ]; then', 'if [ "1" = "1" ]; then')}),
        ),
        (
            "C5 a declaration naming a version no recipe pins fails",
            "does not pin",
            lambda t: _fixture(t, overrides={
                (PROJECT.as_posix() + "/toolchains.json"): json.dumps(
                    {"heavy_checks": [{"id": "sil", "toolchains": ["arm-toolchain/7.7.rel7"]}]}),
            }),
        ),
        (
            "C5 a declaration naming a recipe the provisioner ignores fails",
            "nobody installs",
            lambda t: _fixture(t, overrides={
                "workspace/toolchains/rv-toolchain/conandata.yml":
                    'sources:\n  "2.0.rel1":\n    riscv-none-elf:\n      sha256: "bb"\n',
                (PROJECT.as_posix() + "/toolchains.json"): json.dumps(
                    {"heavy_checks": [{"id": "sil", "toolchains": ["rv-toolchain/2.0.rel1"]}]}),
            }),
        ),
        (
            "C0 a rule declared but never decided or abstained fails",
            "neither decided nor abstained",
            lambda t: _fixture(t, overrides={
                (PROJECT.as_posix() + "/toolchain.json"): json.dumps({
                    "schema": 1,
                    "provisioner": "workspace/toolchains/provision.py",
                    "manifest": "workspace/toolchains/dist/MANIFEST.json",
                    "recipes": {
                        "arm": "workspace/toolchains/arm-toolchain/conandata.yml",
                        "rv": "workspace/toolchains/rv-toolchain/conandata.yml",
                    },
                    "resolver": "test_package/toolchain.sh",
                    "build_scripts": ["test_package/qemu/build_kat.sh"],
                    "declarations": PROJECT.as_posix() + "/toolchains.json",
                    "rules": ["C1", "C2", "C3", "C4", "C5", "C6", "C7"],
                }),
            }),
        ),
        (
            "C6 a build script that never reports provenance fails",
            "never calls xpert_toolchain_report",
            lambda t: _fixture(t, overrides={
                "test_package/qemu/build_kat.sh": "#!/usr/bin/env bash\ntrue\n"}),
        ),
        (
            "C6 a resolver with no report function fails",
            "defines no xpert_toolchain_report",
            lambda t: _fixture(t, overrides={
                "test_package/toolchain.sh": RESOLVER_FIXTURE.replace(
                    "xpert_toolchain_report() { :; }", "")}),
        ),
    ]
    passed = sum(1 for name, marker, build in cases if _expect(name, marker, build))
    print(f"  {passed}/{len(cases)} fixtures behaved")
    return 0 if passed == len(cases) else 1


def main() -> int:
    if "--selftest" in sys.argv:
        return selftest()
    root = pathlib.Path(".").resolve()
    failures, decided, abstained, notes = check(root)
    if failures:
        print(f"[toolchain] FAIL {len(failures)} problem(s)")
        for f in failures:
            print(f"  - {f}")
        return 1
    doc, _ = _load(root)
    total = len(doc.get("rules") or [])

    # 说清楚「几条规则真的给出了判定」。旧写法是 `ok {total} rule(s)`，在干净克隆上它
    # 声称 6 条全部通过，而实际只有 C2/C6 能决定——一个把「没检查」读成「通过了」的
    # 汇总，正是这个仓库反复抓到的同一类缺陷。
    print(f"[toolchain] ok {len(decided)} of {total} rule(s) decided"
          + (f", {len(abstained)} abstained ({', '.join(sorted(abstained))})" if abstained else ""))

    # ci.sh 只在整条门禁什么都没决定时才把它记成 SKIP。部分弃权不是 SKIP：它决定了
    # 一部分问题，把整条记成 SKIP 会让总结少报这条门禁在 CI 里真实的效力。
    if not decided:
        for note in notes:
            print(f"[toolchain] SKIP {note}")
    else:
        for note in notes:
            print(f"[toolchain] note {note}")
    if not abstained:
        print(
            "[toolchain] the pinned artifacts were present, so C1/C3/C5 compared them against "
            "the recipes too"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
