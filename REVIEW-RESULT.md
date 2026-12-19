# REVIEW-RESULT - p4-unit-11: MERGE-WITH-NITS

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff e4bfb933b6ebcb28fc51a88721599975aa987e8b..HEAD` (3 commits: the move 0fe613283, the MOVED entry 1e8dd2500, the report 9edcbcd42; 7 files, +382/-88) against PLAN-p4-unit-11.md and REPORT-p4-unit-11.md. Load-bearing claims re-verified first-hand, not taken on the report's word. No code edited; this file is the only file written.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree).

## What the change is

The map's M11 leaf, R24: `load_control_vectors` (the control vector's GGUF loader, a free host function at generate.cpp file scope, base 2634-2715) moved verbatim into `engines/qfn/src/model/control_vectors.cpp` as `strata::model`, with the file-local `const Options&` parameter replaced by the explicit `CvecState` struct (five cvec fields by const reference, the unit-3 GroupPolicy precedent). Call site qualified in place. New CMake host library `strata_model` (unconditional) linked into the strata target (GPU-gated) and added to the Metal host list. `gen_region_map.py`'s MOVED dict takes R24 (separate commit, unit-8/10/12 pattern).

## Re-verification (each claim checked, not trusted)

- **Verbatim**: independently re-diffed - base `generate.cpp` 2634-2715 (82 lines) with the two disclosed rewrites (the signature `const Options& o` -> `const CvecState& st`, and `o.cvec_*` -> `st.cvec_*`) applied is byte-identical to the moved body (control_vectors.cpp:21-102). The 13 `st.cvec_*` occurrences (files x1, first x2, last x3, mode x6, single x1) match the report's count. No other rewrite in the body.
- **CPU build + ctest (the plan's named checks, re-run here)**: `cmake --build scratch/build-u11` - "ninja: no work to do" (the coder's build is at HEAD; its post-move log shows exactly 2 steps, control_vectors.cpp + libstrata_model.a, zero warnings). `ctest --test-dir scratch/build-u11 -j4` re-run: 136 passed, 4 GPU-gated skips (the same set), 3 failed = the known host pair (pool_tasks_test #113 Timeout + pool_cores_test #130 Failed, one for one with the coder's baseline and post logs - both "99% tests passed, 2 tests failed out of 143", verified) + platform_numa_test #58, which I re-ran alone: passes (the host memory-drift flake of the unit-8 O1 / unit-13 class, not this change's). The moved TU compiles CPU-only (the library is unconditional) and the suite result is the baseline's.
- **CUDA sm_75 build (build-only)**: `scratch/build-cuda-u11/saguaro-qfn` present, 117,544,960 bytes (matches the report to the byte), build log ends `[207/208] Linking CXX executable saguaro-qfn`; the binary was never executed - GPU rule kept. The link resolves `strata::model::load_control_vectors` and `cvec_upload`, proving the wiring.
- **Launch-order substitute arms**: the launch-trace test does not exist in this tree (re-verified, 0 matches over tests/, engines/qfn/tests/, serve/, tools/ - same as units 1-10). The arms hold: the moved body's only device call is `strata::kernels::cvec_upload` (control_vectors.cpp:84), verbatim, same position and arguments; the call site is the same statement at generate.cpp:5778 (struct construction 5777, 3-line comment 5774-5776, all as the report says) where the unqualified call stood (old 5856); no kernel source, flag or kernel-target input changed (the diff touches no kernel); the "before session_init" ordering comment (5769) and the slot_rope_enable/ple_set_native_postops lines (5767/5768) are untouched.
- **gen_region_map**: `python3 tools/gen_region_map.py --check` re-run here: rc 0, R24 resolved at def@21 range 21-102 (moved: engines/qfn/src/model/control_vectors.cpp) - the MOVED entry does its job. (The tool's own 26-test module is not plan-named; not re-run.)
- **Merge simulations re-run here**: `git merge-tree --write-tree HEAD <branch>` vs the current tips - unit-8 (9f3ca0bd4, matches): CONFLICT in engines/qfn/CMakeLists.txt, generate.cpp, tools/gen_region_map.py (the report's surfaces 1-3); unit-10 (529851491, matches): gen_region_map.py only (surface 1); unit-12: CMakeLists.txt, metal/CMakeLists.txt, generate.cpp, gen_region_map.py (surfaces 1-4). All four are the disclosed benign append/union surfaces. Info: unit-12's tip has since moved (34ef953f2 -> 0056e718e) and unit-13's (base -> 742c6c5bc; it landed after the report), so the report's section-6 table was accurate at its tips - integration should re-simulate at the then-current tips.
- **Feature-OFF unchanged**: the loader runs only inside `if (!o.cvec_files.empty())` (generate.cpp:5772), the guard and its body's behaviour are unchanged (byte-identical callee); the only other build change is an extra static library on the strata link list - no behaviour path changes with the feature off.
- **Locks/threads/stdout**: the moved body carries no lock, no thread, no stdout (the two stderr fprintfs are verbatim); no interleaving surface added.
- **Generated file**: serve/qfn_engine.py, engines/qfn/serve/server.py, wire/, tuning/ - 0-line diffs (diff stat: 7 files, none generated); the extract tool is not owed.
- **Tests**: no test file in the diff; nothing weakened, answered-to-refused or assertion-weakened anywhere in the change.
- **Hygiene**: no attribution lines in any of the 3 commit messages (grep clean); named-path adds (move commit the 5 files, MOVED commit the 1 file); no out-of-repo paths or secrets in the code diff (the /opt/rocm, /usr/local/cuda mentions are the report's environment notes, not code); no conflict markers in the diff (the `====` hits in generate.cpp are pre-existing comment rules).

## Plan conformance

| # | PLAN item | status |
|---|---|---|
| 1 | Read the map's section 7 "Unit 11"; locate R24 by symbol (the map's line numbers are the map's base) | done - report section 1; re-verified: the map's 2568-2651 sits at int-14f 2630-2715 (doc comment 2630-2633 + function 2634-2715), function found by symbol |
| 2 | Touch ONLY the unit's region and its new files | done, with the one disclosed addition below (the R24 MOVED entry) - it is about this unit's own anchor (R24), follows the unit-8/10/12 pattern, restores `gen_region_map.py --check` to rc 0, and is isolated in its own commit (1e8dd2500) the report offers to defer; the CMake/Metal wiring is the move's necessary machinery, not another unit's region |
| 3 | One verbatim move commit (header + namespace strata::<dir>), call sites unchanged, separate from any cleanup | done - 0fe613283, namespace strata::model, verbatim re-verified byte-identical here; the call site is the same statement in the same position with the same other arguments, only the callee qualified and the five Options fields gathered into the struct - the house reading of "call sites unchanged" (units 3-7's precedent); no cleanup mixed in (the "main()" wording nit is queued, report 7.9-analogue) |
| 4 | Behaviour identical: CPU build + ctest | done - baseline + post one for one (143 tests, 99%, the same 2 host-env failures, the same 4 GPU skips; logs verified; my own ctest re-run matches, the #58 flake passing on re-run) |
| 5 | The launch-order check p4-unit-1 used | done as adapted and disclosed (report section 4): the launch-trace test does not exist in this tree (re-verified, 0 matches - units 1-10 re-verified the same); the substitute arms all hold (above) |
| 6 | CUDA sm_75 build of saguaro-qfn (-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc) | done, build-only - binary present at the reported size, link resolves the moved symbols; never executed (GPU rule) |
| 7 | The HIP syntax check | done per the brief's GPU-owed road: owed to the manager, listed not run (report section 5.2): no hipcc/hipify-clang/hipconfig and no /opt/rocm on this host, and tools/hip_syntax_check.py needs a ROCm install (--rocm) - the check is unrunnable here, and the brief's GPU-owed mechanism ("leave GPU tests to the manager, list them in your REPORT") is exactly what the report does; units 8/10/12/13 passed the same arm to the manager the same way (their reports are in this history). Not a coder skip: nothing on this host could run it. See N3 for the one substitute the report did not run |
| 8 | REPORT-p4-unit-11.md: regions moved, lines, expected conflicts with units 8-13 | done - sections 2, 6; the conflict surfaces re-simulated here match (unit-8 3 files, unit-10 1, unit-12 4); the report's line citations spot-checked and correct (2631-2633, 5774-5778, 33,427 -> 33,349) |
| 9 | Named paths, plain commit messages, no attribution lines, no push | done - verified |

No required item is missing or deferred by the coder: the HIP syntax check is environmentally owed to the manager and listed (item 7), which is the brief's own GPU-owed road, not a skipped item. No test changed from answered to refused/fails; no assertion weakened.

## Findings by severity

**FIX-FIRST**: none.

**Nits (no action owed to merge):**

- N1: `engines/qfn/include/strata/model/control_vectors.hpp` lacks the EOF newline ("\ No newline at end of file") - a new file; the tree's missing-EOF files are pre-existing (826 tree-wide per unit-7's report) and a dedicated pass is the right vehicle, but a new file could have shipped with it.
- N2: report section 4.3 cites "cvec.cu:107" - the file is engines/qfn/src/kernels/cuda/cvec.cu (the definition is at 107-108, verified); the path omits the `cuda/` directory. Report-level only; no code impact.
- N3: unlike units 8/10/12/13, the report did not run `tools/check_hip_compat.py` as its HIP-arm substitute. Inert here: I verified the two new files carry zero CUDA-shaped names (grep rc 1), which is the only thing the check looks for, so it would pass trivially. The report's actual substitute (the same host code built clean under g++ and nvcc sm_75) is sound.
- N4 (info, not this branch's): unit-12's and unit-13's tips moved after the report was written (0056e718e / 742c6c5bc vs 34ef953f2 / base), so section 6's table is accurate at its tips but integration should re-simulate at the then-current tips; unit-13's landed work (split_search) touches generate.cpp regions disjoint from R24, and its report independently simulated against unit-11's move commit (clean, the include-slot union).
- N5 (observation, not owed): no test arm pins the moved loader itself (units 3-7 added test arms for their moves; this plan asked for none, and the move is verbatim - cvec_parity covers the kernel, not the loader). A next-cleanup candidate at most.

## GPU work owed to the manager (listed by the report, not run here)

Report section 5: the HIP/Metal/gfx906-compat/Windows-clang-cl builds with the moved file; the HIP syntax check (item 7 above); G0 on the CUDA/HIP arms; an engine run with --cvec-dir on a card; the host-env pair's card-side status. Nothing GPU was run in this review: the CUDA build is the coder's build-only artefact, verified present and unexecuted; my re-runs were the CPU build (no-op), ctest (CPU), gen_region_map --check (read-only) and git merge-tree (read-only).

## Rules checked in this review

No GPU binary run, no engine, no nvidia-smi; worktree containment (relative paths only; my scratch files under scratch/ - review-*.txt, review-ctest.log); the plan's named checks run one at a time; no code edited (REVIEW-RESULT.md only); no sub-agents; no questions asked; no cd, no git stash, no pkill -f/pgrep -f; tools/review_lint.py run on this file before committing.