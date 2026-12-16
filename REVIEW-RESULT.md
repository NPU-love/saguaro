# REVIEW-RESULT - p1-hip-compat (pass 2)

MERGE-WITH-NITS

Second pass over `git diff 03991d8..HEAD` (HEAD c4bfdb99b3; 7 commits: the four plan steps 06f64c6bc9 /
21594d7ad6 / 6abcd9de1c / f416d92832, then the fix pass 2ddd3850dd F1 / 8c1af4461d F3 / c4bfdb99b3 FIX-REPORT)
against PLAN-p1-hip-compat.md, REPORT-p1-hip-compat.md and FIX-REPORT.md. Read-only; REVIEW-RESULT.md is the
only file written and committed. The first pass (its content was this file's previous, never-committed working
tree) was FIX-FIRST on F1 - `cudaHostAllocPortable` remapped on the gfx906 path; F1 is fixed (2ddd3850dd) and
re-verified here, F3's trailing newlines are fixed (8c1af4461d, one nit below), F2/F4/F5 carry the dispositions
the fix pass states. No new correctness finding: every leg was re-verified in-worktree this pass with the
reviewer's own probe TU and scripts (scratch/review2/, gitignored), not trusted from the messages. No GPU used:
no CUDA/HIP test binary, no engine, no nvidia-smi; both configures were given explicit archs so no card is ever
queried (the top level's `native` default would have).

## Findings by severity

No major, no minor. Four INFOs, none blocking, no action required before merge.

### INFO-1 (nit, fix-pass accuracy) - F3's cuda_runtime.h restoration left a CR CR LF EOF ending

`include/maya/hip_compat/cuda_runtime.h` ends (tail bytes `22 0d 0d 0a`) with `#include "intrinsics.hpp"`
followed by CR CR LF. The pre-merge file (03991d8) ended `22 0d 0a` (CRLF). The merge (21594d7ad6) dropped the
final LF, leaving a dangling CR (2ddd3850dd's tail was `22 0d`); F3 (8c1af4461d) then appended `\r\n` - two
bytes - to a file that already ended in CR, so the result is CR CR LF, not the pre-merge CRLF (restoring it
exactly needed one byte: append `\n`). FIX-REPORT.md:20's "one byte per file" and "ends `\r\n`, matching ...
the pre-merge file's own `\r\n` ending" are therefore inaccurate for this file (the other four files got exactly
one byte each, correctly). Zero functional impact: CR is whitespace to the preprocessor - my -E probe at HEAD
gives wave32/wave64 byte-identical and gfx906 token-identical (scratch/review2/verify.py), and
`tools/check_hip_compat.py` is rc 0 at HEAD. Optional one-byte cleanup (drop the extra CR); not owed.

### INFO-2 (nit, report accuracy) - REPORT's "23 new pairs" is now 24

REPORT-p1-hip-compat.md:192-195 claims "the 23 new pairs are exactly the gfx906 set's variants from
strata_hip.h". That was true when written (6abcd9de1c, pre-F1). At HEAD the merged cuda_runtime.h carries 24
new (name, value) `#define` pairs vs the base - the 24th is `cudaHostAllocPortable hipHostMallocPortable`, the
very name F1 restored (verified: pre-F1 merged file 23 new pairs, post-F1 24, the delta exactly that pair).
The substance holds and I re-verified it independently: all 24 new pairs are strata_hip.h variants (same
name+args+value), and all 123 pre-merge base pairs survive with identical values (none lost, none changed).
The count in the report is stale by one; no action owed.

### INFO-3 (context) - `git diff --check` is not clean over the range, by the file's pre-existing CRLF format

`git diff --check 03991d8..HEAD` reports "trailing whitespace" on every added line of
`include/maya/hip_compat/cuda_runtime.h` - those are the CRs of the file's CRLF line endings. The base file was
already CRLF at 03991d8 (`file`: "with CRLF, LF line terminators" - 295 CRLF lines + the one LF line), it is
the tree's only CRLF source file, the merge preserved CRLF deliberately (REPORT:202-203, :248-249), no
.gitattributes rule covers it (`git check-attr` unspecified) and no repo gate runs diff --check (no hooks, no
CI reference). Not a regression and not chargeable to this change; noted so the manager is not surprised by the
non-clean diff --check.

### INFO-4 (disposition confirmed) - F4's one LF->CRLF line

The base file had exactly one LF-only content line (03991d8's cuda_runtime.h:24,
`#define cudaDevAttrMaxThreadsPerMultiProcessor ...`), which the merge re-emitted as CRLF (HEAD :44).
FIX-REPORT.md:22-24's disposition - not changed, because converting it would make the file mixed-ending, and
the note stands for the report's "content-only" CRLF-diff claim - is sound and I verified it (base: one LF-only
content line; HEAD: zero). No action.

