#!/usr/bin/env python3
"""Run one KAT ELF on one *vendor board* model through Renode.

The QEMU runner answers "does this code compute the same thing on that ISA?" on a
generic machine (mps2 / aarch64 user-mode). This runner answers the complementary
question: **does the same image run on a board somebody can buy** -- with that
board's flash base, RAM size and peripherals -- and still agree with the baked
expectation? That board-level fit is the half a generic machine model cannot give.

Renode is not cycle-accurate, so this track produces verdicts (pass/fail), never
performance numbers (plan §17.4); throughput is benchmark's job on real silicon.

Two verdict channels, both measured on the xpert tree:

  arm   semihosting `bkpt 0xAB` SYS_EXIT_EXTENDED, the same protocol the QEMU
        driver uses. Renode reports it only when the platform registers
        `CPU.SemihostingHandler`; without it the run looks hung, not failed, so
        every Cortex-M platform here adds that one line and nothing else.
  riscv the SiFive test finisher word at 0x100000. Renode has no such device, so
        the platform maps a page there and the value is read back over the monitor
        as an exact number instead of a log line to interpret.

The monitor is driven over telnet because `--plain -e` discards command output.
Exit codes: 0 = the program exited 0 on the board model; 1 = failed, timed out, or
the tool is missing (never a silent pass). A board asked for explicitly and not
run is a FAILURE, never a skip.
"""

import argparse
import json
import os
import pathlib
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

HERE = pathlib.Path(__file__).resolve().parent
BOARDS = HERE / "boards"
PLATFORMS = HERE / "platforms"

EXIT_RE = re.compile(r"Program exited with reason (\d+)\(0x([0-9a-fA-F]+)\)")
EXIT_LONG_RE = re.compile(r"Program exited with reason \S+\(0x[0-9a-fA-F]+\) and return code (\d+)")
FINISHER_MAGIC = 0x5555

# Renode abandons the machine instead of ending the run: "This machine has aborted.
# Emulation cannot continue until this machine is removed." `emulation RunFor` then
# never answers, so the command would burn the whole timeout before reporting nothing.
ABORT_MARKERS = ("This machine has aborted", "CPU abort")


def abort_note(text):
    """The abort line in a Renode log, or None when the machine is still running."""
    for line in text.splitlines():
        if any(marker in line for marker in ABORT_MARKERS):
            return line.strip()
    return None


def read_log(path):
    try:
        return pathlib.Path(path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def semihost_exit(text):
    """The last exit code Renode reported, in either printing form, or None."""
    codes = EXIT_RE.findall(text)
    if codes:
        return int(codes[-1][0])
    long_form = EXIT_LONG_RE.findall(text)
    if long_form:
        return int(long_form[-1])
    return None


def load_board(name):
    path = BOARDS / f"{name}.json"
    if not path.is_file():
        raise SystemExit(f"run_renode: unknown board '{name}' (no {path})")
    return json.loads(path.read_text(encoding="utf-8"))


def find_renode():
    """Launcher resolution: RENODE_BIN, /opt/tools, ~/.cache/renode, PATH.

    A missing tool raises rather than skipping -- an explicitly requested board
    that did not run is a failure, not a pass.
    """
    explicit = os.environ.get("RENODE_BIN")
    if explicit:
        if not pathlib.Path(explicit).is_file():
            raise SystemExit(f"run_renode: RENODE_BIN={explicit} does not exist")
        return explicit
    for root in (pathlib.Path("/opt/tools"), pathlib.Path.home() / ".cache/renode"):
        if root.is_dir():
            found = sorted(root.glob("renode*/renode"))
            if found:
                return str(found[-1])
    on_path = shutil.which("renode")
    if on_path:
        return on_path
    raise SystemExit(
        "run_renode: no Renode launcher found (set RENODE_BIN, or install the portable "
        "release under /opt/tools/ or ~/.cache/renode/). The kat-renode track is "
        "local-only on purpose."
    )


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Monitor:
    """A tiny telnet client for Renode's monitor, with prompt-based waiting."""

    def __init__(self, port, machine, timeout=30.0):
        deadline = time.time() + timeout
        last = None
        while time.time() < deadline:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=2.0)
                break
            except OSError as exc:  # the monitor is not listening yet
                last = exc
                time.sleep(0.2)
        else:
            raise RuntimeError(f"run_renode: monitor never came up on port {port} ({last})")
        self.sock.settimeout(5.0)
        self.machine = machine
        self._drain()

    def _drain(self):
        try:
            while True:
                if not self.sock.recv(65536):
                    break
        except socket.timeout:
            pass

    def read_until_prompt(self, timeout=30.0, watch=None):
        """Read until the monitor prompt; `watch` may abort the wait early.

        Renode does not answer `emulation RunFor` after a machine abort -- not with an
        error, with nothing at all -- so a run that crashed is indistinguishable from a
        slow one unless something outside the socket notices. `watch` is called on every
        idle poll and returns a message to fail with, or None to keep waiting.
        """
        deadline = time.time() + timeout
        out = ""
        while time.time() < deadline:
            self.sock.settimeout(0.5)
            try:
                chunk = self.sock.recv(65536)
            except socket.timeout:
                if watch is not None:
                    problem = watch()
                    if problem:
                        raise RuntimeError(problem)
                continue
            if not chunk:
                break
            out += chunk.decode("utf-8", "replace")
            if out.rstrip().endswith(")") and f"({self.machine})" in out:
                break
        return out

    def cmd(self, text, timeout=30.0, watch=None):
        self.sock.sendall((text + "\n").encode())
        return self.read_until_prompt(timeout, watch)

    def close(self):
        try:
            self.sock.sendall(b"quit\n")
            self.sock.close()
        except OSError:
            pass


