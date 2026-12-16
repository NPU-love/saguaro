# REPORT-p0-gate-run - PLAN-p0-gate-run: tools/gate/run.py with the GS checks

Role: coder, unattended. Base: int-1310e review tip (03991d8aa7) on branch saguaro/q1-p0-gate-run.
The run stayed inside the worktree (relative paths only; every fake file under scratch/, gitignored), ran no GPU
code (no CUDA/HIP binaries, no engine, no nvidia-smi - not even the stub), ran no subprocess but the tree-stamp
placeholder's own `git rev-parse` and the test module's `--help`, started no sub-agents, and asked no questions.

## 1. What changed, and the files

- **tools/gate/run.py** (new, ~405 lines): the one entry for every card gate - ARCH 15.1's shape,
  `tools/gate/run.py --gate <G> --host <h> --config <cfg> [--arms a,b]` - built on tools/card_tests/cardrun.py
  (family_of for the engine's name, test_exe for where the run's binary - and so its clean marker - lives; the
  CardServer the later gates run comes with P1). Every gate of the table is an entry now: **GS runs**; G0-G4 and
  GM refuse with where they land (P1 item 14 folds G0-G4 in; the GM steps are tools/release_gate.py's until P0
  item 3), so callers have the one entry from today.
- **tools/gate/test_gate_run.py** (new, 37 tests): the CPU tests with fakes - one per refusal, no card.
- **REPORT-p0-gate-run.md** (this file).

Nothing else in the tree was touched. serve/qfn_engine.py and every engine file are untouched; no CMake change.

## 2. The plan's items 1-4 mapped to commits

