# REPORT-p4-unit-11.md - P4 item 1's eleventh unit: the control vector's GGUF loader (model/, R24's load_control_vectors) out of generate.cpp

Base: int-14f (e4bfb933b). Branch: saguaro/q1-p4-unit-11. Move commit: 0fe613283 (5 files, +163/-88);
MOVED-entry commit: 1e8dd2500 (1 file, +1). CPU only throughout: no GPU binary run, no engine, no nvidia-smi;
the CUDA sm_75 build is build-only (the binary is built, never executed). The GPU-owed list is section 5 (listed,
not run). Read first: ref/REPORT-p4-split-map-2.md section 7 "Unit 11", REPORT-p4-unit-6.md (the method), and the
map itself.

## 1. The unit and why

The plan scopes this unit to model/ (the map's M11's leaf), R24: load_control_vectors - the control vector's GGUF
loader. The map (section 7, "Unit 11") ranks it fourth - "perfectly clean but small": collision-free across all 32
active branches at the map's tips, and a single self-contained function.

Found by symbol per the plan (the map's line numbers are the map's base): the map's R24 (2568-2651, 84 lines) sits
at int-14f's 2630-2715 - the 4-line `// --control-vector-scaled:` doc comment (2630-2633) + the 82-line function
(2634-2715), 86 lines total. The function took generate.cpp's file-local Options by const reference (struct Options
at 709; the five cvec fields at 1145-1148) plus ModelGeometry and the three out-params (summary, digest, err).

It is a free host function at file scope (2634, before main() at 3427), called from main()'s control-vector block -
not a lambda captured from main() like units 3-6's slices, so there are no `[&]` captures to carry; the state
struct instead stands in for the const Options& parameter (section 2, section 7.1).

The one device touch: the map says dev=0 ("pure host GGUF file reads"), but the moved body carries exactly ONE
device call - strata::kernels::cvec_upload (control_vectors.cpp:84), the tables' upload (the same call generate.cpp
made before the move). Everything else is host: the GGUF file reads (strata::GgufFile), the std::vector
arithmetic, the SessionIdentityBuilder digest, the stderr lines. This is why the launch-order check (section 4)
adapts p4-unit-1's first arm rather than applying it verbatim (section 7.5).

## 2. The move (0fe613283)

