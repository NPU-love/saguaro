# REPORT-int-1311d.md - v1.3.11-rc2 part 2: the seven merges of PLAN-int-1311d.md

Base `df7ac3d323` (int-1311c's tip; VERSION stays `1.3.11-rc1` - the rc2 bump and the report-untracking belong to
the release owner's final commit). All seven branches the plan names are merged; `pr25-kernel-check` (the test
branch) is **not** merged, as the plan says. Net: 39 files, +2539 / -410.

## 1. What changed

| merge commit | branch | what it brings |
|---|---|---|
| `0fb6233ea1` | `saguaro/q1-pr19-review` | PR #19 (StrikeDeader): `SAGUARO_HC_P40` + `SAGUARO_QKV_PACKED`, the packed Q8_0 second copies for the hyper-connections and the merged qkv / gate views, default on Pascal when the copies fit without shrinking the expert cache below every expert |
| `51df773520` | `saguaro/q1-pr25-review` | PR #25 (StrikeDeader): `SAGUARO_P40_EXPERT`, the grouped expert kernel's registers-only weight reads, default on sm_61 |
| `3ba2fdd68c` | `saguaro/q1-prefill-pipe-stale` | issue #27: the saved `--prefill-pipe auto` row's key covers the setup, and a saved value more than 2x off the run's first fit is replaced at once |
| `18e7741dfc` | `saguaro/q1-pr20-review` | PR #20 (StrikeDeader): `SAGUARO_SCORES_P40` / `TOPK_P40` / `ATTN_P40`, default on Pascal |
| `abf643ee13` | `saguaro/q1-pr21-review` | PR #21 (StrikeDeader): `SAGUARO_ROUTER_P40` / `ROUTER_P40_DRY` / `P40_SHGATE`, default on Pascal |
| `23c9ff0543` | `saguaro/q1-sm61-tsum` | `SAGUARO_TSUM` in the sm_61 table (issue #16), sixth row |
| `f6440d9915` | `saguaro/q1-prefill-pipe-explore` | issue #27's follow-up: an unchecked saved chunk size explores other sizes on ~1 read in 5 |

The first two merges were already in the worktree when this run started (the prior run's `MERGE-STATUS.md`,
now `scratch/int1311d/MERGE-STATUS.md`, records them and the `prefill-pipe-stale` CHANGELOG conflict that
stopped it); this run resumed at that conflict and carried the rest. A ninth commit, `36565c3337`, writes the
four CHANGELOG bullets the plan's conflict rule asks for (#19, #25, #20, #21 - none of those branches carried a
CHANGELOG change of their own).

### Files

Engine C++ (16 under `engines/qfn/src/kernels/cuda`, 4 under `src/core`, 2 under `src/prefill`, 1 under
`src/program`, 5 headers): the new `attn_p40.cuh`, `scores_p40.cuh`, `topk_p40.cuh`, `expert_p40.cuh`,
`hc_p40.cuh`, `router_p40.cuh`, `resident_plan_body.cuh` (the seven added files; `q8_sm60.cuh` is modified, not
added); the dispatch sites in `qsa_select.cu`,
`qsa_decode_attn.cu`, `native_mmvq.cu`, `fused_gr.cu`, `native_router.cu`, `native_moe.cu`,
`verify_kernels.cu`, `sm61_expert_grp.cuh`; `nv_defaults.cpp`'s sixth sm_61 row; the prefill estimator
(`pipe_auto.hpp`, `prefill.cpp`, `prefill.hpp`) and `generate.cpp`'s copy gate; the two table tests
(`nv_defaults_test.cpp`, `arch_kernel_map_test.cpp`) and `sm61_expert_grp_parity.cpp`'s reworked fb-1B case.

Shared lists and docs: `docs/SETTINGS.md` (11 rows - nine new switches plus the reworded `SAGUARO_SM61_DEFAULTS`
and `--prefill-pipe` rows), `docs/TUNING.md`, `docs/USING.md`, `serve/env_switches.py` (+9 names),
`tools/test_repeatable_switches.py` (+9), `CHANGELOG.md`.

`serve/qfn_engine.py` is untouched and out of the diff; the generator (`tools/saguaro/extract_qfn_engine.py`)
is absent from this tree, so the plan's generator rule is moot and honoured (as in int-1311c).

## 2. The conflicts, and how each was resolved

The plan expected conflicts in the shared lists. Exactly two arose, both the same shape - two sides adding a
name to a sorted list at the same place:

