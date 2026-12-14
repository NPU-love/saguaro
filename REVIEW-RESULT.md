VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - int-1310a (the first 1.3.10 integration -> v1.3.10-beta.1)

Reviewed `git diff 29b4387f77c9bfd8a05d72b5db7cd836dc330e3d..HEAD` (13 commits: 8 merges + 1 fix + 1 version +
the report) read-only against PLAN-int-1310a.md and REPORT-int-1310a.md. The merge mechanics are sound: every
branch's tree content landed identical to its reviewed branch tip (verified by per-file diffs against each branch
ref: bench/card-138 and tools/qwen4/engram_check.py identical to their tips; the gfx12, grid-pad, sysprompt and
lookup-skip files likewise, the only HEAD-side deltas being the other merges' own additions), the conflict
resolutions are right (merge 1's native_mmvq.hpp comment keeps both 1.3.9's native_mmvq_il sentence and the
branch's CUDA/HIP split; merge 5's emptiness proven - the branch's two tools/ blobs are byte-identical to v1.3.9's,
f205a1d7bb / 3003d5c1d3 on both sides), and the tree carries no branch REPORT/PLAN/REVIEW/FIX-REPORT/SWITCH-TABLE
or scratch file (git ls-files: the only match is the plan's one allowed force-add, REPORT-int-1310a.md). No
correctness bug found. Two MEDIUMs are record/decision items for the manager, not code defects. No GPU touched by
this review; all runs CPU-only, one module at a time, outputs under scratch/review-*.

## FINDINGS

### MEDIUM-1 - the step-9 (port-serve-perf-r5) record is stale: the branch's review EXISTS and passed, after the integration reached step 9 but before its report was written.

The plan gates step 9 on "its review has passed when you reach this step (check sup/STATUS.md or its
REVIEW-RESULT*.md)". REPORT-int-1310a.md:60-64 and :204-206 state the branch "carries no REVIEW-RESULT*.md",
that no review record exists "anywhere in the repository's history (searched every ref's tree and the full log)",
and the version commit (0c56ab0a1a) calls it "unreviewed". All three are false as of those commits' own
timestamps: `saguaro/q1-port-serve-perf-r5`'s tip IS 90fde8bb7a "port-serve-perf-r5: REVIEW-RESULT -
MERGE-WITH-NITS" (verdict passed, nits only), committed 2026-12-14 09:28:18 -0800 (branch reflog), i.e. AFTER
the step-8 merge (738d07be21, 09:09:13) but BEFORE the fix commit (09:19:47 is before it - the step-9 check
almost certainly ran there), the version commit (09:37:10) and the report commit (09:45:04). The skip decision was
defensible when made (the review landed ~19 min after step 8), but the report's present-tense claim is now
verifiably wrong and the plan's gate condition is MET today: the branch is a clean four-file merge on the 1.3.9
base (serve/frontend.py, serve/responses.py, serve/server.py, serve/test_streaming_parity.py) whose own review
ran the full serve suite green CPU-only. Manager action: either merge perf-r5 as a follow-up now that its review
has passed, or record the timing; do not leave the report's "no review record exists" standing as the record.

### MEDIUM-2 - check-sysprompt-ckpt merged with NO review and NO report record anywhere, and its switch ships ON by default.

Verified: `git log --all` carries only the branch's two code commits (97a9cfd50b, abb7e18656) - no REPORT
(its commit message names one never committed; the report's open question 3) and no REVIEW-RESULT for it exists
on any ref; sup/STATUS.md does not exist in the tree or history. Yet SAGUARO_CACHE_ROOT_RUN is on by default
(engines/qfn/src/program/generate.cpp:14179-14183, :27266-27270), so production prompt-cache root placement
changes by default with no card measurement behind it. The plan's rule reads "every new switch keeps its branch's
default (off unless its report proved exact + faster on a card)": the main clause supports the ON ship (the
branch shipped ON; REPORT-int-1310a.md:216-218 discloses it), but the parenthetical's "proved" evidence cannot be
checked because no report exists. The code itself is sound - leading_run_end is pure and header-only
(root_boundary.hpp:56-70), pinned by root_boundary_test's 17 checks (all pass here), the read scan and both
retention root_length calls take the same switch so saved and pinned roots agree (generate.cpp:14196-14197,
:14234-14235, :27274-27281; conv_cache.hpp:102-113), and the =0 arm reproduces the old first-boundary scan
line-for-line (generate.cpp:27278-27280). Manager action: sign off the default-ON ship explicitly or hold the
production rollout behind the report's card item 4 before beta.1 reaches a card.

### NIT-1 - three dangling references to files the integration rules kept out of the tree.