Verbatim, explicit state struct, separate from any cleanup (the plan's rule; the unit-3/4/5/6 method).

**The struct** (include/strata/model/control_vectors.hpp, 42 lines, new): `CvecState` - the five Options fields the
body reads, all by const reference: `cvec_files` (the vector<pair<string,float>>), `cvec_first`, `cvec_last`,
`cvec_mode`, `cvec_single`. The map's section 7 says "State struct: none" for this unit, but the function's first
parameter was generate.cpp's file-local Options (which model/ cannot name), so the explicit struct carries the five
fields by reference (the unit-3 GroupPolicy precedent), and the references see every later write, as the parameter
did. Disclosed as a deviation (section 7.1). The header is device-free (strata/core/geometry.hpp + <cstdint>,
<string>, <utility>, <vector>).

**The body** (src/model/control_vectors.cpp, 104 lines, new): the moved function (21-102, 82 lines) with only the
signature (the `const CvecState& st` parameter, the rest unchanged) and the thirteen `o.cvec_*` reads rewritten
through the struct - cvec_files x1, cvec_first x2, cvec_last x3, cvec_mode x6, cvec_single x1 = 13 occurrences (the
plan's "10 reads" counted the five fields; the body has 13 occurrences, section 7.3). Diffed mechanically against
the base (scratch/build_control_vectors.py extracted lines 2634-2715, applied the 2 rewrites - the signature + the
13 reads - and diffed the result against the moved function): **byte-identical** ("VERBATIM OK"). The function sits
at column 0, the body at 4 spaces (the original's indentation), inside `namespace strata::model`.

**The call site** (generate.cpp, main()'s `if (!o.cvec_files.empty())` block, now 5771-5782): the old
`if (!load_control_vectors(o, g, cvec_summary, cvec_digest, ce))` (old 5856) is replaced in the same statement's
position by the CvecState construction (5777) + the qualified call
`strata::model::load_control_vectors(cvec_state, g, cvec_summary, cvec_digest, ce)` (5778) - same position, same
other arguments, only the callee qualified and the five Options fields gathered into the struct. The 3-line comment
above it (5774-5776) records the move.

**The definition site** (generate.cpp, base 2630-2715): the 86 lines (doc comment + function) removed, replaced by
a 3-line pointer comment (now 2631-2633). generate.cpp 33,427 -> 33,349 lines (+9/-87: the include at 44, the
pointer comment, the struct construction, the qualified call).

**The CMake** (engines/qfn/CMakeLists.txt, +7/-1): `strata_model` - a new unconditional STATIC library
(`add_library(strata_model STATIC src/model/control_vectors.cpp)` + `target_include_directories(strata_model PUBLIC
include)`), placed after the strata_sched block and before `if(SAGUARO_BUILD_TESTS)` - unconditional like
strata_sched, so the CPU-only build compiles the moved TU (verified: the CPU build's only steps were control_vectors.
cpp + libstrata_model.a). It needs no GPU headers to compile (the host's GGUF file reads are its own); the one
strata::kernels::cvec_upload call resolves through the strata target's strata_kernels link exactly as it did in
generate.cpp. `strata_model` added to the strata target's link list (the GPU-gated block, after strata_sched). The
strata target (the saguaro-qfn executable, which compiles generate.cpp) is GPU-gated, so generate.cpp is not
compiled on this CPU-only host - the CUDA build is what compiles and links it (section 3).

**The Metal host list** (engines/qfn/metal/CMakeLists.txt, +1): `${S}/model/control_vectors.cpp` added to
SAGUARO_METAL_HOST_SOURCES after the group_policy.cpp line (the Metal build is macOS-only; not runnable here).

**No env reads moved**: the moved body carries no getenv (verified, grep rc 1), so config/env_reads_allow.txt is
untouched (unlike units 10/12, whose regions carried env reads).

**The MOVED entry** (tools/gen_region_map.py, 1e8dd2500, +1): the move orphaned R24's MANIFEST anchor
(load_control_vectors), so `gen_region_map.py --check` went rc 0 -> rc 1 (R24 MISSING). Added
`"R24": "engines/qfn/src/model/control_vectors.cpp"` to the MOVED dict after R31 (the unit-8/10/12 entry pattern);
`--check` back to rc 0 (R24 resolved, def@21 range 21-102, moved: engines/qfn/src/model/control_vectors.cpp), the
tool's 26 tests OK. Disclosed as a necessary tracking change (section 7.2).

## 3. Tests (the plan's named checks, CPU only, one at a time)

| check | command | result |
|---|---|---|
| baseline configure | `cmake -S engines/qfn -B scratch/build-u11 -G Ninja -DSAGUARO_BUILD_TESTS=ON` | rc 0 |
| baseline build + ctest | `cmake --build scratch/build-u11` ; `ctest --test-dir scratch/build-u11 -j4` | build rc 0; ctest **143: 99% passed, 2 failed** - the known host pair pool_tasks_test #113 (Timeout) + pool_cores_test #130 (Failed); 4 GPU-gated skips (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2) |
| post-move build (incremental) | `cmake --build scratch/build-u11` | rc 0 (2 steps - control_vectors.cpp + libstrata_model.a), zero warnings |
| post-move ctest | `ctest --test-dir scratch/build-u11 -j4` | **143: 99% passed, the same 2 failed, the same 4 skips** - one for one with the baseline (logs scratch/ctest-u11-base.log, scratch/ctest-u11-post.log: the same 99% / 2-failed / 4-skipped result and the same FAILED pair; the two logs differ in per-test order and timing - ctest -j4 runs the tests in parallel - as expected) |
| CUDA sm_75 configure | `cmake -S engines/qfn -B scratch/build-cuda-u11 -G Ninja -DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc` | rc 0 (nvcc IS present on this host: CUDA 13.1, V13.1.115, at /usr/local/cuda-13.1/bin/nvcc, not on PATH) |
| CUDA sm_75 build | `ninja strata` (nproc 40) | rc 0, 208 steps, `[207/208] Linking CXX executable saguaro-qfn`; scratch/build-cuda-u11/saguaro-qfn = **117,544,960 bytes**; only pre-existing warnings (iq_kernels.cu #128-D/#20058-D/#177-D, the generate.cpp -Waddress at 20161). **Build-only - the binary is never run.** The link proves strata::model::load_control_vectors (strata_model) and cvec_upload (strata_kernels) both resolve. |
| generate.cpp syntax check | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"0.1.48-metal"' -I scratch/p4/stub -I <the CUDA build's include set> engines/qfn/src/program/generate.cpp` | rc 0, zero errors (the precedent host-syntax gate; the stub scratch/p4/stub/cuda_runtime.h = metal_compat/cuda_runtime.h + the CUDART_VERSION 12060 define) |
| verbatim check | scratch/build_control_vectors.py (extract base 2634-2715 + apply the 2 rewrites + diff) | **byte-identical** ("VERBATIM OK") |
| gen_region_map --check | `python3 tools/gen_region_map.py --check` | rc 0 (R24 resolved in its new home); before the MOVED entry it was rc 1 (R24 MISSING) |
| gen_region_map tests | `python3 tools/test_gen_region_map.py` | **26 tests OK** |
| launch-trace test | grep over tests/ engines/qfn/tests/ serve/ tools/ | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1..10 re-verified); the substitute arms are section 4 |
| env-read surface | grep getenv/SAGUARO_ over control_vectors.cpp | none (rc 1) - no env_reads_allow.txt change owed |
| generated-file / engine diff | `git diff --stat` over serve/qfn_engine.py, engines/qfn/serve/server.py, wire/, tuning/ | 0-line diffs - tools/saguaro/extract_qfn_engine.py not owed; no generated file in the diff; no out-of-repo paths in the code diff; no secrets |

The **HIP syntax check** (the plan's fourth named check): owed, not run (section 5) - no hipcc/hipify-clang/hipconfig
and no /opt/rocm on this host, and the tree's only CUDA-names shim is metal_compat/cuda_runtime.h (no HIP shim, no
HIP syntax-check target; hip_backend.cmake has no fsyntax hook and needs CMAKE_HIP_COMPILER). The moved code is
plain host C++ already proven under CPU (g++, strata_model) and CUDA (nvcc sm_75, saguaro-qfn); the HIP arm compiles
the same host code with hipcc's host compiler.

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (0 matches, the grep above). What was checked instead - p4-unit-1's
three arms, adapted for this unit:

1. The moved body's device surface: ONE call, `strata::kernels::cvec_upload` (control_vectors.cpp:84) - the tables'
   upload, the same call generate.cpp made before the move. (p4-unit-1's first arm - "the moved body contains no
   kernel launch, no CUDA call and no device interaction" - does NOT apply verbatim here, as disclosed in section
   7.5; the arm that matters is that the call is unchanged.) The call is verbatim: same position in the body, same
   arguments (dir, s, st.cvec_mode, first, last, N, g.hc, err - the `o.cvec_mode` read going through the struct),
   same return handling. It cannot reorder relative to any other launch because it is the body's only device
   interaction and the body's statement order is unchanged.
2. The call site is the same statement in the same position with the same other arguments - main()'s
   `if (!o.cvec_files.empty())` block, the qualified call at 5778 where the unqualified call stood at 5856 (the line
   shift is the move's own -82). The diff was reviewed hunk by hunk (`git show 0fe613283`): the include, the pointer
   comment, the struct construction, the qualified call - nothing else.
3. No compile flag, kernel source, or kernel-target input changed: the CMake diff adds a new host library
   (strata_model) and links it; no kernel target, no flag, no kernel source. cvec_upload's kernel (cvec.cu:107) is
   untouched. The ordering invariant the call site's comment states - "before session_init: every graph captured
   from here on has the vector's kernels where it applies" - holds: load_control_vectors (and so cvec_upload) still
   runs after slot_rope_enable (5767) / ple_set_native_postops (5768) and before session_init (7299).

## 5. GPU work owed to the manager (listed, not run)

1. The strata target's real builds with the moved file: HIP (hipcc - no hipcc/ROCm on this host), Metal (macOS - no
   macOS here; control_vectors.cpp is on the Metal host list), the gfx906-HIP-compat arm, Windows clang-cl
   (control_vectors is plain C++20, no intrinsics). The CUDA sm_75 build was done here build-only.
2. The HIP syntax check (the plan's fourth named check) - owed for the reason in section 3.
3. G0 on the CUDA/HIP arms (no numerics, no kernel change, no behaviour path changed: the moved code is the
   always-on path; G1 not owed).
4. An engine run with a control vector loaded (--cvec-dir) on a card, to confirm cvec_upload + the session digest
   are unchanged end to end (build-only here).
5. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair, one for
   one across the baseline and post-move).

## 6. Expected conflicts with units 8-13

Simulated at the branches' current tips with `git merge-tree --write-tree HEAD <branch>` (the whole tree merges, so
every file is covered - p4-unit-5/6's method), post-move. unit-13's tip is the base (no work yet) and unit-9 has no
branch, so neither conflicts now. Every conflict below is benign - a "keep all / union" resolution:

| branch (tip) | this move's files that conflict | nature |
|---|---|---|
| p4-unit-8 (9f3ca0bd4) | engines/qfn/CMakeLists.txt, generate.cpp, tools/gen_region_map.py | surfaces 1-3 below |
| p4-unit-10 (529851491) | tools/gen_region_map.py | surface 1 only (generate.cpp auto-merges clean) |
| p4-unit-12 (34ef953f2) | engines/qfn/CMakeLists.txt, metal/CMakeLists.txt, generate.cpp, tools/gen_region_map.py | surfaces 1-4 below |
| p4-unit-13 (e4bfb933b = base) | none (no work yet) | - |
| p4-unit-9 (no branch) | none | - |

The four shared surfaces:

1. **tools/gen_region_map.py's MOVED dict** (vs 8, 10, 12): all four units append their entry right after R31 (the
   last base entry) - unit-8 adds R18/R19, unit-10 R22, unit-12 R35, unit-11 R24 - so it is an append-vs-append
   conflict; keep all (the union of the four entries). This is the conflict units 8/10/12's reports already disclose
   among themselves; unit-11 joins it.
2. **generate.cpp's include block** (vs 8, 12): each of unit-8 (strata/platform/host_telemetry.hpp), unit-12
   (strata/mem/chunk_plan.hpp) and unit-11 (strata/model/control_vectors.hpp) adds its include at line 44, right
   after the group_policy.hpp line (43) - an add/add conflict at the same position; keep all (the union of the three
   includes). unit-10's include sits elsewhere (before <cuda_runtime.h>), so generate.cpp auto-merges clean against
   unit-10 (confirmed by the simulation). The region edits themselves are disjoint (R18/R19 ~1856-2081, R22
   2330-2553, R24 2630-2715, R35 ~10371-10712) - no conflict there.
3. **engines/qfn/CMakeLists.txt** (vs 8, 12): the strata target's link list line - unit-8 adds strata_platform,
   unit-12 strata_mem, unit-11 strata_model, all on the same line - plus the new-library block region. Union of the
   link list and the blocks. The integration must keep the link-order constraints the parallel units proved:
   unit-8's strata_platform before strata_engine (the memory_source_name cross-archive symbol, proven at the binary
   level in unit-8's review) and unit-12's strata_mem's strata_prefill link. unit-11's strata_model links after
   strata_sched (verified: the CUDA sm_75 link resolves load_control_vectors + cvec_upload).
4. **engines/qfn/metal/CMakeLists.txt** (vs 12 only): the SAGUARO_METAL_HOST_SOURCES list - unit-12 adds
   chunk_plan.cpp, unit-11 control_vectors.cpp; keep both. unit-8 touches no Metal file.

## 7. Open questions, deviations

1. **The state struct** (the map's section 7 says "State struct: none"): the map read the function as taking only
   host types. In fact its first parameter is generate.cpp's file-local Options (709; the cvec fields 1145-1148),
   which model/ cannot name - so CvecState carries the five fields by const reference (the unit-3 GroupPolicy
   precedent). The references see every later write, as the parameter did. The map's "none" is superseded by this
   disclosed struct.
2. **The MOVED entry** (the plan's scope): the plan scoped unit-11 to "moves only" / "touch ONLY your unit's region
   and its new files", and lists neither gen_region_map.py nor a --check gate. But the move orphaned R24's MANIFEST
   anchor, driving `gen_region_map.py --check` from rc 0 to rc 1 - a regression in the tool the integration uses.
   Units 8/10/12 each added the analogous entry for their anchor, so unit-11 added R24's (a separate commit,
   1e8dd2500), restoring --check to rc 0. The entry is about unit-11's own region (R24); the resulting MOVED-dict
   conflict is disclosed in section 6. If the manager prefers the entry deferred to integration, it is one line and
   isolated in its own commit.
3. **The "10 reads" vs 13**: the plan/map wording ("10 o. reads") counted the five Options fields; the body has 13
   `o.cvec_*` occurrences (cvec_files x1, cvec_first x2, cvec_last x3, cvec_mode x6, cvec_single x1). All 13 are
   rewritten through the struct; the verbatim diff is clean.
4. **The map's stale coordinates**: the map's R24 (2568-2651) is the map's base; at int-14f the function is at
   2630-2715. Located by symbol per the plan.
5. **dev=0 vs the one cvec_upload call**: the map says dev=0 ("pure host GGUF file reads"); the body carries one
   device call (cvec_upload). Disclosed; it is why section 4 adapts p4-unit-1's first arm rather than applying it
   verbatim.
6. **The namespace** (strata::model, per the map's section 7 convention list and the plan's strata::<dir>).
7. **The split-map branch** is still not in this history (the map + report read from ref/).
8. **The optional R68 stage_prefill companion** (the map's "not required", deferred with GPU owed): not done.
9. **The inline comments' "main()" wording**: the moved header/source/CMake comments describe the loader as living
   "in generate.cpp's main()"; it is in fact a free host function at file scope (2634, before main() at 3427) that
   main() calls. The plan itself frames the unit as "out of QFN main()", so the wording mirrors the plan's; the
   accurate description is here. Left as committed (the plan's "separate from any cleanup"); a one-word follow-up if
   the manager wants it.

## 8. Rules checked

No GPU binary run, no engine, no nvidia-smi (the CUDA sm_75 build is build-only; the GPU-owed list confirmed, not
run); worktree containment (relative paths only; scratch/ for the builds, the stub, the verbatim script, the merge
simulations, the logs); one commit per step with named-path adds (the move commit adds exactly the 5 changed files;
the MOVED commit exactly gen_region_map.py; the report commit will add exactly this file - force-added past the
shared info/exclude that names REPORT-p4-unit-11.md, the house pattern); no git stash, no pkill -f/pgrep -f, no cd
outside the worktree; the plan's named checks run one at a time; no test weakened (no test file in the move; the
143-test suite is the verification, the same set pre/post); no sub-agents; no questions asked; no Co-Authored-By /
Claude-Session / Assisted-by lines; serve/qfn_engine.py + server.py 0-line diffs (the extract tool not owed); no
generated file in the diff; no secrets; no out-of-repo paths in the code diff; no push.