## The fix pass, verified

- F1 (2ddd3850dd) - CORRECT. `include/maya/hip_compat/cuda_runtime.h:147` now maps
  `cudaHostAllocPortable -> hipHostMallocPortable` inside the `SAGUARO_HIP_GFX906` branch beside
  Default/Mapped, and `:151` keeps the base `hipHostAllocPortable` in the `#else` (the diff moves the base line
  into the else, +2/-1, nothing else touched). The name is live on the gfx906 path
  (engines/qfn/src/prefill/prefill.cpp:1708,1791,2508,2659; engines/qfn/src/program/generate.cpp:2366,12350,
  12360,12510; engines/qfn/src/core/verify.cpp; layer.cpp; peer_experts.cpp - all re-grepped). My independent
  checks confirm the mapping is back on gfx906 and wave32/wave64 are untouched (below).
- F2 - the probe gap is closed: my own probe TU (scratch/review2/probe_core.cu:51-52) ORs `cudaHostAllocPortable`
  into the host-alloc flags; gfx906 preprocesses token-identically before/after with it included.
- F3 (8c1af4461d) - functionally fixed: all five merged headers end with a newline (tails re-checked with od);
  the four LF files got one byte each; cuda_runtime.h's restoration carries INFO-1's nit.
- F4 - disposition confirmed (INFO-4).
- F5 - accepted: the gfx906 build now takes the layer from the repo root
  (engines/qfn/CMakeLists.txt:313 `${CMAKE_CURRENT_SOURCE_DIR}/../../include/maya/hip_compat`, path arithmetic
  correct - engines/qfn/../.. is the repo root - with an EXISTS check at :314-317 mirroring the wave32 path's
  SAGUARO_HIP_COMPAT_DIR, engines/qfn/cmake/hip_backend.cmake:96-102). Intrinsic to the plan's one-layer goal.

## Independent re-verification (all CPU-only, inside the worktree, outputs under scratch/review2/)

Method: gcc's preprocessor with stub `<hip/*>`/`<hipblas/hipblas.h>` headers (no ROCm here, no compiler
frontend), my own probe TUs covering every name the two pre-merge sets differed on plus the gfx906 set's own
surface and the shared layer's extras, and a full macro-namespace (`gcc -E -dM`) diff per config. Pre-merge
sides rebuilt from git (03991d8's include/maya/hip_compat; 06f64c6bc9's deleted engines/qfn copy).

- gfx906 (`-DSAGUARO_HIP_GFX906=1 -D__HIP_PLATFORM_AMD__=1 -D__HIPCC__=1 -D__HIP_DEVICE_COMPILE__=1`):
  probe_core TOKENS IDENTICAL before/after (the raw diff is whitespace-only). Macro namespace: 0 lost, 0
  unexplained changed - the only two text-level divergences are the sanctioned `cudaMemcpyToSymbol` /
  `cudaMemcpyFromSymbol` parameter-name variants (strata's explicit `sym, src` vs the base `symbol, ...`
  `__VA_ARGS__` form), which expand token-identically for every valid (>= 3-arg) call, as probe_core's
  identical expansion proves; a 2-arg call would have been ill-formed before the merge too. 23 new macros,
  every one a pre-merge base-set define with the base value (the additive widening: the copy lacked
  cuda_runtime_api.h / cuda_profiler_api.h / cuda_bf16.h and the base-only names; REPORT:144-147, :281-285 -
  confirmed live: probe_extra preprocesses clean against the merged layer under gfx906 and fails to resolve
  cuda_runtime_api.h against the old copy). Deleted-file define survival: all 160 `#define`s of the five
  deleted files checked (159 + the self-define), divergences exactly the two sanctioned ones - the
  `SAGUARO_HIP_GFX906` self-define is supplied by CMake for every source of that build
  (engines/qfn/CMakeLists.txt:329 `add_compile_definitions` + :323 CUDA::cudart INTERFACE, both re-read).
- wave32 and wave64: probe_core AND probe_extra BYTE IDENTICAL before/after; macro namespaces identical
  (0 new, 0 lost, 0 changed). The feature-OFF (CUDA) path is untouched by construction: the headers are
  HIP-only and the only CMake change sits inside `if(SAGUARO_HIP_GFX906)` (engines/qfn/CMakeLists.txt:306).
