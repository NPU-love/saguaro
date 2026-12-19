# REVIEW-RESULT - mu-11-host-halves (MU-11: the host halves of eleven QFN .cu kernels into backend-neutral .cpp)

MERGE-WITH-NITS

Read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (25 files, +579/-191:
eleven new `engines/qfn/src/kernels/*_host.cpp`, the eleven `.cu` host-half removals + accessor rewires,
`gr.hpp` +2, `CMakeLists.txt` +11, the report) against PLAN-mu-11-host-halves.md and
REPORT-mu-11-host-halves.md, with the plan's binding refs (ref/DESIGN-metal-unify.md MU-11,
ref/PLAN-migration.md P4 item 7, ref/DECISIONS-ken-metal-unify.md). Load-bearing claims re-verified in
this worktree, not taken on the report's word: the verbatim proof (re-run as a script), every moved
symbol's header declaration, the absence of dangling references in the eleven .cu, the iq_kernels /
native_mmvq / qsa_decode_attn exclusion reasons (read at the source), the CMakeLists seat, the fast-math
list, the backend-neutrality of rope_host.cpp's one float dependency, and the CPU ctest + engine relink
(commands and scratch/ below). No GPU, no engine, no `nvidia-smi`; the GPU list is the report's section 6
plus the items below, owed to the manager. The one judgment that sets the verdict is the cleanup (MU-11's
deletions) - finding 1; everything else is verified done.

## What the diff is

The host-only code of eleven QFN kernel files - everything that is not a `__global__`/`__device__` body or
a `<<<>>>` launch - moved verbatim into eleven new `engines/qfn/src/kernels/<name>_host.cpp`, each seated in
`strata_kernels` beside its .cu (CMakeLists.txt:832-868, inside the `if(SAGUARO_ENABLE_CUDA OR
SAGUARO_ENABLE_HIP)` gate at :776, one listing each, no duplicates). The .cu files keep the kernels and the
launch wrappers; their reads of the moved switches go through the accessors that already existed in the
public headers. The only code added beyond the moves is one getter (`gr_fp32_activations_enabled`,
gr.hpp:43 / gr_host.cpp:20) and the include scaffolding a standalone .cpp needs. The three Metal host copies
(`engines/qfn/metal/src/engine/{iq,mmvq,setup}_host.cpp`) are untouched - the cleanup, finding 1.

## Plan conformance

Every requirement the PLAN states, each done (commit) or not. The PLAN is a paragraph, not numbered items,
so the rows are its clauses; the binding refs it names (DESIGN MU-11, PLAN-migration P4 item 7) are folded
into the rows they qualify.

