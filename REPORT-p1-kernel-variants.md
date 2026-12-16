# REPORT-p1-kernel-variants - 1.4 P1 item 10 (BLD-4 / S-18; ./ref/PLAN-migration.md P1 item 10)

Branch `saguaro/q1-p1-kernel-variants`, one commit per plan step plus this report (the last):

| Step | Commit | What |
|---|---|---|
| 1 | `1eba4127af` | `engines/qfn/cmake/saguaro_kernel_variants.cmake` - the function, included from engines/qfn's CMakeLists.txt (no caller yet) |
| 2 | `ac604d432b` | the replacements: the 11 `*_qwen4.cu` wrappers, the two CPU-lane rows and `mmq_nvfp4_w4a4.cu:18` now go through the function; the 13 wrapper files deleted |
| - | `a07676870c` | hygiene: `kernel_geo.hpp`'s comment names the variant mechanism (its `<file>_qwen4.cu` sentence was stale) |
| 3 | (this report) | the gate: the before/after `ninja -t commands` per object (§3) - no tree change owed |
| 4 | (this report) | the include-lint allowlist note (§1, item 4) |

No GPU, no engine run, no nvidia-smi: nvcc 13.1 compiled the GPU code here (the plan's "build GPU code, run
CPU-only tests"), the cards were not touched. Relative paths only, inside the worktree; the two build trees
(`scratch/build-before`, `scratch/build-after`), the pinned llama.cpp checkout (`scratch/llama.cpp`, commit
3cf03257f) and every capture are under gitignored `scratch/`; named-path commits; no attribution lines; no
sub-agents; no questions asked. The plan names no test modules, so none were run - the verification is the
plan's own: configure + build + the item-3 gate (§3, §4).

## 1. What changed - mapped to the plan's items

### Item 1 - `saguaro_kernel_variants()`

`engines/qfn/cmake/saguaro_kernel_variants.cmake` (new, ~180 lines, house comment style): compiles one source
once per variant.

```cmake
saguaro_kernel_variants(TARGET <target>
    SOURCES <src>...
    VARIANT <name> [DEFINES <define>...] [OPTIONS <option>...]
    [VARIANT <name> ...]
    [COPY_SOURCES])
```

- Every VARIANT block with definitions gets an OBJECT library `<target>_<name>_<stem>` compiling the SAME source
  path under the variant's defines; its objects join the target with `target_sources($<TARGET_OBJECTS:...>)`, so
  the target's archive carries them beside its own. The target's own compile of each source is the generic
  variant (the source stays in the target's source list) - no wrapper file exists, so the compiler's depfile is
  complete by construction: the stale-copy class the wrappers created (27e2a3f0a2's `OBJECT_DEPENDS` glob patched;
  the glob is deleted with them, §1 item 2) cannot occur.
- The variant's compile replicates the target's flags exactly, read once at the call: `COMPILE_DEFINITIONS` /
  `COMPILE_OPTIONS` and their per-configuration forms (re-applied under `$<CONFIG:...>`), `INCLUDE_DIRECTORIES`,
  `LINK_LIBRARIES` (for the linked targets' interface include directories and definitions; `$<TARGET_OBJECTS>`
  entries and bare linker flags stay out), `POSITION_INDEPENDENT_CODE` / `CUDA_ARCHITECTURES` /
  `CUDA_SEPARABLE_COMPILATION` when set, and the directory's properties by inheritance. Per-source-file
  properties (`LANGUAGE`, `INCLUDE_DIRECTORIES`, `COMPILE_OPTIONS`, `COMPILE_DEFINITIONS`) are NOT copied - they
  belong to the file, so the variant's compile of the same path gets them as the target's does:
  `native_ple_postops.cu`'s `--use_fast_math` (named for the file and its wrapper alike before) reaches the
  variant on its own, and the HIP gfx906 block's `LANGUAGE HIP` over every `.cu` reaches the variant objects the
  same way.
- The parser is hand-rolled over `ARGN`, not `cmake_parse_arguments`: the latter drops empty-string arguments and
  flattens a `;`-carrying argument into the list, and a variant's defines/options ARE lists (verified:
  `cmake -P` probes in scratch). ARCH 13.1's sketch (`VARIANTS generic "" qwen4 "SAGUARO_KGEO_QWEN4=1"`) needs
  the empty defines pair to survive; it does not, so the generic pair needs no entry - the target's own compile
  IS that variant, and a VARIANT block with no DEFINES makes nothing.
- `COPY_SOURCES` serves the CPU-lane rows, the one case where the file's own properties must NOT reach the
  variant: a source-file property has no per-target scope, and CMake puts those AFTER the target's options on the
  command line (verified in the step-1 harness), so a same-file variant of `iq2v_rows.cpp` would compile the
  AVX-512 forms under the base's `/arch:AVX2` (cl takes the last `/arch`) - a guaranteed Windows build break.
  There each variant compiles a copy of the source generated into the build tree (`add_custom_command`, the base
  its full DEPENDS - BLD-1's shape), which carries no per-file properties; the variant's DEFINES + OPTIONS then
  say everything about the compile.
- Call the function AFTER the target's compile flags are final - the flags are read once, at the call. Every call
  site here is placed after the target's last flag block (the positions are checked in §3's captures: the call
  reads the final state).

### Item 2 - the replacements; the wrapper files deleted

**engines/qfn/CMakeLists.txt** (the 11 wrappers, at the plan's line sites 690-731 / 878 / 1103 / 1113 / 2429 /
2706-2729 / 3085):

- `strata_kernels` (seven: `s2_expert_grouped`, `native_ple_postops`, `fused_gr`, `qsa_decode_attn`,
  `qsa_prompt_attn`, `qsa_pattn`, `iq_kernels`): the wrapper entries left the source list, the call
  (`VARIANT qwen4 DEFINES SAGUARO_KGEO_QWEN4=1`) sits after the `--use_fast_math` source-property block (the
  plan's :878 site - the wrapper entry left that list; the base's property reaches the variant on its own).
- `strata_prefill` (`kernels`, `gdn_chunk`): both wrapper entries left; one call after the MMQ branches'
  `endif()` - `strata_prefill`'s PUBLIC `SAGUARO_PREFILL_MMQ` / `SAGUARO_PREFILL_FUSED` definitions (added in
  both branches) are part of its own compile's flags, and the call reads them. `gdn_chunk.cu` joins the call's
  SOURCES only under `SAGUARO_ENABLE_CUDA`, as its wrapper was (CUDA-only source).
