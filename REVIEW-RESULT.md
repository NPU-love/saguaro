# REVIEW-RESULT - int-138d (the 1.3.9 merge, step 4: multicard fix + card batch 12-13 + beta.2, code-only, host q4)

**Verdict: MERGE-WITH-NITS.**

No correctness bug and nothing blocking. The integration is sound: the multicard branch merged --no-ff with its code
byte-identical to the reviewed branch tip, its INFO-5 nit fixed in the nit commit, the q8il-not-exact skip justified by
in-worktree evidence with the plan's own fallback (TODO-1 carried), the batch's verdicts recorded without moving a
single default, and VERSION/CHANGELOG at 1.3.9-beta.2 agreeing. The one NIT below is pre-existing (a missing trailing
newline the branch's new function joins); the INFOs are records, none owes a code change.

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` read-only against PLAN-int-138d.md and
REPORT-int-138d.md. No code edited, nothing committed but this file; no GPU of any kind touched; no sub-agents; no
questions asked; relative paths only; no `cd`, no `cd ..`, no `git stash`, no `git add -A`; the test runs were the
CPU-only ones the plan's "off-card tests as before" names, one at a time.

## 0. Scope - what the brief's range carries, and what this review is about

The brief's range spans two integrations, and the review is scoped to the second:

- `cde67168..f929de19cf` (211 commits) is the **disclosed base**: the commit-free fast-forward the report's section 0
  records (the branch stood at cde67168cb, "slot-picture-saves review, pre-base", and was `--ff-only`'d onto the plan's
  named base f929de19cf = saguaro/q1-int-138c, v1.3.9-beta.1). I re-verified `git merge-base --is-ancestor cde67168
  f929de19cf` is TRUE, so the FF is real and lost nothing, and the base's own content was reviewed in prior runs (the
  tree's REVIEW-RESULT.md is int-138c's record at f0411da932, untouched by this run - REVIEW-RESULT.md is not in the
  `f929de19cf..HEAD` diff). The FF is reversible by moving the branch pointer, as the report says.
- `f929de19cf..HEAD` (5 first-parent commits, 8 files +412/-12 - the report's 7 code/docs files +79/-12 plus its own
  REPORT commit +333) is **int-138d's** work, the subject of PLAN-int-138d.md and REPORT-int-138d.md. Reviewed line by
  line below: `63c8524fa4` (merge 1, --no-ff, parents f929de19cf + 4f409e36fb verified), `96eda24fa0` (merge 1 nits -
  SWITCH-TABLE.md), `9d30ba2a1e` (step 3 - nv_defaults.cpp comment), `e4dbc19366` (step 4 - CHANGELOG + VERSION),
  `3b106a0706` (the REPORT). One commit per numbered step, each naming exactly its files, no attribution trailers;
  step 2 produced no commit (the skip), as the plan's fallback allows.

## 1. The merge, verified

- **Fidelity.** `git diff 4f409e36fb HEAD -- engines/qfn/src/program/generate.cpp
  engines/qfn/include/strata/core/mtp_pass.hpp engines/qfn/tests/core/mtp_pass_rows_test.cpp` is EMPTY - the merged
  code is byte-identical to the reviewed branch tip, as the report claims. The only engines/qfn difference between the
  branch and HEAD is nv_defaults.cpp's comment (step 3, a separate commit). The merge commit's tree carries no
  REPORT/PLAN/REVIEW of the branch's (`git ls-tree 63c8524fa4` shows only the integration's own records), and the
  branch's records are kept under scratch/ (rr-mtp-passes-multicard.md, report-mtp-passes-multicard.md - both present).
- **The fix is correct** (re-derived here, not just trusted from the branch review): `MtpDrafter::load` takes the
  drafter's device from the current one (`cudaGetDevice(&device_)`, mtp.cpp:361) and its shared-weights check compares
  `shared->device_` with it (mtp.cpp:368-373, "mtp: incompatible shared weights"); the pass runner's setup ran on the
  engine thread's device (the primary's) while under `--split-layers` the shared weights live on the last stage's
  card. The new `const strata::core::OnDevice on_pass(mtp.device())` at generate.cpp:12476 wraps exactly the
  `setup`+`prepare` calls (:12477-12481) and restores on block scope exit - the same pattern as the slot drafters'
  `on_slot_mtp` guard at :12417 and the solo drafter's `on_mtp` at :7256. The guard is a no-op on the current or a
  negative device (on_device.hpp:12-17), so single-card and Metal paths are unchanged. The fallback: a failed
  setup/prepare now logs ONE stderr line (:12483-12485) and leaves `mtp_pass_ok` false (:7235) instead of `return 1`;
  the gather gate at :18885 (`strata::core::mtp_pass_gather(mtp_passes_on, mtp_pass_ok, mtp_pass_runner.live())`, the
  pure rule at mtp_pass.hpp:89-91) is then false, `pround` stays empty, and the round block at :18907 is unreachable -
  every window goes slot by slot via the per-slot path that was the default. I checked the never-fully-set-up runner
  is safe at the seven `mtp_pass_idle` sites (:7241-7242's lambda and its callers :18220/:18270/:18318/:19524/:19581/
  :19608/:22150): `idle()` (mtp_pass.cpp:228-235) wraps `OnDevice(drafter_.device())` with `device_` defaulting to -1
  (mtp.hpp:381) and `stream()` returning the default-null `cs_` (mtp.hpp:114), so it returns true without GPU work.
  `round_drafts`/`round_begin`/`round_poll`/`refused`/`drafts` are reached only inside the gated block.
- **Feature-OFF byte-identical.** With the switch off (the default, the read at generate.cpp:7230-7233): the setup
  block is skipped, `mtp_pass_ok` stays false, and the gate `mtp_pass_gather(false, false, live())` is false - the
  old gate `mtp_passes_on && !live()` was false too. With the switch on and a successful setup: the gate reduces to
  `!live()`, the old expression exactly. The only behaviour change is the switch-on setup-failure path (was: `return
  1`, now: one line + per-slot) - the disclosed, branch-reviewed INFO-1, the manager's to ratify; the switch stays
  default-off and no default moved anywhere in this run.
- **Locks/threads/stdout.** `mtp_pass_ok` is a plain bool written once at startup before any thread and read in the
  gather lambda - the same shape as the adjacent `mtp_pass_why_logged`/`mtp_pass_refused_logged` flags (:7236-7237);
  no lock, no nested acquire, no race. The two new/changed stderr lines each fire at most once at startup
  (the fallback line on failure, the success line on success - mutually exclusive branches); no stdout interleaving
  change.

## 2. The skip and the batch verdicts

- **q8il-not-exact skipped, correctly.** The plan conditions the merge on its review having passed and names the
  events log outside the worktree (unreadable under the boundary). The in-worktree evidence supports "not passed":
  `git log --all --grep=q8il-not-exact` carries only the branch's five commits (f702600336..0972a27b1f) plus this
  run's mentions - no REVIEW-RESULT commit exists for the branch anywhere; its tip 0972a27b1f is its own REPORT; the
  branch is intact at 0972a27b1f for the follow-up merge. The plan's fallback applied and TODO-1 is carried in the
  report. I confirmed docs/SETTINGS.md:2506's row still carries the unqualified "bitwise the per-row kernel's outputs"
  claim - consistent with the report's statement that the qualifier rides the branch's merge, and with the CHANGELOG
  beta.2 section pointing at it.
- **p40-dense-f32 KEEP.** The nv_defaults.cpp change is comment-only (+3/-2): the row `{"SAGUARO_DENSE_F32", "1"}`
  is untouched, the sm_61 default stays on, and the comment records the batch's go (+6.8 %/+7.3 % reads, byte-equal).
  nv_defaults_test re-run green here (section 5).
- **mtp-q4-minp: nothing to drop.** The plan drops the port's keys only IF it changed a default; the report's four-way
  check stands (no default moved; the keys stay opt-in). The CHANGELOG's bullet records the batch's -0.8 %/not-exact
  figure without moving anything.
- **CHANGELOG/VERSION.** The "### Saguaro 1.3.9 (beta.2, unreleased)" section (CHANGELOG.md:22-55) matches the plan's
  step 4: the multicard fix and the batch's per-host numbers, all sourced (the report's section 3 discloses that the
  mangonel results.json were unread and the figures come from the plan and the branch report - honest, and the
  standing mangonel gap is Open question 2 / manager item 4). VERSION is 1.3.9-beta.2 and
  serve.test_update's VERSION/CHANGELOG agreement test passes (re-run here, 31 OK).

## 3. Tests that really exercise the change

- mtp_pass_rows_test.cpp's five new checks (tests/core/mtp_pass_rows_test.cpp:106-110) pin the gather gate's
  meaningful combinations, including the two the fix turns on (setup-ok gathers; setup-failed does not). The test
  includes the real header (line 6) and is registered (engines/qfn/CMakeLists.txt:591-593, ctest #33). It pins the
  pure rule, not the :18885 wiring - the branch review's INFO-3, the house pattern; the wiring is one gate call and
  the OnDevice fix is GPU-side, its check the manager's.
- The report's C++ battery is consistent with what I can verify off-card: the build in scratch/build-int138d-qfn is
  current with HEAD (`ninja` reports no work), and the two ctest failures it discloses reproduce on this host:
  pool_cores_test FAILS (rc 1, the topology assertion) and pool_tasks_test HANGS past 120 s - both outside the diff's
  reach (`git diff f929de19cf..HEAD -- engines/qfn/src/kernels/cpu/
  engines/qfn/include/strata/kernels/cpu/` is EMPTY), matching the report's base-reproduction claim.
- The Python battery's counts are the report's; I re-ran the ones this diff touches (section 5) and all reproduce.

## 4. The brief's checklist

- **Correctness bugs:** none found (section 1's re-derivation).
- **Feature-OFF unchanged:** verified (section 1).
- **Locks/threads/stdout:** no nested acquire, no new threads, startup-once stderr lines (section 1).
- **Generated file:** `git diff cde67168..HEAD -- serve/qfn_engine.py tools/saguaro/extract_qfn_engine.py` is EMPTY
  - the rule is moot, as the report says. serve/env_switches.py (the generated pair of this run's concern) is
  unchanged in `f929de19cf..HEAD` and `tools/gen_env_switch_table.py --check` passes rc 0 (re-run); the SWITCH-TABLE.md
  edit is hand-authored documentation, not generated output (the generator writes env_switches.py only,
  tools/gen_env_switch_table.py:22), and the row's citations check out: the switch is registered at
  serve/env_switches.py:1472 and classified inert at tools/test_repeatable_switches.py:72-73 (both re-read).
- **Tests exercise the change:** section 3.
- **No paths outside the repo, no secrets:** the code/docs diff carries none; the only `/data/...` mentions are in
  REPORT-int-138d.md describing the manager's card-box paths (the house pattern - prior reports do the same), and no
  secret-shaped string appears in the diff.
- **Commits:** one per numbered step, named files, no REPORT/PLAN/REVIEW in the merge commit, PLAN-int-138d.md
  untracked, no attribution trailers.

## 5. Tests I ran (CPU-only, one at a time)

| check | result |
| --- | --- |
| ctest #33 mtp_pass_rows_test (scratch/build-int138d-qfn, `ninja` first: "no work to do" - the build is HEAD) | **Passed** |
| ctest nv_defaults_test | Passed |
| /opt/llm/saguaro/.venv/bin/python -m unittest serve.test_update | Ran 31, OK (VERSION/CHANGELOG agree at beta.2) |
| /opt/llm/saguaro/.venv/bin/python -m tools.test_repeatable_switches | Ran 5, OK |
| /opt/llm/saguaro/.venv/bin/python tools/gen_env_switch_table.py --check | rc 0 |
| /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_docs_new_engines | Ran 7, OK |
| ctest pool_cores_test | FAILED - the report's disclosed pre-existing host-topology failure, reproduced |
| ctest pool_tasks_test | hangs past a 120 s cap - the report's disclosed pre-existing timeout, reproduced |

The report's remaining battery (full ctest 122, test_server 248, test_tools 38, test_slot_files 14,
test_turn3_reasoning_prefix 1, test_release_gate 135, test_ckpt_reuse_bench 17, check_hip_compat, check_non_linux,
test_settings_doc, the two g++ -fsyntax-only checks) I did not re-run in full - the counts and shapes match the prior
records and the diff's footprint, and nothing in it reaches those modules' code paths.

**GPU tests left to the manager (none run here, per this run's rule and the report's section 6):** the mangonel 4x T4
`--split-layers` load with `SAGUARO_MTP_DRAFT_PASSES=1` (READY either way); the SWITCH-TABLE parity A/B (decode 2/4/8
chats greedy `=0` vs `=1`, accepted tokens identical arm for arm) and the throughput spot; one switch-OFF load on the
split; the mortar (RX 9070 XT) HIP rebuild + one on-switch load and an AMD box's real HIP compile of generate.cpp/
mtp_pass.cpp; the card boxes' full CUDA builds + on-card test suites (this host has no nvcc/hipcc on PATH); the
optional VRAM-starved start to see the fallback line itself; the q8il-not-exact branch's P40 two-load A/B after its
review passes (TODO-1); the on-card halves of mmvq_il_parity/gemm_f32_parity when those gates next run.

## 6. Findings

**NIT-1 (pre-existing, optional).** engines/qfn/include/strata/core/mtp_pass.hpp ends without a trailing newline
(verified at the base f929de19cf too - pre-existing, not introduced), and the merge's new `mtp_pass_gather`
(mtp_pass.hpp:82-91) lands in that file. The house has fixed missing trailing newlines before (int-138b merge 5's
nit, b21dba0e49; q8il-onecopy's nit 2, bd08fda717). One-byte follow-up commit whenever convenient; no action owed
by this run.

**INFO-1 (the branch review's INFO-1, stands).** The setup-failure fallback goes beyond the plan's conditional clause
(the plan asked for the load to succeed on the split; the fallback also covers a split where it cannot). The branch
review confirmed it reasonable on the plan's unconditional principle ("a default-off speed switch never stops a
server starting"); one revert of 28c6f49f48's else-branch restores the hard-fail. The manager's call, as the report
says.

**INFO-2 (citation, cosmetic).** The report's NIT-1 quote and section 4 cite "CMakeLists.txt:33" for the build's
string form of `STRATA_VERSION`; the actual line is engines/qfn/CMakeLists.txt:33
(`add_compile_definitions(STRATA_VERSION="${PROJECT_VERSION}")`). The substance is right (the bare `-DSTRATA_VERSION`
shorthand defines the macro as 1 and breaks generate.cpp's string concatenation); only the path is imprecise, and it
is inside a quote of the branch review's own words.

**INFO-3 (for the record).** The two pre-existing ctest failures (pool_cores_test, pool_tasks_test) reproduce on this
host exactly as the report discloses, and the diff cannot reach them (empty diff under kernels/cpu/). The report's
base-reproduction (scratch/base-pool_cores.log, scratch/base-pool_tasks.log) stands as the proof they are not this
run's.

**INFO-4 (for the record).** The base fast-forward (cde67168 -> f929de19cf) is commit-free and ancestor-verified
(section 0); the INFO-4 pattern the mtp-passes-multicard review accepted for its own move onto the same base.

## 7. What the manager owes (unchanged from the report's section 6, confirmed)

The GPU/card list in section 5 above, plus the report's standing items: TODO-1 (the q8il-not-exact review then merge),
the CHANGELOG's mangonel rows if wanted (Open question 2), zerocopy-combine's default (Open question 4), INFO-1's
ratification, and the prior reports' standing cards (toolcall-repair field check, topk-reg-minblocks mortar A/B,
lane-mgpu-race 2-GPU regime).