| # | Plan item | Status | Where |
|---|-----------|--------|-------|
| 1 | Move the host-only code (launch param choice, table setup, shape checks, dispatch - everything not a `__global__`/`__device__` body or `<<<>>>` launch) of iq_kernels / native_mmvq / gr / rope / (the others the design lists) into backend-neutral .cpp shared by CUDA, HIP, later Metal | done | 11 new `engines/qfn/src/kernels/*_host.cpp`, commits `5cf44a6e3e`..`472b2b0fca` (steps 1-11); iq_kernels and the rest of native_mmvq not moved because they are not verbatim-movable - verified at the source, finding 2 |
| 2 | Verbatim moves first, one commit per file | done | 11 named-path commits, one per file; verbatim re-proved here (`scratch/verbatim_check.py`: every non-comment non-include code line of all eleven .cpp is present in the base .cu; the only line not is the documented new getter) |
| 3 | "cleanup separate" - MU-11's deletions (DESIGN MU-11 / PLAN-migration P4 item 7: iq_host.cpp, mmvq_host.cpp, setup_host.cpp) | scoped out of this run by the plan's own "cleanup separate" as a separate Mac-gated phase; per-symbol work order mapped in REPORT §5; the three copies untouched | finding 1 - the one item that sets the verdict; the manager confirms the reading |
| 4 | Behaviour identical: CPU host build + ctest | done | re-run here: `make` rc 0 (no recompile, build current with HEAD), ctest 112/112 passed 0 failed (`scratch/review-ctest-cpu.log`, 40 s) |
| 5 | CUDA sm_75 build of saguaro-qfn (-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc) | done | strata_kernels (all eleven .cpp as CXX objects) + `libstrata_kernels.a` current with the final tree; full engine relinked rc 0 in the final state here (`scratch/review-build-engine.log`); the report's per-step + final logs checked (build-step1..11, build-final-engine, build-tests, build-newline) |
| 6 | The HIP syntax check tool if the tree has one | done | `tools/check_hip_compat.py` rc 0 re-run here (`scratch/review-hip-compat.log`; the SyntaxWarning is the tool's own, pre-existing); `tools/hip_syntax_check.py` `sources()` is `(REPO/"src").rglob("*.cu")` - top-level src/ only, engines/qfn out of its scope (verified at tools/hip_syntax_check.py:66-70), as the report says |
| 7 | No card runs | observed | no GPU binary, no engine, no `nvidia-smi` run here; the compile-only CUDA build touches no card; GPU tests listed for the manager below |
| 8 | REPORT: what moved, lines, expected conflicts with int-14e/int-14f and the P4 split branches | done | REPORT §2 (per-file moved-lines table; the 191/334/15 figures reconcile with the diff stat), §7 (conflicts); int-14e's three .cu files verified as named (native_mmvq, native_moe, native_router - none of its files is gr.hpp or any *_host.cpp) |
| 9 | Named paths, plain commit messages, no attribution lines, no push | done | no Co-Authored-By / Claude-Session / Assisted-by in any of the 13 commit messages; named-path adds; the branch has no upstream (not pushed) |

No row is un-done under the reading of item 3 set out in finding 1. No test file is touched by the diff, so
no test was turned from answered to refused and no assertion is weakened.

## Findings

### Blocking

None, under the reading of finding 1 below. The moves - the plan's primary verb - are complete, correct and
verified; the cleanup is the one item the manager must confirm, and it is Mac-gated whatever the reading.

### 1. The cleanup (MU-11's deletions) is not done - scoped out as a separate Mac-gated phase (the manager confirms; this is the item that sets the verdict)

The design's MU-11 row (ref/DESIGN-metal-unify.md:409) and PLAN-migration P4 item 7 (ref/PLAN-migration.md:266-267)
both list "Deletes iq_host.cpp, mmvq_host.cpp, setup_host.cpp" as part of MU-11. The coder did not do the
deletion (REPORT §1: "Did not: the cleanup"), mapping it per symbol instead (REPORT §5). Whether that is a
required item skipped in this run - FIX-FIRST under the brief's rule - or the separate phase the plan's
"cleanup separate" names - not a skip - is the judgment. My reading is the latter, for reasons that are
structural, not the coder's convenience:

- The plan's own words scope it. "Verbatim moves first, one commit per file, cleanup separate" is a
  sequencing clause: the moves first (done, one commit per file), the cleanup separate. The run's deliverable
  is the moves; the deletion is named as the separate thing.
- The deletion is Mac-gated and cannot be done or verified here. The three files are Metal-build sources
  (`engines/qfn/metal/src/engine/`, compiled only into the Metal build). Deleting them and keeping Metal
  working needs a Mac build, which this Linux host cannot run - the plan says "No card runs" and the design's
  own MU-11 card check is "build only (G0 on CUDA)", i.e. MU-11 is CUDA-verified, not Metal-verified. A
  FIX-FIRST here would demand work the coder cannot perform or check on this host.
- The coder did not skip it through neglect: REPORT §5 is a per-symbol work order (what each of the three
  copies' 37+69+99 definitions becomes), and its load-bearing claims check out where I could read them -
  iq_kernels.cu is SAGUARO_KGEO_TU with macro-dispatched host entry points (iq_kernels.cu:7, :7140-7172) and
  `Fmt<T>` carries `__device__ static float dot(...)` members (:750-793), so its host half is not
  verbatim-movable; native_mmvq's `validate_shape` is file-internal with ~30 in-file callers
  (native_mmvq.cu:1853) and the IL/packed paths carry `#if defined(__HIPCC__)` variants a once-compiled .cpp
  cannot express; the moved `native_mmvq_supported` has a single definition in the base (no HIP `#if` twin),
  so moving it is behaviour-safe.

If Ken reads the plan as requiring the deletion in this run, the verdict is FIX-FIRST and this finding is the
whole of it - but the coder would owe a Mac round to do it, not a Linux re-run. If - as I read it - "cleanup
separate" scopes the deletion as its own phase, the moves are this run's work and they are done. The manager
confirms which; the moves stand either way.

### 2. The "not moved" exclusions are correct - verified at the source, not taken on the report's word

The design names iq_kernels first; the coder did not move it. Verified: iq_kernels.cu is a
`SAGUARO_KGEO_TU` (compiled once per model shape, :7), its host entry points are generated through
`STRATA_IQ_KERNELS_API` / `SAGUARO_KGEO_ENTRY_POINTS` (:7140-7172), and gu_qk/d_qk read the file-internal
`Fmt<T>::qk` whose `Fmt<T>` template carries `__device__` members (:750-793) - a verbatim move to a
once-compiled host .cpp would drag the `__device__` dot members and the KGEO dispatch into a backend-neutral
TU. native_mmvq: only `native_mmvq_supported` moved (the type gate, single definition, no HIP variant - the
safe slice); the rest stays for the file-internal reasons above. qsa_decode_attn.cu: REPORT §2 gives the
HD/CHUNK reason; it is also a KGEO TU (`SAGUARO_KGEO_TU` :2, dispatched via `STRATA_QSA_DECODE_ATTN_API`
:1349,:1356) reading file-scope `HD`/`CHUNK` (:27,:32) - the report's reason is incomplete but the conclusion
(not verbatim-movable) is right. fused_gr.cu / prefill/gemm.cu / s2_expert_grouped.cu exclusions (launches,
cudaMemcpyToSymbol, cublas/cudaFree, KGEO) are consistent with what the plan excludes. These are the boundary
of "verbatim moves first", not work left undone.

### 3. Nits / observations (non-blocking)

- N1 (report wording, substance correct): REPORT §4's fast-math note says "none of the moved host code does
  floating-point arithmetic (integer/logic/getenv/atomic only)". Imprecise: rope_host.cpp's
  `build_rope_table_range` does double-precision float arithmetic (`std::pow`/`std::cos`/`std::sin`,
  rope_host.cpp:44-77). The conclusion ("no numerics surface changed on any path") still holds, and I
  checked why: rope.cu is NOT on strata_kernels' `--use_fast_math` list (CMakeLists.txt:1024-1037 lists the
  7 native_* files among the 11; rope.cu is not one of them), so the moved float code was compiled by nvcc's
  host path without fast-math and is now compiled by the host compiler without it - the same host compiler
  makes the same FMA-contraction choices under the same CMAKE_CXX_FLAGS, the only contractable expression
  (the YaRN-corrected `interp*(1-ramp)+extrap*ramp`) is one `fma` either way, and `rope_yarn_ramp`'s
  `__host__ __device__` qualifier is macro-gated to empty for plain host compilation
  (rope_scaling.hpp:40-44), which is what lets rope_host.cpp be a CXX object at all. The 7 fast-math files'
  moved code is integer/logic/getenv/atomic only (verified). Right claim, incomplete reason.
- N2 (record, disclosed by the coder): ctest is 112/112 here vs int-14d's recorded 105/105 (REPORT open
  question 3). The branch touches only engines/qfn + the report, and the top-level CPU build compiles no
  engines/qfn source (MAYA_ENABLE_CUDA/HIP both OFF in the cache), so the branch cannot have added tests -
  the gap is the configure (this run: -DMAYA_BUILD_TESTS=ON, no GPU options). 0 failures on either count.
  The manager's canonical CPU configure should reconcile the record.
