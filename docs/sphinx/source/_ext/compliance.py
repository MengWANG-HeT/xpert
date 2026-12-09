"""Compliance rendering extension (plan §7.5.5).

Renders the compliance mirror (``docs/sphinx/source/_data/compliance/``) into the
compliance pages. The mirror is **tracked**: it is derived from ``PackManifest`` by
``.github/project/docs/compliance.py`` and committed, so the data a page needs is in the
repository rather than in a gitignored directory.

That changes the failure mode on purpose. The directives used to degrade to a notice when
the mirror was absent, which made a clean checkout render a page that told the reader
nothing while the build stayed green (I10). Absence is now a build failure: a missing
mirror means the tracked artefact was deleted, not that the environment is different.

The mirror uses a minimal, line-oriented YAML subset written by
``gen_compliance.py``, so this extension parses it without a YAML dependency.
"""

from __future__ import annotations

import json
import pathlib
import re

from docutils import nodes
from docutils.parsers.rst import Directive, directives


def _mirror_root() -> pathlib.Path:
    # conf.py lives in docs/sphinx/source; the mirror sits next to it and is tracked.
    here = pathlib.Path(__file__).resolve()
    return here.parents[1] / "_data" / "compliance"


def _unquote(v: str) -> str:
    v = v.strip()
    if len(v) >= 2 and v[0] == '"' and v[-1] == '"':
        return v[1:-1]
    return v


def _parse_standards() -> list[dict]:
    path = _mirror_root() / "standards.yml"
    if not path.is_file():
        return []
    industries: list[dict] = []
    current: dict | None = None
    for line in path.read_text(encoding="utf-8").splitlines():
        stripped = line.strip()
        if stripped.startswith("- id:"):
            current = {"id": _unquote(stripped[len("- id:"):])}
            industries.append(current)
        elif current is not None and ":" in stripped and not stripped.startswith("-"):
            key, _, val = stripped.partition(":")
            current[key.strip()] = _unquote(val)
    return industries


def _parse_packs() -> list[dict]:
    packs = []
    packs_dir = _mirror_root() / "packs"
    if not packs_dir.is_dir():
        return packs
    for path in sorted(packs_dir.glob("*.yml")):
        data: dict = {}
        # The mirror is generated with a fixed shallow shape, so this stays a line reader
        # rather than a YAML dependency. One level of nesting is enough: `evidence:` carries
        # the derived renderings that `claim_gate` C8 checks against the claims.
        section = None
        for line in path.read_text(encoding="utf-8").splitlines():
            stripped = line.strip()
            if not stripped or stripped.startswith("#"):
                continue
            if not line.startswith(" ") and stripped.endswith(":"):
                section = stripped[:-1]
                data.setdefault(section, {})
                continue
            if ":" in stripped and not stripped.startswith("-"):
                key, _, val = stripped.partition(":")
                key = key.strip()
                if section and line.startswith(" "):
                    if isinstance(data.get(section), dict):
                        data[section][key] = _unquote(val)
                    continue
                if key in ("id", "version", "safety_class", "fidelity", "validity"):
                    data[key] = _unquote(val)
                    section = None
        if data:
            packs.append(data)
    return packs


class MissingMirror(Exception):
    """The tracked compliance mirror is absent or incomplete.

    Raised instead of rendering a notice: the mirror is committed, so a missing entry
    means the artefact was deleted or the generator was not re-run — a real defect the
    docs build must report, not an environment difference to paper over (I10).
    """


def _require(text: str):
    raise MissingMirror(text)