def run(board, image, label, verbose=False, chain=None, read_word=None):
    platform = PLATFORMS / f"{board['platform']}.repl"
    if not platform.is_file():
        raise SystemExit(f"run_renode: missing platform description {platform}")
    launcher = find_renode()
    port = free_port()
    machine = "kat"
    log = tempfile.NamedTemporaryFile("w+", suffix=".log", delete=False)
    argv = [launcher, "--disable-xwt", "--plain", "-P", str(port)]
    if verbose:
        print(f"[run_renode] {label}: {' '.join(argv)} (platform {platform.name})", flush=True)
    process = subprocess.Popen(argv, stdout=log, stderr=subprocess.STDOUT, text=True)

    verdict = None
    detail = ""
    try:
        monitor = Monitor(port, machine)
        monitor.cmd('mach create "%s"' % machine)
        out = monitor.cmd(f"machine LoadPlatformDescription @{platform}")
        if "There was an error" in out:
            raise RuntimeError(f"platform description rejected: {out.strip()}")
        out = monitor.cmd(f"sysbus LoadELF @{image}")
        if "There was an error" in out:
            raise RuntimeError(f"image rejected: {out.strip()}")
        timeout_s = board.get("timeout_s", 120)
        # 仿真时间预算是板型参数：慢链（贝叶斯在 RISC-V 软浮点下要跑全表 78 条）
        # 需要更多虚拟时间，否则程序还没到 finisher 就被判 FAIL——那是预算错了，
        # 不是程序错了。默认保留 2 s，只有显式声明的链才加预算；
        # 写法可以是整数（整个板型）或 {chain: 秒}（按链，避免别的链白等）。
        budget = board.get("virtual_seconds", 2)
        if isinstance(budget, dict):
            budget = budget.get(chain, budget.get("default", 2))
        seconds = int(budget)

        # A machine that aborts leaves `emulation RunFor` unanswered forever, so watch the
        # log while waiting: a real failure then costs one poll instead of the whole
        # timeout (900 s on the RISC-V board), and the message names the aborting PC.
        def watch_abort():
            note = abort_note(read_log(log.name))
            if note is None:
                return None
            return (f"the machine aborted during the run, so `emulation RunFor` never "
                    f"returns: {note}")

        out = monitor.cmd('emulation RunFor "00:00:%02d"' % seconds, timeout=timeout_s,
                          watch=watch_abort)
        if "There was an error" in out:
            raise RuntimeError(f"emulation failed: {out.strip()}")

        if board.get("exit") == "finisher":
            address = board.get("finisher", "0x100000")
            out = monitor.cmd(f"sysbus ReadDoubleWord {address}")
            words = re.findall(r"0x([0-9a-fA-F]{8})", out)
            if not words:
                raise RuntimeError(f"no value read back from {address}: {out.strip()}")
            value = int(words[-1], 16)
            if (value & 0xFFFF) != FINISHER_MAGIC:
                raise RuntimeError(
                    f"finisher word at {address} is 0x{value:08x}, magic 0x{FINISHER_MAGIC:04x} "
                    f"absent -- the program never reached kat_exit"
                )
            verdict = value >> 16
            detail = f"finisher 0x{value:08x}"
        else:
            # The exit line goes to Renode's log, which is block-buffered when it is
            # not a terminal, so poll to a deadline instead of reading once.
            deadline = time.time() + min(30, board.get("timeout_s", 120))
            verdict = None
            while time.time() < deadline:
                text = pathlib.Path(log.name).read_text(encoding="utf-8", errors="replace")
                verdict = semihost_exit(text)
                if verdict is not None:
                    break
                time.sleep(0.2)
            if verdict is None:
                text = pathlib.Path(log.name).read_text(encoding="utf-8", errors="replace")
                hint = ""
                if "Semihosting handler is not registered" in text:
                    hint = (" -- the platform description does not register "
                            "CPU.SemihostingHandler, so there is no referee")
                raise RuntimeError(f"no semihosting exit in the log{hint}")
            detail = f"semihosting exit {verdict}"
        if read_word is not None:
            out = monitor.cmd(f"sysbus ReadDoubleWord {read_word:#x}")
            if "There was an error" in out:
                raise RuntimeError(f"memory read failed at {read_word:#x}: {out.strip()}")
            words = re.findall(r"0x([0-9a-fA-F]{8})", out)
            if not words:
                raise RuntimeError(f"no value read back from {read_word:#x}: {out.strip()}")
            detail += f", word[{read_word:#x}]={int(words[-1], 16)}"
        monitor.close()
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
        log.close()

    if verdict == 0:
        print(f"[run_renode] PASS {label} ({detail}, {board.get('vendor_board', '?')})")
        return 0
    print(f"[run_renode] FAIL {label}: {detail}, board {board.get('vendor_board', '?')}",
          file=sys.stderr)
    tail = "\n".join(
        pathlib.Path(log.name).read_text(encoding="utf-8", errors="replace").strip().splitlines()[-8:]
    )
    if tail:
        print(f"[run_renode] log tail:\n{tail}", file=sys.stderr)
    return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("board", help="board profile name (file stem in ./boards)")
    parser.add_argument("image", help="path to the ELF image")
    parser.add_argument("label", nargs="?", default=None, help="display name for the run")
    parser.add_argument("--chain", default=None, help="chain id this image compares")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--read-word", type=lambda value: int(value, 0), default=None,
                        help="read a 32-bit memory address after execution")
    args = parser.parse_args()
    if args.read_word is not None and args.read_word < 0:
        parser.error("--read-word must not be negative")

    board = load_board(args.board)
    if board.get("backend") != "renode":
        raise SystemExit(f"run_renode: board '{args.board}' is not a renode profile")
    allowed = board.get("chains")
    if allowed is not None and args.chain and args.chain not in allowed:
        # A board can be too small for a chain; that is a fact about the part, not
        # a defect in the chain. The `chains` field records it and this enforces it.
        print(f"[run_renode] SKIP {args.label or board['id']}: {args.chain} not declared "
              f"for this board ({board.get('chains_why', 'no reason recorded')})")
        return 0
    image = pathlib.Path(args.image)
    if not image.is_file():
        raise SystemExit(f"run_renode: image not found: {image}")

    label = args.label or board["id"]
    try:
        return run(board, image, label, args.verbose, args.chain, args.read_word)
    except RuntimeError as exc:
        print(f"[run_renode] FAIL {label}: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
