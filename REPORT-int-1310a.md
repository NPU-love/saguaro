# REPORT-int-1310a - the first 1.3.10 integration -> v1.3.10-beta.1

Task: PLAN-int-1310a.md. Base: saguaro/q1-int-1310a at 29b4387f77 (= v1.3.9 + main's 29b4387f77 file cleanup; the
remote saguaro/main IS 29b4387f77, so the plan's "start from saguaro/main if it is ahead" resolves to the starting
HEAD - see open question 1 about the local branch of the same name). No GPU touched: no CUDA/HIP binary built or
run, no engine run, no nvidia-smi; the host has no nvcc and no hipcc, so every check below is host-CPU (g++/cmake/
ctest), python3 or static. No sub-agents; no questions asked; relative paths only; no cd; no git stash; no
git add -A; scratch files and all command output under scratch/. serve/qfn_engine.py never edited (no branch
touched serve/server.py's generated pair here; the rule was moot).

## Merges, in the plan's order (each its own merge commit)

1. **saguaro/q1-gfx12-q8-onecopy -> fcb18e5203.** The RX 9070 XT (gfx12/RDNA4) one copy: the packed Q8_0 copy
   becomes the only copy of an eligible dense Q8_0 matrix, opt-in `SAGUARO_Q8_ONE_COPY=1`, default off (the
   branch's review: MERGE-WITH-NITS; its two nits - the lost trailing newlines and the eager
   `native_q8_0_one_copy()` evaluation - are the branch's own, not merge breakage, and were left as the branch
   shipped them). Conflicts: (a) REVIEW-RESULT.md modify/delete (deleted in HEAD, modified on the branch) -
   resolved as DELETED per the plan's rule; (b) REPORT-gfx12-q8-onecopy.md came along as an addition - removed
   from the merge (not taken into the tree); (c) engines/qfn/include/strata/kernels/native_mmvq.hpp - a doc
   comment both sides edited: 1.3.9 added the `native_mmvq_il` reader sentence (#15's decline), the branch
   rewrote the comment for the CUDA/HIP split. Resolution keeps BOTH: 1.3.9's native_mmvq_il sentence inside the
   branch's CUDA/HIP wording, minus the branch's dangling "See REPORT-gfx12-q8-onecopy.md." reference (that file
   is not in the tree). Everything else auto-merged; verified native_mmvq.cu carries both the branch's one-copy
   block and 1.3.9's native_mmvq_il hunks (the ranges do not overlap), and that native_dense.cpp /
   q8_one_copy_rule.hpp / q8_one_copy_rule_test.cpp took the branch's version whole (HEAD had not touched them
   since the merge base cde67168).
2. **saguaro/q1-lookup-skip-rebase -> dbd6762835.** Basalt #2403's prompt-lookup drafter skip,
   `SAGUARO_SFX_SKIP`, default off (the branch is the rebase onto 1.3.9, so no conflict - the plan's MTP
   draft-pass round in generate.cpp was respected by the rebase itself). REPORT-lookup-skip-rebase.md removed
   from the merge. Verified the merged generate.cpp carries the branch's skip wiring (22 SFX_SKIP/sfx_skip hits).
3. **saguaro/q1-port-grid-pad -> 95bb0580bc.** Strata #2492's RDNA4 grid padding, `SAGUARO_GRID_PAD`, default
   off. No content conflict (native_mmvq.cu auto-merged against merge 1's change; verified grid_pad's includes,
   guards and launch pads coexist with the one-copy code). FIX-REPORT.md and REPORT-port-grid-pad.md removed
   from the merge.
4. **saguaro/q1-check-sysprompt-ckpt -> 156d809828.** Strata #9729's system-prompt-end checkpoint: the root is
   the end of the run of leading same-role turns (root_boundary.hpp), in the read scan and both retention
   root_length calls; `SAGUARO_CACHE_ROOT_RUN` on by default (the branch's default; =0 restores the
   first-boundary scan). No conflict (generate.cpp auto-merged against merge 2's change - different regions;
   verified both the SFX_SKIP and root_boundary code present). No REPORT on the branch (its commit message names
   one that was never committed - open question 3).
5. **saguaro/q1-ckpt-reuse-workload -> 2261475225. EMPTY merge by content:** the branch's tools/ files
   (tools/qwen4/ckpt_reuse_bench.py, test_ckpt_reuse_bench.py) are ALREADY in the tree with identical blobs -
   gate-soak-betas' 2bb3d3de64 brought them (and the release gate's soak step) into the 1.3.9 lineage. The merge
   commit records the branch's ancestry only. REVIEW-RESULT.md modify/delete resolved as DELETED;
   REPORT-ckpt-reuse-workload.md and scratch/ckpt-reuse/NOTES-firing-conditions.md NOT taken (plan: tools/ only,
   and the no-agent-files rule). No CHANGELOG bullet (house precedent, int-138c: no code -> no bullet; the
   content is already in the 1.3.9 section).
