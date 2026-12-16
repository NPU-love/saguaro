# FIX-REPORT.md - p1-cuda-toolchains review fixes (REVIEW-RESULT.md, FIX-FIRST on 853922b1a1)

Every FIX-FIRST finding fixed and committed (M-1 `ca89ba0a9b`, M-2 `7af75509f9`); every nit fixed or, where fixing is not cheap or not allowed here, answered below. Four fix commits, each named-path; `FIX-REPORT.md` the only file written outside them. No GPU, no engine, no nvidia-smi anywhere: everything below is `cmake -P`, cmake configure (compiler identification only, nothing compiled), `cmake --build -- -n` dry runs, and shell checks, all under `scratch/`. No test module run - the plan names none.

## Finding -> what changed

### M-1 (correctness) - `all`/`all-major` expansion dropped every letter-suffixed arch - FIXED, `ca89ba0a9b`

`cmake/cuda_ptx.cmake:56-64` and its identical copy `engines/qfn/cmake/cuda_ptx.cmake`: the floor filter matched `^[0-9]+$` on the suffix-stripped base, so `90a` / `100a` / `120a` entries of `CMAKE_CUDA_ARCHITECTURES_ALL` were dropped from the expansion - the engines without their own filter (`maya`, `maya-ds4`, `maya-hy4`, which take `CMAKE_CUDA_ARCHITECTURES` directly) would lose the arch-specific images CMake's own `all` carried. Fixed exactly as the review prescribes: the filter now matches `^[0-9]+[a-z]?$` (the saguaro-ling filter's spelling, `CMakeLists.txt:1783`) and compares the extracted numeric base against `<floor>` (a string compare would call `100a` less than `60`). Both copies edited identically.

Verified (CPU-only, before/after in `scratch/fix-m1-*.log`):

- the reviewer's simulated toolkit list (`scratch/review/ptxall.cmake`): before, `all` -> `60;61;62;70;72;75;80;86;89;90;100;101;103;120;120-virtual` (the letter variants gone, reproducing the finding); after, `all` -> `60;61;62;70;72;75;80;86;89;90;90a;100;100a;101;103;120;120a;120-virtual`, `all-major` likewise;
- the named-list rule table (`scratch/review/ptxcheck.cmake`, the review's twelve cases incl. `90a`, `120a-virtual`, `75-real`, `native`, empty, idempotence): byte-identical before/after (`diff` clean) - the fix touches only the `all`/`all-major` path;
- the review's owed item 8, with this box's REAL toolkit list (`scratch/fix-verify/alllist/`, `cmake` + `enable_language(CUDA)` against `/usr/local/cuda-13.1/bin/nvcc`, compiler identification only - nothing compiled, no GPU): CUDA 13.1.115's `CMAKE_CUDA_ARCHITECTURES_ALL` is `50-real;52-real;53-real;60-real;61-real;62-real;70-real;72-real;75-real;80-real;86-real;87-real;89-real;90` (this CMake spells the pre-Blackwell entries `-real` and carries no letter-suffixed entries for this toolkit), and the fixed helper gives `all` -> `60-real;...;89-real;90;90-virtual`, `all-major` -> `60-real;70-real;80-real;90;90-virtual` - the `-real` entries kept exactly as before the fix (their base is numeric), the floor still left out the `<60` entries. The letter-drop case itself is only reproducible on a toolkit list that carries letter variants (a CUDA 12.x box's, or the reviewer's simulated one), so the simulated-list run above is its evidence; on this box the real-list run proves no regression.

### M-2 (plan item 2 coverage) - `tools/vision` (maya-vision) left out - FIXED, `7af75509f9`

`tools/vision/CMakeLists.txt`: the established three lines under `MAYA_VISION_CUDA`, before `add_subdirectory(${LLAMA_DIR} llama ...)` so the ggml-cuda sub-build inherits the list - guard on a defined non-empty `CMAKE_CUDA_ARCHITECTURES`, `include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/cuda_ptx.cmake)`, `maya_cuda_embed_ptx(... label maya-vision)` (this project's own STATUS speaker, as `tools/vision/lean.cmake`'s lines already are). The comment carries the sibling's rationale (concrete lists only - saguaro.py passes the engine's archs; `native`/`all` unresolvable with CUDA not yet enabled in this project), adapted to this tree. This is the second vision reader the review named: `saguaro.py`'s vision build hands `tools/vision` `-DCMAKE_CUDA_ARCHITECTURES` with the engine's concrete list, exactly as it does for `engines/qfn/tools/vision` (already covered by `ce00a96545`).

