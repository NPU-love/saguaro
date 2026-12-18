#!/usr/bin/env python3
"""tools/check_production_configs.py - the P6 item 10 gate check (ref/PLAN-migration.md P6 item 10: "Live
configs migrated by the stock update; no overrides in production configs (gate check)"; ARCH 4's layer 4:
"Overrides: registered, expiring, printed; none in production configs").

FAILS when a production config still carries an override the tuning table already gives - an env switch
whose value EQUALS the tuning row's default (tuning/*.toml's [[row]] values, via
tools/migrate_live_config.py's own classification): the stock --update's migration drops those (the
engines inject the same values themselves, setenv(..., 0)), so one still in a production config means the
migration did not run there, or the key went back in by hand.  release_gate.py runs this over the
production install's configs (the prod-configs step, read-only); the fix is the stock ./saguaro.sh
--update on production, or the keys out by hand.

An override that DIFFERS from the row's default is a NOTE, never a FAIL: the migration keeps those (dropping
one would change an answer - the plan's migration drops "when they equal the tuning row's default", nothing
wider), and the operator's call it is - the same standing as the tuning table's own rows being the tested
defaults production should run.  Unknown switches (no home yet) are neither: the migration reports them,
this check has nothing to say about them.

    python3 tools/check_production_configs.py <config.json> ...     # named configs
    python3 tools/check_production_configs.py --install DIR         # an install's configs (config_names' list:
                                                                     #   saguaro-*/maya-*.json, sidecars out)
    python3 tools/check_production_configs.py --tuning DIR          # another tuning table's folder

Exit 0 when every config is clean (a missing install folder or one without configs is clean too - nothing
to check, the build-log step's own rule, said), 1 on any FAIL, 2 on a config or table that cannot be read.
CPU only, no engine, no GPU.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))
import migrate_live_config as MC  # noqa: E402  the migration's own classification: one source


def check_config(cfg: dict, defaults: dict) -> tuple:
    """One config's verdict: (fails, notes) as lists of (key, value, reason) - the fails being the env
    switches the tuning table already gives (equal to the row's default: the migration drops them), the
    notes the overrides of a row default (different: kept by the migration, the operator's call)."""
    env = cfg.get("env") if isinstance(cfg.get("env"), dict) else {}
    fails, notes = [], []
    for key, value in env.items():
        text = "" if value is None else str(value)
        candidates = (str(key),) if str(key).startswith("SAGUARO_") else (str(key), "SAGUARO_" + str(key))
        default = None
        for candidate in candidates:
            if candidate in defaults:
                default = defaults[candidate]
                break
        if default is None or default.value is None:
            continue
        if MC._same(text, default.value):
            fails.append((str(key), text, f"the tuning table already gives it ({', '.join(default.where)}: "
                                          f"{default.value})"))
        else:
            notes.append((str(key), text, f"an override of the tuning default {default.value} "
                                          f"({', '.join(default.where)})"))
    return fails, notes


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--install", default=None, metavar="DIR",
                    help="an install's folder: check its configs (config_names' list - saguaro-*/maya-*.json, "
                         "the sidecars and old copies out); a missing folder or none in it is clean")
    ap.add_argument("--tuning", default=None, metavar="DIR",
                    help=f"the tuning table's folder (default {MC.TUNING_DIR.relative_to(ROOT)}/)")
    ap.add_argument("configs", nargs="*", help="model config JSON files to check")
    a = ap.parse_args(argv)
    paths = [Path(c) for c in a.configs]
    if a.install is not None:
        install = Path(a.install)
        if not install.is_dir():
            print(f"no production install at {install} - nothing to check")
            return 0
        import config_names as CN
        found = [p for p in CN.list_configs(install) if p not in paths]
        if not found and not paths:
            print(f"no configs in {install} - nothing to check")
            return 0
        paths.extend(found)
    if not paths:
        ap.error("name the configs, or --install the folder they live in")
    try:
        defaults = MC.tuning_defaults(Path(a.tuning) if a.tuning else None)
    except ValueError as e:
        print(str(e), file=sys.stderr)
        return 2
    rc, n_fails, n_notes = 0, 0, 0
    for path in paths:
        try:
            cfg = json.loads(path.read_text(encoding="utf-8-sig"))
        except (OSError, ValueError) as e:
            print(f"{path}: cannot read: {e}", file=sys.stderr)
            rc = 2
            continue
        fails, notes = check_config(cfg, defaults)
        n_fails += len(fails)
        n_notes += len(notes)
        for key, value, reason in fails:
            print(f"FAIL {path.name}: {key}={value} - {reason}; the stock --update's migration drops it "
                  f"(run it on the install, or take the key out)")
        for key, value, reason in notes:
            print(f"NOTE {path.name}: {key}={value} - {reason}; kept by the migration: the operator's call")
        if not fails and not notes:
            print(f"OK {path.name}: no override the tuning table already gives")
    print(f"# {len(paths)} config(s) checked: {n_fails} FAIL, {n_notes} NOTE")
    return 1 if n_fails else rc


if __name__ == "__main__":
    raise SystemExit(main())