class ComplianceIndustriesDirective(Directive):
    """Render the eight-industry standards registry from standards.yml."""

    has_content = False

    def run(self):
        industries = _parse_standards()
        if not industries:
            _require(
                "the compliance mirror has no standards.yml; run "
                "`python3 .github/project/docs/compliance.py` and commit the result"
            )

        table = nodes.table()
        group = nodes.tgroup(cols=4)
        group += nodes.colspec(colwidth=1)
        group += nodes.colspec(colwidth=2)
        group += nodes.colspec(colwidth=4)
        group += nodes.colspec(colwidth=5)

        head = nodes.thead()
        hrow = nodes.row()
        for label in ("Industry", "Standard", "Position", "Claim guardrail"):
            entry = nodes.entry()
            entry += nodes.strong(text=label)
            hrow += entry
        head += hrow
        group += head

        body = nodes.tbody()
        for ind in industries:
            row = nodes.row()
            for val in (ind.get("industry", ""), ind.get("standard", ""), ind.get("position", ""), ""):
                entry = nodes.entry()
                entry += nodes.paragraph(text=val)
                row += entry
            body += row
        group += body
        table += group
        return [table]


class CompliancePacksDirective(Directive):
    """Render the per-pack fidelity banners from packs/*.yml."""

    has_content = False

    def run(self):
        packs = _parse_packs()
        if not packs:
            _require(
                "the compliance mirror has no pack files; run "
                "`python3 .github/project/docs/compliance.py` and commit the result"
            )

        table = nodes.table()
        group = nodes.tgroup(cols=4)
        group += nodes.colspec(colwidth=3)
        group += nodes.colspec(colwidth=2)
        group += nodes.colspec(colwidth=2)
        group += nodes.colspec(colwidth=2)

        head = nodes.thead()
        hrow = nodes.row()
        for label in ("Pack", "Fidelity", "Validity", "Safety class"):
            entry = nodes.entry()
            entry += nodes.strong(text=label)
            hrow += entry
        head += hrow
        group += head

        body = nodes.tbody()
        for p in packs:
            row = nodes.row()
            for key in ("id", "fidelity", "validity", "safety_class"):
                entry = nodes.entry()
                entry += nodes.paragraph(text=p.get(key, ""))
                row += entry
            body += row
        group += body
        table += group
        return [table]


# The mirror carries the identifiers the library emits -- `Skeleton`, `Frozen`, `ClassA`,
# `Unverified` -- because they are data a consumer can read back from a manifest. A page says
# the same thing in words, because a reader meeting `F2` for the first time cannot tell an
# internal label from a certification grade. The mapping lives here, at the rendering edge,
# so the emitted identifiers stay stable.
# The banner is generated, so it cannot live in a catalogue: Sphinx extracts msgids from
# source text, and a `nodes.Text` built at build time never reaches the extractor. The two
# languages are therefore stated here, next to the mapping they translate.
_FIDELITY_WORDS = {
    "en": {"Frozen": "reference-aligned", "Skeleton": "uncalibrated"},
    "zh": {"Frozen": "参考对齐", "Skeleton": "未标定"},
}
_VALIDITY_WORDS = {
    "en": {"Reference": "agrees with its reference, which is not the field",
           "Unverified": "not verified in the field"},
    "zh": {"Reference": "与它的参考一致，但那不是现场", "Unverified": "未在现场验证"},
}
_CLASS_WORDS = {
    "en": {"ClassA": "A", "ClassB": "B", "ClassC": "C"},
    "zh": {"ClassA": "A", "ClassB": "B", "ClassC": "C"},
}
_EVIDENCE_WORDS = {
    "en": {"Declared": "declared, not measured",
           "Tested": "checked on a host, not on hardware",
           "Measured": "measured on hardware"},
    "zh": {"Declared": "声明，未经实测",
           "Tested": "在主机上检查过，不是在硬件上",
           "Measured": "在硬件上实测"},
}
_BANNER = {
    "en": {
        "title": "Status of this example",
        "fields": ("Example level", "Real-world validity", "Safety class"),
        "skeleton": ("This example runs and can be extended. It claims no accuracy: its "
                     "thresholds and its probability tables are placeholders written for the "
                     "example, not values measured on a machine, and nobody has compared its "
                     "advice with what a real device should have done."),
        "frozen": ("This example's rules are the frozen specification, and the implementation "
                   "is compared against them. That comparison says the code matches the "
                   "specification. It does not say the specification is right for your "
                   "machine, and it says nothing about outcomes in the field."),
    },
    "zh": {
        "title": "这个示例的状态",
        "fields": ("示例级别", "现场有效性", "安全等级"),
        "skeleton": ("这个示例能跑，也能扩展，但它不声称准确：它的阈值与概率表是为示例写下的占位值，"
                     "不是在某台机器上实测出来的；也没有人拿它的建议与真实设备本该做的事比对过。"),
        "frozen": ("这个示例的规则就是冻结的规格，实现是拿来与规格比对的。那次比对说明代码符合规格，"
                   "并不说明这份规格适合你的机器，也没有说明现场会出现什么结果。"),
    },
}