Verified (CPU-only, configure only, nothing compiled - `scratch/fix-verify/vision`, log `scratch/fix-verify/vision-configure.log`): `-DMAYA_VISION_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75;80;86;89;90;120` (the pinned `scratch/llama.cpp` as `LLAMA_DIR`) configures rc 0 with STATUS `maya-vision: PTX for sm_120 embedded (120-virtual): a card newer than this list JIT-compiles it`, and the entry provably reaches ggml-cuda: the pinned llama.cpp's own `12X -> 12Xa` replace logs `Replacing 120-virtual in CMAKE_CUDA_ARCHITECTURES with 120a-virtual` (final list `75;80;86;89;90;120a;120a-virtual`), and `build.ninja` carries the PTX-only form `--generate-code=arch=compute_120a,code=[compute_120a]` beside the combined `[compute_120a,sm_120a]` - 119 CUDA objects' worth of flags each. The real compile of maya-vision's ggml-cuda stays owed to the manager (item 9 below).

### N-1 (trailing newlines) - FIXED, `dbbe5a1d43`

Newline appended to `cmake/cuda_ptx.cmake`, `engines/qfn/cmake/cuda_ptx.cmake` and `tools/ci/build_matrix.sh`; whitespace-only (the diff shows the three last lines unchanged, the no-newline marker gone), `bash -n` still clean.

### N-2 (`min_arch`/`max_arch` ignoring letter-suffixed entries) - FIXED, `0cf7d1dcdb`

`tools/ci/build_matrix.sh:63-64`: both functions' sed now takes an optional letter run and an optional `-real`/`-virtual` suffix before the number (`s/^\([0-9]\+\)[a-z]*\(-\(real\|virtual\)\)\?$/\1/p`) - the same base the cmake helper strips - so `--archs-new "61a;70"` can no longer slip past the up-front CUDA-13/pre-Turing refusal, and `run_leg`'s target pick (saguaro-ling at 61+, maya-mm3 at 70+) sees suffixed entries too. Verified: `bash -n` clean; the functions on `61a;70` / `90-virtual` / `120a;120-virtual` / `75-real` (all now numeric) and `native` (still empty, as before - keywords were never numbers); and end to end, `--only new --archs-new "61a;70"` on this box's CUDA 13.1 now exits 64 with D-014's reason (`scratch/fix-n2.log`), where before the fix it passed the up-front check.

### N-3 (the no-checkout dry path unverified) - VERIFIED, no code change needed

The path the review called unproven now is proven: `bash tools/ci/build_matrix.sh --dry --only new --out scratch/fix-nc` (no `--llama-dir`, and `third_party/llama.cpp` is indeed absent on this tree) runs rc 0 - the warning at `build_matrix.sh:26-28` fires as worded, the configure carries `-DMAYA_NATIVE_EXPERTS=OFF` and keeps `SAGUARO_QFN=ON` for the dry run (`scratch/fix-nc/new/CMakeCache.txt`), and the `cmake --build -- -n` dry run completes 158 steps ending `Completed 'qfn_engine'` (`scratch/fix-nc-run.log`, `scratch/fix-nc/new-build.log`). Nothing compiled, nothing ran on a GPU. The script's comment states fact; no edit owed.

### N-4 (no committed test for `maya_cuda_embed_ptx`) - NOT DONE, deliberately