6. **saguaro/q1-card-runner-fixes -> b4a55c457a.** The card-batch runner, bench/card-138/ (6 files: ports.py,
   arms.py, table.py, run_batch.py, test_card138.py, README.md) - production unloaded per host before the first
   load and re-checked before every load, FAIL-LOAD instead of a dead batch, the grade on all four figures.
   REVIEW-RESULT.md modify/delete resolved as DELETED; REPORT-card-prep-138.md and REPORT-card-runner-fixes.md
   removed from the merge (plan: tools/bench only).
7. **saguaro/q1-mac-coldstart-diverge - NOT merged.** The branch is report-only: its whole range is one REPORT
   commit + its REVIEW-RESULT commit, and its own review states "No code changed". The plan: "its fix commit
   only, if it has one; a report-only branch adds nothing." It has none; nothing to merge.
8. **saguaro/q1-engram-table-bf16 -> 738d07be21.** Only tools/qwen4/engram_check.py taken (the plan: "only
   scripts/tools it adds; never model files" - the branch carries no model files; its diff is the tool + its
   REPORT + REVIEW-RESULT). REVIEW-RESULT.md modify/delete resolved as DELETED; REPORT-engram-table-bf16.md
   removed from the merge.
9. **saguaro/q1-port-serve-perf-r5 - NOT merged: the plan's review gate is not met.** The plan: merge ONLY if
   its review has passed, checked via sup/STATUS.md or its REVIEW-RESULT*.md. Found NEITHER: the branch carries
   no REVIEW-RESULT*.md (its tip is its own REPORT), no sup/STATUS.md exists in the worktree or anywhere in the
   repository's history (searched every ref's tree and the full log), and no branch or commit anywhere records a
   review of perf-r5. Per the plan: skipped, and said so here.

After the merges, the tree carries no branch REPORT-*/PLAN-*/REVIEW-*/FIX-REPORT*/SWITCH-TABLE.md or scratch/
file: verified by `git ls-files` (no match) and by the plan's final check below.

## Merge breakage fixed (c4ad775d00)

- serve/env_switches.py: REGENERATED with tools/gen_env_switch_table.py. The check-sysprompt-ckpt merge added
  generate.cpp's `SAGUARO_CACHE_ROOT_RUN` read without generating it into the table, so `--check` failed on the
  merged tree. The one added name is SAGUARO_CACHE_ROOT_RUN (between SAGUARO_CACHE_MESSAGE_BOUNDARY and
  SAGUARO_CKPT_LIVE_REUSE).
- tools/test_repeatable_switches.py: SAGUARO_CACHE_ROOT_RUN classified NEUTRAL - a prompt-cache retention knob
  --repeatable does not touch (repeatable.hpp has no prompt-cache/root pin), exactly its siblings
  SAGUARO_CACHE_MESSAGE_BOUNDARY and the SAGUARO_CKPT_* family. The five tests then passed.