def _lang(env) -> str:
    """The build language, folded to the two the site publishes."""
    tag = str(getattr(env.config, "language", "en") or "en")
    return "zh" if tag.lower().startswith("zh") else "en"


class DomainBannerDirective(Directive):
    """Render a per-domain status banner from packs/*.yml.

    One positional argument: the domain id. The level, validity and safety
    class come from the generated mirror, which is the single source of truth.
    On a clean checkout the directive degrades to a notice instead of failing
    the docs build.
    """

    required_arguments = 1
    has_content = False
    option_spec = {"title": directives.unchanged}

    def run(self):
        domain = self.arguments[0]
        packs = _parse_packs()
        match = next((p for p in packs if p.get("id") == domain), None)
        if match is None:
            _require(
                f"no pack mirror for domain '{domain}'; run "
                "`python3 .github/project/docs/compliance.py` and commit the result"
            )

        fidelity = match.get("fidelity", "?")
        validity = match.get("validity", "?")
        # `ClassA` on its own reads as a certification. It is a statement about the role the
        # recommender plays, and no board has run one -- so the mirror carries how the class
        # is rendered (the claim gate refuses a rendering above its evidence) and the banner
        # prints it. Under-claiming is recoverable; an unearned "Class A" is not.
        basis = (match.get("evidence") or {}).get("safety_class")

        lang = _lang(self.state.document.settings.env)
        words = _BANNER[lang]
        level = _FIDELITY_WORDS[lang].get(fidelity, fidelity)
        seen = _VALIDITY_WORDS[lang].get(validity, validity)
        klass = _CLASS_WORDS[lang].get(match.get("safety_class", "?"),
                                      match.get("safety_class", "?"))
        if basis:
            klass = f"{klass} ({_EVIDENCE_WORDS[lang].get(basis, basis)})"

        title = self.options.get("title", words["title"])
        admonition = nodes.admonition()
        admonition += nodes.title(text=title)
        para = nodes.paragraph()
        para += nodes.strong(text=f"{words['fields'][0]}: {level} · {words['fields'][1]}: "
                                 f"{seen} · {words['fields'][2]}: {klass}")
        admonition += para

        posture = nodes.paragraph()
        posture += nodes.Text(words["skeleton"] if fidelity == "Skeleton" else words["frozen"])
        admonition += posture
        return [admonition]


