#!/usr/bin/env python3
"""Run one KAT image on one board profile.

Exit codes: 0 = the target exited with 0 (pass); non-zero = fail/timeout.
Board profiles live in ./boards/*.json and carry the machine, the QEMU binary,
the load kind (raw bin for M-profile, ELF elsewhere) and the exit protocol.

QEMU 仅验证功能正确性（行为/输出对错），不测性能（cycles/RAM/ROM）——QEMU 是功能
模拟器，非 cycle-accurate 模型；性能数据由 benchmark 承担（plan §17.4）。
"""

import argparse
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BOARDS = HERE / "boards"


def load_board(name):
    path = BOARDS / f"{name}.json"
    if not path.is_file():
        raise SystemExit(f"run_kat: unknown board '{name}' (no {path})")
    return json.loads(path.read_text(encoding="utf-8"))


def qemu_argv(board, image, extra=(), prog_args=()):
    if board.get("mode") == "userspace":
        # 用户态模拟直接执行 ELF：无 machine/loader/半主机，进程退出码即判定。
        # `extra` 是 qemu 参数（image 前）；`prog_args` 是程序 argv（image 后）。
        return [board["qemu"], *extra, image, *prog_args]
    argv = [board["qemu"], "-M", board["machine"], "-nographic", "-monitor", "none"]
    argv += [*extra]
    if board.get("serial_none", True):
        argv += ["-serial", "none"]
    if board["load"] == "raw":
        argv += ["-kernel", image]
    elif board["load"] == "loader":
        argv += ["-device", f"loader,file={image},addr={board['load_addr']},force-raw=on"]
    else:
        argv += ["-bios", "none", "-kernel", image]
    if board["exit"] == "semihost-sys-exit":
        argv += ["-semihosting-config", "enable=on,target=native"]
    return argv


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("board", help="board profile name (file stem in ./boards)")
    parser.add_argument("image", help="path to the .bin (raw boards) or .elf image")
    parser.add_argument("label", nargs="?", default=None,
                        help="display name for the run (board:variant); defaults to the board id")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--qemu-arg", action="append", default=[], metavar="ARG",
                        help="extra argument for qemu (repeatable)")
    parser.add_argument("--chain", default=None, help="the chain this image runs; echoed in the verdict")
    parser.add_argument("--arg", action="append", default=[], metavar="ARG",
                        help="program argv (userspace mode only, after the image); repeatable")
    args = parser.parse_args()

    board = load_board(args.board)
    image = Path(args.image)
    if not image.is_file():
        raise SystemExit(f"run_kat: image not found: {image}")

    label = args.label or board["id"]
    argv = qemu_argv(board, str(image), args.qemu_arg, args.arg)
    if args.verbose:
        print(f"[run_kat] {label}: {' '.join(argv)}", flush=True)
    try:
        done = subprocess.run(argv, capture_output=True, text=True,
                              timeout=board.get("timeout_s", 20))
    except subprocess.TimeoutExpired:
        print(f"[run_kat] FAIL {label}: timeout after {board.get('timeout_s', 20)} s",
              file=sys.stderr)
        return 1
    if done.returncode == 0:
        what = f" {args.chain}" if args.chain else ""
        print(f"[run_kat] PASS {label}{what}")
        return 0
    print(f"[run_kat] FAIL {label}: qemu exit {done.returncode}", file=sys.stderr)
    for stream, text in (("stdout", done.stdout), ("stderr", done.stderr)):
        tail = "\n".join(text.strip().splitlines()[-5:])
        if tail:
            print(f"[run_kat] {stream} tail:\n{tail}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
