#!/usr/bin/env python3
"""tools/gate/run.py - PLAN-p0-gate-run (PLAN-migration P0 item 2, ARCH 15.1, BLD-2/3, PERF-8, D-028): the one
entry for every card gate - `tools/gate/run.py --gate <G> --host <h> --config <cfg> [--arms a,b]` - built on
tools/card_tests/cardrun.py the way ARCH 15.1's table names (the test copy, its own log, the sessions, the port;
cardrun refuses writes into the install).

P0 lands GS, the stamp gate (ARCH 14.1/15.1): the refusals run BEFORE any measurement, so a card number can never
come from a build that is not clean or not of this tree, a config the gate must never run (forced, Turbo), or a
box whose cards another run claims or whose clocks move under the measurement:

  1. the clean-build marker and the tree stamp (PERF-8, D-028, BLD-2/3): the build is not from a clean build dir
     when `build/<engine>.clean` - the file the clean build writes after `ninja -t clean` / a fresh dir, holding
     the tree stamp, that any incremental build deletes - is missing, or its stamp is not the checked-out tree's.
     The tree stamp is build-stamp-1310's (D-029, D-037) once that plan merges; until then a git-tree hash
     placeholder stands in (tree_stamp's TODO names it).
  2. the config (VER-4, CTX-7): a config with force_config on or Turbo on - the release gate never runs a FORCED
     or Turbo config.
  3. the GPU claim (the card protocol, PERF-8): no CLAIM line for THIS run in the host's card log
     (/tmp/gpu-status - the file tools/release_gate.py, tools/ik2/claim.sh and tools/ik2/bench.py use): the run
     must have claimed the cards it is about to measure on.
  4. the clock lock (PERF-6): clocks not locked (`llm-gpu-clocks status`) on a multi-card NVIDIA host - an
     unpinned multi-card measurement is void (mortar's 9070 XT is the noted exception: measured unlocked, noted
     per row).

G0-G4 and GM are not landed here yet: P1 folds them under this entry (PLAN-migration P1 item 14) and the GM
steps are tools/release_gate.py's until P0 item 3 wires them; the entry names every gate and refuses the ones
that are not yet in, so callers have the one entry from now on.

Nothing here touches a GPU: GS is the checks (its "measurement" is the verification), the tool starts no server
in P0, and the clock-lock check only READS the clock state (`llm-gpu-clocks status`).  The card runs of the
other gates come with P1, and the real-host GS runs are the manager's (REPORT-p0-gate-run.md lists them).

    tools/gate/run.py --gate GS --host mangonel --config saguaro-qwen4-....json
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "card_tests"))
import cardrun as CR  # noqa: E402  (the helper every card check shares: family_of, verdict; ARCH 15.1's base)

STATUS_FILE = "/tmp/gpu-status"        # the host's card log: one CLAIM line per run (tools/release_gate.py:203)
CLOCK_CMD_DEFAULT = "sudo -n llm-gpu-clocks"   # (tools/ik2/bench.py's SAGUARO_CLOCK_CMD convention)

# Every card gate of ARCH 15.1's table.  P0 lands GS only; the others are refused with the pointer to where they
# land (PLAN-migration: P1 item 14 folds G0-G4 in; the GM steps are tools/release_gate.py's until P0 item 3).
GATES = ("GS", "G0", "G1", "G2", "G3", "G4", "GM")
PENDING_WHY = {
    "G0": "P1 folds G0 (build-identical, the eq-compare method) under this entry (PLAN-migration P1 item 14)",
    "G1": "P1 folds G1 (greedy-identical) under this entry (PLAN-migration P1 item 14)",
    "G2": "P1 folds G2 (KL) under this entry (PLAN-migration P1 item 14)",
    "G3": "P1 folds G3 (speed) under this entry (PLAN-migration P1 item 14)",
    "G4": "P1 folds G4 (feature) under this entry (PLAN-migration P1 item 14)",
    "GM": "the GM steps are tools/release_gate.py's until P0 item 3 wires them here",
}

# The known card boxes and what each one's cards are (bench/card-138/ports.py's HOSTS, the same facts): the
# clock-lock check needs the vendor (NVIDIA only - PERF-6) and, when the config names no cards, the card count.
# Every box the vendor table knows must have a card count too (N3/REVIEW-RESULT): a box missing from HOST_CARDS
# would fall to the "host is unknown" note though its vendor is known - paul is the single P40 ("idle only").
HOST_VENDORS = {"mangonel": "nvidia", "p40": "nvidia", "paul": "nvidia", "mortar": "amd", "mac": "apple"}
HOST_CARDS = {"mangonel": 4, "p40": 1, "paul": 1, "mortar": 1, "mac": 1}


# ------------------------------------------------------------------------------------------------ the tree stamp
def tree_stamp(root: Path = ROOT) -> str:
    """The stamp of the checked-out tree: which tree the gate's binary must have been built from.

    TODO(build-stamp-1310): this is the git-tree hash PLACEHOLDER (D-028's "until the full stamp" clause).  When
    build-stamp-1310 (plans/q1/build-stamp-1310, D-029/D-037) merges, tools/stamp.py's tree stamp - a hash of
    every git-tracked file under the engine's source trees, plus the CMake files, compile options/defines and
    toolkit version - replaces it, and the build dir's `<engine>.stamp` (which that plan's build step writes)
    matches it by construction.  Until then the clean build must write the SAME placeholder into its marker and
    stamp file, or the gate refuses every build (which is the point: PERF-8 - numbers only from known builds).
    """
    p = subprocess.run(["git", "rev-parse", "HEAD^{tree}"], cwd=str(root),
                       capture_output=True, text=True, timeout=30)
    if p.returncode != 0:
        raise RuntimeError(f"git rev-parse HEAD^{{tree}} failed (rc {p.returncode}): {p.stderr.strip()[:200]}")
    return p.stdout.strip()


# ------------------------------------------------------------------------------------------------ the checks
# Every check answers "" when it passes, or the reason it refuses.  Each refusal names the fix (PLAN item 3).

def engine_of(cfg: dict) -> str:
    """The engine's name for the build-dir files (`build/<engine>.clean`, `<engine>.stamp`): the config's family,
    the way cardrun.family_of reads a card box's config (its exe is what a test copy keeps)."""
    return CR.family_of(cfg)


