#!/usr/bin/env python3
"""Draw `OUT_<domain>_decision.png` from `<domain>.csv`, and pin what it drew.

This is a MANUAL step, deliberately.  It is not run by `docs/build.py`, not run by
`docs-build.yml`, and not run by any gate:

  * `docs-build.yml` is checked byte for byte by `scaffold_gate`, and its tolerated-fork
    budget is spent -- nine tolerated files, nine allowed;
  * the page design says so as a rule, not as a preference: the figure's generator is kept
    out of the build ("图的生成器不挂进构建…但手工步骤要固定版本",
    `workspace/DOC-PAGES-DESIGN.md`, `DOC-LINES-ARCHITECT-GUIDE.md` §3.3).

So the version below is pinned instead, and `docsexamples_gate.py` X6 pins the result: it
stores `{csv_sha256, png_sha256}` in `figures.json` and recomputes both without importing
matplotlib, so a figure that no longer matches its data is red in CI on a machine that has
never installed a plotting library.

Requires matplotlib == 3.11.2 (the version this output was drawn with; run it as
`/tmp/cidocs/bin/python docs/sphinx/examples/make_figures.py`).

If you are here because you want the figures rebuilt automatically: that is the change this
paragraph exists to stop.  Wire it into `docs/build.py` and the docs job gains a dependency
the scaffold cannot declare, and the pinned `png_sha256` values start moving on every image
library upgrade.

Usage:
  python3 docs/sphinx/examples/make_figures.py            # redraw all nine, rewrite figures.json
  python3 docs/sphinx/examples/make_figures.py --check     # redraw nothing, report drift
"""

from __future__ import annotations

import csv
import hashlib
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[2]
IMAGES = REPO / "docs" / "images"
SPHINX_IMAGES = REPO / "docs" / "sphinx" / "images"
PINS = HERE / "figures.json"
PINNED_MATPLOTLIB = "3.11.2"
WIDTH_PX = 900
DPI = 100


def fig_name(domain: str) -> str:
    return f"OUT_{domain}_decision.png"


def read_table(path: pathlib.Path) -> tuple[dict, list[dict]]:
    """The CSV is a contract: `# key=value` lines, then `case,d0,d1,label` rows."""
    meta: dict = {"values": {}}
    body: list[str] = []
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("# "):
            key, _, value = line[2:].partition("=")
            if key == "values":
                dim, _, listy = value.partition(":")
                meta["values"][dim] = listy.split("|")
            else:
                meta[key] = value
        elif line and not line.startswith("#"):
            body.append(line)
    rows = list(csv.DictReader(body))
    if not rows:
        raise SystemExit(f"{path}: no case rows")
    return meta, rows


def draw(csv_path: pathlib.Path, png_path: pathlib.Path) -> None:
    import matplotlib

    if matplotlib.__version__ != PINNED_MATPLOTLIB:
        raise SystemExit(
            f"matplotlib {matplotlib.__version__} is not the pinned {PINNED_MATPLOTLIB}; "
            "the png_sha256 values in figures.json are only reproducible on the pinned one"
        )
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import to_rgba

    meta, rows = read_table(csv_path)
    dims = [int(part.split(":")[1]) for part in meta["dims"].split(",")]
    names = [part.split(":")[0] for part in meta["dims"].split(",")]
    if len(dims) != 2:
        raise SystemExit(f"{csv_path}: this draw assumes a two-dimensional pack, got {dims}")
    labels = meta["labels"].split("|")

    # The axis ticks are the pack's declared values, taken from the CSV the program wrote out
    # of `model.shared["vocabularies"]` -- not from a list kept a second time in this file.
    for name, size in zip(names, dims):
        if len(meta["values"][name]) != size:
            raise SystemExit(f"{csv_path}: '{name}' declares {size} values, lists {len(meta['values'][name])}")

    grid = {(int(r["d0"]), int(r["d1"])): r["label"] for r in rows}
    colours = {
        label: to_rgba(plt.get_cmap("Set3")(index / max(1, len(labels) - 1)))
        for index, label in enumerate(labels)
    }

    fig, ax = plt.subplots(figsize=(WIDTH_PX / DPI, WIDTH_PX / DPI * 0.62), dpi=DPI)
    for (x, y), label in sorted(grid.items()):
        ax.add_patch(plt.Rectangle((x, y), 1, 1, facecolor=colours[label], edgecolor="white", linewidth=2))
        ax.text(x + 0.5, y + 0.5, label, ha="center", va="center", fontsize=9)
    ax.set_xlim(0, dims[0])
    ax.set_ylim(0, dims[1])
    ax.set_xticks([i + 0.5 for i in range(dims[0])])
    ax.set_xticklabels(meta["values"][names[0]], rotation=45, ha="right", fontsize=8)
    ax.set_yticks([i + 0.5 for i in range(dims[1])])
    ax.set_yticklabels(meta["values"][names[1]], fontsize=8)
    ax.set_xlabel(names[0])
    ax.set_ylabel(names[1])
    ax.set_aspect("equal")
    fig.tight_layout()
    # No title: the page caption is the title.  `Software` is dropped so the bytes depend on
    # the data and the pinned matplotlib only -- a version string inside the file would make
    # every upgrade a new `png_sha256` for an unchanged picture.
    fig.savefig(png_path, dpi=DPI, metadata={"Software": None})
    plt.close(fig)


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main(argv: list[str]) -> int:
    tables = sorted(HERE.glob("*.csv"))
    if not tables:
        print(f"[figures] no .csv in {HERE}; nothing to draw")
        return 1
    pins = {}
    drift = []
    for table in tables:
        domain = table.stem
        png = IMAGES / fig_name(domain)
        mirror = SPHINX_IMAGES / fig_name(domain)
        if "--check" in argv:
            if not png.is_file():
                drift.append(f"{png.relative_to(REPO)} is missing")
                continue
        else:
            draw(table, png)
            mirror.write_bytes(png.read_bytes())
        pins[domain] = {"csv_sha256": sha256(table), "png_sha256": sha256(png)}

    if "--check" in argv:
        if drift:
            print("[figures] " + "; ".join(drift))
            return 1
        print(f"[figures] ok {len(pins)} figure(s) present (not redrawn)")
        return 0

    PINS.write_text(
        json.dumps(
            {
                "_comment": [
                    "Pins for docs/images/OUT_<domain>_decision.png. X6 in docsexamples_gate.py",
                    "recomputes both hashes and reds when either moved, so a figure that no",
                    "longer matches its data cannot be committed quietly. Written by",
                    "make_figures.py, which is a manual step -- see that file's docstring.",
                ],
                "matplotlib": PINNED_MATPLOTLIB,
                "figures": pins,
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print(f"[figures] drew and pinned {len(pins)} figure(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
