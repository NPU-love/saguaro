# REPORT-gate-parallel-scratch - the stubs check's work folder is now per run

Plan: PLAN-gate-parallel-scratch.md. Base: rel-140b5 lineage (branch `saguaro/q1-gate-parallel-scratch`).
The bug: two release gates started at once from one tree (mangonel + paul, 12-18 beta.5) both ran
tools/check_non_linux.py in the same checkout; the check wrote its objects and its stub-header copy to the fixed
path `scratch/check-non-linux/` in the tree, so the runs overwrote each other's `.o` - mangonel's gate failed
"nm failed on .../conversation_memory-non-linux.o" and refused to deploy; a re-run alone passed.

## What changed

1. **tools/check_non_linux.py** (commit e5e59dba69) - every run now takes its own work folder: a fresh
   `tempfile.mkdtemp(prefix="check-non-linux-", dir=<repo>/scratch)` created in `main()`, holding the run's
   objects (`<stem>-linux.o`, `<stem>-non-linux.o`) and its metal_compat stub copy (`stub_include_dir` now copies
   into the run's folder instead of the shared `scratch/check-non-linux/stubs`), removed in a `finally` when the
   run ends. Parallel runs never share a file; the tree's `scratch/` gains nothing persistent. Module docstring
   updated to say so.
2. **tools/test_check_non_linux.py** (commit dc885c7c4b) - new test, `TwoRunsAtOnce`: two `main()` runs against a
   mini-repo fixture, started as two threads that overlap for real (a `threading.Barrier(2)` inside the recorder
   that replaces `check_one`, so both runs are inside their work folder simultaneously). Asserts: the two runs'
   work folders differ, each folder exists while its run checks, each run's stub copy is inside its own folder,
   neither folder is left behind, and no `check-non-linux-*` folder remains in the fixture tree's `scratch/`.
   No compiler, no GPU, no engine - nothing is built or run; the fixture repo lives under the checkout's `scratch/`.

The plan's "or gate_work's folder" alternative: no `gate_work` folder exists anywhere in this tree (grep: zero
hits), so the fix uses the tree's own `scratch/` as the mkdtemp parent.

## The gate's other in-tree writers, checked (plan item 3)

- `scratch/release-gate.jsonl` (tools/release_gate.py:165, written by `record()` at tools/release_gate.py:1834):
  the gate's own run record, opened append-only, one `json.dumps` line per record. Concurrent appends of a single
  short line are safe (O_APPEND), and a shared log across runs is the file's purpose - not a collision like the
  objects were. **Left as-is.**
- `scratch/gate-soak`, `scratch/gate-fake`, `scratch/gate-update-config.json` (tools/release_gate.py:995-996,
  1334-1336, 1618, 1748): all under `$BETA` on the remote host's install, not in this tree - two gates from one
  tree do not share them. (Two gates deploying to the *same host* at once would share those host-side folders,
  but that is outside this plan's "in-tree writers" scope and the gate's per-host card claim already serialises
  the dangerous part - see Open questions.)
- The gate runs no other tool in-tree locally: the only local `subprocess` call is the check_non_linux pre-check
  itself (tools/release_gate.py:2224). **check_non_linux was the only in-tree writer that needed the fix.**

## Tests run and results

- `python -m unittest tools.test_check_non_linux -v` (on /opt/llm/saguaro/.venv/bin/python): **1 test, OK**
  (0.013s).
- End-to-end sanity, CPU-only: `python tools/check_non_linux.py` on this tree - **exit 0**, "13 of 32 source(s)
  checked, 19 skipped". The 19 skips are pre-existing and unrelated to this change: the Linux world of several
  sources does not compile under the check's stub headers because generated headers are absent from a bare
  checkout (`saguaro/mem/backend.hpp`, `saguaro/config/arch_rows_generated.hpp`), plus core/mtp.cpp's missing
  llama.cpp checkout - the check names each skip by design. No `check-non-linux-*` folder left under `scratch/`
  afterwards (the old fixed `scratch/check-non-linux/` is no longer created at all).

## GPU tests left to the manager

None were run here (none needed: the change is a Python file-folder change, CPU only). For the record, the
verification this fix cannot do locally and the manager may want on a real pair of gates:

- start two `tools/release_gate.py` runs at once from one checkout (e.g. `--host mangonel` and `--host paul`,
  `--dry-run` is enough to exercise the local pre-check path) and confirm both pass the stubs pre-check with no
  nm failure;
- the full gates themselves (mangonel 4x T4, paul P40, mortar RX 9070 XT, the Mac, the Windows VM) - GPU work,
  left untouched per the run's constraints.

## Open questions

- The gate's record `scratch/release-gate.jsonl` stays shared across parallel runs by design (append-only log).
  If rows from two concurrent gates ever become hard to tell apart, the run's host/ref is already in every row,
  so no change is planned - noting it because it is the one remaining in-tree path two parallel gates write.
- Two gates deploying to the *same* host simultaneously would still share that host's `$BETA/scratch/gate-soak`
  and `scratch/gate-fake` folders. Out of this plan's scope (in-tree writers only); the gate's card claim
  (tools/release_gate.py's "steps that load the model" section) is the existing guard. Worth a separate plan if
  same-host parallel deploys are ever intended.