def config_hash(cfg_path: Path) -> str:
    """The config's fingerprint for the result JSON (ARCH 15.1: the result carries the config hash)."""
    return hashlib.sha256(Path(cfg_path).read_bytes()).hexdigest()[:16]


def clean_build_refusal(cfg: dict, build_dir: Path, tree: str) -> str:
    """PERF-8 / D-028 / BLD-2-3: the clean-build marker (`build/<engine>.clean`, the file the clean build writes
    after `ninja -t clean` / a fresh dir and any incremental build deletes, ARCH 14.1) present, and its tree
    stamp the checked-out tree's.  A missing marker, a missing stamp file, the two disagreeing, or a stamp of a
    different tree all refuse: the build is not from a clean build dir of this tree."""
    engine = engine_of(cfg)
    marker = Path(build_dir) / f"{engine}.clean"
    stamp_file = Path(build_dir) / f"{engine}.stamp"
    if not marker.is_file():
        return (f"the build is not from a clean build dir: {marker} is missing - the clean build writes it "
                f"(after `ninja -t clean` or in a fresh dir) and any incremental build deletes it; fix: rebuild "
                f"from a clean build dir so the marker is written (BLD-3/PERF-8)")
    if not stamp_file.is_file():
        return (f"the clean-build marker {marker} is there but {stamp_file} is not - the build never recorded "
                f"which tree built it; fix: rebuild from a clean build dir with the stamp step (build-stamp-1310,"
                f" BLD-2)")
    marker_stamp = marker.read_text(encoding="utf-8", errors="replace").strip()
    stamp = stamp_file.read_text(encoding="utf-8", errors="replace").strip()
    if marker_stamp != stamp:
        return (f"the clean marker's stamp ({marker_stamp[:12]}) is not the build's stamp ({stamp[:12]}) - the "
                f"marker and the build disagree; fix: rebuild from a clean build dir (BLD-3)")
    if stamp != tree:
        return (f"the binary was built from tree {stamp[:12]}, the checked-out tree is {tree[:12]} - a mismatching "
                f"build's numbers are void (PERF-8); fix: rebuild from this tree (`--update` rebuilds from a clean "
                f"build dir on any tree change, D-029/D-037)")
    return ""


