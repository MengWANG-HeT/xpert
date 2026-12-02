"""Compliance rendering extension (plan §7.5.5).

Renders the generated compliance mirror (``workspace/compliance/``) into the
compliance pages. The mirror is the single source of truth derived from
``PackManifest`` by ``workspace/tools/gen_compliance.py``; when it is absent
(e.g. on a clean CI checkout) the directives degrade to a notice line instead
of failing the docs build (G13: "降级可构建").

The mirror uses a minimal, line-oriented YAML subset written by
``gen_compliance.py``, so this extension parses it without a YAML dependency.
"""

from __future__ import annotations

import pathlib

from docutils import nodes
from docutils.parsers.rst import Directive, directives


def _mirror_root() -> pathlib.Path:
    # conf.py lives in docs/sphinx/source; the mirror is at <repo>/workspace/compliance.
    here = pathlib.Path(__file__).resolve()
    return here.parents[4] / "workspace" / "compliance"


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
        for line in path.read_text(encoding="utf-8").splitlines():
            stripped = line.strip()
            if ":" in stripped and not stripped.startswith("-") and not stripped.startswith("#"):
                key, _, val = stripped.partition(":")
                if key.strip() in ("id", "version", "safety_class", "fidelity", "validity"):
                    data[key.strip()] = _unquote(val)
        if data:
            packs.append(data)
    return packs


def _degrade_note(text: str) -> nodes.note:
    para = nodes.paragraph()
    para += nodes.Text(text)
    note = nodes.note()
    note += para
    return note


class ComplianceIndustriesDirective(Directive):
    """Render the eight-industry standards registry from standards.yml."""

    has_content = False

    def run(self):
        industries = _parse_standards()
        if not industries:
            return [_degrade_note(
                "The eight-industry registry is generated from PackManifest by "
                "`workspace/tools/gen_compliance.py`. Run it locally to populate this table; "
                "the CI docs build degrades to this note."
            )]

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
            return [_degrade_note(
                "Per-pack fidelity is generated from PackManifest by "
                "`workspace/tools/gen_compliance.py`. Run it locally to populate this table; "
                "the CI docs build degrades to this note."
            )]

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


def setup(app):
    app.add_directive("compliance-industries", ComplianceIndustriesDirective)
    app.add_directive("compliance-packs", CompliancePacksDirective)
    return {"version": "0.1", "parallel_read_safe": True, "parallel_write_safe": True}