Writing `tools/test_cuda_ptx.py` is not a cheap nit: it is a new test module, and this run's rules allow running only the test modules the plan names - the plan (`PLAN-p1-cuda-toolchains.md`) names none - so a committed test could not be run or verified here, and an unverified test is worse than none. The review itself calls it "not blocking" and "the obvious follow-up"; it stays the report's open question 4, with the rule table now pinned by evidence in `scratch/review/ptxcheck.cmake` / `ptxall.cmake` (re-run clean after the M-1 fix) for whoever writes it.

### N-5 (the two helper copies hand-kept in step) - VERIFIED byte-identical; the identity check stays a follow-up

After both M-1 edits and the N-1 newlines: `diff cmake/cuda_ptx.cmake engines/qfn/cmake/cuda_ptx.cmake` clean - the copies are byte-identical at HEAD. An automated identity check (the report's open question 5) would touch CI or the test layout the plan does not name, so it is not done here; the diff is recorded in the M-1 and this commit's evidence.

### The review's observed-no-action note - LEFT AS IS, per the review

A list already ending `120a-virtual` still gains `120-virtual` (the generic image is the more portable one); `75-real` correctly gains `75-virtual`. The review called both harmless; no change made.

## What ran (all CPU-only, all under scratch/ or the worktree)

1. `cmake -P scratch/review/ptxall.cmake` and `scratch/review/ptxcheck.cmake` - before (M-1 reproduced) and after (M-1 fixed, rule table unchanged), logs `scratch/fix-m1-before.log`, `scratch/fix-m1-check-before.log`, `scratch/fix-m1-after.log`, `scratch/fix-m1-check-after.log`;
2. `cmake` configure of `scratch/fix-verify/alllist` with `/usr/local/cuda-13.1/bin/nvcc` (compiler identification only) - the review's owed item 8, log `scratch/fix-verify/alllist-run.log`;
3. `cmake` configure of `tools/vision` with `MAYA_VISION_CUDA=ON` and the engine's list shape - M-2, log `scratch/fix-verify/vision-configure.log`, flags counted from `scratch/fix-verify/vision/build.ninja`;
4. `bash -n` + direct function tests + `build_matrix.sh --only new --archs-new "61a;70"` (exits 64 before any cmake) - N-2, log `scratch/fix-n2.log`;
5. `build_matrix.sh --dry --only new --out scratch/fix-nc` - N-3, log `scratch/fix-nc-run.log` (real configure, 158-step `-n` dry build, rc 0);
6. `diff` of the two helper copies (N-5), `git diff --check`, `bash -n` after N-1.

No CUDA/HIP test binary, no engine, no nvidia-smi, nothing compiled (the two configures run nvcc's compiler identification only; the dry builds compile nothing).

## GPU work owed to the manager (nothing here ran on a card)

The report's seven items stand verbatim (REPORT-p1-cuda-toolchains.md): (1) the old leg's real compile on a 12.x box; (2) the full both-toolkit matrix; (3) the unknown-card JIT checks on sm_100+/sm_120 cards - the `90`-list ik2 build on an sm_100+ card is the one this change exists for; (4) saguaro-qfn's real sub-build compile incl. the w4a4 `120a-virtual` on an RTX 50 box; (5) strata-vision's real compile; (6) the sm_61-target compile carried from int-1310e; (7) a real build on an older CMake if a box has one. Added by the review: (9) maya-vision's real ggml-cuda compile with the PTX entry (M-2 is fixed and configure-verified here; the compile itself is a build). Of the review's additions, (8) - the CPU-only rule-table re-run with a real `CMAKE_CUDA_ARCHITECTURES_ALL` set - is DONE here (item 2 above). The manager's `python -m unittest discover -s tools` still stands to confirm the repo's CPU gates (no test module was run here; the plan names none).

Rules checked: PLAT-6 (ref/SPEC-saguaro.md:247 - D-014's two-toolchains rule, unchanged: both legs, compile-only), PLAT-1, CFG-7, BLD-1..3 (via D-028 - every number above from a fresh scratch dir), VER-5/VER-6 - none weakened; no test file touched by any of the four commits; `serve/qfn_engine.py` and every generated file untouched.