docs/SETTINGS.md:2500 ("the proof: REPORT-gfx12-q8-onecopy.md"), engines/qfn/src/kernels/cuda/native_mmvq.cu:2420
("See REPORT-gfx12-q8-onecopy.md.") and engines/qfn/include/strata/kernels/grid_pad.hpp:13
("(REPORT-port-grid-pad.md)") cite report files that are deliberately not in the tree. The merge removed the same
class of reference from native_mmvq.hpp's comment (REPORT-int-1310a.md:21-23) but these three survived; a reader
of the tree cannot follow them.

### NIT-2 - missing trailing newlines at end of file.

engines/qfn/include/strata/program/root_boundary.hpp (new file; last byte 'm', xxd-verified) and
engines/qfn/include/strata/kernels/q8_one_copy_rule.hpp (last byte 's'). The q8_one_copy_rule.hpp one is the
branch's own disclosed NIT-1 (branch review ee48a97f4f, left as the branch shipped it, per the report); the
root_boundary.hpp one is new in this integration and was not disclosed by either the branch or the report.

### INFO-1 - the merged generate.cpp has never been compiled by anyone; the two ROOT_RUN statics are in different scopes (checked), so the first full compile of the combination rides the manager's build list.

SAGUARO_SFX_SKIP (merge 2) and SAGUARO_CACHE_ROOT_RUN (merge 4) landed in the same file from two branches each
compiled individually (the lookup-skip rebase's report claims a clean nvcc 13.1 compile of its own version; the
sysprompt branch carries no compile evidence). This host has no nvcc/hipcc and the report lists the compile-only
check as owed - confirmed. I verified by inspection the one collision the combination could create: the two
`static const bool root_run` definitions (generate.cpp:14179 and :27266) sit in different nested scopes ~13,000
lines apart, so no redefinition; both are C++11 magic statics (thread-safe init, no lock). Everything else in the
combined diff is switch-gated additive code reviewed on its own branch.

### INFO-2 - every plan-named off-card test re-run here, green, counts reproducing the report.