- Nothing else was fixed: the branches' own disclosed nits (gfx12's trailing newlines and eager guard
  evaluation, card-runner's MEDIUM-1/LOWs, engram's six nits) are the branches' records for the manager, not
  merge breakage.

## Version (0c56ab0a1a)

- VERSION = 1.3.10-beta.1.
- CHANGELOG.md: new "### Saguaro 1.3.10 (beta.1, unreleased)" section above 1.3.9 - one bullet per merged item
  that changed the tree (the RDNA4 Q8 one-copy opt-in, the lookup drafter skip, the RDNA4 grid padding, the
  system-prompt-end root checkpoint, the card batch runner, the PLE-table checker); measured numbers only where a
  card measured them (the grid-pad bullet cites upstream's +14.6-22 % reference, attributed as upstream's),
  "not yet measured" everywhere else; no host or person names. No bullet for the empty ckpt-reuse merge or the
  two not-merged branches.

## Tests run (all CPU-only, one at a time; every output under scratch/)

Build (the plan's "build the engine"): this host has no nvcc/hipcc, so tools/qfn/build.sh (a CUDA build) is
impossible here; the engines/qfn CPU cmake build - what the previous integrations (int-138c/d) built and ran -
was done instead: `cmake -S engines/qfn -B scratch/build-int1310a -DCMAKE_BUILD_TYPE=Release
-DSAGUARO_BUILD_TESTS=ON` then the FULL target set: rc 0, zero warnings, zero errors. The two .cu edits
(native_mmvq.cu, native_bf16.cu) and generate.cpp's device passes are NOT compiler-verified here - the manager's
CUDA/HIP engine builds are their first compile (owed list below).

C++ tests (built from the merged tree, run one at a time):

| Test | From | Result |
|---|---|---|
| q8_one_copy_rule_test | merge 1 | ok, rc 0 (the branch's review pins 29 checks) |
| suffix_drafter_test | merge 2 | OK |
| window_plan_test | merge 2 | all passed |
| mtp_pass_rows_test | merge 2's gate | ok |
| grid_pad_test | merge 3 | ok |
| root_boundary_test | merge 4 | OK (17 checks) |
| conv_cache_test | merge 4 (regression) | PASS |
| full ctest set | all | 125 tests: 118 passed, 4 skipped (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2 - the host-CPU/no-GPU skips), 2 FAILED: pool_cores_test + pool_tasks_test (Timeout) - BOTH PRE-EXISTING: int-138d proved them failing on its base, and no commit v1.3.9..HEAD touches any pool file (`git log v1.3.9..HEAD -- "*pool*"` empty); they are NUMA-topology tests on this 2-node host. Not merge breakage; left alone per the plan. |

Scripts and gates:

| Check | Result |
|---|---|
| tools/check_hip_compat.py | exit 0 (merge 3's named test) |
| tools/check_non_linux.py | 31 of 32 sources, rc 0; the mtp.cpp skip is the pre-existing one (no third_party/llama.cpp) - merge 1's named test |
| tools/gen_env_switch_table.py --check | rc 0 (after the regeneration above) |
| tools/test_repeatable_switches.py | 5 OK (after the classification above; merge 2's named test) |
| tools/test_settings_doc.py | 5 OK (the merged switches' doc gate) |
| serve.test_update (TMPDIR=scratch/tmp-update) | 31 OK - the VERSION/CHANGELOG agreement included |

The merged branches' named Python test modules:

| Module | Result |
|---|---|
| tools.qwen4.test_ckpt_reuse_bench (CUDA_VISIBLE_DEVICES empty) | 17 OK (the branch's count reproducing) |
| bench/card-138/test_card138.py | 36 OK (the branch's count reproducing; I/O stubbed, no HTTP) |
| tools/qwen4/engram_check.py --selftest (TMPDIR=scratch/engram-selftest) | 9/9 cases (the review's count reproducing) |

Named but NOT runnable here: generate.cpp's compile-only check (merges 2 and 4 named it; both ran it on hosts
with the toolchain - nvcc 13.1 / g++ -std=c++20). g++ -fsyntax-only fails at capture_lock.hpp's
`#include <cuda_runtime.h>`; the tree's include/maya/hip_compat stubs are no substitute (they include
<hip/hip_runtime.h>). tools/hip_syntax_check.py needs ROCm's clang. Both ride the manager's build list.

## The final added-files check

`git diff --name-only --diff-filter=A v1.3.9 HEAD` before the report commit: 11 files, all legitimate tree
content, no agent work file to remove - bench/card-138/{README.md,arms.py,ports.py,run_batch.py,table.py,
test_card138.py}, engines/qfn/include/strata/kernels/grid_pad.hpp,
engines/qfn/include/strata/program/root_boundary.hpp, engines/qfn/src/program/root_boundary_test.cpp,
engines/qfn/tests/core/grid_pad_test.cpp, tools/qwen4/engram_check.py.

## The card list owed (one line per switch: arms, shapes, bar)

1. SAGUARO_Q8_ONE_COPY (HIP/gfx12): first HIP build of the branch's native_mmvq.cu/native_dense.cpp
   (tools/qfn/build_hip.sh, must print QFN HIP BUILD OK); then arm A (1.3.7+ defaults, two-copy) vs arm B
   (SAGUARO_Q8_ONE_COPY=1) plus the negative arm (SAGUARO_Q8_ONE_COPY=1 SAGUARO_DENSE_MMQ=1), Qwen4-35B-A3B
   UD-Q4_K_XL on the RX 9070 XT, one short greedy prompt per arm; bar: no throw (the "no kernel"/"no GGUF
   blocks" throws would be a reader gap), coherent answers, arm B's log "Q8 one-copy: 50 of 50 dense Q8_0
   matrices kept as packed planes only ... 510.0 MiB of VRAM freed for the expert cache" and the expert-cache
   line ~3658 -> ~3922 slots, the negative arm's log "asked for but no matrix took it" with the cache at arm
   A's count; optional: q8_one_copy_parity adapted for HIP (CUDA-only today, Pascal-wide shapes); unchanged
   from 1.3.7: the 9070 XT stack A/B the gfx12 defaults owe (solo + 2 chats, greedy tokens equal).
2. SAGUARO_SFX_SKIP: the engine build (CUDA device passes + link) first; then the four-arm A/B -
   SAGUARO_SFX_SKIP off/on crossed with SAGUARO_MTP_DRAFT_PASSES off/on - on the Qwen4 config with MTP
   (--spec >= 2, --suffix-draft at its default 3) at parallel 1 (the skip fires only at copy_active_max 1, the
   agent shape); bar: greedy tokens byte-identical across all four arms, the skip-rate line ("SAGUARO_SFX_SKIP:
   N of M drafter launches skipped") showing a healthy rate on both switch-on arms, tok/s no slower than the
   switch-off baseline.
3. SAGUARO_GRID_PAD: HIP build first (the first compile of the padded/guarded kernels and of the two .cu
   edits); then the four arms - SAGUARO_GRID_PAD 0/1 each with and without MTP, on chat decode and agent
   decode - Qwen4-35B-A3B UD-Q4_K_XL, 32K context, int8 KV, --spec 4, ABBA order, greedy; bar: greedy tokens
   byte-identical arm-for-arm (any divergence is a port bug), prefill flat, decode up (upstream's reference:
   R9700 +14.60 % after a 22K prompt, +18.23 % short GPU-resident; 9070 XT +21 %/+20 % chat/agent without MTP;
   our stack is ROCm 7.1.0); the clock caveat applies (no --lock-clocks -> two-clock-state figures). The
   default moves to on ONLY if byte-identical AND faster on our stack; otherwise it stays the opt-in it ships as.
4. SAGUARO_CACHE_ROOT_RUN: the full engine build (this box has no nvcc) and then default-on vs =0, two fresh
   chats of the same client on the Qwen4 production config (system prompt at least --prompt-cache-root tokens);
   bar: identical greedy answers, and the re-read figures (the BRA/RDONE lines) lower on the default-on arm -
   the second chat mounts the root through the client's system prompt instead of re-reading it; the =0 arm
   reproduces 1.3.9's re-read (the fix is a pure checkpoint-placement change, no answer change).
5. SAGUARO_CKPT_LIVE_REUSE (the bench tool; the switch itself is 1.3.9's): the two-arm A/B with both arms
   pinning SAGUARO_TURN_SAVE_DELAY_S=0 and differing only in the switch - 6 conversations x 4 turns, seeded
   20-60 s tool gaps, every reply appended EXACTLY as answered (reasoning included), via
   tools/qwen4/ckpt_reuse_bench.py; bar: arm B's turn-save lines show growth "already in its file" (the reuse
   observable - ckpt_use counts takes-over, not save-side reuse, a 0 there is not evidence); BEFORE reading the
   two log-routed figures (reread_tokens, the sess_event breakdown) settle the review's MEDIUM-1: confirm the
   capture carries a true stdout+stderr engine log, else they read 0 in a standard cardrun capture; plus the
   report's trace/turns-6 leg and the read-only production-log parser pass.
6. bench/card-138 (no engine switch - the batch runner itself): settle the review's MEDIUM-1 first (the p40
   in-flight quiet rule is release_gate's DEMOTED fallback made the only check, and REQUEST_LINE's anchor never
   matches the done line in the repo's own log fixture - a quiet answer decoding past 5 min looks quiet); then
   the three batches, one per host, with the protocol now RUNNING (the first real run is the protocol's own
   verification: keyed unload + hold + wait + re-checks + restore; the conditional :8080 unload; the quiet wait
   + SIGTERM + re-checks); plus the nine ctest parity gates named per row (sampler_parity, mmq_qwen4_parity,
   iq_parity, iq_multi_parity, prefill_fused_moe_test, mmvq_il_parity, gemm_f32_parity, native_multi_parity,
   q8_gemv_bench), lane-mgpu-race's 2-GPU trigger regime, save-pingpong's on-card save smoke with
   --session-dir, the KL gate for the non-exact ports, and the three engine builds (CUDA sm_75, CUDA 12.x
   sm_61, HIP gfx1201).
7. engram_check.py (no engine switch - the checker tool): the card-host build plus ple_reader_selftest /
   ple_reader_test --gguf (GPU-configured, engines/qfn/CMakeLists.txt:619), the engine A/B with its load line
   (generate.cpp:6719-6720), and route A's downloads/df (outside the worktree by the branch's design).

## Open questions

1. The local branch refs/heads/saguaro/main (c4792743db, the mm3-elastic line) is ahead of the REMOTE
   saguaro/main and shadows its name (git warns "refname 'saguaro/main' is ambiguous"). The plan's base
   resolves to 29b4387f77 (= v1.3.9 + the cleanup = HEAD = remote saguaro/main = q1-rel-139), which is what
   this integration started from; the mm3-elastic work is NOT in it (the plan names neither it nor any of its
   branches). If the manager meant that branch by "saguaro/main", this is a different integration.
2. port-serve-perf-r5 is a clean four-file merge when its review lands (serve/frontend.py, serve/responses.py,
   serve/server.py + the new serve/test_streaming_parity.py, all on a 1.3.9 base); its REPORT claims CPU-only
   with no card test owed - but the plan's gate is the review's, and no review record exists, so it stayed out.
3. check-sysprompt-ckpt's commit message names REPORT-check-sysprompt-ckpt.md, which the branch never
   committed; its card item 4 above is derived from the change itself (the switch's own =0 arm and the BRA/RDONE
   re-read figures the branch's code comments cite).
4. SAGUARO_SFX_SKIP has no docs/SETTINGS.md row / ENGINE_CHECKED entry (the branch review's INFO-3;
   test_settings_doc passes anyway - the row is owed only if the manager wants it documented, per the branch's
   own note).
5. The two pre-existing ctest failures (pool_cores_test, pool_tasks_test) remain on this host (NUMA topology);
   int-138d's base-proof stands, and no merge touched pool code.
6. The default flips are all the manager's after the card tests: SAGUARO_Q8_ONE_COPY (config row or an
   arch_defaults.cpp gfx12 row - the latter needs arch_defaults_test's gfx12 count updated), SAGUARO_GRID_PAD
   (on ONLY if byte-identical AND faster on our stack), SAGUARO_SFX_SKIP (its report proved nothing on a card
   yet). SAGUARO_CACHE_ROOT_RUN ships on by default - the branch's default, kept per the plan's rule.
7. The CHANGELOG's grid-pad bullet cites upstream's +14.6-22 % as upstream's reference; our stack's A/B decides
   the default (open question 6).

## Files changed (by commit)

- fcb18e5203 (merge 1): docs/SETTINGS.md, engines/qfn/include/strata/kernels/native_mmvq.hpp (conflict
  resolved), .../q8_one_copy_rule.hpp, engines/qfn/src/core/native_dense.cpp,
  engines/qfn/src/core/q8_one_copy_rule_test.cpp, engines/qfn/src/kernels/cuda/native_mmvq.cu.
- dbd6762835 (merge 2): NOTICE.md, engines/qfn/include/strata/program/window_plan.hpp,
  engines/qfn/include/strata/spec/suffix_drafter.hpp, engines/qfn/src/program/generate.cpp,
  engines/qfn/src/spec/suffix_drafter_test.cpp, engines/qfn/tests/program/window_plan_test.cpp,
  serve/env_switches.py, tools/test_repeatable_switches.py.
- 95bb0580bc (merge 3): engines/qfn/CMakeLists.txt, engines/qfn/include/strata/kernels/grid_pad.hpp,
  engines/qfn/src/kernels/cuda/native_bf16.cu, engines/qfn/src/kernels/cuda/native_mmvq.cu,
  engines/qfn/tests/core/grid_pad_test.cpp, serve/env_switches.py.
- 156d809828 (merge 4): engines/qfn/CMakeLists.txt, engines/qfn/include/strata/program/conv_cache.hpp,
  engines/qfn/include/strata/program/root_boundary.hpp, engines/qfn/src/program/generate.cpp,
  engines/qfn/src/program/root_boundary_test.cpp.
- 2261475225 (merge 5): no tree change (empty merge; content already in v1.3.9).
- b4a55c457a (merge 6): bench/card-138/{README.md,arms.py,ports.py,run_batch.py,table.py,test_card138.py}.
- 738d07be21 (merge 8): tools/qwen4/engram_check.py.
- c4ad775d00 (fix): serve/env_switches.py (regenerated), tools/test_repeatable_switches.py (the NEUTRAL row).
- 0c56ab0a1a (version): VERSION (1.3.10-beta.1), CHANGELOG.md (the 1.3.10 beta.1 section).
- (this report, force-added past the shared info/exclude the house way; PLAN-int-1310a.md stays untracked.)

Scratch artifacts (all gitignored, under scratch/): build-int1310a/ (the cmake build + its logs), the test
outputs test-*.txt / check-*.txt / syntax-*.txt / ctest-full.txt / gen-env-switch*.txt / test-repeatable*.txt /
test-update.txt, engram-selftest/ and tmp-update/ (the TMPDIR redirects that kept tempfile writes inside the
worktree).