- **`prefill-pipe-stale`, `CHANGELOG.md`** (the conflict that stopped the prior run): the branch's #27 bullet and
  the base's #26 / spec-pipe bullets land at the same spot. Both kept, each bullet byte-identical to the side that
  wrote it (the #27 bullet diffed against the branch's own copy: identical), all inside the 1.3.11 section.
- **`pr21-review`, `serve/env_switches.py` and `tools/test_repeatable_switches.py`**: each carried
  `SAGUARO_P40_EXPERT` (from the pr25 merge) where the branch adds `SAGUARO_P40_SHGATE`. Both names kept in
  sorted order (`P40_EXPERT` before `P40_SHGATE`, both between `P2P_HANDOFF` and `PARALLEL_LOAD`); no name
  dropped. `serve/env_switches.py` is then what `tools/gen_env_switch_table.py`'s scan gives (`--check` rc 0).

`pr19`, `pr25`, `pr20`, `sm61-tsum` and `prefill-pipe-explore` auto-merged with no conflict.

### Verification of every merge

- All seven branch tips are ancestors of HEAD (`git merge-base --is-ancestor`, seven for seven).
- No conflict markers in any tracked file (`git grep -E '^(<{7}|>{7}|={7})( |$)'`: empty).
- **Every both-sides file matches a clean `git merge-file` auto-merge** of its merge base and the branch tip -
  the int-1311b/c method. Checked for all nine both-sides files across the five merges this run made
  (`CHANGELOG.md`, `docs/SETTINGS.md`, `docs/TUNING.md`, `docs/USING.md`, `generate.cpp`, `verify.hpp`,
  `verify.cpp`, `env_switches.py`, `test_repeatable_switches.py`), all rc 0 and byte-identical.
- **Every single-owner file is byte-identical to its branch tip** (hash comparison, all seven branches).
- **Every line each branch added is present in the merged tree**: counted per file for pr19 (14/14 in
  `native_mmvq.cu`, 40/40 in `generate.cpp`), pr25 (1/1 in each of the three shared files), pr20 (188+12+15+110+291
  kernel lines, 3+3+3 list lines), pr21 (128+234+62+18+31+2+1+11 kernel lines, 3+3+3 list lines) - no drops.
- The branch agent task files (`FIX-REPORT.md`, `REPORT-pr20-review.md`, `REVIEW-RESULT.md`,
  `REPORT-pr21-review.md`, `REPORT-prefill-pipe-explore.md`) are kept out of the tree at the merge, the house
  pattern (`tools/test_repo_tidy.py`'s TASK regex at :12). The only tracked task-pattern file is the base's own
  `REPORT-int-1311c.md`, pre-existing and disclosed there.
- `CHANGELOG.md`'s diff against the base is pure insertions (no `-` lines at all), its released 1.3.10 section is
  byte-identical to the base's (287949 chars both sides), and the 1.3.11 section grows from 12 to 18 top-level
  bullets - the six the plan asks for: #27, #19, #25, #20, #21 and sm61-tsum's TSUM (which arrived with its own
  merge, byte-identical to the branch's). The tree's other 410 deleted lines are the base's `REVIEW-RESULT.md`
  going out (218), pr21's `verify_kernels.cu` -> `resident_plan_body.cuh` move (109) and the issue #27 rework's
  own edits (`prefill.cpp` 44, `pipe_auto.hpp` 7 and the rest) - none of them a CHANGELOG edit.

## 3. Tests run (the plan's, one at a time, all CPU)

| check | result |
|---|---|
| `tools/gen_env_switch_table.py --check` | rc 0 - the merged `serve/env_switches.py` is what the scan gives |
| `nv_defaults_test` (built standalone, `g++ -std=c++20 -Iengines/qfn/include`) | **OK**, rc 0 - and it now pins **six** sm_61 rows, as the plan's UPDATE 2 says (`nv_defaults.cpp`'s sm_61 block counts 6) |
| `tools/test_repeatable_switches.py` (`python -m unittest -v`) | **5 tests OK**, 3.8 s - every switch read classified, nothing stale, the lists disjoint |

Logs and objects under `scratch/int1311d/`.

### Builds (not tests - no GPU was run, nothing was executed on a card)

`nvcc` here is 13.1, which **dropped `compute_61`** (`nvcc --list-gpu-arch` starts at `compute_75`;
`--generate-code arch=compute_61` fails with "Unsupported gpu architecture"). So the sm_61 build is entirely the
manager's, as `engines/qfn/CMakeLists.txt:356-357` already says. What this box could do, and did, is a compile-only sm_75 pass
of every translation unit the merges touch:

- `.cu`, rc 0 and an object each: `qsa_select.cu`, `qsa_decode_attn.cu`, `fused_gr.cu`, `native_mmvq.cu`,
  `native_router.cu`, `native_moe.cu`, `verify_kernels.cu`, and `iq_kernels.cu` (the one that pulls in
  `expert_p40.cuh` through `sm61_expert_grp.cuh:247`) - 24 warnings, every one in `iq_kernels.cu` itself, **none in
  any file the merges add or change**. `iq_kernels.cu` needs `engines/qfn/third_party/ggml` on the include path
  (`ggml-common-tq.h`), which is in the tree.
- host TUs through `nvcc -x c++`, rc 0: `native_dense.cpp`, `verify.cpp`, `prefill.cpp`, and `generate.cpp`
  (the last needs `-DSTRATA_VERSION`, a build-system define, not a defect).
- `g++ -fsyntax-only` rc 0: `pipe_auto_test.cpp`, `arch_kernel_map_test.cpp`.

That is the exposure int-1311c left open (its report's open question 1: "the merged engine C++ is
compile-unverified") closed as far as a cardless box allows - at sm_75, not at the sm_61 the new kernels gate on.

## 4. GPU work left to the manager

Nothing here ran a GPU, the engine, or `nvidia-smi`. In priority order:

1. **The engine build on a card box with CUDA 12.x** - the real gate. Every new kernel is sm_60 / sm_61 only and
   nvcc 13.1 here cannot compile for them; the sm_75 passes above prove the merged tree parses and the dispatch
   sites are well-formed, not that the Pascal kernels compile or run.
2. **`sm61_expert_grp_parity` on the P40, both arms** - pr25's H-2 rework (the fb-1B case moved from Q5_K to Q4_K
   so #16's byte-at-a-time fallback is still exercised) has never run on a card.
3. **The AMD / HIP build** - resolves pr25's H-1 (`__funnelshift_r` replaced by the 64-bit shift in
   `expert_p40.cuh`); `check_hip_compat.py` is blind to device intrinsics, so only a real build settles it.
4. **PR #19's card check** - the bitwise A/B (`SAGUARO_HC_P40=0 SAGUARO_QKV_PACKED=0` vs `=1`, outputs byte-identical)
   and the VRAM gate's one load line on a card where the copies would cost cache slots.
5. **PR #20's three kernels on a card** - the bitwise claims (`block_scores_multi_kernel`, the six-read top-k,
   `attn_chunk_kernel_pre75`) and the decode speedup.
