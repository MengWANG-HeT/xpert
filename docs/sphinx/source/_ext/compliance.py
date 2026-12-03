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

import pathlib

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


class DomainBannerDirective(Directive):
    """Render a per-domain fidelity banner from packs/*.yml (plan §7.3).

    One positional argument: the domain id. The fidelity / validity / safety
    class come from the generated mirror (single source of truth); on a clean
    checkout it degrades to a notice instead of failing the docs build (G13).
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
        # is rendered (claim_gate C8 refuses a rendering above its evidence) and the banner
        # prints it. Under-claiming is recoverable; an unearned "Class A" is not.
        safety = match.get("safety_class", "?")
        basis = (match.get("evidence") or {}).get("safety_class")
        if basis:
            safety = f"{safety} ({basis})"

        title = self.options.get("title", "Fidelity")
        admonition = nodes.admonition()
        admonition += nodes.title(text=title)
        para = nodes.paragraph()
        para += nodes.strong(text=f"Fidelity: {fidelity} · Validity: {validity} · Safety class: {safety}")
        admonition += para

        posture = nodes.paragraph()
        if fidelity == "Skeleton":
            posture += nodes.Text(
                "This domain is an F2 walk-through skeleton: runnable, explainable "
                "and extensible, with no accuracy claimed (unverified)."
            )
        else:
            posture += nodes.Text("This domain is F1 frozen: rules are the verified specification.")
        admonition += posture
        return [admonition]


class DomainCoexistenceDirective(Directive):
    """Render the dual-engine coexistence table shared by every F2 domain (§7.2).

    The rule engine gives a deterministic answer; the Bayesian engine, with no
    training data, holds a uniform prior so an empty cell falls back to m0_alpha
    and argmax picks the first index (labelled ``Fallback``).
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
        for label in ("Aspect", "Rule engine", "Bayesian engine (F2)"):
            entry = nodes.entry()
            entry += nodes.strong(text=label)
            hrow += entry
        head += hrow
        group += head

        rows = [
            ("Decision", "deterministic rule cascade", "uniform prior; empty cell -> m0_alpha"),
            ("Certainty", "Deterministic / Fallback", "Fallback (argmax takes the first index)"),
            ("Learning", "none (fixed rules)", "none (uniform prior, no training data)"),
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


def setup(app):
    app.add_directive("compliance-industries", ComplianceIndustriesDirective)
    app.add_directive("compliance-packs", CompliancePacksDirective)
    app.add_directive("domain-banner", DomainBannerDirective)
    app.add_directive("domain-coexistence", DomainCoexistenceDirective)
    return {"version": "0.1", "parallel_read_safe": True, "parallel_write_safe": True}
