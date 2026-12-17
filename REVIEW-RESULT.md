# REVIEW-RESULT.md - int-1311d re-review (post-FIX-FIRST), range df7ac3d323..HEAD (HEAD e230991338)

**Verdict: MERGE-WITH-NITS**

Re-review of the full range after the coder's FIX-FIRST pass (merge `a04d0265a4` carrying UPDATE 4, report
correction `a79bebc664`, `FIX-REPORT.md` at `e230991338`). The prior review's sole FIX-FIRST - UPDATE 4 missing
in all three parts - is now carried: `8422aebebd` is an ancestor of HEAD, `serve/test_pick_hip_devices.py` is in
the tree and passes (re-run here: 8 tests OK), and its CHANGELOG bullet is first in the 1.3.11 section,
byte-identical to the branch's. Every plan-required item is done; no test weakened or turned refused; the carried
nits are all GPU-gated or the manager's call, each answered with reasons in FIX-REPORT.md. No code edited by this
review; the only file written is this one.

## Plan conformance (binding - every numbered item, done/missing)

Plan = PLAN-int-1311d.md with UPDATEs 1-4 (UPDATE 4 names the test; FIX-REPORT.md is the fix pass over the prior
REVIEW-RESULT.md, not itself plan-binding).

1. **Base = int-1311c tip `df7ac3d323`** - done. The range starts exactly there; `VERSION` untouched (1.3.11-rc1).
2. **Merge `prefill-pipe-stale` (issue #27 fix)** - done: merge `3ba2fdd68c`, second parent `b2f9803186`,
   ancestor of HEAD.
3. **Merge `pr19-review` (SAGUARO_HC_P40 + SAGUARO_QKV_PACKED)** - done: merge `0fb6233ea1`, second parent
   `a02b1cc188`, ancestor.
4. **Merge `pr25-review` (SAGUARO_P40_EXPERT)** - done: merge `51df773520`, second parent `dc8bdff54d`, ancestor.
   **Do NOT merge `pr25-kernel-check`** - honoured: its tip `4f0db1dff4` is not an ancestor of HEAD.
5. **UPDATE 1: merge `pr20-review` and `pr21-review`** - done: merges `18e7741dfc` (`40aeb3d756`) and
   `abf643ee13` (`453da181ef`), both ancestors. **NOT #22 or #23** - honoured: `787f9488f8` (pr22) and
   `25f874006c` (pr23) are on `saguaro/q1-int-p40-pr1923`, not ancestors of HEAD. The CHANGELOG's #20/#21
   bullets say "Measured by the contributor on 2 x P40 with every expert in VRAM ... our single-P40 box ...
   cannot resolve that" (CHANGELOG.md:258-259, 267-269) - the plan's exact ask.
6. **UPDATE 2: merge `sm61-tsum` (`5879478cdd`), nv_defaults_test counts 6 sm_61 rows** - done: merge
   `23c9ff0543`, `5879478cdd` an ancestor; `nv_defaults_test.cpp:54,69` pin `size() == 6` for sm_61; the test
   built from the merged tree and run here: OK.
7. **UPDATE 3: merge `prefill-pipe-explore`, CHANGELOG folded into the #27 bullet** - done: merge `f6440d9915`,
   tips `153ebe271c` + `e4843fb966` ancestors; the #27 bullet's tail carries the exploring read
   (CHANGELOG.md:224-228: "about one read in five ... never explored"), one bullet, not two.
8. **UPDATE 4: merge `saguaro/q1-hip-hide-igpu` (`8422aebebd`), run `serve/test_pick_hip_devices.py` after the
   merge, its CHANGELOG bullet kept in the 1.3.11 section** - done (the prior review's FIX-FIRST): merge
   `a04d0265a4`, `8422aebebd` an ancestor (`git merge-base --is-ancestor` passes); the branch's content came in
   byte-for-byte (`git diff 8422aebebd HEAD -- serve/qfn_engine.py serve/test_pick_hip_devices.py CMakeLists.txt`
   empty); the bullet is the first of the 1.3.11 section (CHANGELOG.md:24-29), byte-identical to the branch's;
   the test run after the merge and re-run here: **8 tests OK** (scratch/r1311d-review2/pick_hip.log).
9. **Conflicts in the shared lists** - done per the rule: `serve/env_switches.py` is what the generator's scan
   gives (`tools/gen_env_switch_table.py --check` rc 0, re-run here); CHANGELOG one bullet each for #19/#25/#20/#21
   (commit `36565c3337`), StrikeDeader credited by GitHub name, measured P40 numbers only (#19 "+8 % solo,
   +12 % with four chats at once" on UD-Q4_K_XL, CHANGELOG.md:238-239; #25 "+1 to +6 % decode", :248).
10. **"A check failing also on int-1311c is listed, not fixed"** - honoured: nothing outside the plan's scope was
    "fixed"; the only code changes since the base are the merged branches' own plus UPDATE 4's.
11. **`REPORT-int-1311d.md` untracked** - the report is committed (`dd7caabc7c`), a disclosed deviation matching
    the int-1311b/c course the manager accepted (int-1311c's REVIEW-RESULT ruled the same shape not
    FIX-FIRST; the untracking belongs to the rc final commit). Carried as the prior review ruled it, not a
    missing/deferred item. `tools/test_repo_tidy.py`'s TASK regex (:12) will flag it, `REPORT-int-1311c.md`,
    `FIX-REPORT.md` and this file until then - the same disclosed house-pattern state.

No required item is missing or deferred. No test changed from answered to refused or weakened: the only test
changes in the range are additive (the +9 switch pins in `test_repeatable_switches.py`, the 5->6 sm_61 row pins
the plan mandates, `sm61_expert_grp_parity.cpp`'s fb-1B Q5_K->Q4_K retype which keeps the unaligned-base
fallback reachable through a type `p40_expert_launch` declines with the `diffs == 0 && nonzero == 0` check
unchanged - pr25's H-2, prior review verified, unchanged since), and `serve/test_pick_hip_devices.py` is new.

## Correctness review of the range (re-verified first-hand)

- **Merge structure**: all eight merge commits' second parents are the named branch tips and all are ancestors
  of HEAD; `pr25-kernel-check`, #22 and #23 not merged (above). No conflict markers in any tracked file
  (`git grep -lE '^(<{7}|>{7}|={7})( |$)'` empty).
- **UPDATE 4's code** (`serve/qfn_engine.py:4541-4561, 4587-4591`, `CMakeLists.txt:2868-2870`): `pick_hip_devices`
  now, when device 0 is already runnable, hides the devices the build has no code for (`keep = runnable`) instead
  of returning `(None, None)`; the all-runnable case still returns `(None, None)` - the feature-OFF path
  (nothing hidden) is byte-identical behaviour. The `best` path (#3203's single-card pick) is untouched.
  `hip_auto_devices`' print joins the visible list on one `flush=True` line - no stdout interleaving change; the
  engine's own new lines are gated stderr (verified below). `CMakeLists.txt` adds `strata-device` to the stock
  HIP build's `BUILD_COMMAND` targets - the probe `hip_auto_devices` already looked for at :4573-4575. The 8-test
  file covers the new keep path both ways (hidden iGPU behind a card, visible one kept, two cards + iGPU) and the
  unchanged cases; it exercises `pick_hip_devices` itself, not a mirror.
- **Feature-OFF paths** (engine C++ unchanged since the prior review's line-by-line pass; spot re-verified here):
  `hc_p40_pack` returns nullptr under `__HIPCC__`, on `SAGUARO_HC_P40=0`, on wrong shapes and `major != 6`
  (fused_gr.cu:2350-2372); `q8_sm60_on()` is false on HIP and honours `=0` (native_mmvq.cu:1993-2005, gates at
  :2146, :2340, :2374, :2455, :2480); `attn_p40_on`/`topk_p40_on` guard their dispatch sites
  (qsa_decode_attn.cu:1013, 1107; qsa_select.cu:3240); `router_p40_on` guards the fused router (verify.cpp:1312);
  PR #19's VRAM copy gate is behind `second_copy_default() && second_copy_bytes() > 0` with the off-by-default
  load lines (generate.cpp:8850-8863, 9447-9455). Every off path runs the kernels and code it ran before.
- **Locks/threads**: `pa.mu` (non-reentrant) is taken at exactly six sites in prefill.cpp (:2824, 2848, 2854,
  2861, 2944, 2961), each a single scoped `lock_guard`; `pipe_auto_record`'s take calls `pipe_auto_save`
  (:2802-2820), which takes no lock - no nested acquire; the explore take at :2944 is its own scope and its
  callers hold nothing; the static `ids` map at :2826 is under the same lock. No new threads anywhere in the
  range. `log_plan`'s read of `pa.saved_text` (:2961) is under the lock; `settled` is an atomic read outside it.
- **Generated files**: `serve/qfn_engine.py` changed only via the merge applying the branch's own commit - no
  hand edit by any run. The run instruction's generator rule is moot in this tree and honoured: the generator
  (`tools/saguaro/extract_qfn_engine.py`) and `engines/qfn/serve` are deleted here and `serve/qfn_engine.py` is
  the source (`docs/DIVERGENCE.md:719-720`, item 2 of the removals list); `serve/server.py` and `VERSION` are
  byte-identical to the base and out of the diff.
- **Hygiene**: no secrets in the diff; no out-of-repo paths in any changed file; the four `Co-Authored-By:
  Claude Opus 5.5` trailers `git log` finds in the range are on StrikeDeader's original PR commits
  (81e52a2cc5, 8c7766928b, 502b9a22f1, 146849d230) - pre-existing branch history, not rewritten, disclosed by
  FIX-REPORT.md; every commit this run's chain added (`3f0bdc9dc1..HEAD`) is trailer-free. The one
  "Claude-Session" grep hit is the prior review's own commit message reciting the rule, not a trailer.
- **The N5 report fix** (`a79bebc664`) is text-only and accurate: SETTINGS.md is 11 rows (nine new + the
  reworded `SAGUARO_SM61_DEFAULTS` and `--prefill-pipe` rows) and `q8_sm60.cuh` is in the M-list, the seven
  added files being attn_p40 / scores_p40 / topk_p40 / expert_p40 / hc_p40 / router_p40 / resident_plan_body
  (`git diff --name-status` A-list re-checked here).
- **CHANGELOG**: the diff against the base is pure insertions (`--numstat` 68/0), the released 1.3.10 section is
  byte-identical both sides (12995 bytes extracted the same way each side, `cmp` clean), and the 1.3.11 section
  holds 19 top-level bullets - the plan's six (#27 with explore folded in, #19, #25, #20, #21, TSUM) plus
  UPDATE 4's AMD bullet first.

## Tests run (the plan's, one at a time, all CPU; logs scratch/r1311d-review2/)

| check | result |
|---|---|
| `tools/gen_env_switch_table.py --check` | rc 0 - the merged `serve/env_switches.py` is what the scan gives |
| `nv_defaults_test` (built standalone `g++ -std=c++20 -Iengines/qfn/include`, both its CMake sources) | **OK**, rc 0 - the six sm_61 rows pinned (UPDATE 2) |
| `tools/test_repeatable_switches.py` (`python -m unittest -v`) | **5 tests OK**, 3.3 s |
| `serve/test_pick_hip_devices.py` (UPDATE 4, after the merge) | **8 tests OK**, rc 0 |

Nothing else was run. No GPU: no CUDA/HIP test binary, no engine, no `nvidia-smi`; `nvcc` was not run at all in
this review. The report's GPU list for the manager (REPORT-int-1311d.md:111-130 plus FIX-REPORT.md's item 10,
the AMD-box iGPU-hiding check now that UPDATE 4 is live) is accurate and stands.

## Findings by severity

No blocking finding. Carried nits (all disclosed with reasons in FIX-REPORT.md; none is a plan-required item):

- **N1 (pr21's INFO-1, re-confirmed)**: the gated combine's vec4 branch is not Pascal-exclusive under LFUSE and
  skips the scalar one's ZADD step - an exactly-zero element can differ in its sign bit. The remedy is one
  LFUSE=1 byte-run on a T4 arm - a GPU run, the manager's (FIX-REPORT's list item 6).
- **N2 (pr25's M-1, the manager's call)**: the p40 kernels dropped #16's per-group alignment insurance; today's
  256-byte placements are safe (`sm61_expert_grp.cuh:252`'s `down_off % 16` decline). Adding the fallback back
  is a kernel change on a card-verified branch - the manager rules (FIX-REPORT's list item 2).
- **N3 (pr25's L-2)**: `SAGUARO_P40_EXPERT` / `SAGUARO_HC_P40` / `SAGUARO_QKV_PACKED` env parses read
  ""/"false" as ON, unlike neighbouring atoi-style switches. Documented in SETTINGS.md; changing it is a
  behaviour change on a tree whose card verification is owed - left, correctly.
- **N4 (pr19's N1/N2)**: the VRAM copy gate and `kernel_exact` have no in-tree CPU test; the plan binds the card
  A/B, which is owed (FIX-REPORT's list item 4).
- **N6 (observation)**: the `SAGUARO_TSUM` + `SAGUARO_HC_P40` both-default-on interaction on the
  hyper-connection read (hc_p40 runs before the ts read, fused_gr.cu:2289-2291) is not in the CHANGELOG
  bullets; the plan-bound bullet text and the manager's P40 A/B (which sees the composed read) cover it.
- **N7 (this review's, trivial)**: `hip_auto_devices`' new print names only the first visible device's name and
  arch when several stay visible (`{d['name']}, {d['arch']}{', ...'}` - qfn_engine.py:4589); cosmetic only, the
  index list is right, and the line is a startup notice.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this
worktree - `ls` confirms neither path exists).

## GPU work left to the manager

The report's list stands (REPORT-int-1311d.md:111-131), plus FIX-REPORT.md's updated items: the CUDA 12.x engine
build (the real gate - nvcc 13.1 here cannot compile sm_60/61), `sm61_expert_grp_parity` both arms on the P40,
the HIP build, PR #19's bitwise A/B + VRAM-gate load line, PR #20's three kernels, PR #21's router fusion (+ N1's
optional T4 LFUSE byte-run), `SAGUARO_TSUM`'s P40 A/B (N6 visible there), issue #27's end-to-end check, the full
ctest, and UPDATE 4's AMD-box check of the new automatic-HIP iGPU hiding.

Conduct: no code edited; REVIEW-RESULT.md the only file written (committed by named path, force-added past the
shared exclude - never `git add -A`); the plan's test modules run one at a time, all CPU; no GPU, no engine, no
`nvidia-smi`; relative paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions
asked; scratch and logs under `scratch/r1311d-review2/`; no `Co-Authored-By` / `Claude-Session` / `Assisted-by`
lines in this review's commit.