6. **PR #21's router fusion on a card** - the "bitwise the four launches it replaces" claim, which its own review
   calls structurally sound but card-confirmable only.
7. **`SAGUARO_TSUM`'s P40 A/B** - the +0.4 to +1.8 % writing / +4.5 % at four chats, and the 6-of-620 differing
   answers the bullet discloses.
8. **Issue #27's end-to-end check** - a planted stale `prefill-pipe.txt` row against same-size reads on a layer
   split, and the exploring read forming a fit within a few reads.
9. The full `ctest` on a card box, which subsumes 2-8's test-side arms.

## 5. Open questions

1. **The #20 and #21 numbers are the contributor's, and our box cannot check them.** The plan is explicit that our
   single P40 has part of the experts in RAM where the contributor's 2 x P40 run had every expert in VRAM, so the
   +3.5 % / +5 % (#20) and +1.7 % (#21) are unresolvable here. Both CHANGELOG bullets say so in as many words
   ("measured by the contributor on 2 x P40 ... our single-P40 box ... cannot resolve that"), as the plan asks.
   The manager's card run is the only way to confirm or correct them.
2. **The plan's `REPORT-int-1311d.md untracked` line vs this run's instruction to commit it.** Committed, per the
   run instruction and the house pattern int-1311b and int-1311c took (the manager accepted both). The substance -
   the report exists and says what changed - is met; the untracking belongs to the rc final commit. Flagged for
   the manager to overrule. The same applies to `tools/test_repo_tidy.py`'s `test_no_task_files_tracked`, which
   will flag this file until then (it already flags the base's `REPORT-int-1311c.md`).
3. **The prior run's pr19 merge deleted the base's `REVIEW-RESULT.md`** (int-1311c's review, 218 lines) from the
   tree. That is consistent with the house pattern - `REVIEW-RESULT.md` matches the same TASK regex and the
   int-1311c review itself says the task files are dropped at the merge - and it is committed, so it is in git
   history. Noted, not changed: redoing it would mean rewriting a merge this run did not make.
4. **`generate.cpp`'s `STRATA_VERSION`** is a build-system define; a bare `nvcc -x c++` pass needs it supplied.
   Not a defect, recorded so the next compile-only pass does not chase it.
5. **The sm_61 kernels have never been compiled by anyone here.** The pr25 and pr21 reviews each did a compile-only
   sm_75 pass of their own files; this run's passes cover the merged tree at sm_75. The Pascal codegen - the thing
   the new kernels are for - stands on the manager's CUDA 12.x build.

## 6. Rules

No GPU, no engine, no `nvidia-smi`; `nvcc` was used compile-only (`-c`, no run) and only for sm_75, which this
toolkit supports. No test module outside the plan's three was run. No file outside the worktree was read, listed
or written (the one absolute path is the permitted `/opt/llm/saguaro/.venv/bin/python`). Relative paths only; no
`cd`, no `git stash`, no `pkill -f` / `pgrep -f`; scratch under `scratch/int1311d/`; no sub-agents; no questions
asked; no `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines in any commit; `git add` by named path only,
never `-A`.