def config_refusal(cfg: dict) -> str:
    """VER-4 / CTX-7: the gate never runs a FORCED or Turbo config.  force_config is the config key CTX-7 names
    (it lands with P3; the check reads it now so a forced config is refused from the day it exists); Turbo on is
    the config's "turbo" note (serve/models.py's turbo_on: a dict is on)."""
    if cfg.get("force_config"):
        return ("the config has force_config: true - a forced load, which the release gate never runs (VER-4, "
                "CTX-7); fix: take force_config out, or gate a config CTX-3 accepts")
    if isinstance(cfg.get("turbo"), dict):
        return ("the config has Turbo on (its \"turbo\" note) - the gate never runs Turbo (VER-4); fix: switch "
                "Turbo off for the model (serve/models.py's turbo_disable) before gating")
    return ""


def claim_refusal(status_path: Path, tag: str) -> str:
    """The card protocol (PERF-8's harness clause, tools/ik2/claim.sh's pattern, release_gate.py's claim block):
    this run's CLAIM line is in the host's card log - one "CLAIM <tag> ..." line naming THIS run, written before
    the run and removed after.  A CLAIM of another run is not this run's claim: the cards may be free, but the
    gate may not measure on a box it has not claimed.  The tag must be a whole token of the line (N5/REVIEW-
    RESULT): "CLAIM gate-GS-mangonel-extra: ..." does not stand in for this run's "gate-GS-mangonel"."""
    try:
        text = Path(status_path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        text = ""
    pat = re.compile(r"CLAIM\s+" + re.escape(tag) + r"(?=$|[\s:])")
    for line in text.splitlines():
        if pat.match(line):
            return ""
    return (f"no GPU CLAIM line for this run ({tag}) in {status_path} - the run has not claimed the cards it "
            f"measures on; fix: claim them first (one \"CLAIM {tag}: <note> <date>\" line, the tools/ik2/claim.sh "
            f"pattern) and remove the line after the run")


def gpu_count(cfg: dict) -> int | None:
    """How many cards the config names: its "gpu" list, else --gpus N (the two spellings the setup writes)."""
    g = cfg.get("gpu")
    if isinstance(g, list) and g:
        return len(g)
    args = [str(a) for a in (cfg.get("args") or [])]
    for i, a in enumerate(args):
        if a == "--gpus" and i + 1 < len(args):
            try:
                return int(args[i + 1])
            except ValueError:
                return None
        if a.startswith("--gpus="):
            try:
                return int(a.split("=", 1)[1])
            except ValueError:
                return None
    return None


def vendor_of(cfg: dict, host: str) -> str | None:
    """"nvidia", "amd" or "apple" (or None when nothing says): the known boxes first, then the config's own env
    (CUDA_* is an NVIDIA box's, HSA_/ROCR_/HIP_ an AMD one's - bench/card-138/ports.py's HOSTS facts)."""
    if host in HOST_VENDORS:
        return HOST_VENDORS[host]
    env = cfg.get("env") or {}
    if any(str(k).startswith("CUDA_") for k in env):
        return "nvidia"
    if any(str(k).startswith(p) for k in env for p in ("HSA_", "ROCR_", "HIP_")):
        return "amd"
    return None


def clocks_state(rc, output: str):
    """True / False / None (unknown) from `llm-gpu-clocks status`'s answer.  Locked only when the command
    SUCCEEDED (rc == 0 - a failed command's output cannot vouch for the lock state, and the runner's error path
    returns rc None) and the output says "locked" and not "unlocked"/"not locked"; anything else the tool prints
    is unknown, and unknown refuses - the gate may not call a measurement clock-locked it cannot read.
    (The status wording is to be confirmed on mangonel - REPORT-p0-gate-run.md's open question.)"""
    out = (output or "").lower()
    if rc != 0:
        return None
    if "unlocked" in out or "not locked" in out:
        return False
    if "locked" in out:
        return True
    return None


def clocks_runner():
    """The real clock-status runner: SAGUARO_CLOCK_CMD (tools/ik2/bench.py's convention) or
    `sudo -n llm-gpu-clocks`, with `status`.  It only READS the state - nothing here locks or unlocks."""
    cmd = (os.environ.get("SAGUARO_CLOCK_CMD") or CLOCK_CMD_DEFAULT).split()

    def run() -> tuple:
        try:
            p = subprocess.run(cmd + ["status"], capture_output=True, text=True, timeout=30)
            return p.returncode, (p.stdout or "") + (p.stderr or "")
        except (OSError, subprocess.SubprocessError) as e:
            return None, str(e)
    return run


def clocks_refusal(cfg: dict, host: str, runner=None) -> tuple:
    """PERF-6: multi-card measurements are clock-locked; unpinned ones are void.  The check applies on a
    multi-card NVIDIA host (the known boxes' vendors and counts, else the config's); elsewhere it passes with a
    note (mortar's 9070 XT is measured unlocked, noted per row - PERF-6's own exception).  Returns
    (refusal, note)."""
    vendor = vendor_of(cfg, host)
    if vendor != "nvidia":
        return "", f"the clock-lock check does not apply (host {host!r} is not NVIDIA as far as anything says)"
    n = gpu_count(cfg)
    if n is None:
        n = HOST_CARDS.get(host)
    if n is None:
        return "", "the config names no card count and the host is unknown - the clock-lock check is skipped; " \
                   "name --host or give the config its gpu list"
    if n < 2:
        return "", f"single-card ({n} card) - PERF-6's clock-lock clause is for multi-card measurements"
    rc, output = (runner or clocks_runner())()
    state = clocks_state(rc, output)
    if state is None:
        return (f"the clock-lock state cannot be read on a multi-card NVIDIA host ({n} cards) - "
                f"`{(os.environ.get('SAGUARO_CLOCK_CMD') or CLOCK_CMD_DEFAULT)} status` did not answer a "
                f"readable lock state; fix: run it by hand and lock the clocks "
                f"(`{(os.environ.get('SAGUARO_CLOCK_CMD') or CLOCK_CMD_DEFAULT)} lock`) before measuring",
                "clocks: unknown")
    if not state:
        return (f"the clocks are not locked on a multi-card NVIDIA host ({n} cards) - an unpinned multi-card "
                f"measurement is void (PERF-6); fix: lock them "
                f"(`{(os.environ.get('SAGUARO_CLOCK_CMD') or CLOCK_CMD_DEFAULT)} lock`) and re-check with "
                f"`status` before measuring",
                "clocks: unlocked")
    return "", "clocks: locked"


def gs_checks(cfg: dict, host: str, *, build_dir: Path, status_path: Path | None = None,
              tree: str | None = None, clocks_run=None, gate: str = "GS", claim_tag_override: str | None = None) -> tuple:
    """The GS checks, in PLAN-p0-gate-run item 2's order, before any measurement.  Returns (checks, refusals,
    notes, tree): checks is [(name, ok, detail)] for EVERY check - the detail is the refusal's words when it
    refuses, the note when it passes (--dry-run prints all of them, PLAN item 3); refusals is [(name, why)] for
    the ones that refuse - the gate stops there; notes are the passing checks' words (the result JSON records
    them); tree is the checked-out tree's stamp the checks resolved (None only when the tree stamp refused, so
    the caller records the stamp of the tree the checks actually ran against - REVIEW-RESULT F1).
    status_path None means the host's card log, STATUS_FILE (tests pass a fake).  claim_tag_override lets a
    caller that holds the cards itself (tools/release_gate.py's claim block writes "CLAIM release-gate: ...")
    name the tag its CLAIM line carries."""
    status_path = Path(status_path or STATUS_FILE)
    tag = claim_tag_override or claim_tag(host, gate)
    checks, refusals, notes = [], [], []

    def add(name: str, ok: bool, detail: str):
        checks.append((name, ok, detail))
        if ok:
            notes.append(f"{name}: {detail}")
        else:
            refusals.append((name, detail))

    if tree is None:
        try:
            tree = tree_stamp()
        except (RuntimeError, OSError, subprocess.SubprocessError) as e:
            add("tree stamp", False,
                f"the checked-out tree's stamp cannot be computed: {e} - fix: run the gate from a git checkout "
                f"(build-stamp-1310's stamp replaces this when it merges)")
            # N6 (REVIEW-RESULT): the remaining checks are listed as skipped (not run - the build's stamp cannot
            # be compared without the tree), so --dry-run still prints every check, PLAN item 3's contract.
            for name in ("clean build", "config", "gpu claim", "clock lock"):
                checks.append((name, False, f"skipped: the tree stamp cannot be computed, so {name} does not run"))
            return checks, refusals, notes, None
    add("tree stamp", True, tree[:12])
    why = clean_build_refusal(cfg, build_dir, tree)
    add("clean build", not why, why or
        f"{Path(build_dir) / (engine_of(cfg) + '.clean')} present, stamp matches the tree")
    why = config_refusal(cfg)
    add("config", not why, why or "no force_config, no Turbo")
    why = claim_refusal(status_path, tag)
    add("gpu claim", not why, why or f"the {tag} line is in {status_path}")
    why, note = clocks_refusal(cfg, host, clocks_run)
    add("clock lock", not why, why or note)
    return checks, refusals, notes, tree


def claim_tag(host: str, gate: str = "GS") -> str:
    """The run's CLAIM tag: the gate's own name and host, so a CLAIM line of another run never stands in for
    this run's (the tools/ik2/claim.sh and release_gate.py lines are of THEIR runs).  A caller that holds the
    cards itself passes its own tag instead (--claim-tag)."""
    return f"gate-{gate}-{host}"


# ------------------------------------------------------------------------------------------------ the entry
def load_config(cfg_path: Path) -> dict:
    try:
        cfg = json.loads(Path(cfg_path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        raise SystemExit(f"cannot read the config {cfg_path}: {e}")
    if not isinstance(cfg, dict):
        raise SystemExit(f"the config {cfg_path} is not a JSON object")
    return cfg


def resolve_build_dir(cfg: dict, override: str | None) -> Path:
    """Where the clean marker and the stamp file live: --build-dir when given; else the folder the run's exe is
    in - the TEST build when SAGUARO_TEST_EXE names one (cardrun.test_exe: the folder a card check builds into,
    where the clean build's marker is), else the config exe's own folder (bin/ on an install); else the repo's
    build/."""
    if override:
        return Path(override)
    exe = CR.test_exe(cfg) or str(cfg.get("exe") or "")
    if exe:
        p = Path(exe)
        if p.is_dir():
            return p
        if str(p.parent) not in ("", "."):
            return p.parent
    return ROOT / "build"


def run_gate(gate: str, host: str, cfg_path: Path, *, out: Path | None = None, build_dir: str | None = None,
             arms: str = "", status_path: Path | None = None, tree: str | None = None,
             clocks_run=None, dry_run: bool = False, claim_tag_override: str | None = None) -> tuple:
    """One card gate on one host with one config.  Returns (ok, lines): the lines are what the caller prints -
    every refusal with its fix, then the verdict.  GS runs its checks and nothing else (its measurement IS the
    verification); the other gates are refused with where they land until P1 (and item 3 for GM).  status_path
    None means the host's card log, STATUS_FILE (tests pass a fake).  claim_tag_override lets a caller that
    holds the cards itself (release_gate.py's claim block) name the tag its CLAIM line carries."""
    if gate not in GATES:
        return False, [f"REFUSE: unknown gate {gate!r} - the entry knows {', '.join(GATES)} (ARCH 15.1)"]
    if gate != "GS":
        return False, [f"REFUSE: gate {gate} is not landed yet - {PENDING_WHY[gate]}"]
    cfg = load_config(cfg_path)
    bdir = resolve_build_dir(cfg, build_dir)
    checks, refusals, notes, tree = gs_checks(cfg, host, build_dir=bdir, status_path=status_path, tree=tree,
                                              clocks_run=clocks_run, gate=gate, claim_tag_override=claim_tag_override)
    lines = []
    if arms:
        lines.append(f"NOTE: --arms {arms} - GS takes no arms; recorded for the gates that do (P1)")
    if dry_run:
        # PLAN item 3: a --dry-run that only prints the checks - every one with its verdict, nothing measured,
        # nothing written (no result JSON below).
        lines.append("dry-run: the GS checks, in order - nothing is measured, nothing is written")
        for name, ok, detail in checks:
            mark = "OK    " if ok else ("SKIP  " if detail.startswith("skipped:") else "REFUSE")
            lines.append(f"  {mark} [{name}]: {detail}")
        return not refusals, lines + [f"DRY-RUN: {'all GS checks pass' if not refusals else 'the gate would refuse'}"]
    for name, why in refusals:
        lines.append(f"REFUSE [{name}]: {why}")
    if refusals:
        return False, lines
    # N2 (REVIEW-RESULT): the verdict line prints the clock check's own note - "clocks: locked" only when the
    # check actually verified locked clocks; a skipped check (AMD, single-card, unknown host) says so, so the
    # line can never be read as a locked-clocks confirmation it is not.
    clock_note = next((d for n, ok, d in checks if n == "clock lock" and ok), "clocks: not applicable")
    verdict_line = (f"GS on {host} with {cfg_path.name}: clean build of tree {tree_stamp_short(cfg, bdir)}, "
                    f"config ungated-clean, cards claimed, {clock_note}")
    result = {"gate": gate, "host": host, "verdict": "PASS", "engine": engine_of(cfg),
              "config": {"path": str(cfg_path), "sha256": config_hash(cfg_path)},
              "build_dir": str(bdir),
              "checks": [{"name": n, "ok": ok, "detail": d} for n, ok, d in checks],
              "notes": notes, "arms": arms or None, "dry_run": dry_run}
    if not dry_run and out is not None:
        out = Path(out)
        out.mkdir(parents=True, exist_ok=True)
        result["tree_stamp"] = tree or ""
        result_path = out / f"gate-{gate}-{host}-{result['config']['sha256']}.json"
        result_path.write_text(json.dumps(result, indent=1), encoding="utf-8")
        lines.append(f"result: {result_path}")
    lines.append("PASS: " + verdict_line)
    return True, lines


def tree_stamp_short(cfg: dict, bdir: Path) -> str:
    try:
        return (Path(bdir) / (engine_of(cfg) + ".stamp")).read_text(encoding="utf-8").strip()[:12]
    except OSError:
        return "?"


def main(argv: list) -> int:
    ap = argparse.ArgumentParser(prog="tools/gate/run.py",
                                 description="the one entry for every card gate (ARCH 15.1); P0 lands GS")
    ap.add_argument("--gate", required=True, choices=GATES, help="the card gate to run (GS now; the rest until P1)")
    ap.add_argument("--host", required=True, help="the card box (mangonel, mortar, p40, mac, ...) - the claim "
                    "tag and the clock-lock check's facts")
    ap.add_argument("--config", required=True, help="the run config JSON (only read)")
    ap.add_argument("--arms", default="", help="the arms for the gates that take them (GS: recorded, unused)")
    ap.add_argument("--out", default="scratch/gate", help="where the result JSON lands (default scratch/gate)")
    ap.add_argument("--build-dir", default=None, help="where the clean marker and stamp file live (default: the "
                    "run's exe's folder - the TEST build when SAGUARO_TEST_EXE names one)")
    ap.add_argument("--dry-run", action="store_true", help="print the checks and their verdicts only: no "
                    "measurement, no result JSON")
    ap.add_argument("--claim-tag", default=None, help="the tag the run's CLAIM line in the card log carries "
                    "(default gate-<gate>-<host>; a caller that holds the cards itself - release_gate.py's "
                    "claim block - names its own)")
    a = ap.parse_args(argv[1:])
    ok, lines = run_gate(a.gate, a.host, Path(a.config), out=Path(a.out), build_dir=a.build_dir,
                         arms=a.arms, dry_run=a.dry_run, claim_tag_override=a.claim_tag)
    for ln in lines:
        print(ln, flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))