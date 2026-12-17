# REPORT-p2-mac-gate - 1.4 P2 item 10: the Mac in the gate set for QFN from this phase

Plan: PLAN-p2-mac-gate.md (ref/PLAN-migration.md P2 item 10 + the gate sections G0/G1/G3/GM, ref/SPEC-saguaro.md
VER-*). Commit: 2570ee67d2 (host entry + tests) and this report. CPU-only: nothing here ran on a GPU; the Mac's
own gate runs are the manager's (listed below). No paths outside the worktree; scratch under scratch/.

## What changed

tools/gate/run.py gains the **host table** (`HOSTS`, data only - the bench/card-138/ports.py pattern) with the
`mac` entry, and `run_gate` enforces it: a gate the entry lists as N/A on a host is refused on that host with the
entry's reason and the fix, before any measurement (like the unknown-gate refusal). `host_entry()` is the
accessor. The module docstring and the `--host` help name the table.

The `mac` entry records, per the plan's four asks:

1. **What it runs on Metal** - the QFN Metal engine (`engines/qfn/metal`, the same `saguaro-qfn` the setup
   builds, exe `build-metal/qfn/saguaro-qfn`), Qwen4-35B-A3B **UD-IQ3_XXS** (every expert resident on 32 GB;
   pictures via vision-qfn + mmproj; MTP drafting), the Mac's production config shape: **2 x 512K, parallel 2**
   (`max_context` 524288, `parallel` 2, guarantee "2 x 512K" - G = 2 conversations x 512K guaranteed context,
   CTX-3's shape). The entry notes that DECISIONS-ken-p3 Q15 has the manager check the Mac's live config first
   (2 x 1M was asked 12-16), so the live config decides what a run names.
2. **How the manager hands it to the Mac session** - the manager hands the gate command and config to the Mac
   session; the Mac runs `tools/gate/run.py` **locally** on its own box (the box's own `/tmp/gpu-status` carries
   the run's CLAIM line, as on every host) and **posts the result file** back: the result JSON the run writes
   under `--out` (default `scratch/gate`), `gate-<GATE>-mac-<config-sha256-16>.json`. **No ssh** - the manager
   never reaches into the Mac (docs/RELEASE-CHECKS.md: "The Mac runs its own gate locally: unchanged").
3. **Which gate rows apply on Metal, and which are N/A with the reason** - every row of `GATES` is listed:
   - **GS applies** - every card gate, from P0 (ARCH 15.1); the clock-lock check skips with its note on the Mac
     (one Apple device, not a multi-card NVIDIA host; PERF-6's own clause).
   - **G0 N/A** - the eq-compare method names the CUDA build's sections (`.text/.rodata/.nv_fatbin`) and
     cuobjdump's kernel list (tools/gate/g0.py); a Metal build is Mach-O with MSL compiled at run time - it has
     neither. Pure moves are gated with G0 on the CUDA host.
   - **G1 applies** - the Mac is gated with QFN from P2 (PLAN's hosts row, ARCH 17.1): E0's rule (same binary +
     config + placement + batch shape -> identical tokens) is the engine's own and does not depend on the
     backend; the fixed prompt set (short, 32K, 120K, picture) runs on the Mac's production config (picture via
     vision-qfn, batch shape at parallel 2); from P2 the ledger's per-card table equal too (the Metal backend
     lands under metal_compat, P2 item 1). Judgment call, see open questions 1.
   - **G2 N/A** - the row applies to E1 engines, HIP QFN and any math change; QFN on Metal is none of those -
     the Metal engine is judged by its own parity suite (engines/qfn/metal/tests: expert_parity, prompt_parity,
     sample_parity, token_chain); a math change anywhere re-instates the row (its own clause).
   - **G3 applies** - anything that can move speed (PERF-1); the Mac's PERF-3 row is the M2 Max row.
   - **G4 applies** - the behaviour steps on the Mac's paths: save->restart->restore (the Mac's disk-save path
     for snapshots over a 16th of the RAM), exit within budget, 1M smoke (Qwen4's native 1M, elastic YaRN),
     pictures, drafting (MTP), give-way to apps (the macOS memory-pressure path, SAGUARO_METAL_PRESSURE), ranks
     (from P5), Turbo per chat (from P6); mortar-pressure is the 9070 XT's step, not the Mac's.
   - **GM applies** - every phase (VER-4): 200K + the configured max_context + restores + two long at once (the
     production shape's parallel 2) + the impossible config rejected; the 1M conversation restores from the
     per-release saved file (`<beta>/longctx-session-qfn`, tools/qwen4/prepare_long_session.py); reconcile from
     `task_vm_info.phys_footprint` - unified memory, never RSS + Metal (MEM-3).
   - CI is noted beside the rows (not a gate row): the Metal build is in CI on every commit
     (.github/workflows/macos.yml: the qfn-metal job builds and links engines/qfn/metal).
4. **The pass bars** - GS: every check passes. G1: every (arm, prompt) cell identical across its runs, the
   prompt set covered, from P2 the ledger's per-card table equal. G3: no arm slower than the baseline beyond
   same-build noise - PERF-1's ~3-5 %, read as 5 % (g3.py's tolerance) - against the previous release on the
   same box, clean stamped builds only (PERF-8); reference row docs/SPEEDS.md's M2 Max UD-IQ3_XXS figures
   (62.0 tok/s lone, 64.5 total two at once, 619/635 tok/s 2K/8K read - v1.3.2, re-measure clean). G4: every
   step's exit code 0. GM: no refusal, no truncation, the impossible config rejected; reconcile within 64 MiB
   per card and 256 MiB host - the gate FAILS above on the Mac (P2's exit: Linux and the Mac fail, only Windows
   warns).

## Files

- tools/gate/run.py - the HOSTS table with the mac entry, `host_entry()`, the N/A-row refusal in `run_gate`,
  the docstring and `--host` help (+121/-2).
- tools/gate/test_gate_run.py - the host-table tests, +10 (+90/-2).

## Tests run and their results (CPU-only, one at a time; the plan names the host-table tests)

- `tools/gate/test_gate_run.py` - **56 tests OK** (1.470 s), stdlib only, no card, no model, no server: the 46
  existing plus 10 new - the entry's shape (engine/quant/config shape), the no-ssh local-run-and-post handoff,
  every GATES row listed applies-or-N/A with a reason, the N/A rows being exactly G0 and G2 with their reasons
  (".nv_fatbin"/"cuobjdump", "E1"/parity suite), a bar for every applying row, the vendor/card-table
  consistency, `host_entry` of an unlisted host is None, `run_gate` refusing G0/G2 on mac (reason + fix, rc 1),
  the applying rows reaching the GS checks (GS on mac passes with the clock check's Apple note), the CI row.
- CLI sanity (no GPU, scratch config under scratch/p2-mac-gate/): `--gate G0 --host mac` and `--gate G2 --host
  mac` refuse with the entry's reason and fix (rc 1); `--gate G1 --host mac --dry-run` reaches the GS checks
  (clock check skips with the Apple note); `--gate GS --host mangonel` unchanged.
- `tools/spec/trace.py --check` - rc 2, **pre-existing**: `ref/DECISIONS.md` is not in this worktree (ref/ is
  untracked reference material; the DECISIONS file lives outside the tree). Unrelated to this change - no
  `@rule` tag and no spec.lock line changed (the item is a plan item, not a DECIDED rule, so no spec.lock line
  is owed; VER-1's pending list is untouched).

## Rules checked

Rules checked: VER-4, MEM-3, CTX-3, PERF-1, PERF-3, PERF-6, PERF-8, BLD-2, BLD-3, PLAT-1, VER-1, VER-3, VER-6.

- **VER-4 / GM** - the Mac's GM steps (200K + max_context + restores + two long + impossible config, 1M from
  the per-release saved file) are the entry's applying row and bar.
- **MEM-3** - the reconcile source on the Mac (`task_vm_info.phys_footprint`, unified, never RSS + Metal) and
  the bounds (64 MiB/card, 256 MiB host; the gate fails above per P2's exit) are in the GM bar.
- **CTX-3** - the guarantee shape (G x guaranteed context: 2 x 512K) is the entry's config shape.
- **PERF-1 / PERF-3 / PERF-6 / PERF-8** - the G3 bar (same-build noise ~3-5 %, previous release, clean stamped
  builds), the M2 Max reference row, the clock-lock check's skip on a non-NVIDIA host, the stamp/clean-build
  premise of every number.
- **BLD-2 / BLD-3** - GS's stamp and clean-build checks run on the Mac like everywhere (the entry's GS row).
- **PLAT-1** - Metal is first class; the Mac is in the gate set from P2 (PLAN's hosts row, ARCH 17.1).
- **VER-1 / VER-3** - no spec.lock or @rule change owed (see above); the pending list only shrinks - untouched.
- **VER-6** - this report names the rules checked and the plan item done below.

## Plan conformance

| Item | State | Where |
|---|---|---|
| PLAN-p2-mac-gate: the mac host entry (what it runs on Metal, the handoff, the gate rows with reasons, the pass bars) | done (2570ee67d2) | tools/gate/run.py HOSTS |
| PLAN-p2-mac-gate: tests for the host table | done (2570ee67d2) | tools/gate/test_gate_run.py, 56 OK |
| PLAN-p2-mac-gate: REPORT-p2-mac-gate.md with "Rules checked" | done (this commit) | this file |

## GPU tests left to the manager (this run was CPU-only; nothing ran on a GPU)

The Mac's own gate runs, which the Mac session does locally per the entry and posts back (no ssh):

1. **GS on mac** against the production install: the Metal build's clean marker + stamp of the gated tree
   (`build-metal/qfn/qfn.clean` / `.stamp`), the ungated production config, the Mac's own CLAIM line.
2. **G1 on mac**: the fixed prompt set (short, 32K, 120K, picture - picture via vision-qfn) on the production
   config at the parallel-2 batch shape, repeated; the ledger's per-card table equal from P2.
3. **G3 on mac**: the M2 Max row against the previous release on the same box, clean stamped builds, quiet
   machine (docs/BENCHMARKING.md); the bars above.
4. **G4 on mac**: the behaviour steps on the Mac's paths (save/restore via the disk-save path, exit budget, 1M
   smoke, pictures, MTP drafting, the macOS memory-pressure give-way).
5. **GM on mac**: 200K + 512K + restores + two long at once + the impossible config; the 1M from the
   per-release saved file (prepared once per release, tools/qwen4/prepare_long_session.py); reconcile from
   `task_vm_info.phys_footprint` within the bounds.
6. **CI's Metal jobs** (.github/workflows/macos.yml) run on every commit already - nothing owed here, listed so
   the manager sees the Metal build's place in the set.

## Open questions

1. **G1's applies decision is a judgment call.** SPEC's G1 row names E0 = "QFN/Qwen4 on CUDA"; the entry applies
   G1 on the Mac from "the Mac (QFN Metal, gated with QFN from P2, ARCH 17.1)" + P2's exit (G0/G1 + G3) + P3's
   exit (G1 unqualified) and the P4 exit ("the Mac gated"). If the manager reads the CUDA clause as excluding
   the Mac, the entry's G1 row flips to N/A with a reason - one data edit, no code change.
2. **The config shape.** The plan names 2 x 512K at parallel 2; DECISIONS-ken-p3 Q15 has the manager check the
   Mac's live config first (2 x 1M was asked 12-16). The entry encodes the plan's shape and notes the check; if
   the live config differs, the entry's config block follows the live config.
3. **G1's prompt set vs the batch's probes** (the p1-gate-fold review's HIGH-1, d252157ace): g1.PROMPTS
   (short/32k/120k/picture) vs tools/card_tests/p40_repeatability.py's p0..p4 probes - the coverage check
   refuses a real batch on every host until the sets are reconciled. The Mac's first real G1 run needs that
   manager decision first.
4. **The Mac's 1M saved file** (`<beta>/longctx-session-qfn`) must be prepared once per release before the
   first Mac GM run (tools/qwen4/prepare_long_session.py) - a Mac-session task on the first run.
5. **No clock-lock tool for Metal.** PERF-6's clock lock is a multi-card NVIDIA check and skips on the Mac with
   its note; the Mac's G3 numbers rest on the quiet-machine standard (docs/BENCHMARKING.md). If the manager
   wants a Mac thermal/quiet protocol of its own, that is a follow-up outside this item.
6. **trace.py --check fails on this worktree** (ref/DECISIONS.md absent, ref/ untracked) - pre-existing, not
   caused by this change; noted so the manager is not surprised when CI's trace hook runs on a tree like this.