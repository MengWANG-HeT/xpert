#!/usr/bin/env python3
"""Compile a .po to .mo without gettext.

Used only because `msgfmt` is not installed here and a .mo that lags its .po renders the
translated text the .po no longer says. This is the documented .mo layout: a seven-word
header, then the original and translation tables sorted by msgid, then the string data.
"""

import gettext
import pathlib
import struct
import sys


def parse_po(text: str):
    """msgid/msgstr pairs a compiler may publish, fuzzy entries excluded.

    `#` lines do two jobs here and they are not the same job. A `#:` or `#.` line merely
    annotates the entry that follows, so it ends whatever came before. `#, fuzzy` is a
    verdict on that entry -- the translator says the text is stale -- and msgfmt refuses to
    compile such an entry. This parser used to drop every `#` line into one bucket and
    compile the fuzzy ones like any other, so a stale translation published as soon as
    anybody ran this tool: `compliance/packs.po` carried a three-domain sentence against a
    nine-domain source and `index.po` a two-example one against nine, both invisible because
    Sphinx's own msgfmt had skipped them and D6 compares `.po` against `.mo` with the same
    rule this function never had.
    """
    entries = []
    cur = {"msgid": None, "msgstr": None, "fuzzy": False}
    mode = None

    def unquote(raw: str) -> str:
        raw = raw.strip()
        if raw.startswith('"') and raw.endswith('"') and len(raw) >= 2:
            return raw[1:-1].encode("latin-1", "backslashreplace").decode("unicode_escape")
        return raw

    def flush():
        if cur["msgid"] is not None and cur["msgstr"] is not None and not cur["fuzzy"]:
            entries.append((cur["msgid"], cur["msgstr"]))
        cur["msgid"] = None
        cur["msgstr"] = None
        cur["fuzzy"] = False

    for line in text.splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        if stripped.startswith("#"):
            if stripped.startswith("#,") and "fuzzy" in stripped:
                cur["fuzzy"] = True
            else:
                flush()
                mode = None
            continue
        if stripped.startswith("msgid "):
            if cur["msgid"] is not None:
                flush()
            cur["msgid"] = unquote(stripped[6:])
            mode = "id"
        elif stripped.startswith("msgstr "):
            cur["msgstr"] = unquote(stripped[7:])
            mode = "str"
        elif stripped.startswith('"'):
            if mode == "id":
                cur["msgid"] += unquote(stripped)
            elif mode == "str":
                cur["msgstr"] += unquote(stripped)
    flush()
    return entries  # the empty msgid is the metadata entry; gettext needs its charset


def compile_mo(entries, keep_empty=False):
    # An empty msgstr means "not translated yet". msgfmt leaves such entries out, so
    # gettext falls back to the msgid; keeping them would serve an empty string instead.
    # `keep_empty` exists so the docs-surface gate can build that wrong shape and prove it
    # rejects the .mo a naive compiler would write.
    if not keep_empty:
        entries = [(k, v) for k, v in entries if k == "" or v.strip()]
    entries = sorted(entries, key=lambda e: e[0])
    n = len(entries)
    header = 7 * 4
    orig_tab = header
    trans_tab = orig_tab + n * 8
    data_off = trans_tab + n * 8

    orig = b""
    trans = b""
    cursor = data_off
    for key, _ in entries:
        raw = key.encode("utf-8")
        orig += struct.pack("<II", len(raw), cursor)
        cursor += len(raw) + 1
    for _, value in entries:
        raw = value.encode("utf-8")
        trans += struct.pack("<II", len(raw), cursor)
        cursor += len(raw) + 1

    strings = b"".join(k.encode("utf-8") + b"\x00" for k, _ in entries)
    strings += b"".join(v.encode("utf-8") + b"\x00" for _, v in entries)

    header_bytes = struct.pack("<7I", 0x950412DE, 0, n, orig_tab, trans_tab, 0, 0)
    return header_bytes + orig + trans + strings


def main() -> int:
    po = pathlib.Path(sys.argv[1])
    mo = po.with_suffix(".mo")
    entries = parse_po(po.read_text(encoding="utf-8"))
    if not any(k == "" for k, _ in entries):
        entries.insert(0, ("", "Content-Type: text/plain; charset=UTF-8\n"))
    entries = [
        (k, v if k else (v if "charset=" in v else v + "Content-Type: text/plain; charset=UTF-8\n"))
        for k, v in entries
    ]
    mo.write_bytes(compile_mo(entries))
    # read it back the way the docs build will
    with mo.open("rb") as handle:
        catalog = gettext.GNUTranslations(handle)
    print(f"{po} -> {mo}: {len(entries)} entries, {mo.stat().st_size} bytes")
    probe = [k for k, v in entries if v][:1]
    if probe:
        print(f"  probe ok: {catalog.gettext(probe[0])[:40]!r}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