- Text-level: the merged intrinsics.hpp gfx906 device branch is verbatim the deleted strata_hip.h device
  section (116 = 116 lines); the merged intrinsics.hpp `#else` branch is verbatim the base intrinsics.hpp
  (206 lines, `#pragma once` moved to the file top); the merged cublas_v2.h `#else` branch is verbatim the
  base cublas_v2.h (93 lines + the top `#pragma once`) and its gfx906 branch is the deleted qfn cublas_v2.h
  verbatim (its `strata_hip.h` include becoming the merged `cuda_runtime.h`); cuda_fp16.h and math_constants.h
  keep both sets. The inline functions (strata_host_alloc, strata_device_get_attribute, cudaInitDevice,
  cudaFuncGetName, both cudaGraphInstantiate overloads) match their pre-merge texts and are exercised by
  probe_core.
- The repo's own HIP syntax check, re-run one at a time: `tools/check_hip_compat.py` rc 0 (its SyntaxWarning
  is pre-existing - the file is untouched by this diff), `tools.test_hip_compat` Ran 10, OK.
- Item 4's configures, re-run by the reviewer (configure only, explicit archs, no build):
  `cmake -S engines/qfn -B scratch/review2/qfn-cuda-cfg -DSAGUARO_ENABLE_CUDA=ON ...` -> "Strata: CUDA
  enabled, arch 120", rc 0; `cmake -S . -B scratch/review2/top-cuda-cfg -DMAYA_ENABLE_CUDA=ON
  -DCMAKE_CUDA_ARCHITECTURES=80 ...` -> "Saguaro: CUDA enabled, arch 80", rc 0 - both matching REPORT:216-221.
  Both parse the edited gfx906 block (its `find_package(hip)` runtime needs a ROCm host - owed to the manager).
- Inventory completeness (item 1), swept independently: the only files outside the merged layer and
  include/maya/sycl_compat/ carrying `#define cuda*` are engines/qfn/include/strata/core/guarded_waits.hpp
  (the wait-guard remap on both backends) and engines/qfn/include/strata/hip_qfn_post.h (the WDDM
  cudaMemGetInfo remap, `#undef`+redefine, map-independent) - both listed and kept with reasons
  (REPORT:57-62, :72-73); src/ds4/ds4_peer_cuda_compat.cuh is the reverse direction (REPORT:69-71). The
  deleted copy's directory is gone from the tree (engines/qfn/include/strata/platform/ has no hip_compat),
  engines/ holds only qfn, and no live reference to the deleted path remains (only the new headers' history
  comments).

## Plan conformance (binding)

No PLAN-UPDATE or RCA exists (none on disk, none in git history), so the binding items are the plan's four plus
the report requirement:

| plan item | status |
|---|---|
| 1. find every CUDA->HIP shim, list with file:line | DONE - 06f64c6bc9 (REPORT section 1); completeness re-swept independently (above) |
| 2. merge into ONE header every engine includes; delete the copies | DONE - 21594d7ad6. The plan's example path (src/gpu/hip_compat.h) is not usable literally - the interception mechanism needs the file NAMES cuda_runtime.h / cublas_v2.h / cuda_fp16.h / math_constants.h on the include path - so "one header" landed as one layer in one directory (include/maya/hip_compat/) with one entry per include name, taken by the root HIP build (force-include, cmake/hip_backend.cmake:141-145), qfn's wave32 build (force-include, engines/qfn/cmake/hip_backend.cmake:145-155) and    qfn's gfx906 build (include path, engines/qfn/CMakeLists.txt:313-329); the qfn copy is deleted. The deviation from the example path is disclosed (REPORT:86-89) and sound |
| 3. no behaviour change: same calls, via the repo's HIP syntax check (no ROCm here) | DONE - 6abcd9de1c (REPORT section 3); re-verified independently above (check_hip_compat rc 0, test_hip_compat 10 OK, -E probe byte/token-identical all three configs). The plan's "2 representative .cu files" cannot be preprocessed without ROCm/nvcc (their engine/toolkit includes cannot be satisfied); the plan's stated alternative - explain why only names moved, using the repo's HIP syntax check - is what the report does, and the probe covers the same four entries and call surface |
| 4. CUDA configure still passes | DONE - f416d92832 (REPORT section 4); both configures re-run by the reviewer, rc 0, messages matching |
| REPORT maps 1-4 to commits, "Rules checked" | DONE - REPORT's step->commit map (:287-294, all four shas verified against git) and section 5 (:228-249) |