class DomainCoexistenceDirective(Directive):
    """Render the dual-engine coexistence table shared by every uncalibrated example.

    The rule engine gives a deterministic answer. The Bayesian engine is a
    conditional model over the observed dimensions: an observation selects a
    cell, argmax reads that cell, and the selected cell learns from feedback.
    Two things stay fixed: the prior is uniform (no training data), and the
    empty-cell fallback ``m0_alpha`` is frozen, so a load whose observation
    cannot be read keeps getting the conservative category no matter how much
    the neighbouring cells have learned.
    """

    has_content = False

    def run(self):
        table = nodes.table()
        group = nodes.tgroup(cols=3)
        group += nodes.colspec(colwidth=2)
        group += nodes.colspec(colwidth=5)
        group += nodes.colspec(colwidth=5)

        head = nodes.thead()
        hrow = nodes.row()
        for label in ("Aspect", "Rule engine", "Bayesian engine"):
            entry = nodes.entry()
            entry += nodes.strong(text=label)
            hrow += entry
        head += hrow
        group += head

        rows = [
            (
                "Decision",
                "deterministic rule cascade",
                "observed dimensions select a cell, argmax reads that cell",
            ),
            (
                "Certainty",
                "Deterministic / Fallback",
                "Fallback when the observation is missing or the cell is empty; "
                "Confident once one category leads by the declared margin",
            ),
            (
                "Learning",
                "none (fixed rules)",
                "the selected cell learns; the empty-cell fallback stays frozen, "
                "so unreadable input still gets the conservative answer",
            ),
        ]
        body = nodes.tbody()
        for cells in rows:
            row = nodes.row()
            for cell in cells:
                entry = nodes.entry()
                entry += nodes.paragraph(text=cell)
                row += entry
            body += row
        group += body
        table += group
        return [table]


def _prior_root() -> pathlib.Path:
    return _mirror_root() / "priors.json"


def _load_priors() -> dict:
    path = _prior_root()
    if not path.is_file():
        raise MissingMirror(
            "the prior distributions are generated from the engine by "
            "`.github/project/docs/compliance.py`. Run it locally to populate "
            "`_data/compliance/priors.json`; each domain page draws its figure from it."
        )
    try:
        return json.loads(path.read_text(encoding="utf-8")).get("packs") or {}
    except json.JSONDecodeError as exc:
        raise MissingMirror(f"{path.name} does not parse: {exc}") from exc


_BAR_W = 260
_BAR_H = 22
_LABEL_W = 96


def _prior_svg(values: list[str], probs: list[float], conservative: str) -> str:
    """A flat bar chart, drawn as SVG so it needs no matplotlib and no image pipeline.

    The bars are the engine's own probabilities, so a non-uniform prior is visible rather
    than asserted in prose. The conservative value is marked because the fallback answer is
    `support[0]` and the reader needs to see which bar that is.

    The viewport is computed from the last row rather than guessed. It used to be
    `22 * n + 8`, which cut five pixels off the final bar on every domain page: the drawing
    starts at y=18, so the last row ends at `18 + 22 n`. Nothing noticed, because an SVG whose
    contents overflow is silently clipped -- the figure looked crowded rather than truncated.
    `_assert_fits` is what turns that silence into a failed build.
    """
    chart_top = 18
    height = chart_top + _BAR_H * len(values) + 4
    width = _LABEL_W + _BAR_W + 64
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}" '
        f'role="img" aria-label="uniform prior distribution">',
        '<text x="0" y="12" font-size="11" fill="#444">probability</text>',
    ]
    # `strict=True` is the contract this loop already assumed: `run()` refuses a pack whose
    # values and probs differ in length, and a silent truncation here would draw a chart the
    # table beside it disagrees with.
    for i, (value, prob) in enumerate(zip(values, probs, strict=True)):
        y = chart_top + i * _BAR_H
        bar = max(1.0, prob * _BAR_W)
        fill = "#2b6cb0" if value != conservative else "#276749"
        parts.append(f'<text x="0" y="{y + 14}" font-size="12">{value}</text>')
        parts.append(
            f'<rect x="{_LABEL_W}" y="{y + 3}" width="{bar:.2f}" height="{_BAR_H - 8}" '
            f'fill="{fill}"/>'
        )
        parts.append(
            f'<text x="{_LABEL_W + bar + 6:.2f}" y="{y + 14}" font-size="11" fill="#333">'
            f'{prob:.3f}</text>'
        )
    parts.append("</svg>")
    svg = "".join(parts)
    _assert_fits(svg, width, height)
    return svg


