# FIX-REPORT.md - int-1311d fixes for REVIEW-RESULT.md (FIX-FIRST verdict)

Every finding of REVIEW-RESULT.md, one by one: what was changed, or why not. Two commits carry the fixes
(`a04d0265a4` the UPDATE 4 merge, `a79bebc664` the N5 report correction) plus this report's own commit.
All work CPU-only: no GPU, no CUDA/HIP test binary, no engine, no nvidia-smi. Tests: the plan-named modules
only, one at a time; logs under `scratch/int1311d-fix/`.

## FIX-FIRST (the verdict)

**Items 17/18/19 - UPDATE 4 missing in all three parts.** FIXED, in one merge (`a04d0265a4`).

- **17 (merge `saguaro/q1-hip-hide-igpu`, 8422aebebd):** merged; the branch tip is now an ancestor of HEAD
  (`git merge-base --is-ancestor 8422aebebd HEAD` passes). The merge auto-resolved clean - no conflict at any
  of the four files: `serve/qfn_engine.py`, `CMakeLists.txt` and `serve/server.py` are untouched on this tree
  since rc1 (2b17107757), the branch's base, so `git diff 8422aebebd HEAD -- serve/qfn_engine.py
  serve/test_pick_hip_devices.py CMakeLists.txt` is empty - the branch's content came in byte-for-byte.
  The CHANGELOG hunk merged without conflict too. `serve/test_pick_hip_devices.py` is now in the tree
  (39 lines, the branch's file verbatim).
  Note on the generator rule (the run instruction's "never edit serve/qfn_engine.py by hand"): no hand edit
  was made - git applied the branch's commit. The branch's change is a direct edit of the generated driver,
  which is this tree's standing practice because both the generator (`tools/saguaro/extract_qfn_engine.py`)
  and `engines/qfn/serve` are deleted here: `serve/qfn_engine.py` is now the source
  (`docs/DIVERGENCE.md:719-720`, item 2 of the removals list; as the int-1311b/c reviews and this review's
  line 101-103 recorded). `serve/server.py` is untouched and still byte-identical to the base.
- **18 (its CHANGELOG bullet in the 1.3.11 section):** carried by the merge; verified byte-identical to the
  branch's bullet (`diff` of the extracted lines empty) and placed where the branch placed it - the first
  bullet of the `### Saguaro 1.3.11 (unreleased)` section (CHANGELOG.md:24-29). The section now holds 19
  bullets (the review's 18 plus this one); the diff vs base stays pure insertions (`git diff --numstat
  df7ac3d323 HEAD -- CHANGELOG.md` = 68/0) and the 1.3.10 section is byte-identical on both sides
  (12995 bytes extracted the same way each side).
- **19 (run `serve/test_pick_hip_devices.py` after the merge):** RUN - **8 tests OK**, rc 0
  (`/opt/llm/saguaro/.venv/bin/python -m unittest -v serve.test_pick_hip_devices`; log
  `scratch/int1311d-fix/test_pick_hip_devices.log`). CPU-side only: it imports `pick_hip_devices` and runs
  the pure selection function over fake device dicts; no engine, no probe, no card.

**Item 8 (REPORT-int-1311d.md committed vs the plan's "untracked")** - the review ruled this a disclosed
deviation, not FIX-FIRST (the report's substance met; untracking belongs to the rc final commit;
`tools/test_repo_tidy.py`'s TASK test will flag it until then, as it flags the base's `REPORT-int-1311c.md`).
No change made, per that ruling.

## The review's re-run requests, done

The review's fix path ended "then re-run the three plan checks and this review's range". All re-run on the
post-merge tree, one at a time, all CPU:

| check | result |
|---|---|
| `tools/gen_env_switch_table.py --check` | rc 0 (log `scratch/int1311d-fix/gen_env_check.log`) |
| `nv_defaults_test` (built standalone `g++ -std=c++20 -Iengines/qfn/include`, as its CMake target; the binary and build log under `scratch/int1311d-fix/`) | **OK**, rc 0 - the six sm_61 rows still pinned |
| `tools/test_repeatable_switches.py` (`python -m unittest -v`) | **5 tests OK**, 3.4 s (log `scratch/int1311d-fix/repeatable.log`) |
| `serve/test_pick_hip_devices.py` (UPDATE 4) | **8 tests OK**, rc 0 (above) |

This review's range re-verified post-merge: no conflict markers in any tracked file
(`git grep -lE '^(<{7}|>{7}|={7})( |$)'` empty); the branch tip an ancestor (above); the CHANGELOG diff
pure insertions and the 1.3.10 section byte-identical (above); no `Co-Authored-By` / `Claude-Session` /
`Assisted-by` trailers on the merge commit or any commit this run made (the trailers `git log` finds in
`df7ac3d323..HEAD` are on the original pr19 contributor commits - pre-existing, history not rewritten);
the merge's whole delta over the review's HEAD is exactly the branch's four files
(`git diff --numstat 3f0bdc9dc1 HEAD` = CHANGELOG 5/0, CMakeLists 3/1, qfn_engine 9/3, test 39/0);
full range `df7ac3d323..HEAD` = 43 files, +3033/-414.

## The nits, one by one

- **N1 (pr21's, re-confirmed) - the gated combine's vec4 branch is not Pascal-exclusive under LFUSE and
  skips the scalar one's ZADD step (an exactly-zero element can differ in its sign bit, -0.0 vs +0.0, in the
  mixed-zero-signs corner).** NOT FIXED - not a code change the review asks for: the gated math is bitwise
  the same by construction, and the review's own remedy is "one LFUSE=1 byte-run on a T4 arm covers the
  non-Pascal path" - a GPU run, the manager's (listed below). No code edit can substitute for it.
- **N2 (pr25's M-1, the manager's call) - the p40 kernels dropped #16's per-group alignment insurance
  (byte-at-a-time fallback); a future unaligned placement would fault the Q5_K kernel or silently misread
  in Q6_K.** NOT FIXED - the review says pr25's review concurs it is not a cheap fix and "the manager rules
  whether to keep a check anyway". Adding the fallback back is a kernel change on a card-verified branch
  (bitwise claims pinned to a P40); doing it unattended, with no card to re-verify on, is exactly the kind
  of change the manager's call exists for. Today's placements are safe (256-byte slot rounding,
  `sm61_expert_grp.cuh:252`'s `down_off % 16` decline). Left as the review framed it.
- **N3 (pr25's L-2) - `SAGUARO_P40_EXPERT`'s parse reads ""/"1"/"false" as ON (same shape in
  `SAGUARO_HC_P40`, `SAGUARO_QKV_PACKED`), unlike the neighbouring switches' atoi-style semantics.** NOT
  FIXED - the review itself rules it "documented" (the SETTINGS.md rows say "`1` forces"; unset/empty
  default) and lists it as carried, none-blocking. Changing the parse would change the three switches'
  behaviour for odd values on a tree whose card verification is still owed - a semantics change, not a cheap
  nit fix. Left as documented.
- **N4 (pr19's N1/N2) - the VRAM copy gate (`generate.cpp:8850-8866`, :9447-9458) and `kernel_exact`
  (`q8_sm60.cuh:136-205`) have no in-tree CPU test.** NOT FIXED - the review: "pr19's review recommended a
  host-side pin ... and a `kernel_exact` case in `q8sm60_order_test` before merge; neither was added -
  noted, the card check is the gate the plan binds." Building a host-side pin means new test scaffolding
  around engine program code this tree has no CPU test target for, and the plan binds the card A/B
  (REPORT-int-1311d.md:120-121's arms), which is owed anyway (below). Not cheap; left for the manager's
  card check, as the review framed it.
- **N5 (trivial, report accuracy) - REPORT-int-1311d.md:35-36 says SETTINGS.md carries "10 rows" (the diff
  touches 11 lines); :28 lists `q8_sm60.cuh` among the files the merges "add" (it is modified, not added).**
  FIXED - commit `a79bebc664`, text-only: "10 rows" -> "11 rows" (re-verified first-hand: `git diff
  --numstat df7ac3d323 3f0bdc9dc1 -- docs/SETTINGS.md` = 11/2 - nine new rows plus the reworded
  `SAGUARO_SM61_DEFAULTS` and `--prefill-pipe` rows), and `q8_sm60.cuh` moved out of the added list with an
  explicit "(the seven added files; `q8_sm60.cuh` is modified, not added)" (re-verified: `git diff
  --name-status` A-list = attn_p40, expert_p40, hc_p40, resident_plan_body, router_p40, scores_p40, topk_p40
  - seven files, q8_sm60.cuh in the M-list). No code or tree behaviour touched.
- **N6 (observation, interaction) - on a P40 where both land by default (`SAGUARO_TSUM=1` and packed
  `SAGUARO_HC_P40`), the hyper-connection read takes `hc_p40_down/up` before the `ts` read, so the two
  default-on switches do not compose additively for that read; the CHANGELOG's #19/#25 bullets do not
  mention the interaction.** NOT FIXED - the review files it as an observation whose definitive check is the
  card A/B ("the card A/B covers P40 behaviour"), and the CHANGELOG bullets are plan-bound content (one
  bullet each, contributor credited, measured P40 numbers only) that an unattended edit would be rewriting
  on the release owner's behalf. Left to the manager's P40 A/B, which sees the composed behaviour anyway;
  flagged here so the manager can add a line at the rc2 write-up if the A/B shows anything.

## GPU work left to the manager (updated list)

The report's list (REPORT-int-1311d.md:111-130) stands, plus the UPDATE 4 item the review added - now that
the merge is carried:

1. The CUDA 12.x engine build (the real gate: nvcc 13.1 here cannot compile sm_60/61).
2. `sm61_expert_grp_parity` both arms on the P40.
3. The HIP build (resolves pr25's H-1 and the `expert_p40.cuh` compile).
4. PR #19's bitwise A/B + the VRAM gate's load line (also N4's card check).
5. PR #20's three kernels.
6. PR #21's router fusion, plus N1's optional LFUSE=1 byte-run on a T4 arm.
7. `SAGUARO_TSUM`'s P40 A/B - and N6's composed `SAGUARO_TSUM`+`SAGUARO_HC_P40` read is visible there.
8. Issue #27's end-to-end check.
9. The full ctest.
10. **UPDATE 4 (added by the review, now live):** the merged branch changes the automatic-HIP-start
    behaviour (`serve/qfn_engine.py`'s `pick_hip_devices`/`hip_auto_devices`, the `strata-device` build
    target in `CMakeLists.txt:2868-2870`). `serve/test_pick_hip_devices.py` is CPU-side and has been run
    (8 OK); the iGPU-hiding behaviour on a real Ryzen-APU-with-dGPU box is a card question the branch's own
    report owns - the manager's AMD box check.

## This run's conduct

Two fix commits plus this report's, each `git add`-ed by named path (never `git add -A`; FIX-REPORT.md
force-added past the shared `info/exclude` line 43 by named path - the house way the review itself recorded
for REVIEW-RESULT.md); no hand edit of `serve/qfn_engine.py` (the merge applied the branch's commit; the
generator and `engines/qfn/serve` are absent from this tree, `docs/DIVERGENCE.md:719-720`); the plan-named
test modules run one at a time, all CPU; no GPU, no engine, no nvidia-smi; relative paths only; no `cd`,
no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; scratch and logs under
`scratch/int1311d-fix/`; no `Co-Authored-By` / `Claude-Session` / `Assisted-by` lines.