- `strata_mmq` (`moe_fused_iq` CUDA + HIP, `moe_f16_kq` HIP): the wrapper entries left the CUDA `add_library`
  (plan's :2429), the HIP `_strata_mmq_sources` (plan's :2706-2729) and the HIP compat `INCLUDE_DIRECTORIES`
  property list (the bases' entries cover the variant objects' compiles); one call per branch after each
  branch's final strata_mmq flags. The gfx906 block's stray `moe_f16_kq_qwen4.cu` `target_sources` entry (plan's
  :3085) is gone - that block runs only when the HIP branch created strata_mmq, and the HIP branch's call
  covers the variant.
- The dead `OBJECT_DEPENDS` glob (the plan's :3122-3129 block, 27e2a3f0a2's patch for exactly the wrappers'
  stale-copy class) is deleted with the wrappers it served.

**The pool's CMakeLists.txt** (the CPU-lane rows, the plan's `iq2v_rows_z.cpp:5` / `iq3v_rows_z.cpp:5`):

- The two `*_z.cpp` files (deleted) were the bases under `IQ?V_PART=2` and `/arch:AVX512`; two calls now
  (`VARIANT avx512 DEFINES IQ2V_PART=2` / `IQ3V_PART=2`, `OPTIONS /arch:AVX512;/fp:strict`, `COPY_SOURCES`),
  inside `if(MAYA_CPU_X86 AND MSVC)` as the split always was, after the ggml links and `MAYA_NATIVE_EXPERTS=1`
  so the call reads the final flags. The bases' `/arch:AVX2;/fp:strict` + `MAYA_IQV_SPLIT=1` source properties
  stay (the base's compile is untouched - §3). clang-cl: `/arch:AVX512` leaves VNNI/VBMI off there, so the
  variant carries the same `/clang:-mavx512*` feature list the clang-cl block below adds to a file with the
  `/arch:AVX512` property (the copies live in the build tree, outside that block's glob) - the list is duplicated
  from the block with a comment naming it (open question 3).
- The rows' base files' comments name the avx512 variant instead of the deleted wrappers (comments only - no
  command changes; `maya_kernels_cpu` rebuilds clean, §4).

**`mmq_nvfp4_w4a4.cu:18`** (SPEC BLD-4's "P1 makes quantize.cu a shared header + one object"):

- The TU now includes `quantize.cuh` (declarations - renamed by the `#define`s above them) instead of
  `quantize.cu`, and `strata_mmq_w4a4`'s second object is `quantize.cu` under the same seven renames via
  `saguaro_kernel_variants` (the call after the w4a4 target's flags: 12x -> 12xa architectures, includes,
  `--extended-lambda -use_fast_math`, `/bigobj`, links - all copied to the variant). The FP4 activation
  quantizer still sees `BLACKWELL_MMA_AVAILABLE` from `mmq.cuh` under the same compile (the variant gets the
  target's architectures), and the renames keep it from folding with `strata_mmq`'s plain-arch quantize copy.
  The file compiled is `"${_strata_mmq}/quantize.cu"` - the plain pinned copy the TU included before (the
  trellis overlay's directory is not on this target's include path, as before; the overlay's copy stays
  strata_mmq's).

**`tools/win_syntax_check.py`**: the two dead wrapper names left `QFN_HIP_GGML` (the bases' entries cover every
source the variant objects compile; the set is membership-only - verified at :162/:176).

### Item 3 - the gate

§3: every common object's `ninja -t commands` line is byte-identical before/after; each wrapper object's
replacement differs by the variant define, the source path and the object path - nothing else.

### Item 4 - the include lint's allowlist

`p1-include-lint` (branch tip `b0c76ff764`, `tools/lint/no_include_source.py` + its 19-entry allowlist) is NOT
merged into this branch (`git merge-base --is-ancestor b0c76ff764 HEAD` -> not an ancestor), so there is no
allowlist here to shrink - noted, per the plan's "if merged here; else note it". When the two branches meet, the
shrink is forced by the lint's own machinery, not by hand: 14 of the 19 entries go stale by this change - the 11
wrapper entries and the 2 rows' entries name files that no longer exist, and `mmq_nvfp4_w4a4.cu`'s entry names a
file that no longer `#include`s a source - and the lint's `stale_entries` refuses to leave stale entries behind
(its REPORT: "when that lands, stale_entries refuses to leave them behind"). The 5 test-file entries (SPEC BLD-4's
four plus `ds4_attn_v7t4_test.cu`) are this plan's non-scope and stay. Merge order note: whichever of the two
branches merges second carries the allowlist shrink (removing the 14 entries) in the same merge or immediately
after - if the lint merges first onto this tree, it fails on the 14 stale entries until they are removed.

## 2. Files

Changed in `ac604d432b` (19 files, +126/-91):

- `CMakeLists.txt` (pool): the rows' calls + the function include; the `*_z.cpp` sources/properties out.
- `engines/qfn/CMakeLists.txt`: the five `saguaro_kernel_variants` calls (strata_kernels, strata_prefill,
  strata_mmq CUDA, strata_mmq_w4a4, strata_mmq HIP) + the wrapper entries out + the dead `OBJECT_DEPENDS` glob
  out. (The function's include rode in step 1's `1eba4127af`.)
- `engines/qfn/cmake/saguaro_kernel_variants.cmake` (new, step 1).
- `engines/qfn/src/prefill/mmq_nvfp4_w4a4.cu`: `quantize.cu` -> `quantize.cuh` + the header comment.
- `src/kernels/cpu/iq2v_rows.cpp`, `iq3v_rows.cpp`: comments name the avx512 variant (no code change).
- `tools/win_syntax_check.py`: the two dead `QFN_HIP_GGML` entries out.
- Deleted (13): `engines/qfn/src/kernels/cuda/{fused_gr,iq_kernels,native_ple_postops,qsa_decode_attn,
  qsa_pattn,qsa_prompt_attn,s2_expert_grouped}_qwen4.cu`, `engines/qfn/src/prefill/{gdn_chunk,kernels,
  moe_f16_kq,moe_fused_iq}_qwen4.cu`, `src/kernels/cpu/{iq2v_rows_z,iq3v_rows_z}.cpp`.

## 3. The gate (item 3): before/after `ninja -t commands` per object

Method: `scratch/build-before` configured at the pre-change tree and `scratch/build-after` at the post-change
tree with the same options (Ninja, Release, nvcc 13.1, `CMAKE_CUDA_ARCHITECTURES=80`, `SAGUARO_ENABLE_CUDA=ON`,
`SAGUARO_GGML_DIR=scratch/llama.cpp` at the pinned 3cf03257f, trellis overlay on), `ninja -t commands` captured
per target, the two build-dir prefixes normalised to `<BUILD>` (the only before/after noise: each build dir's own
path in `-I` flags of generated interfaces), then compared per object (`-o` key) and, for the objects on only one
side, token-diffed pairwise (`scratch/cmdcmp.py`, `scratch/cmdpair.py`; the full output in
`scratch/gate-evidence.txt`, 173 lines).

| Target | common objects | differing | wrapper objects out | variant objects in |
|---|---|---|---|---|
| `strata_kernels` | 67 | 0 | 7 | 7 |
| `strata_prefill` (with its dependencies) | 168 | 0 | 10 | 11 (10 qwen4 + the w4a4 quantize, transitive) |
| `strata_mmq` (with its dependencies) | 39 | 0 | 1 | 2 (qwen4 + the w4a4 quantize, transitive) |
| `strata_mmq_w4a4` (with its dependencies) | 10 | 0 | 0 | 1 (the quantize variant - new) |

Every object that exists on both sides has a byte-identical compile command - the bases' compiles, ggml-base's,
the MMQ instances', everything. Each wrapper object's replacement differs by exactly (iq_kernels' pair shown; the
other nine are the same shape in `scratch/gate-evidence.txt`):

```
+-DSAGUARO_KGEO_QWEN4=1
-CMakeFiles/strata_kernels.dir/src/kernels/cuda/iq_kernels_qwen4.cu.o
+CMakeFiles/strata_kernels_qwen4_iq_kernels.dir/src/kernels/cuda/iq_kernels.cu.o
-CMakeFiles/strata_kernels.dir/src/kernels/cuda/iq_kernels_qwen4.cu.o.d
+CMakeFiles/strata_kernels_qwen4_iq_kernels.dir/src/kernels/cuda/iq_kernels.cu.o.d
-/.../src/kernels/cuda/iq_kernels_qwen4.cu
+/.../src/kernels/cuda/iq_kernels.cu
-CMakeFiles/strata_kernels.dir/src/kernels/cuda/iq_kernels_qwen4.cu.o
+CMakeFiles/strata_kernels_qwen4_iq_kernels.dir/src/kernels/cuda/iq_kernels.cu.o
```

= the variant define, the source path (wrapper -> base) and the object's path (`-o`/`-MT`/`-MF`: the object now
lives in its own object library's directory - the plan's "separate objects"); no include, definition, option,
architecture or language flag drifts. The `native_ple_postops` variant carries `--use_fast_math` in both (the
source-file property), as the wrapper had it.

The w4a4 pair: `mmq_nvfp4_w4a4.cu.o`'s command is byte-identical before/after (the include swap is source
content, not flags), and the new `quantize.cu.o` differs from that TU's command by exactly the seven rename
defines plus its own source/object paths (token diff in the report's runs below) - the target's architectures
(`--generate-code=arch=compute_80,...` here; 12x -> 12xa in a 12x build), includes and options all copied.

Not capturable here, and why:

- **The rows** (`maya_kernels_cpu`): the calls are `if(MAYA_CPU_X86 AND MSVC)` - there is no MSVC on this box, so
  no before/after command exists to capture (the `*_z.cpp` files were never compiled on Linux either). The
  mechanism is proven by the step-1 harness (scratch/kvharness: a `.cpp` base with a `/arch`-like source
  property, the copy variant not seeing it, the touch/content rebuild chain) and the top-level configure +
  `maya_kernels_cpu` build here (§4); the rows' MSVC and clang-cl compiles are owed to the manager's Windows
  side (§6).
- **HIP** (`strata_mmq`'s HIP branch, the gfx906 block): no ROCm on this box; the changed CMake parses in the
  CUDA configure, and the variant objects' HIP shape rides the same mechanisms verified on CUDA (the bases'
  `LANGUAGE HIP` / compat `INCLUDE_DIRECTORIES` source-file properties reach the variant objects by construction -
  they belong to the file). The HIP builds are owed to the manager (§6).

## 4. Runs and their results (CPU only, one at a time)

The plan names no test modules, so no unittest/ctest module was run. What ran, all CPU-only (nvcc compiles, no
card touched, no engine run):

1. **Step-1 harness** (scratch/kvharness, untracked): the function on a two-source CXX project - the same-file
   variant gets the target's defines/includes plus the variant's (a multi-define list), the `COPY_SOURCES`
   variant does NOT see the base's source-file property while the target's own compile does, a DEFINES-less
   VARIANT makes nothing, the copy regenerates and rebuilds on a content change and stays put on a touch, and
   GNU ar takes the two same-named members in one archive. Configure/build OK.
2. **engines/qfn configure** (before and after, scratch): rc 0 both (trellis overlay on, ggml 3cf03257f).
3. **Build** (scratch/build-after): `strata_kernels` + `strata_prefill` + `strata_mmq` 187/187, then
   `strata_mmq_w4a4` + `strata` 32/32 - `saguaro-qfn` links, 112.7 MB (int-1310e's full-engine figure was
   114 MB). The 8 warning lines are the pre-existing #177-D "declared but never referenced" class (the
   geo_qwen4 copies mirror the geo_flash ones). Checks on the products: `libstrata_kernels.a` carries both
   same-named members per base (ar/ranlib accept); 2829 `geo_qwen4::` symbols in the binary and
   `strata::kernels::geo_qwen4::native_expert_kql_pick` resolves - the undefined-symbol class 27e2a3f0a2
   patched is now provided by the variant objects; `libstrata_mmq_w4a4.a` holds `quantize.cu.o` +
   `mmq_nvfp4_w4a4.cu.o` with the renamed quantize symbols.
4. **Top-level configure** (scratch/build-top, Unix Makefiles - the default generator here): rc 0, the rows'
   calls parse (the MSVC branch does not execute on Linux).
5. **`maya_kernels_cpu` build** (top-level, 40 jobs): 100%, 0 errors - the bases (comment-updated) compile and
   the library links.
6. **`tools/check_pre75.py`**: rc 0 - 174 CUDA sources of the Pascal-tier engines (was 185: the 11 wrappers
   left the scanned set; the tool's own EXCEPTIONS name none of them).
7. **`tools/check_hip_compat.py`**: rc 0 (its `SyntaxWarning` is pre-existing - the file is untouched by this
   run, as int-1310e's review recorded).
8. **`git show --check`** on the step-2 commit: clean; `git status` clean after it.

## 5. Rules checked

| Rule | What it says | How it is checked here | Result |
|---|---|---|---|
| PLAN item 1 | a CMake function `saguaro_kernel_variants()` compiles one source several times with per-variant defines into separate objects | `engines/qfn/cmake/saguaro_kernel_variants.cmake` (step 1); the harness (§4.1) and the ten CUDA variant objects (§3) exercise it | done |
| PLAN item 2 | the 11 wrappers (the plan's line sites), the rows' includes and `mmq_nvfp4_w4a4.cu:18` replaced with it; the wrapper files deleted | §1 item 2's five calls + the two rows' calls + the quantize variant; 13 files `git rm`'d; a whole-tree grep for the 13 names: only engines/qfn/CMakeLists.txt's own BLD-4 comments (naming what they replaced), the plan file, and the docs of open question 4 | done |
| PLAN item 3 | each target's flags replicated exactly; the before/after `ninja -t commands` diff per object only the source path + the variant define | §3: 284 common objects across the four captures, 0 differing; the ten wrapper pairs' token diffs; the w4a4 pair | done for the CUDA side; the rows (MSVC) and HIP are not capturable here (§3, §6) |
| PLAN item 4 | shrink the include lint's allowlist (p1-include-lint, if merged here; else note it) | not merged here (`git merge-base` check); noted in §1 item 4 - the lint's own `stale_entries` forces the 14-entry shrink when the branches meet | noted |
| Task: no GPU | no CUDA/HIP test binary, no engine, no nvidia-smi load | nvcc compiled; nothing executed from the build except ar/nm/ranlib (host tools); no nvidia-smi at all | kept |
| Task: worktree confinement | never read/list/write outside it; temp files under scratch/ | every path relative; the two build trees, the llama.cpp checkout, the captures and the harness all under scratch/ (gitignored) | kept |
| Task: commits | one commit per numbered step; named-path adds; never `git add -A`; no attribution lines | `1eba4127af` (step 1), `ac604d432b` (step 2), this report force-added past the shared info/exclude that names it (the house way); every `git add` named the files | kept |
| Task: tests | run only the test modules the plan names, one at a time | the plan names none; none run (§4 lists what did run - configure/build/source-scanners, not test modules) | kept |
| Task: generated files | never hand-edit serve/qfn_engine.py | not touched (no generator run due - no serve/ change) | kept |
| Task: unattended / alone | no questions, no sub-agents | none asked, none started | kept |

## 6. GPU work owed to the manager (none run here)

1. **G0 for the variant step** (the plan's gate: "Gate G0 after replicating each target's flags exactly"): the
   qfn engine's card gate on a T4/P40 host - the generic path is byte-identical by construction (§3), the
   qwen4 path runs the same source under the same define as the wrapper did; G0 confirms on the cards.
2. **The rows' Windows compiles**: MSVC cl (`/arch:AVX512;/fp:strict`, `IQ?V_PART=2`) and clang-cl (with the
   copied `/clang:-mavx512*` list) on `maya_kernels_cpu` - the `COPY_SOURCES` path has never compiled here
   (no MSVC); the first Windows build is the proof.
3. **The HIP builds**: gfx906 (the `LANGUAGE HIP` glob + the compat `INCLUDE_DIRECTORIES` properties on the
   variant objects) and a gfx1100 wave32 build (strata_mmq's HIP branch call) - no ROCm on this box.
4. **The sm_61-target compile** (carried from int-1310e): nvcc 13.1 dropped Pascal; `check_pre75` rc 0 over the
   174 sources stands in for it until a CUDA 12.x host compiles the variants for sm_61 (the variant objects
   compile the same sources the wrappers did - no new sm_61 surface).
5. **The Windows link of the engine**: GNU ar/ld took the same-named base/variant members here; the Windows
   toolchain (llvm-lib under clang-cl, or MSVC lib.exe) is the manager's side to confirm (open question 2).

## 7. Open questions

1. **The duplicate archive member names.** Each base and its variant share an object basename, so a static
   archive carries two members of the same name (GNU ar/ranlib/ld accept - verified here, the binary links and
   the symbols resolve). llvm-lib (clang-cl's archiver) is GNU-ar-compatible by design; MSVC `lib.exe` was not
   exercised - if the Windows side objects, the fallback is a per-variant object suffix, which the function can
   add without touching the flags.
2. **The rows' clang-cl flag list is duplicated** from the clang-cl block further down the pool's CMakeLists.txt
   (the copies live in the build tree, outside that block's glob). If the block's list ever changes, the rows'
   `OPTIONS` must follow - the comment at the call names the coupling.
3. **The w4a4 quantize variant compiles the plain pinned `quantize.cu`** even when the trellis overlay is on -
   exactly the file the TU `#include`d before (the overlay dir is not on strata_mmq_w4a4's include path, as
   before). If the overlay's quantize.cu ever needs to reach W4A4, that is a behaviour change for another day,
   not a silent one.
4. **Docs naming the deleted files** remain (not in the plan's scope): `docs/SETTINGS.md:297`'s stack-frame
   measurement note (`iq_kernels_qwen4.cu`), `docs/design/arch14/arch14-kernel-libs.md:53` and
   `cpu-simd.md:105-106/:198`, `D-cpu-dispatch.md:281` (the rows' split-file workaround - which this run
   replaces); the arch14 rows' lines even predict this work ("1.4: the MSVC split-file workaround is build-time -
   replace with `target()`-equivalent or `/arch:` per TU"). Amending them is a docs pass for whoever owns those
   files. (The source-side stale comment - `kernel_geo.hpp:73`'s `<file>_qwen4.cu` sentence - is fixed in the
   hygiene commit; the rows' base files' comments rode in the step-2 commit.)
5. **The function's flags are read once, at the call** (documented in its header): a future
   `target_compile_definitions`/`options`/`include_directories` added to a target AFTER its call does not reach
   the variant objects. Every call site here is placed after the target's final flag block; a new flag block
   added later must go before the call (the call sites' comments say so).