def _assert_fits(svg: str, width: float, height: float) -> None:
    """Refuse a chart whose own contents fall outside the viewport it declares.

    An overflowing SVG is clipped by the browser with no warning, so the defect renders as a
    slightly crowded figure instead of an error. The elements are re-read from the string that
    is about to be published, so the check cannot disagree with the drawing code above it.
    """
    for match in re.finditer(r'<rect[^>]*\by="([^"]+)"[^>]*\bheight="([^"]+)"', svg):
        if float(match.group(1)) + float(match.group(2)) > height:
            raise ValueError(
                f"prior chart: a bar ends at y={match.group(1)}+{match.group(2)}, "
                f"past the {height}px viewport"
            )
    for match in re.finditer(r'<text[^>]*\by="([^"]+)"[^>]*\bfont-size="([^"]+)"', svg):
        # The baseline needs room below it for descenders.
        if float(match.group(1)) + 0.3 * float(match.group(2)) > height:
            raise ValueError(
                f"prior chart: a label at y={match.group(1)} has no room below it in a "
                f"{height}px viewport"
            )
    for match in re.finditer(r'<rect[^>]*\bx="([^"]+)"[^>]*\bwidth="([^"]+)"', svg):
        if float(match.group(1)) + float(match.group(2)) > width:
            raise ValueError(
                f"prior chart: a bar ends at x={match.group(1)}+{match.group(2)}, "
                f"past the {width}px viewport"
            )


class DomainPriorDirective(Directive):
    """Draw a pack's prior distribution from the generated engine export.

    One positional argument: the Bayesian pack id. The numbers are what
    `infer_attribute` returns for an empty observation, so the figure and the engine cannot
    disagree -- `conformance.hpp` asserts the same distribution is uniform, which is why the
    bars are all one length in an uncalibrated domain.
    """

    required_arguments = 1
    has_content = False

    def run(self):
        pack_id = self.arguments[0]
        packs = _load_priors()
        entry = packs.get(pack_id)
        if entry is None:
            raise MissingMirror(
                f"priors.json has no entry for '{pack_id}'; the page would draw an empty figure"
            )
        attributes = entry.get("attributes") or []
        if not attributes:
            raise MissingMirror(f"priors.json entry for '{pack_id}' declares no attributes")

        out = []
        for attribute in attributes:
            values = [str(v) for v in attribute.get("values") or []]
            probs = [float(p) for p in attribute.get("probs") or []]
            if not values or len(values) != len(probs):
                raise MissingMirror(
                    f"priors.json {pack_id}:{attribute.get('target')}: values and probs differ in length"
                )
            conservative = values[0]
            block = nodes.container(classes=["domain-prior"])
            block += nodes.raw("", _prior_svg(values, probs, conservative), format="html")

            # A table carries the same numbers for non-HTML builders and screen readers; the
            # figure is the readable form, not the only form.
            table = nodes.table(classes=["prior-table"])
            group = nodes.tgroup(cols=3)
            group += nodes.colspec(colwidth=3)
            group += nodes.colspec(colwidth=2)
            group += nodes.colspec(colwidth=3)
            head = nodes.thead()
            hrow = nodes.row()
            for label in ("Value", "Probability", "Role"):
                entry_node = nodes.entry()
                entry_node += nodes.strong(text=label)
                hrow += entry_node
            head += hrow
            group += head
            body = nodes.tbody()
            for value, prob in zip(values, probs, strict=True):
                row = nodes.row()
                for text in (value, f"{prob:.3f}", "fallback (conservative)" if value == conservative else ""):
                    cell = nodes.entry()
                    cell += nodes.paragraph(text=text)
                    row += cell
                body += row
            group += body
            table += group
            block += table
            out.append(block)
        return out


def setup(app):
    app.add_directive("compliance-industries", ComplianceIndustriesDirective)
    app.add_directive("compliance-packs", CompliancePacksDirective)
    app.add_directive("domain-banner", DomainBannerDirective)
    app.add_directive("domain-coexistence", DomainCoexistenceDirective)
    app.add_directive("domain-prior", DomainPriorDirective)
    return {"version": "0.1", "parallel_read_safe": True, "parallel_write_safe": True}
