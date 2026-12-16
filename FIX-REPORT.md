# FIX-REPORT - p1-hip-compat

The fix pass over REVIEW-RESULT.md (reviewed range 03991d8..f416d92): every FIX-FIRST finding fixed and committed, the cheap nits fixed or dispositioned, nothing else touched. Three commits - F1's fix, the F3 newlines, this report. No GPU used anywhere in this pass: no CUDA/HIP test binary, no engine, no nvidia-smi (not even a stub); every check below was CPU-only (gcc's preprocessor, the repo's own Python checks) inside the worktree, outputs under scratch/.

## F1 (major, blocking) - `cudaHostAllocPortable` remapped on the gfx906 path: FIXED, 2ddd3850dd

- What changed: `include/maya/hip_compat/cuda_runtime.h` - `cudaHostAllocPortable` moved out of the unconditional block into the `SAGUARO_HIP_GFX906` branch beside `cudaHostAllocDefault`/`Mapped` (now :144-150): gfx906 gets `#define cudaHostAllocPortable hipHostMallocPortable` (the deleted `strata_hip.h:55`'s spelling, re-read from `git show 06f64c6bc9:...` before the edit), the base `#else` branch keeps `hipHostAllocPortable` verbatim. Two lines added, one removed; no other name touched.
- Cross-check redone as the review asked, this time over ALL FIVE deleted files, not just the base `cuda_runtime.h`: `scratch/fixhip/crosscheck.py` extracts every `(name, value)` `#define` pair from the pre-merge `strata_hip.h`, `cuda_runtime.h`, `cublas_v2.h`, `math_constants.h`, `cuda_fp16.h` (159 pairs, whitespace-normalized) and checks each survives in the merged layer. Result: the only divergences are the three already-known-justified ones - the dropped self-`#define SAGUARO_HIP_GFX906 1` (CMake defines it for every source of that build, `engines/qfn/CMakeLists.txt`, as the merge commit documented) and the two `cudaMemcpyToSymbol`/`cudaMemcpyFromSymbol` parameter-name variants the reviewer himself found to expand token-identically to the base set's `__VA_ARGS__` macros. `cudaHostAllocPortable` was indeed the only value divergence, and it is now carried.
- Repo checks re-run, one at a time: `python3 tools/check_hip_compat.py` rc 0 (the SyntaxWarning is pre-existing), `python3 -m unittest tools.test_hip_compat` Ran 10, OK.

## F2 (minor) - the -E probe's coverage gap: FIXED (in scratch/, verified)

- What changed: `scratch/hipcompat-eq/probe_core.cu:49` now ORs `cudaHostAllocPortable` into the `cudaHostAlloc` flags (with a comment marking it as F2's name), and `probe.sh`'s before-gfx906 side reads the pre-merge copy rebuilt in `scratch/fixhip/old-inc/` from `git show 06f64c6bc9` (the original directory was deleted by the merge commit). Both files live under gitignored scratch/, so nothing to commit - the fix's substance is the F1 mapping plus the evidence below.
- Probe re-run, all three configs:
  - gfx906: before (pre-merge copy) vs after (fixed merged layer) - token stream identical (blank-normalized diff clean; the only raw differences are the probe's known 3 blank-line shifts from gcc's stdlib expansion). Expanded names on the gfx906 side, before and after: `hipHostMalloc`, `hipHostMallocCoherent`, `hipHostMallocDefault`, `hipHostMallocMapped` (x2), `hipHostMallocPortable`, `hipHostMallocWriteCombined` - the `hipHostMalloc*` spelling is back.
  - wave32 and wave64: preprocessed the SAME extended probe against the pre-fix header (`git show HEAD` before the F1 commit, in `scratch/fixhip/pre-inc/`) and against the fixed header - BYTE IDENTICAL for both, so the fix cannot perturb the non-gfx906 configs (the moved line's `#else` branch is text-identical).

## F3 (trivial) - trailing EOF newlines: FIXED, 8c1af4461d

- What changed: one byte per file - `include/maya/hip_compat/`'s `cuda_runtime.h` (ends `\r\n`, matching its whole-file CRLF and the pre-merge file's own `\r\n` ending), `intrinsics.hpp`, `cublas_v2.h`, `cuda_fp16.h`, `math_constants.h` (each `\n`, matching their pre-merge endings). Verified against `git show 06f64c6bc9`'s tail bytes before appending. `check_hip_compat.py` rc 0 re-run after; no preprocessor effect possible (EOF whitespace).

## F4 (trivial) - the one LF->CRLF line: NOT CHANGED (deliberate, noted for accuracy)

- `include/maya/hip_compat/cuda_runtime.h` is CRLF throughout (296 of 296 lines), preserved from the pre-merge file on purpose - the merge report documents "the merge keeps CRLF, the probe normalizes" and the review itself calls the line "harmless to the preprocessor". Converting only line 44 to LF would make the file mixed-ending, a new wart; converting the whole file would break the CRLF-preserving property the report claims and inflate the diff. The review asks only for a note: the report's "content-only" CRLF diff claim is therefore imprecise for that one line (it is a line-ending change on a line whose content is unchanged), and this report is the note.

## F5 (info) - gfx906 build now requires the repo root: NO CHANGE (accepted by the review)

- Intrinsic to the plan's one-layer goal (item 2: the shared layer lives at the repo root); the review says "Accepted, noted only". No action.

## GPU owed to the manager (nothing GPU was run in this fix pass)

The review adds no new GPU items, and neither fix here owes a card run beyond the gfx906 build itself (F1's mapping is only exercised by a HIP compile of the gfx906 config, which has never been compiled - REPORT §6.2). The manager owes, per REPORT-p1-hip-compat.md sections 5-6, unchanged plus the one sharpened item:

1. `hip_syntax_check.py`'s compiler pass on mortar (ROCm needed; the plan's HIP syntax check's real compiler).
2. The gfx906 branch's configure + build + tests on a gfx906 box - now including a compile of the `cudaHostAllocPortable` call sites (prefill.cpp, generate.cpp, verify.cpp, layer.cpp, peer_experts.cpp) against `hipHostMallocPortable`, which is exactly what F1 restored; before F1 they would have needed `hipHostAllocPortable` to exist in that box's ROCm.
3. The root HIP build + ctest on a ROCm box (wave32/wave64 paths; F1/F3 provably cannot change their preprocessed output, but the build itself was never run here).
4. The optional CUDA build (configure re-verified rc 0 both trees at f416d92832; a full compile remains optional).

## Run record

Unattended, no questions asked, no sub-agents. Relative paths only for every file read/written/listed; nothing outside the worktree touched; no `cd`, no `git stash`, no `pkill`/`pgrep -f`, no `git add -A` (all three commits named their paths). `serve/qfn_engine.py` untouched (no engine code changed; the F1 fix is a header macro). Only the plan-named test modules were run, one at a time (`tools/check_hip_compat.py`, `tools.test_hip_compat`), both CPU-only. scratch/ holds every temp file (crosscheck.py, the pre-merge header rebuilds, the probe outputs); scratch/ is gitignored and no commit touches it. Commits: 2ddd3850dd (F1+F2 evidence), 8c1af4461d (F3), this report. No attribution lines.