- N3 (verification posture, disclosed): "Behaviour identical" is verified on this host structurally
  (verbatim moves, zero dangling references, every moved symbol declared in its public header, static-init
  order-independent) and by compilation (CUDA sm_75 build + engine relink) - not by execution. The
  runtime-exercising tests (gr_parity, shared_expert_parity, the ple/mmvq/qsa/gdn/router/indexer parity
  programs) need a card and are owed (REPORT §6). The CPU ctest is a regression guard, not a
  change-exerciser - none of the 112 compiles an engines/qfn source. That is the honest limit of a card-less
  host, and the report states it.
- N4 (point-in-time): REPORT §7 says int-14f "does not exist as a branch yet"; `saguaro/q1-int-14f` exists
  now (created after the report; it merges int-14e). Accurate when written; the manager's merge plan should
  now account for int-14f. int-14e's overlap is as the report describes (native_mmvq.cu, native_moe.cu,
  native_router.cu - verified; no P4 split branch or this branch's edit sites among int-14e's touched
  kernel files), so the hunk-level cleanliness claim is reasonable, though a post-merge re-verify of the
  moved regions is the cheap insurance the report itself recommends.

## Verification I ran (CPU-only; logs under scratch/)

- Verbatim proof, re-run independently (`scratch/verbatim_check.py`): every non-comment, non-include code
  line of all eleven new .cpp is present (trimmed) in the corresponding base .cu at dc22ce06. The only line
  not present is the documented new getter `gr_fp32_activations_enabled` (gr_host.cpp:20); the other
  apparent misses are the new files' `}  // namespace` scaffolding braces (structural, whitespace-only). The
  moved accessor bodies are byte-identical (e.g. native_moe.cu base :172-173 == native_moe_host.cpp:14-15).
