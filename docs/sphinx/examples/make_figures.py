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

    # A cell is `dims[0]` columns wide in the drawn area, and the drawn area is not the
    # figure: the tick labels and the axis title take a share of it. The washing machine has
    # eighteen materials in 900 px, which leaves about 40 px per cell -- less than the word
    # `protect20` needs at 9 pt, so every cell's label ran into its neighbours. Below the
    # measured width a cell carries a number and the legend below the grid carries the word.
    drawn_px = WIDTH_PX * (1 - 0.30)  # the measured tick-label + axis-title share
    cell_px = drawn_px / dims[0]
    words_fit = cell_px >= 62

    # Height follows the grid, not a constant. A cell is square (`set_aspect("equal")`), so
    # the axes is `dims[1]/dims[0]` as tall as it is wide; the rotated tick labels and, when
    # present, the legend then add a fixed strip below. A single constant height put 720 px of
    # canvas around a 200 px grid on the eighteen-material page and left the legend marooned.
    axes_px = WIDTH_PX * 0.88 * dims[1] / dims[0]
    below_px = 150 if words_fit else 210  # tick labels, and the legend when it is needed
    # A wide grid is short and must be measured; a square one already fits the standard canvas,
    # and giving it its measured height would double the size of a nine-cell picture.
    height_px = min(WIDTH_PX * 0.62, axes_px + below_px) if words_fit else axes_px + below_px
    fig, ax = plt.subplots(figsize=(WIDTH_PX / DPI, height_px / DPI), dpi=DPI)
    for (x, y), label in sorted(grid.items()):
        ax.add_patch(plt.Rectangle((x, y), 1, 1, facecolor=colours[label], edgecolor="white", linewidth=2))
        text = label if words_fit else str(labels.index(label) + 1)
        ax.text(x + 0.5, y + 0.5, text, ha="center", va="center",
                fontsize=9 if words_fit else 11)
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
    if not words_fit:
        # The legend is the labels in the order the numbers index them, so a cell's digit and
        # its word cannot drift apart: both come from `labels`, which is the CSV header.
        from matplotlib.patches import Patch

        # The legend goes in figure coordinates, below everything the axes draws: the rotated
        # tick labels reach further down than the axes itself, so an offset measured from the
        # axes (a negative `bbox_to_anchor`) lands on top of them.
        ax.set_xlabel("")
        fig.subplots_adjust(bottom=0.08 + 110 / height_px)
        fig.legend(
            handles=[Patch(facecolor=colours[label], edgecolor="white",
                           label=f"{index + 1}  {label}")
                     for index, label in enumerate(labels)],
            title=f"{names[0]} (programme)",
            loc="lower center",
            bbox_to_anchor=(0.5, 0.01),
            ncol=min(4, len(labels)),
            fontsize=8,
            frameon=False,
        )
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
    if "--check" in argv:
        # `--check` used to test only that each PNG existed and then print success, which is a
        # false claim in the flag's own help text: a figure drawn from data that has since
        # changed passed it. It now compares both hashes against the pins without importing
        # matplotlib, so it answers the question it is named for on a machine that has never
        # had a plotting library -- the same comparison `docsexamples_gate.py` X6 makes.
        pinned = {}
        if PINS.is_file():
            pinned = json.loads(PINS.read_text(encoding="utf-8")).get("figures") or {}
        for table in tables:
            domain = table.stem
            png = IMAGES / fig_name(domain)
            mirror = SPHINX_IMAGES / fig_name(domain)
            entry = pinned.get(domain)
            if not png.is_file():
                drift.append(f"{png.relative_to(REPO)} is missing")
                continue
            if entry is None:
                drift.append(f"{domain} is drawn but not pinned; run without --check")
                continue
            if sha256(table) != entry.get("csv_sha256"):
                drift.append(f"{domain}: the CSV changed since the figure was drawn")
            elif sha256(png) != entry.get("png_sha256"):
                drift.append(f"{domain}: the PNG changed since it was pinned")
            elif not mirror.is_file() or sha256(mirror) != entry.get("png_sha256"):
                drift.append(f"{mirror.relative_to(REPO)} is not the pinned image")
        for domain in sorted(set(pinned) - {t.stem for t in tables}):
            drift.append(f"{domain} is pinned but has no CSV")
        if drift:
            print("[figures] drift:\n  " + "\n  ".join(drift))
            return 1
        print(f"[figures] ok {len(tables)} figure(s) match their pins (nothing redrawn)")
        return 0

    for table in tables:
        domain = table.stem
        png = IMAGES / fig_name(domain)
        mirror = SPHINX_IMAGES / fig_name(domain)
        draw(table, png)
        mirror.write_bytes(png.read_bytes())
        pins[domain] = {"csv_sha256": sha256(table), "png_sha256": sha256(png)}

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
