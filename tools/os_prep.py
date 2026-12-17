"""tools/os_prep.py - OS preparation for dedicated mode (D-020, P11 item 5) and Visual Studio's clang component
(D-021): what the OS must allow before an install pins RAM, read and judged, with the exact fix for each case.

Dedicated mode pins the plan's RAM tier (QFN's --resident-budget-gib, GLM / DeepSeek's pinned CPU-lane tier); the
pin only works if the OS lets this process page-lock that much:

  * Linux: the memory-lock limit (RLIMIT_MEMLOCK, `ulimit -l`).  Two places set it: the account's
    /etc/security/limits.conf (a login shell) and a systemd unit's LimitMEMLOCK= (the service - the process's own
    rlimit under a unit IS that limit).  saguaro.sh raises the soft limit to the hard one at start and says once
    when even the hard one is too low; this module judges the limit the install actually runs with - the unit's when
    it runs under a unit, the shell's hard limit otherwise - and prints the fix for that context: the limits.conf
    line, or the unit drop-in.
  * Windows: the "Lock pages in memory" right (SeLockMemoryPrivilege) - without it the engine's pin fails however
    much RAM is free; the fix is the user right assignment.  And the clang-cl the engine's C++ is compiled by
    (D-021): Visual Studio's "Clang compiler for Windows" component or a standalone LLVM.
  * macOS: the wired-memory limit (iogpu.wired_limit_mb) - how much memory the GPU driver may wire; Metal's
    unified-memory allocations fail past it.  The fix is a sysctl.

The verdicts are pure functions of the state handed to them (no I/O), so tools/test_os_prep.py tests them with
fake values; the readers below take the real OS's state and feed them.  A verdict is {"status": ..., "lines": ...}:
"ok" (nothing wrong - a Mac's reading is reported as an ok line), "warn" (shared mode: the install starts, the pin
comes up short) or "refuse" (dedicated mode: the start would not keep the pin - D-020: no silent fallback from a
promise the box did not keep; saguaro.py's setup stops there, --check reports without stopping).

Nothing here refuses on its own: the verdict's mode is what decides (the RAM budget's rule - tools/ram_budget.py:
a pick below the top is the shared mode; a big-RAM box, never asked, runs dedicated).
"""
from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

UNLIMITED = "unlimited"      # how `ulimit -l` and LimitMEMLOCK spell "no limit" (the reader's figure, not a number)
MIN_PIN_GIB = 8.0            # the smallest pinned RAM tier a plan can lay out: qfn_fit's resident_budget_gib floor
                             # (max(8, RAM - spare) GB) - the same 8 GiB saguaro.sh's raise_memlock judges against


def _kib(gib) -> int | None:
    """A GiB figure in KiB (`ulimit -l`'s unit); None stays None (nothing to pin)."""
    return None if gib is None else int(round(float(gib) * 2 ** 20))


# ------------------------------------------------------------------------------------------------ Linux
def systemd_unit_name(cgroup_text: str) -> str | None:
    """The unit a /proc/self/cgroup names this process runs in ("0::/system.slice/saguaro.service" and the v1
    "12:pids:/system.slice/saguaro.service" both give "saguaro.service"): the last .service in the path, None when
    there is none (a host, a container, a slice without a unit)."""
    for line in cgroup_text.splitlines():
        if ":" not in line:
            continue
        path = line.rsplit(":", 1)[-1].strip("/")
        for part in reversed(path.split("/")):
            if part.endswith(".service"):
                return part
    return None


def unit_memlock_kib(systemctl_value: str | None) -> int | None:
    """A `systemctl show -p LimitMEMLOCK --value` answer in KiB: "infinity" is UNLIMITED, a byte figure is divided
    to KiB; anything else (no answer, unparsable) is None - under a unit the process's own hard rlimit is that
    limit's value, so the verdict falls back to it."""
    if not systemctl_value:
        return None
    v = systemctl_value.strip()
    if v.lower() == "infinity":
        return UNLIMITED
    try:
        return int(v) // 1024
    except ValueError:
        return None


def _shell_memlock_line(hard_kib, need: str) -> str:
    return (f"the memory-lock limit (`ulimit -l`) is {hard_kib} KiB, under the {need} the pinned RAM tier needs: "
            f"the engine pins at most {hard_kib} and reads the rest of the tier from the SSD. Fix: a "
            f'"<user> - memlock unlimited" line in /etc/security/limits.conf, then log out and in')