Built from the merged tree (cmake Release, SAGUARO_BUILD_TESTS=ON, incremental rebuild of the report's
scratch/build-int1310a: rc 0, zero warnings/errors). C++, one at a time: q8_one_copy_rule_test ok,
suffix_drafter_test OK, window_plan_test all passed, mtp_pass_rows_test ok, grid_pad_test ok, root_boundary_test
OK (17 checks), conv_cache_test PASS - all rc 0. Python: tools/gen_env_switch_table.py --check rc 0 (the
regenerated table is current - the fix commit's claim holds); tools/test_repeatable_switches.py 5 OK;
tools/test_settings_doc.py OK; serve.test_update (TMPDIR under scratch/) 31 OK (the VERSION/CHANGELOG agreement);
tools/check_hip_compat.py rc 0; tools/check_non_linux.py 31 of 32 rc 0 (the mtp.cpp skip pre-existing);
tools.qwen4.test_ckpt_reuse_bench (CUDA_VISIBLE_DEVICES empty) 17 OK; bench/card-138/test_card138.py 36 OK;
tools/qwen4/engram_check.py --selftest 9/9. The full ctest set was NOT re-run (the plan names the merged
branches' own tests, not the whole set); the report's 125-test result stands as written, and its pre-existing-
failure claim is corroborated: `git log v1.3.9..HEAD -- "*pool*"` is empty (no commit in the range touches pool
code).

### INFO-3 - the merge-2 rebase branch itself carries no review; its origin branch's clean MERGE review covers the same four commits.

saguaro/q1-lookup-skip-rebase has no REVIEW-RESULT of its own, but saguaro/q1-port-lookup-drafter-skip's review
(41f3242391, verdict MERGE, "no findings at nit level or above") reviewed exactly the four cherry-picked commits,
and the rebase's REPORT discloses its one conflict resolution (fix 3's generate.cpp hunk, keeping both the MTP
round declarations and the skip flag). HEAD's generate.cpp differs from the rebase tip only by merge 4's ROOT_RUN
additions (diffed), so nothing of the reviewed content was altered. Acceptable; noted for the record.

## Verified clean per the brief

- **Feature OFF byte-identical.** Merge 1: q8_one_copy_matrix_ok with hip=false reduces to the pre-branch
  condition (q8_one_copy_rule.hpp:38-44); native_q8_0_one_copy() on HIP returns false with the env unset exactly
  as 1.3.9 did (native_mmvq.cu:2413-2425 vs the old `return false;`); one_copy_count == 0 prints nothing.
  Merge 2: every new path gated on sfx_skip > 0 - plan()'s lookup_alone/continue/w/agreement
  (window_plan.hpp:117-127, with the switch off reducing to the old `s.n_draft <= 0` continue and the old
  agreement check), plan_slot's follow gate (generate.cpp:16607-16616, off = the old early return), plan_round's
  lesson gate (:16638-16644), the pump's skip block (:18885-18908), the counters and the idle line
  (:18945, :19450-19454). Merge 3: grid_pad_apply is the identity with the switch off, on a CUDA build, or off
  gfx12 (grid_pad.hpp:60-80); the new kernel entry guards never fire at unpadded geometry (the grids are exact).
  Merge 4: root_run=false reproduces the old first-boundary scan in both the read scan and root_length
  (conv_cache.hpp's default argument is false; conv_cache_test passes unmodified). The one feature-independent
  change is bf16_gemv_fp32_mmvf_multi's new n_out > INT_MAX refusal (native_bf16.cu:305-307) - the branch's
  disclosed FIX-REPORT item, unreachable at real sizes, host-side only.
- **Locks/threads/stdout.** No new lock anywhere in the diff; no nested acquire. The new statics are C++11
  magic statics; grid_pad_apply's static state[16] is device-query cache written once per device from the launch
  path (the branch's reviewed design). New output lines: the one-copy load log (single-threaded load), the SFX_SKIP
  idle line (pump thread, beside the existing stats - the branch review's finding), the engram tool's single
  stdout. No interleaving surface added.
- **Generated file.** serve/qfn_engine.py and engines/qfn/serve/server.py untouched (diff file list);
  serve/env_switches.py carries exactly the three new names (SAGUARO_CACHE_ROOT_RUN, SAGUARO_GRID_PAD,
  SAGUARO_SFX_SKIP) and `gen_env_switch_table.py --check` passes - the regeneration rule held, including the fix
  commit's catch of the merge-4 miss.
- **Tests exercise the change.** root_boundary_test pins leading_run_end across folds/runs/limits/invalid inputs;
  grid_pad_test pins grid_pad_blocks' pad arithmetic (incl. the below-one-slot 4095/4094 cases); window_plan_test
  and suffix_drafter_test pin the skip's window and predicate; q8_one_copy_rule_test pins the per-matrix decision
  including the DENSE_MMQ guard. The engine wiring itself (generate.cpp's pump, native_dense.cpp's upload) has no
  off-card test - inherent (GPU pump), disclosed on each branch, and the card list in REPORT-int-1310a.md:146-195
  covers it per switch with arms, shapes and bars.
- **Tree hygiene.** No agent work file in the tree beyond the allowed REPORT-int-1310a.md; the added-files list
  (`git diff --name-only --diff-filter=A v1.3.9 HEAD`) is the report's 11 files plus that report - matches
  REPORT-int-1310a.md:138-144 exactly. No attribution trailers in any of the 13 commits (grep clean); tree clean
  before this review; worktree-internal paths only (the bench tool's box-runtime paths - /tmp/mangonel.hold, the
  :8080/:8081 URLs - are the tool's card-box contract, disclosed and reviewed on its branch); no secrets (the
  card-138 key handling was verified by its branch review and its 36-check module re-passes here).
- **Version/CHANGELOG.** VERSION = 1.3.10-beta.1; the CHANGELOG's 1.3.10 section has one bullet per tree-changing
  merge (six), measured numbers only where a card measured them (the grid-pad bullet attributes upstream's
  +14.6-22 % as upstream's; "not yet measured" elsewhere), no host or person names; no bullet for the empty merge
  or the two unmerged branches - as the plan and the report say. serve.test_update's 31 OK (re-run here) covers
  the VERSION/CHANGELOG agreement.
- **Report accuracy otherwise.** The merges' conflict descriptions, the merge-breakage fix (c4ad775d00), the
  card list and open questions all check out against the tree and history; the only false statement found is
  MEDIUM-1's "no review record exists".

## What this review ran (CPU-only, one at a time)

Incremental cmake rebuild of scratch/build-int1310a (rc 0, zero warnings); the seven named C++ tests above;
gen_env_switch_table --check; test_repeatable_switches; test_settings_doc; serve.test_update; check_hip_compat;
check_non_linux; test_ckpt_reuse_bench; test_card138; engram_check --selftest - all green, outputs under
scratch/review-*.txt. No GPU of any kind: no CUDA/HIP binary built or run, no engine, no nvidia-smi.

## GPU left to the manager (unchanged from the report's list, REPORT-int-1310a.md:146-195, plus these additions)

The report's seven owed items stand as written. This review adds: (1) the first full compile of the MERGED
generate.cpp (SFX_SKIP + ROOT_RUN together - INFO-1) rides ahead of every card item that uses it; (2) the
step-9 decision (MEDIUM-1) and the ROOT_RUN default-ON sign-off (MEDIUM-2) are the manager's before beta.1
reaches a production card.

REVIEW-RESULT.md is the only file written by this review; nothing else edited or committed; no GPU touched; no
sub-agents; relative paths only; no cd, no git stash, no git add -A; scratch files under scratch/.