- Dangling references: grepped each of the eleven .cu for every moved symbol - zero direct references to the
  moved state remain (the five `enabled` atomics, the rope config, the gr/shared_expert/ple path switches,
  `native_mmvq_supported`); the only cross-TU reads are through the declared accessors (gr.cu:365-366,433,471,488;
  native_rope.cu:193 `rope_table_enabled()`; shared_expert.cu/ple.cu `native_mmvq_supported`). Non-moved
  helpers are intact (`no_multi_gr` gr.cu:420, `same_scaling` native_rope.cu:178).
- Header declarations: every moved function is declared in the public header its .cpp includes (mrope.hpp:86,
  rope.hpp:47-61, rope_scaling.hpp:190-191, native_rope.hpp:6-7, native_mmvq.hpp:171, shared_expert.hpp:26-27,49,
  ple.hpp:35-42,115, gr.hpp:31-43,80, native_moe/gdn/router/qsa/qsa_indexer .hpp) - the declarations pre-date
  the move (only gr.hpp changed, +the new getter), so callers resolve exactly as before.
- CMakeLists: the eleven .cpp are each listed once (grep count 1 each), inside the
  `if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` gate (CMakeLists.txt:776) in the `strata_kernels` source
  list (:823+); no other target references them.
- Backend-neutrality: rope_host.cpp's one float dependency, `rope_yarn_ramp`, is
  `STRATA_ROPE_SCALING_HD`-qualified, which is `__host__ __device__` only under `__CUDACC__`/`__HIPCC__` and
  empty otherwise (rope_scaling.hpp:40-44) - so the .cpp compiles as plain C++20 even in the CUDA build, as
  the report claims (it built as a CXX object; `scratch/build-newline.log`).
- Builds/tests (one at a time, CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch): top-level CPU `make` rc 0 with no
  recompile (build current with HEAD); `ctest` 112/112 passed 0 failed (`scratch/review-ctest-cpu.log`);
  engine `make strata` rc 0 in the final state - relink only, zero compiler invocations
  (`scratch/review-build-engine.log`; saguaro-qfn now current); `tools/check_hip_compat.py` rc 0
  (`scratch/review-hip-compat.log`). The report's CUDA build logs (build-step1..11, build-final-engine,
  build-tests, build-newline) were checked: rc 0, and the edited .cu / new .cpp object timestamps are current
  with the final tree.
- No test file is touched by the diff (file list: engines/qfn kernels + gr.hpp + CMakeLists + the report) -
  nothing answered-to-refused, nothing weakened. No generated file / serve/ touched (so no qfn_engine.py
  generator route). No secrets, no absolute/out-of-repo paths in any added code line; the only getenv in the
  moved code is the pre-existing SAGUARO_ROPE_TABLE feature flag (native_rope_host.cpp:24). No stdout/stderr,
  no locks, no threads in the moved code (the five `enabled` switches are relaxed atomics; the plain bools are
  startup-write-then-read, as in the base).

## Rules checked

Rules checked: none touched. This is a kernel host-code refactor: the diff changes no SPEC rule's behaviour,
touches no spec.lock, and the brief's plans/arch-next/SPEC-saguaro.md is absent from this worktree (the only
rule-shaped artefacts in the tree are spec.lock and tools/review_lint.py, neither touched here).

## GPU / other-host work owed to the manager (none run here)

Carried from REPORT §6, unchanged by this review, plus the reconciliations above: the engine's HIP builds
(SAGUARO_HIP_GFX906 gfx906 and SAGUARO_ENABLE_HIP wave32) over the eleven edited .cu + eleven new .cpp -
the .cpp are plain host C++20 and the .cu edits are definition removals + accessor calls, so the HIP risk is
structurally nil, but the builds are the gate, and no in-tree tool syntax-checks engines/qfn's HIP path
(tools/hip_syntax_check.py is top-level src/ only); G0 on a CUDA card (the sm_75 build is done here, the G0
run is owed); the engine parity suite on a card (gr_parity, shared_expert_parity, the ple/mmvq/qsa/gdn/router/
indexer parity programs - all compiled here, none run); and, if/when the cleanup (finding 1) runs, the Metal
build + a Mac gate round (the copies are untouched, so today's Metal build is byte-unchanged by this branch).