def linux_memlock_verdict(hard_kib, under_unit, unit_limit_kib, need_kib, mode, unit_name=None):
    """The memory-lock limit judged against what the plan pins (D-020).  `hard_kib`: the shell's hard limit in KiB
    (`ulimit -l`'s figure; UNLIMITED, or None when it could not be read - nothing is said then).  `under_unit`:
    the install runs under a systemd unit.  `unit_limit_kib`: that unit's LimitMEMLOCK in KiB (UNLIMITED, or None
    when it could not be read - under a unit the shell's hard reading IS that limit, so the verdict falls back to
    it).  `need_kib`: the pinned RAM the plan needs in KiB (None or 0: nothing to pin, always ok).  `mode`:
    "dedicated" or "shared".  `unit_name`: the unit's name for the drop-in path, when known.

    Under a unit both limits are checked, each with its own fix: the unit's LimitMEMLOCK (the service's own limit;
    a drop-in /etc/systemd/system/<unit>.d/90-saguaro-memlock.conf with LimitMEMLOCK=infinity) and the shell's
    reading when it is a different figure from the unit's (the account's limits.conf line).  Elsewhere the shell's
    hard limit is the one that counts (saguaro.sh raises the soft to it at start) and its fix is the limits.conf
    line.  A short limit under `mode` "dedicated" refuses (the start would not keep the pin), under "shared" warns;
    unlimited or at-or-above the need: ok with nothing said."""
    if mode not in ("dedicated", "shared"):
        raise ValueError(f"os_prep: unknown mode {mode!r}")
    if not need_kib:
        return {"status": "ok", "lines": []}
    need = f"{need_kib // 2 ** 20} GiB" if need_kib % 2 ** 20 == 0 else f"{need_kib} KiB"
    lines = []

    def short(limit):
        return isinstance(limit, int) and limit < need_kib

    if under_unit:
        unit = unit_limit_kib if unit_limit_kib is not None else hard_kib
        if short(unit):
            lines.append(
                f"the systemd unit's LimitMEMLOCK is {unit} KiB, under the {need} the pinned RAM tier needs: the "
                f"service pins at most {unit} and the rest of the tier is read from the SSD. Fix: a drop-in "
                f"/etc/systemd/system/{unit_name or '<the unit>'}.d/90-saguaro-memlock.conf with a '[Service]' "
                f"section holding 'LimitMEMLOCK=infinity', then sudo systemctl daemon-reload and restart the service")
        if unit_limit_kib is not None and short(hard_kib) and hard_kib != unit_limit_kib:
            # a different figure from the unit's configured value (the rlimit the process actually got): say it too
            lines.append(_shell_memlock_line(hard_kib, need))
    elif short(hard_kib):
        lines.append(_shell_memlock_line(hard_kib, need))
    if not lines:
        return {"status": "ok", "lines": []}
    return {"status": "refuse" if mode == "dedicated" else "warn", "lines": lines}


def linux_memlock_state() -> dict:
    """What this OS says about the memory-lock limit, for linux_memlock_verdict: the process's hard RLIMIT_MEMLOCK
    in KiB (UNLIMITED for unlimited, None when it cannot be read), whether the process runs under a systemd unit
    (systemd sets NOTIFY_SOCKET and INVOCATION_ID for a service), that unit's name from /proc/self/cgroup and its
    LimitMEMLOCK from `systemctl show`, each None when it cannot be read."""
    hard = None
    try:
        import resource
        s, h = resource.getrlimit(resource.RLIMIT_MEMLOCK)
        hard = UNLIMITED if h == resource.RLIM_INFINITY else h // 1024
    except (ImportError, OSError, ValueError):
        pass
    under_unit = bool(os.environ.get("NOTIFY_SOCKET") or os.environ.get("INVOCATION_ID"))
    unit_name = unit_limit = None
    if under_unit:
        try:
            unit_name = systemd_unit_name(Path("/proc/self/cgroup").read_text())
        except OSError:
            unit_name = None
        unit_limit = _systemctl_limit_memlock(unit_name)
    return {"hard_kib": hard, "under_unit": under_unit, "unit_limit_kib": unit_limit, "unit_name": unit_name}


def _systemctl_limit_memlock(unit_name):
    """`systemctl show <unit> -p LimitMEMLOCK --value` through unit_memlock_kib; None when there is no unit, no
    systemctl to run, or an answer it cannot parse."""
    if not unit_name:
        return None
    try:
        p = subprocess.run(["systemctl", "show", unit_name, "-p", "LimitMEMLOCK", "--value"],
                           capture_output=True, text=True, timeout=10)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return unit_memlock_kib(p.stdout) if p.returncode == 0 else None


# ------------------------------------------------------------------------------------------------ gather
def merge_verdicts(verdicts: list) -> tuple:
    """(status, lines) over several verdicts: the lines in order, the status the worst of them ("refuse" beats
    "warn" beats "ok")."""
    status, lines = "ok", []
    for v in verdicts:
        lines += v["lines"]
        if v["status"] == "refuse":
            status = "refuse"
        elif v["status"] == "warn" and status != "refuse":
            status = "warn"
    return status, lines


def os_prep_status(mode: str, need_gib=None) -> tuple:
    """The verdicts for this OS, gathered (merge_verdicts): (status, lines), "ok" with no lines when there is
    nothing to say.  `need_gib`: the pinned / wired memory the plan needs (GiB); None or 0: nothing to pin, every
    verdict ok.  Linux: the memory-lock limit.  Windows: the lock-pages right and the VS clang component.  macOS:
    the wired-memory limit."""
    if mode not in ("dedicated", "shared"):
        raise ValueError(f"os_prep: unknown mode {mode!r}")
    need_kib = _kib(need_gib)
    verdicts = []
    if sys.platform.startswith("linux"):
        st = linux_memlock_state()
        verdicts.append(linux_memlock_verdict(st["hard_kib"], st["under_unit"], st["unit_limit_kib"],
                                              need_kib, mode, st["unit_name"]))
    return merge_verdicts(verdicts)