| Plan item | Commit | What landed |
|---|---|---|
| 1. tools/gate/run.py built on tools/card_tests/cardrun.py: one entry for every card gate | 994161f012 | the CLI (--gate/--host/--config/--arms, plus --out/--build-dir), the GATES table (GS..GM per ARCH 15.1), the pending-gate refusals with their pointers, the result JSON (stamp, clean marker, host, config hash sha256-16, the per-check table), the PASS/FAIL verdict line in cardrun's shape. Items 1 and 2 share this commit: the entry and its checks are one file's core, and a commit per item would have split one working tool in two. |
| 2. GS refusals before any measurement | 994161f012 | the four refusals, in the plan's order: (a) the build is not from a clean build dir - `build/<engine>.clean` (ARCH 14.1's marker, written by the clean build after `ninja -t clean` / a fresh dir, deleted by any incremental build) missing, its stamp file missing, the two disagreeing, or the stamp != the checked-out tree; the tree stamp is a **git-tree hash placeholder with the TODO naming build-stamp-1310** (that plan is NOT merged in this tree - its branch carries only item 3's cherry-pick, d43dc771ec - so tools/stamp.py's stamp replaces tree_stamp() when it merges); (b) a config with force_config / Turbo on (VER-4, CTX-7; Turbo on is serve/models.py turbo_on's shape, reimplemented to keep the gate stdlib-only, the comment names the source); (c) no GPU CLAIM line for this run in /tmp/gpu-status (the file release_gate.py:203, tools/ik2/claim.sh and tools/ik2/bench.py use; the tag is `gate-<gate>-<host>`, another run's CLAIM never stands in); (d) clocks not locked (`llm-gpu-clocks status`, SAGUARO_CLOCK_CMD's convention) on multi-card NVIDIA (PERF-6; the known boxes' vendors/counts from bench/card-138/ports.py, else the config's CUDA_*/HSA_* env and its gpu list / --gpus; unlocked OR unreadable refuses - the gate may not call a measurement clock-locked it cannot read; mortar/AMD and single-card hosts skip with a note - PERF-6's own exception). |
| 3. Each refusal names the fix; a --dry-run that only prints the checks | 8218b4b524 | gs_checks answers (name, ok, detail) for EVERY check, so --dry-run prints all five with their verdicts and a DRY-RUN line, measures nothing and writes no result JSON; the exit code still mirrors the verdict (0 all pass, 1 would-refuse). Every refusal string in the file carries "fix:" - clean marker missing, stamp file missing, marker/stamp disagree, stamp of another tree, tree stamp uncomputable (the fix names build-stamp-1310), force_config, Turbo, no CLAIM line, clock state unreadable, clocks unlocked - pinned by the test module's `test_every_refusal_names_its_fix`. |
| 4. CPU tests with fakes for each refusal; no card runs; this report maps 1-4 to commits | e7dcaf2b16, e95525ddb6, this commit | tools/gate/test_gate_run.py: 36 tests at e7dcaf2b16, +1 with the --claim-tag seam at e95525ddb6 (release_gate.py's claim block writes "CLAIM release-gate: ..." - a caller that holds the cards itself names its own tag; the default tag still refuses that line). Every input is a fake and nothing leaves the worktree: the build dir is a scratch folder, the card log is a fake status file under scratch/ (never /tmp/gpu-status), the clock-status runner is a lambda, the tree stamp is the placeholder's own git rev-parse or a literal. |

## 3. Tests run and their results

Run one at a time, CPU-only, with the sanctioned venv python:

| Module | Result |
|---|---|
| tools/gate/test_gate_run.py (`/opt/llm/saguaro/.venv/bin/python tools/gate/test_gate_run.py`) | **37 tests OK** in 0.044 s - the final run after the last commit's edit; the earlier runs (36, then 36 after two test-side fixes: tearDownClass as a classmethod, SAGUARO_TEST_EXE's folder created in the test) are in the commit messages. |
| `py_compile tools/gate/run.py` | OK (every run; the test module's import covers it too). |
| Smoke runs under scratch/ (not committed; recorded in the commit messages) | the placeholder stamp (40 hex, tracks HEAD - it moved between runs as the commits landed), every refusal and pass shape of the four checks, the dry-run's pass and would-refuse shapes with no JSON written, the fix audit over all refusal strings, `--help`. |

What the 37 tests pin (by group): the tree stamp placeholder (a 40-hex git tree hash; its TODO names
build-stamp-1310 and tools/stamp.py; an uncomputable stamp refuses and names build-stamp-1310); the four clean
-build refusals and the pass (the mismatch's words carry both trees' prefixes); the engine name from the config
(qfn, deepseek); force_config and Turbo refusals, plain config (force_config false, turbo null) passes; the claim
- missing file, another run's CLAIM, this run's CLAIM, the tag shape, the --claim-tag override; clocks unlocked /
unreadable (rc 1, rc None, unparseable) refuse on multi-card NVIDIA, locked passes, AMD and single-card and
unknown-vendor hosts skip with a note, the CUDA_* env inference applies it, an unknown card count skips with a
note; gpu_count's three spellings; every refusal names its fix; the checks' order and that they keep going past a
refusal; the result JSON's shape on a pass and nothing written on a refusal; --dry-run's two shapes; the pending
-gate refusals (G0-G4, GM) and the unknown gate; --arms recorded with a note; resolve_build_dir's four shapes
(--build-dir, the exe's folder, SAGUARO_TEST_EXE's folder, the repo's build/).

## 4. GPU tests left to the manager (none run here)

1. **mangonel (4x T4), the real GS run**: a clean build dir (fresh or `ninja -t clean`) whose clean build wrote
   `build/<engine>.clean` + `<engine>.stamp` with the tree stamp; a real CLAIM line in /tmp/gpu-status; the real
   `sudo -n llm-gpu-clocks status`; verify the pass, the result JSON under scratch/gate, and the clock wording
   against `clocks_state`'s contract (open question 1).
2. **The refusals on a real host** (at least mangonel): an incremental build (no marker), a stamp of another
   tree, a force_config / Turbo config, a missing CLAIM line, clocks unlocked - each refuses with its fix.
3. **mortar (9070 XT, HIP)**: the AMD skip note; and the release_gate wiring - `tools/release_gate.py` calling
   this entry for its card steps (P0 item 3) with `--claim-tag` naming release_gate's own claim block.
4. **paul/p40 (single card)** and **the Mac**: the skip notes (single-card; non-NVIDIA).
5. **A card number taken through the gate**: one G-gate run (once P1 folds the measurements in) whose result
   JSON the release records - the PERF-8 chain end to end.

## 5. Open questions

1. **`llm-gpu-clocks status`'s wording is unverified** - the tool lives on the card boxes, not here. The parser
   contract: locked only when the output says "locked" and not "unlocked"/"not locked"; anything else is unknown,
   and unknown refuses. Confirm the real status output on mangonel and adjust `clocks_state` if it differs.
2. **build-stamp-1310 is not merged in this tree** (its branch carries only item 3's cherry-pick, d43dc771ec).
   The tree stamp is the git-tree hash placeholder with the TODO naming it. When that plan merges, `tree_stamp()`
   becomes tools/stamp.py's tree stamp - and until then a clean build must write the SAME placeholder into its
   marker and stamp file, or the gate refuses every build (which is the point: PERF-8, numbers only from known
   builds). Whoever lands the build step needs this clause.
3. **The marker/stamp file naming** (`build/<engine>.clean`, `<engine>.stamp`, engine = the config's family per
   cardrun.family_of) is ARCH 14.1's convention read onto this tree; build-stamp-1310's actual layout (and the
   minimax family's saguaro-mm3 binary name) should be confirmed against it when the stamp lands.
4. **`ignore_machine_profile: true`** - ARCH 15.1's GS row lists it, PLAN-p0-gate-run item 2 does not, and the
   key does not exist in this tree yet (P2a introduces it in config/settings.toml). Not implemented; add it with
   the key (one line in config_refusal).
5. **The claim check reads /tmp/gpu-status without flock** - tools/card_tests/harness/win4.sh holds
   GPU_STATUS_LOCK around claim writes; a claim written mid-check could race. The gate reads once, before any
   measurement; the release_gate wiring (P0 item 3) should decide whether the check joins the flock window.
6. **force_config is read before it exists** (P3/CTX-7 lands the key): the check is ahead of the config key on
   purpose, so a forced config is refused from the day it can be written.
7. **Unknown hosts**: the clock check needs the vendor (the known-box table or CUDA_*/HSA_* env) and a card count
   (the config's gpu list / --gpus, else the host table); with neither it skips with a note. New card boxes need
   a HOST_VENDORS/HOST_CARDS row (bench/card-138/ports.py's HOSTS is the source).

## 6. House notes

- Committed per step with named paths (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by
  lines; no git stash; no cd. REPORT-p0-gate-run.md is force-added past the shared info/exclude that names it,
  the house way (PLAN-p0-gate-run.md stays untracked, as the plan's copies do).
- scratch/ (the test module's fakes, the smoke runs) is gitignored and was cleaned; nothing outside the worktree
  was read, listed or written - /tmp/gpu-status was never touched (the tests pass fake status files under
  scratch/), and no GPU, engine or nvidia-smi load ran at any point.