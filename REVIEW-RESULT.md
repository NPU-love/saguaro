# REVIEW-RESULT - port-q8v70-turing (1.3.8, shortlist-138 §3, #9434)

VERDICT: MERGE

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` read-only against PLAN-port-q8v70-turing.md and
REPORT-port-q8v70-turing.md. The range is one commit (d6b47f7b18) touching one file: REPORT-port-q8v70-turing.md,
+112/-0. No source, build, doc or tool file changed; serve/qfn_engine.py untouched (the generated-file rule moot);
no lock, thread or stdout line added (no code). The report's verdict is DOES NOT APPLY / nothing ported, under the
plan's stop rule ("audit our tree at the cited file:line first; if it does not apply, say so in the report and stop").
The stop rule fired correctly, and every claim in the report checks out against the tree and the upstream PR.

## What was verified (all off-card, CPU only, no GPU command of any kind)

1. **The PR's subject is absent here - the stop rule's precondition.** grep for `q8_v70_kernel|q8_v70_on|
   STRATA_Q8_V70|q8_v70`: zero hits in the worktree (REPORT:21-24). `gh pr view/diff 9434 -R Niko1221/Strata`
   (scratch/pr9434.diff, scratch/pr9434_body.txt): open, +13/-10, title "[Engine] native_mmvq: STRATA_Q8_V70 also on
   Turing (sm_75)"; the code half is exactly +5/-5 in `engine/src/kernels/cuda/native_mmvq.cu` - the device guard
   widened to `__CUDA_ARCH__ != 700 && __CUDA_ARCH__ != 750` and `q8_v70_on` accepting `maj == 7 && (mnr == 0 ||
   mnr == 5)` - kernel body unchanged, opt-in since 2026-11-22 (first_commit 53f59c0640 per the register hunk), PR
   body claims ~2% decode on a Tesla T4 and a Quadro RTX 6000 with token ids unchanged, no default changes. The rest
   of the PR is docs (NVIDIA_V100.md, OLDER_GPUS.md, SETTINGS.md) and the settings-register entry - Strata-repo
   artifacts. Porting it here would mean writing the whole base kernel first: a new kernel, not a port of this diff.
   REPORT:7-17,21-24 accurate on every point.
2. **The audit question the plan asked (does our decode run 2-4-column dense Q8_0 GEMVs): yes, and Q8G already takes
   them on sm_75.** The verify window's dense projections run as multi-column MMVQ, ncols = the window's rows
   (kVerifyMaxT = 8, engines/qfn/include/strata/kernels/verify_kernels.hpp:22): mmvq_columns/native_mmvq at
   engines/qfn/src/core/verify.cpp:1320-1326,1745-1760,2882-2884; MTP drafts at engines/qfn/src/core/mtp.cpp:1213,
   :1346; heads at engines/qfn/src/core/mtp.cpp:1518 and engines/qfn/src/core/dflash2.cpp:612-615. A Q8_0 pack (ggml
   type 8) dispatches to native_q8_0_mmvq (engines/qfn/src/kernels/cuda/native_mmvq.cu:3342), whose order is packed
   planes, q8g_mmvq, small_mmvq (:3263-3270); the pair path defers to Q8G too (:3245). q8g_takes (:3054-3058) takes
   ncols 2..8 (MAX_NCOLS = 8, :832), g_multi_exact (default true, :1160), n_in % 32 == 0, n_out >= 2048
   (SAGUARO_SM75_Q8G_MIN_OUT), smem <= 48 KB (q8g_smem, :2990); q8g_on (:2997-3027) is ON by default on a 7.5 card
   since K1 (docs/DIVERGENCE.md QFN item 1, :500-510), `=0` turns it off, and the live T4 box pins `SAGUARO_SM75_Q8G=1`
   (tools/qfn_fit.py:131 T4_ENV). Bitwise machinery present (:2980-2983 comment, SAGUARO_SM75_Q8G_CHECK :3036-3052,
   engines/qfn/src/kernels/mmvq_multi_parity.cpp:211-282, q8_gemv_bench --ab). All line citations verified at the
   lines.
3. **The shape table's arithmetic is right.** The ten engine shapes (engines/qfn/src/kernels/q8_gemv_bench.cpp:31-36)
   were re-checked row by row against the two guards: every shape with n_out >= 2048 passes q8g_takes (the PR's own
   measured 6144->2560 at 4 cols: q8g_smem = 4*(6144 + 192*4) = 27,648 B <= 48 KB - the report's number is correct);
   the upstream guard (ncols 2..4, n_in a multiple of 1024 with nit 2..8, even n_out) fails on every shape except
   6144->2560, which Q8G already takes. The report's key claim - the only region the upstream kernel covers that Q8G
   does not is n_out < 2048 with ncols 2..4 - holds: under the upstream guard smem is bounded by 4*(8192+1024) =
   36,864 B and n_in % 1024 == 0 implies n_in % 32 == 0, so only the 2048 floor differs; and of the three engine
   shapes below 2048 (2560->512, 10240->320, 2560->640) none passes the upstream guard (two have n_in % 1024 = 512,
   one has nit = 10 > 8). A ported q8_v70_kernel would never fire on a call this engine makes: the +2% cannot
   manifest here. REPORT:42-63 accurate.
4. **Precedent and docs-half claims.** docs/DIVERGENCE.md QFN item 16 (:627-636) records exactly the rollback the
   report describes (pr/qfn-q8rows-sm75, no measurable gain, plus SAGUARO_SM75_Q8G_ROWS=4 not shipped), citing
   ref/PERF-LEDGER.md:337-344,359-379. docs/NVIDIA_V100.md, docs/OLDER_GPUS.md and terminal/data/settings-register.json
   do not exist in this tree (ls confirms); docs/SETTINGS.md:8-10 documents SAGUARO_* names (STRATA_* the earlier
   names), so there is no switch here to document. REPORT:65-72 accurate.
5. **Base disclosure.** The plan names v1.3.7-rc7; the tree's VERSION reads 1.3.7-rc1, tag v1.3.7-rc1 at da6bf91c61,
   branch saguaro/q1-rel-137 at cde67168cb (the slot-picture-saves review commit on top of the tag). The report
   discloses the mismatch (REPORT:3-4); verified as stated.
6. **Tests.** No module was touched, so the plan's "the touched module's tests" and the nvcc/hipcc -fsyntax-only checks
   have no subject - the report says so (REPORT:88-89); correct. The plan's one named off-card check,
   tools/check_non_linux.py, was run anyway as the report did: rc 0, "30 of 31 source(s) checked ... 1 skipped", the
   skip the pre-existing engines/qfn/src/core/mtp.cpp ggml.h note - the report's claim (REPORT:90-91) reproduces
   exactly (this review's log: scratch/check_non_linux_review.log).
7. **The manager's optional card confirmation is well-formed.** Target q8_gemv_bench exists
   (engines/qfn/CMakeLists.txt:2730-2732); `--cols`/`--ab` exist (q8_gemv_bench.cpp:6,61,65); arm A = Q8G off, arm B =
   Q8G forced on via native_q8_0_turing_tune (:166-176); the "(B = default kernel)" marker prints exactly when Q8G
   declines the shape (:179-180) - i.e. the three n_out < 2048 shapes - and the expected "bitwise equal" /
   "q8_gemv_bench: 0 shape/column count(s) differing" lines and rc 0 match the bench's prints and exit (:180-181,
   :190-191). REPORT:100-105 accurate. Left to the manager; nothing GPU was run or built here.

## Findings

None at nit level or above. Three INFO observations, none affecting the verdict:

- INFO-1: ref/PERF-LEDGER.md is cited at REPORT:67 but is not in this worktree - ref/ is excluded from git (shared
  info/exclude line 39 `ref/`) and the file is not physically present. The cited lines (337-344,359-379) match
  verbatim what docs/DIVERGENCE.md QFN item 16 itself cites, and the report attributes the claim to DIVERGENCE item 16
  first, so this is the house convention (DIVERGENCE.md:10-11: numbers quoted as written, nothing re-derived), not an
  independent unverifiable claim. The ledger lines can only be read on the live box.
- INFO-2: REPORT:30-31 ("every one of those lands in native_q8_0_mmvq") glosses the IL path: the verify dispatch
  checks g_mmvq_il() && native_mmvq_il_supported() first (engines/qfn/src/core/verify.cpp:1749-1757) and
  native_mmvq_il_supported accepts ggml type 8 when its row table is nonzero
  (engines/qfn/src/kernels/cuda/native_mmvq.cu:3722-3728). On sm_75 the Q8_0 IL rows exist only from the sm_61 table
  (SAGUARO_SM61_Q8IL) or a test's (:3704-3706 comment), so IL declines type 8 on a T4 and the claim holds on the card
  in question; even if IL took some calls, the verdict is unchanged (the PR's kernel is absent either way, and Q8G
  covers what reaches native_q8_0_mmvq).
- INFO-3: the report cites "docs/DIVERGENCE.md item 1" and "item 16" without the section name; DIVERGENCE.md numbers
  items per section (GLM/DS4/MM3/HY4/IK2/QFN/...). Both resolve to the QFN section's items
  (docs/DIVERGENCE.md:500, :627) and the context (Q8G is QFN) leaves no ambiguity.

## Compliance

- No paths outside the repo and no secrets in the committed file: the report's only path-like strings are relative
  repo paths and the Strata-repo filenames it says are absent (the scan's one "/data/" hit is the relative
  `terminal/data/settings-register.json` in prose, REPORT:71); no tokens or keys.
- Commit hygiene: d6b47f7b18 adds exactly the report file; no Co-Authored-By / Claude-Session / Assisted-by trailers
  in the commit message; working tree clean; PLAN-port-q8v70-turing.md and REVIEW-BRIEF.md remain untracked per the
  shared info/exclude (lines 1184, 41), the house way.
- Behaviour with the feature OFF: unchanged by construction - nothing was ported, no byte path touched.
- This review wrote and committed REVIEW-RESULT.md only (force-added past the shared info/exclude that names it at
  line 42, the house way); nothing else edited or committed; no GPU touched, no CUDA/HIP binary built or run; no
  sub-agents; no questions asked; relative paths only, no cd, no git stash, no git add -A; scratch files under
  scratch/ (scratch/pr9434.diff, scratch/pr9434_body.txt, scratch/check_non_linux_review.log).

## GPU tests left to the manager

Nothing is owed - no code changed. The report's optional on-card confirmation (<= 5 min, any T4/sm_75 box) stands as
written and verified well-formed above: `cmake --build build --target q8_gemv_bench`, then
`./build/q8_gemv_bench --cols 2,3,4 --ab`, expecting Q8G to take every n_out >= 2048 shape bitwise, the marker on the
three n_out < 2048 shapes, and "q8_gemv_bench: 0 shape/column count(s) differing" with rc 0.