No required item is missing or deferred by the coder. No test changed from "answered" to "refused/fails" and no
assertion was weakened (REVIEW-BRIEF.md:12): the only test-file change in the diff is a comment repoint
(engines/qfn/tests/core/device_error_test.cpp:5-7); tools/check_hip_compat.py and tools/test_hip_compat.py are
untouched and pass; the merge adds no suite test (the -E probe is migration evidence in gitignored scratch/,
which is the right shape for a no-behaviour-change proof).

## Hygiene

- Locks / threads / stdout interleaving: not engaged - the diff is headers (macros and inline functions,
  compile-time), CMake and comments; no runtime code, no I/O, no concurrency surface.
- Generated file: serve/qfn_engine.py untouched (serve/ is not in the diff); the no-hand-edit rule owed
  nothing.
- No paths outside the repo in any code change (grep over the diff: no absolute paths; the CMake uses
  `${CMAKE_CURRENT_SOURCE_DIR}`-relative paths). The REPORT's one absolute path, /usr/local/cuda/bin/nvcc
  (REPORT:211, :241-243), is a toolchain probe of the same kind as `which cmake`, disclosed; my configure
  re-runs used the same.
- No secrets (scan over the diff: the only hits are the words "token"/"token stream" in prose).
- Commit structure: each numbered plan item is one commit, matching the report's map; the fix pass is three
  named-path commits (F1, F3, FIX-REPORT); no `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by
  lines (grep over the range's bodies: 0); no git stash.
- REVIEW-RESULT.md is tracked and not ignore-excluded (plain `git add`; PLAN-p1-hip-compat.md is the ignored
  untracked agent file, the house pattern).

## Rules checked

Rules checked: none touched. (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are not on this branch -
verified absent - so no SPEC rule ids apply and the lint could not be run; this review is written to satisfy
its shape: verdict line first, findings by severity, the plan-conformance table with every item marked, and
this line.)

## GPU work owed to the manager (none was run here)

REPORT section 6 / FIX-REPORT's list stands verbatim, nothing retracted:

1. `tools/hip_syntax_check.py`'s compiler pass on mortar (needs ROCm): the full HIP source set, gfx1201 and
   gfx1100 (its defaults), and a wave64 pass (`-DMAYA_HIP_WAVE64`, e.g. gfx90a).
2. The gfx906 branch's configure + build + tests on a gfx906 box - it has never been compiled by a real
   compiler (no ROCm here; the -E probe is text-level). This now includes: a compile of the
   `cudaHostAllocPortable` call sites (prefill.cpp, generate.cpp, verify.cpp, layer.cpp, peer_experts.cpp)
   against `hipHostMallocPortable` - exactly what F1 restored - and confirmation that the dropped
   strata_hip.h self-define of `SAGUARO_HIP_GFX906` is indeed supplied to every source by CMake
   (engines/qfn/CMakeLists.txt:323, :329) in that build, then the engine's gfx906 tests
   (native_grouped_fused_parity, gfx906_gdn_rec_head, the gfx906 hip_router_fast - REPORT:256-260).
3. The root HIP build + HIP ctest set on mortar (wave32): the merged cuda_runtime.h / intrinsics.hpp are
   force-included into every source there, so a full build is the real confirmation of the byte-identical
   claim; G1 on the fixed prompt set if the build differs from a pre-merge build in anything but the layer.
4. Optional: a routine CUDA build on mangonel/paulish (the merge does not touch the CUDA path; configure is
   re-verified rc 0 both trees, so this is belt-and-braces).
5. Reviewer's note (confirmation, not owed): qfn's own wave32 HIP build (SAGUARO_ENABLE_HIP) also consumes the
   merged headers - force-included via engines/qfn/cmake/hip_backend.cmake, and
   engines/qfn/tests/hip/intrinsics.cpp:3 / lane_xor_test.cpp:4 include the merged intrinsics.hpp directly -
   so a qfn wave32 HIP build+test pass would confirm that path on a real compiler too. Its preprocessing is
   proven byte-identical here, so this is confirmation rather than obligation.

## Run record

Unattended, no questions asked, no sub-agents; every step done in one session. Relative paths only for every
file read/written/listed (the two configure commands' build dirs are under scratch/review2/; the nvcc path is
the disclosed toolchain probe); nothing outside the worktree touched; no `cd`, no `git stash`, no
`pkill`/`pgrep -f`, no `git add -A`. No GPU, no engine, no nvidia-smi; the only checks run were the
plan-named ones (check_hip_compat, test_hip_compat, one at a time, TMPDIR=scratch) and item 4's two
configures, CPU-only. My temp files and outputs are under scratch/review2/ (gitignored; nothing committed
from it). REVIEW-RESULT.md is the only file written; no code edited, nothing else staged. No attribution
lines.