# REPORT-int-1311c - v1.3.11-rc2 integration (scripted merge verified, two failed checks resolved)

Base: `2b17107757` (saguaro/q1-int-1311b = v1.3.11-rc1). Branch: `saguaro/q1-int-1311c`. The scripted merge of
the five reviewed branches (Ken 12-17) was already on the branch when this run picked it up (the five merge
commits, 10:26 PST, `MERGE-STATUS.md` and `.merge-rc` the script's artifacts - both left untracked); this run
verified the merge, fixed the one conflict-rule violation it found, resolved the two failed checks per the plan's
rule, and wrote this report. No GPU work of any kind: nothing built or run that touches a card, no engine run, no
`nvidia-smi`; the cards serve other work and every GPU check is listed for the manager at the end.

## What changed

1. **The five merges (already committed by the script, verified here).** `6c3bcf6b8f` sm61-q8rows1-off,
   `f7bea5a619` root-ckpt-batch, `07c0a81ef1` bench-gen-batch (#18 --bench fix), `e900d35bfa` port-spec-pipe
   (#17 two-card overlap, opt-in), `492ce01293` stop-save-backlog (#17 stop-save fix). Verified: all five branch
   tips are ancestors of HEAD; no conflict markers in any tracked file; the branch's agent task files
   (REPORT-/REVIEW-/FIX-REPORT) were kept out at the merge (the house way - `git ls-files` matches zero task-file
   patterns), which is why `test_no_task_files_tracked` passes on this tree where it failed on int-1311b.
2. **The one fix this run committed: `b40b91c297` - the spec-pipe CHANGELOG bullet moves into the 1.3.11
   section.** The port-spec-pipe merge left it at the end of the **released** `### Saguaro 1.3.10 (2026-12-16)`
   section (it sat between the cache/clear bullet and the 1.3.9 heading). Cause: the branch carries
   `### Saguaro 1.3.10 (unreleased)` from its pre-rc1 base (`aaf9e5805a`, int-1310d) and appended its bullet
   there; the auto-merge mapped "after the cache/clear bullet" into the restructured tree, where that spot is the
   end of the released 1.3.10 section. Not a conflict - every both-sides file below is byte-identical to a clean
   `git merge-file` auto-merge - but a violation of the plan's conflict rule ("CHANGELOG: both bullets in the
   1.3.11 section"), since the feature is unreleased 1.3.11 work. The move is a pure 15-line block relocation,
   byte-identical to the branch's bullet (`diff` against `saguaro/q1-port-spec-pipe`'s copy: identical). After
   it: the 1.3.11 section carries all twelve bullets (the base's nine plus sm61's, root-ckpt's and this one,
   last), and `git diff 2b17107757..HEAD -- CHANGELOG.md` is pure insertions (zero deleted lines) with both hunks
   inside the 1.3.11 section - the released 1.3.10 content is byte-identical to rc1.
3. **This report** (committed against the plan's "untracked" note - see the disclosure at the end).

No other file was edited. `serve/qfn_engine.py` and `serve/server.py` are untouched by the merge (the generator
and `engines/qfn/serve/` are absent from this tree, so the extract rule is moot); `serve/env_switches.py` is the
merge's only serve/-side file and the script's `env-switch-table` check passed on it.

## Files the merge touches (23, `git diff 2b17107757..HEAD --name-only`)

CHANGELOG.md (the fix above on top), DESIGN-spec-pipe-ncards.md, docs/SETTINGS.md,
engines/qfn/CMakeLists.txt (both new test targets present: `stop_save_backlog_test` :322-326,
`root_batch_test` :1992-1994), engines/qfn/include/strata/core/{mtp,nv_defaults,verify}.hpp,
engines/qfn/include/strata/program/root_boundary.hpp, engines/qfn/src/core/{nv_defaults.cpp,nv_defaults_test.cpp,
stop_save_backlog_test.cpp,verify.cpp}, engines/qfn/src/kernels/arch_kernel_map_test.cpp,
engines/qfn/src/kernels/cuda/native_mmvq.cu, engines/qfn/src/program/{generate.cpp,root_batch_test.cpp},
serve/env_switches.py, tools/card_tests/spec_pipe_exact.py, tools/maya_bench.py, tools/test_bench.py,
tools/test_repeatable_switches.py, tools/test_settings_doc.py, tools/test_spec_pipe_rollback.py.

Both-sides-changed files verified byte-identical to clean `git merge-file` auto-merges (rc=0, the int-1311b
method): CHANGELOG.md (root-ckpt merge and spec-pipe merge), docs/SETTINGS.md, verify.cpp, generate.cpp,
serve/env_switches.py, tools/test_repeatable_switches.py (all spec-pipe merge), engines/qfn/CMakeLists.txt
(stop-save merge). The merged generate.cpp carries both intents: 8 `root_scan`/`root_boundary` references
(root-ckpt) and 22 `SAGUARO_SPEC_PIPE` references (spec-pipe).

## Tests run and results (all CPU-only; no GPU, no engine, no CUDA/HIP binary, no nvidia-smi)

The script's checks (MERGE-STATUS.md, on the post-merge tree): configure PASS, build PASS (206 targets,
CPU-only - this worktree has no nvcc, so the qfn engine sub-build is not part of it), ctest PASS (86 tests, the
11 "failures" all Not-Run tests the CPU-only configure does not build - the script's own rule), check_hip_compat
PASS, check_pre75 PASS, env-switch-table PASS, serve-tests FAIL (2 errors of 2060), tools-tests FAIL (7F/2E of
3008). The two failed checks, resolved per the plan's rule - nothing fixed, everything listed:

**serve-tests (errors=2)** - both the disclosed "15 s subprocess wait" timing family (int-1311a/b: timing/
signal assertions under full-suite load on a box serving other work); the merge's diff touches neither module
nor serve/'s startup path (its only serve/ file is the generated env_switches.py):
- `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` - TimeoutExpired on
  `p.wait(15)`; re-run individually at HEAD: **OK, 1.8 s** (scratch/int1311c/rerun-load-crash.log).
- `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config` - same
  shape; re-run individually: **OK, 2.8 s** (rerun-starting.log). int-1311b's script run had the same two serve
  errors of 2060 (report `bc098bcf74`), each passing on individual re-run.

**tools-tests (7F/2E)** - six of the nine are int-1311b's disclosed state (review `4cc4fce4e6`), listed not
fixed: `test_glm_oracle` and `test_shards` loader errors (ref/ absent from the tree - ModuleNotFoundError
`glm` / `load`), `test_api_doc.test_no_unmapped_route_families` (POST /slots/* unmapped, serve/server.py:10511 -
a file the merge does not touch), and the three `test_rename_upstream.RealTree` checks. The remaining three are
the Ctrl+C/screen timing flake family int-1311b's script run also hit (its p40_sweep re-run was 0.02 s, the same
as here), each passing on individual re-run at HEAD, none in a module the merge touches:
- `test_p40_sweep_disk.SweepDiskTest.test_ctrl_c_trap_removes_every_session_folder` - **OK, 0.02 s** (rerun-p40-sweep.log).
- `test_setup_tui.Screen.test_ctrl_c_twice_stops_the_setup_and_the_running_command` - **OK, 3.0 s** (rerun-tui-ctrlc.log).
- `test_setup_tui.Screen.test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it` - **OK, 4.8 s** (rerun-tui-maya.log).
- `test_repo_tidy.test_no_task_files_tracked` - **passes on this tree** (zero tracked task files; on int-1311b it
  listed four). Note: committing this report re-introduces one tracked task file, so the check will flag
  REPORT-int-1311c.md until the rc final commit untracks it - the house pattern (`2b17107757` did exactly that
  for the rc1 reports; the drop belongs to the release owner).

**Re-run after the CHANGELOG fix** (the two tests that read CHANGELOG.md content, plus the merge's own new CPU
tests built from the merged tree with the branches' documented commands):
- `serve.test_update` - **31 OK, 1.8 s** (rerun-test-update.log; its top-heading regex is unaffected - 1.3.11 is
  still the first `### Saguaro` heading).
- `tools.test_docs_new_engines` - **7 OK** (rerun-docs-new-engines.log).
- `root_batch_test` (merged tree, g++ -std=c++20) - **OK, 20 checks** (root_batch_test.log).
- `stop_save_backlog_test` (merged tree, the header's own c++ command) - **OK, 626 checks** (stop_save_backlog_test.log).
The branches' other CPU tests were not re-run: nv_defaults_test, arch_kernel_map_test and root_boundary_test are
byte-identical to the versions the branch reviews ran green on the branch tips (the sm61 and root-ckpt merges
were clean single-side merges of those files), and the spec-pipe branch's modules (test_spec_pipe_rollback 19,
test_repeatable_switches 5, gen_env_switch_table --check) all ran inside the script's tools-tests /
env-switch-table checks on this tree with no failures.

## GPU tests left to the manager (nothing GPU was run here)

1. **The engine build on a card box** - the merged engine C++ (generate.cpp with root-ckpt + spec-pipe combined,
   verify.cpp, nv_defaults.cpp, native_mmvq.cu) has never been compiled: this worktree has no nvcc and the
   script's build is the CPU-only configure, which skips the qfn sub-build. The spec-pipe port was already in
   this state on its branch (its review: "the build ... owed to the manager"); the merge's clean auto-resolution
   is not a compile. Build saguaro-qfn (the sm_75/T4 line or any CUDA box) and confirm it compiles and links;
   the CPU configure's ctest (86 tests) is green but does not cover the engine targets.
2. **spec-pipe (#17, opt-in `SAGUARO_SPEC_PIPE=1`)** - the start line on each box (ACTIVE on mangonel's
   two-card arm; "not taken" with the right reason on Paul's one card, mangonel's four-card config and mortar's
   one card); the exactness card check `tools/card_tests/spec_pipe_exact.py` on mangonel's two-card arm (the
   byte-identical-answers PASS, the kept-rate evidence - ideally the issue's own 14 long requests); the tok/s
   A/B (mangonel two-card, 1 chat, the four prompt kinds, off/on) and the 4-chat / four-card no-regression arms;
   the watch items (the off arm must show NO stage-by-rows lines; the copy prompt's arm settles the review's
   nit 8); the optional N-card follow-up only after the two-card port is confirmed.
3. **root-ckpt-batch (#26)** - the reporter's three new chats (6.3K system prompt + 3 tools) at `--parallel 8`
   and `--parallel 1`: chats 2/3 should show "N reused" ~= the system prompt's length where they showed 0, and
   the 10K row's reuse kept (~9,980); the speed arm: `SAGUARO_CACHE_ROOT_RUN` off byte-identical to rc1 (on the
   6.3K prompt it saves nothing), on showing the saved re-read in chats 2/3's TTFT.
4. **sm61-q8rows1-off (#16)** - the confirming A/B on a P40 (2x P40, Qwen4 Q8_0, defaults vs rc1: writing
   +1.1 to +3.3 %, reads within ~±1 %, identical text); the two opt-in routes on a P40
   (`SAGUARO_SM61_Q8ROWS1=1` still prints `saguaro q8rows1 sm61:`; an explicit `SAGUARO_SM75_Q8ROWS1=1` still
   takes the rule but prints no line of its own - pre-existing); the optional T4 pin (CPU tests already pin it);
   other quants' writing A/B (UD-Q4_K_XL / UD-Q6_K) if the departure is to be confirmed beyond Q8_0.
5. **bench-gen-batch (#18)** - the reporter's repro: `./saguaro.sh --bench` on the 2x T4 box with the reporter's
   config (SAGUARO_SLOT_ADMIT=1, the UD-Q4_K_XL Qwen4 config) - expect the bench past the warm-up (before: it
   stopped at the first `GEN 32`), saguaro-bench.txt with real decode numbers, the several-at-once section
   measured; the issue's second setup (the QFN CYBER-FROST config); `--bench --compare <ref>` and `--bench-smoke`;
   the CI lane's `tools/ci/t1.py` run; and the engine log watched for the refusal shapes the bench now surfaces
   ("would not hold a benchmark request in a batch slot: ram/solo", "ERR BGEN: no such free slot").
6. **stop-save-backlog (#17)** - none owed: the branch's deliverable is the CPU-only test, which passes on the
   merged tree (626 checks). Optionally, the real #17 shape (a stop after 620 short requests) on a card box.

## Open questions

1. **The merged engine C++ is compile-unverified** (question 1 above) - the integration's real exposure. The
   auto-merge is byte-clean and both intents are present in generate.cpp, but no compiler has seen the combined
   file.
2. **The five timing flakes** (2 serve + 3 tools) are load artifacts on a box serving other work, not merge
   regressions: each passes individually, the suite ran 2060/3008 tests in 1216 s/1303 s, and the same family
   (15 s subprocess waits, Ctrl+C/SIGINT handling) was disclosed on int-1311a/b with the same pass-on-re-run
   outcome. If the manager wants them gone for good, the wait budgets are the place - not this integration.
3. **VERSION stays 1.3.11-rc1.** The rc2 bump (VERSION + the release-owner's final commit, which also untracks
   the integration reports per `2b17107757`'s pattern) is not part of this scripted merge; int-1311b likewise
   left VERSION alone.
4. **Inherited nits, not from this merge** (listed so they are not lost): the root-ckpt review's N1 (`root_at`
   missing from align_grid's cut set - a rare duplicate checkpoint under a non-default grid knob, one-liner
   follow-up); the spec-pipe review's nit 8 (the copy prompt's arm carries it, settled only by the card run);
   the sm61 review's N1 (the "+0.0 to +1.3 %" comment range is off one evidence cell).

## Disclosures

- **The plan says "REPORT-int-1311c.md untracked"; the run instruction says commit it.** Committed, following
  the run instruction and the manager-accepted int-1311b course (`bc098bcf74` committed, review `4cc4fce4e6`
  accepted it as a disclosed deviation): the file is force-added past the shared info/exclude by named path
  (`git add -f REPORT-int-1311c.md`, the house way - `git check-ignore` shows the exclude names it), never
  `git add -A`. The manager can overrule; the rc final commit untracks it per the house pattern.
- `git check-ignore -v` printed the shared exclude's own path (`/data/llm/maya/.git/info/exclude:1675`) - git's
  output, not a read of anything outside the worktree; no path outside the worktree was read, listed or written.
- `MERGE-STATUS.md` and `.merge-rc` (the merge script's artifacts) are left untracked on disk; this report cites
  MERGE-STATUS.md for the script's check results.
- Relative paths only; no `cd`; no `git stash`; no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked;
  scratch files only under `scratch/` (`scratch/int1311c/`, plus the merge-file check's temp files); one commit
  per step, named paths only; no Co-Authored-By / Claude-Session / Assisted-by lines.