"""tools/calibrate_driver - the one calibrate driver (P6 item 4; ref/PLAN-migration.md P6.4, ARCH 4.2).

One driver replaces tools/calibrate*.py and tools/qfn_calibrate.py as the calibration: per family it runs
the same measured sweeps the old per-engine tools ran - every measurement kept, the same outputs - and
writes the machine tuning profile (var/tuning/<device-key>.toml, CFG-6) from what it measured, with the
guardrails (D-024: exact choices only, evidence per entry) and the tuning-ABI validity (S-16).  The old
entry points stay beside it as thin shims that print the new command (their removal is a later P item);
the shims re-export these families' functions, so every caller (saguaro.py, setup.py) and every test keeps
working on the same code.

    python tools/calibrate_driver.py <family> <config.json>    (the CLI lands with the families; see __main__)

The family modules (strata, glm, ds4_tp, draft, ds4, mm3_prefill, qfn) carry the old tools' measurement
code; profile.py carries the machine-profile layer (schema, guardrails, validity, the writer and the
checker the load's resolver will reuse).  CPU only here: the probes read procfs/sysfs and the tree's own
files; a calibration run itself is card work (the manager's).
"""
import sys
from pathlib import Path

# (the old tools' own bootstrap: the repo root and tools/ importable, however this package is reached -
# through a shim, the CLI, or a test)
ROOT = Path(__file__).resolve().parents[2]
for _p in (str(ROOT), str(ROOT / "tools")):
    if _p not in sys.path:
        sys.path.insert(0, _p)

from . import profile  # noqa: E402,F401  (the machine-profile layer; families join as they land)

__all__ = ["profile"]