"""tools/qwen4/gate_work.py - the gate steps' work folders: on disk, and their saved conversations removed at the end.

The release gate's served steps (long-ctx, long-answer, served smoke, vision smoke/pair, crosscheck, the prepared
session) each start a test server with a work folder holding its log and, where the config saves conversations,
its --session-dir.  /tmp is tmpfs (RAM) on the hosts, and a 1M long-ctx run's saved conversations are tens of GB
(12-18: 61 GB left in /tmp/longctx-* got mangonel's production engine OOM-killed), so:

  - default_work(root, prefix): the folder is <root>/var/gate-work/<prefix><time>-XXXX, under the install being
    gated (var/ is git-ignored), never /tmp;
  - run_main(main): every work folder the run registered (default_work registers its own; a --work the caller
    gave is registered with register()) loses its sessions/ on every exit path - a return, a failure, an
    exception, Ctrl-C, SIGTERM / SIGHUP; the small files (server.log, server.out, the copied config) stay.
"""
from __future__ import annotations

import pathlib
import shutil
import signal
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
_WORK: list[pathlib.Path] = []


def register(work: pathlib.Path) -> pathlib.Path:
    """The run's work folder, whose sessions/ run_main removes at the end."""
    work = pathlib.Path(work)
    if work not in _WORK:
        _WORK.append(work)
    return work


def default_work(root: pathlib.Path | None, prefix: str) -> pathlib.Path:
    base = pathlib.Path(root or ROOT) / "var" / "gate-work"
    base.mkdir(parents=True, exist_ok=True)
    return register(pathlib.Path(tempfile.mkdtemp(prefix=prefix + time.strftime("%Y%m%d-%H%M%S-"), dir=base)))


def remove_sessions() -> None:
    for work in _WORK:
        shutil.rmtree(work / "sessions", ignore_errors=True)


def _raise(signum, _frame):
    raise SystemExit(128 + signum)


def run_main(main) -> int:
    """main() with the cleanup on every exit path (SIGTERM / SIGHUP become SystemExit, so the finally runs)."""
    old = {}
    for name in ("SIGTERM", "SIGHUP"):
        s = getattr(signal, name, None)
        if s is not None:
            try:
                old[s] = signal.signal(s, _raise)
            except (ValueError, OSError):
                pass
    try:
        return main()
    finally:
        try:
            remove_sessions()
        finally:
            for s, h in old.items():
                signal.signal(s, h)
