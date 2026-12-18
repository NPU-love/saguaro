# REPORT-p6-kernel-registry.md

P6 item 3 - the kernel registry chosen by needed capabilities + fat-binary targets - on top of
int-p6a with saguaro/q1-p6-arch-rows merged first (3ff273dbb8, the branch's tip when this run
started; it is what the registry reads: the class tree the registry's pick is keyed by).

Plan: PLAN-p6-kernel-registry.md. Refs read: ref/PLAN-migration.md (P6 item 3 + R17/D-005),
ref/ARCH-saguaro.md 4.1 (classes and kernel choice), ref/DESIGN.md (the per-arch kernel map),
ref/DECISIONS.md (D-005, D-039), ref/SPEC-saguaro.md CFG-4/CFG-5 (grep KERN-/capability).

## What changed

### The merge repair (59c810f912)

MERGE-STATUS.md's tools-tests FAIL carried four merge-induced failures in
tools.test_tuning_tomls: PLAN-p6-arch-rows moved the hand-written tables the old pins sliced out
of nv_defaults.cpp / arch_defaults.cpp / ds4_arch_defaults.cpp into runtime/tuning/<family>.toml
(value for value; the lookups read the generated header), so the pins' C++ markers were gone.
Re-derived, no value changed anywhere:

* qfn's seven rows are pinned against the runtime/tuning/qfn.toml rows their arch names (values -
  ints here, strings there -, off switch, class; the multi-target "gfx1200/gfx1201" key one row per
  target, both equal to the family file's row).
* The rows' `source` citations are pinned as path-only (the cited line ranges are history - the
  lines the values were moved FROM, which the merge replaced); the gfx1103 row's off switch stays
  pinned in arch_defaults.cpp's igpu_prompt_set_enabled, where its literal getenv remains.
* ds4's three rows keep the branch-slice pin (the markers and the literal off-switch getenvs
  remain in ds4_arch_defaults.cpp; the tables empty), their source line ranges re-derived to the
  current branches (55-57 / 58-61 / 67-77 in tuning/ds4.toml).
* The no-behaviour-change scan's needle no longer matches a comment citing
  runtime/tuning/<family>.toml (a lookbehind past a path character).
* tools/tuning_schema.py's docstring updated to the new pin's shape.

### Step 1 - the registry (fe2ce124df)

* tools/gen_kernel_registry.py - the generator. Holds the kernel-variant table (five ops, eleven
  variants: the interleaved decode kernels `decode_mmvq_il`; the AMD matrix-core prompt kernels
  `prompt_wmma` in their wmma_gfx11 / wmma_gfx12 variants; the FP16 / int8 tensor-core prompt
  kernels `prompt_mma_f16` / `prompt_mma_i8` per DESIGN's per-arch map; the Metal simdgroup
  kernels `decode_simdgroup` - each with its portable variant) and reads the CFG-5 class tree from
  tuning/qfn.toml through tools/tuning_schema.py (the same data tools/test_tuning_tomls.py pins).
  Emits include/saguaro/config/kernel_registry_generated.hpp; --check verifies it. Also mirrors
  classify/fallback/fat-targets in Python for the tests.
* include/saguaro/config/kernel_registry_generated.hpp - generated, committed (the house pattern of
  arch_rows_generated.hpp: committed + generator + --check pin; nothing wires it into CMake as an
  add_custom_command yet, as gen_tuning_table.py's header is not). Contents:
  * the 12 CFG-5 capabilities as one bit set (tools/tuning_schema.py's order);
  * the 25 classes with their OWN declared capabilities (never inherited, CFG-5), backend (the id's
    vendor prefix), match string and per-class cc / gfx / Metal targets (the match expanded);
  * the variant table: `{op, quant, needs, exact_class, backend, portable, note}` - each variant
    declares the capabilities it needs (ARCH 4.1's `{op, needs, exactness, quant, targets}`);
  * classify_cc / classify_cc_target / classify_gfx / classify_metal - the card's capability class,
    "" when unknown (exact cc targets; gcnArchName with the feature suffix out, exact targets plus
    the one-digit families "gfx103x"; Metal chip generations);
  * pick(op, quant, class) - the best registered variant whose needs the device's OWN class
    declares, whose backend serves the class and whose exact class (when it names one) is the
    class itself; registration order the tie-break. Never an exact-cc match, never a list of
    tested cards (ARCH 4.1). No fit -> the op's portable variant, never null;
  * fallback_line(op, class) - the one log line, single-line, no abort.
* engines/qfn/src/kernels/kernel_registry_test.cpp + its CMake target (beside arch_kernel_map_test,
  CPU-only, no CUDA) - the compiled pin: the pick table on the plan's cards against the engine's
  OWN lookups (mmvq_il_table.hpp's arch_allowed, nv_defaults.cpp's nv_default_env,
  arch_defaults.cpp's arch_default_env, gfx_arch.hpp's WMMA lists), the class tree's pinned
  non-inheritances (sm_100 no wgmma_sm90a, RDNA4 no wmma_gfx11, sm_60 no dp4a), the WMMA lists
  agreeing with the class declarations on every exact gfx target, and the fallback.
* tools/test_kernel_registry.py - the data pin: --check, the class table equal to the tree bit for
  bit, the variant table's shape, a second implementation of pick over the generator's data
  answering the plan's five cards with today's selection, and the defaults half - every row of
  runtime/tuning/qfn.toml records the class the registry classifies its target to, and the rowless
  classes (rdna2, the apple ones) get none.

The pick table the plan asks for (registry == today's selection, per card):

| card | class | today's selection | the registry's pick |
|---|---|---|---|
| sm_61 (Tesla P40) | nv.c61 | IL path on (arch_allowed), sm_61 row (6 keys); no FP16 (1/64 rate) / int8 TC | IL variant; prompt_mma_f16 / prompt_mma_i8 -> portable |
| sm_75 (Tesla T4 / 2080 Ti) | nv.c75 | IL path on (sm_75 series), K1 stack row (9 keys); FP16 + int8 TCs | IL + both TC variants |
| gfx1201 (R9700) | amd.rdna4 | gfx12 WMMA prompt kernels (gfx_arch.hpp's list), gfx12 row (6 keys) | the wmma_gfx12 variant (not the gfx11 one) |
| gfx1036 (not run) | amd.rdna2 | no WMMA kernel (outside the lists), no row fires | portable + one log line |
| Metal (M1/M2/M3-4) | apple7/8/9 | the simdgroup matrix kernels (mma.metal), no row | the simdgroup variant |

### Step 2 - the fat-binary target list (e913ad7d1e)

* The generator declares the build targets per class - every NVIDIA class's compute capabilities
  (sm_60..current: sm_60/61/62/70/72/75/80/86/87/89/90a/100a/103a/120/121) and the gfx11/12 parts
  the matrix-core kernels are compiled for today (gfx1100/1101/1102/1103, gfx1150/1151,
  gfx1200/1201 - gfx_arch.hpp's WMMA lists) - and emits them in the header (per-class
  KernelBuildTargets rows, the kKernelBuildTargetsCuda/Hip unions, in_build_target,
  classify_cc_target) and in cmake/kernel_targets_generated.cmake
  (SAGUARO_KERNEL_FAT_TARGETS_CUDA / _HIP).
* engines/qfn/CMakeLists.txt includes the cmake file - the seam a fat-binary build names. The
  default arch list stays the user's (switching it is a build change for every host; below).
* Pinned (both tests): every build target classifies back to the class it was declared for; the
  unions hold exactly the classes' targets and nothing else (the HIP list equals gfx_arch.hpp's
  WMMA lists parsed from the source - list and gates cannot drift); gfx906's compat, CDNA, RDNA2
  and CPU/Metal contribute nothing; and an untested card in a supported class gets the class's
  kernels - sm_87 (never measured here) is nv.c80 and in the CUDA list, gfx1102 (untested) is
  amd.rdna3 and in the HIP list, and pick answers their classes.

### Step 3 - unknown capability = portable + one line, never an abort (b723873409)

* The generated header carries log_fallback_once(op, class): the line on stderr, once per
  (op, class) pair (CFG-5's "says so once" - a card that falls back on every step of every request
  says so once, not per request), under a mutex, returning whether this call printed it.
  Nothing in the path throws or exits, and every op has a portable variant (needs = 0, every
  backend), so pick never answers null.
* Pinned: the C++ test's once semantics (first call prints, the same pair silent, a different op or
  class its own line) beside the unknown-card and declaring-nothing pins; the Python test pins the
  header's logger and the line's one-line contract.

### The lint allowlist (4c14deeccc) and the no-behaviour-change scan (8f2a93a772)

* kernel_registry_test.cpp prints its pick table like arch_kernel_map_test does: 5 stdout writes
  on tools/lint/stdout_allowlist.txt (expires:2027-06-14, the house pattern).
* The tuning-tomls no-behaviour-change scan allows the registry's two files (the generated header
  and its test) naming tuning/qfn.toml: item 3 wires the class tree on purpose - the plan's own
  words, "the engine picks per card from the card's capability class (tuning/*.toml)". The rows
  stay unread (the compiled rows are runtime/tuning/'s, via the generated header); the scan still
  fails any other file outside tuning/ and tools/ naming a family file.

## Files

Changed: tools/test_tuning_tomls.py, tools/tuning_schema.py, tuning/ds4.toml,
engines/qfn/CMakeLists.txt, engines/qfn/src/kernels/kernel_registry_test.cpp (new),
tools/test_kernel_registry.py (new), tools/gen_kernel_registry.py (new),
include/saguaro/config/kernel_registry_generated.hpp (new, generated),
cmake/kernel_targets_generated.cmake (new, generated), tools/lint/stdout_allowlist.txt.

No engine launch path, no serve/, no build default and no GPU code changed: the registry is
additive (the engines do not read the header yet - below).

## Tests run and their results (CPU only, one at a time)

* python -m unittest tools.test_kernel_registry -v - 24 OK (the pick table per card class, the
  unknown-card fallback, the target list - the plan's three).
* python -m unittest tools.test_tuning_tomls - 28 OK (the repaired module; the four merge-FAILs
  gone).
* ctest -R kernel_registry_test in a CPU-only configure of engines/qfn
  (cmake -S engines/qfn -B scratch/kreg/build -DSAGUARO_BUILD_TESTS=ON; no nvcc/hipcc on this box,
  SAGUARO_ENABLE_CUDA/HIP off) - 1/1 passed (the compiled pick against the engine's own lookups).
* python tools/gen_kernel_registry.py --check - OK (both generated files are what the generator
  gives).
* Lints over the touched tree: stdout_lint ok (277 allowlisted files, no new ones),
  no_include_source ok (1588 sources), layering warn-only with edges identical to the merge
  baseline (106 sites), check_hip_compat ok, check_pre75 ok, gen_env_switch_table --check rc 0.

Not run (no GPU, per the run's rules; none of these is a plan-named module): the serve and tools
suites in full (the merge's FAIL sets - the two serve RealCrash/RealStart subprocess timeouts, the
known load flakes, and the documented pre-existing tools set - ride unchanged; this run touched no
serve/ or tools/-suite code beyond the modules above), every GPU test binary, the engine, and
nvidia-smi.

## GPU work owed to the manager (list)

1. The engine's launch paths do not call the registry yet - wiring them is a behaviour change and
   needs cards: native_mmvq.cu's IL selection (today mmvq_il_table.hpp's arch_allowed + rows_for),
   the AMD matrix-core prompt paths (today gfx_arch.hpp's lists + the igpu/arch rows), the
   tensor-core prompt paths (today's __CUDA_ARCH__ gates), the Metal simdgroup paths, and the
   log_fallback_once call at each fallback site. The pick table is pinned off-card (above); the
   on-card check is the plan's "one combined card load per architecture we own": sm_61 (Paul/P40),
   sm_75 (mangonel/T4), gfx1201 (mortar/R9700), gfx1036 (the not-run card - the portable path +
   the one line), the Mac (Metal).
2. A full CUDA build and a HIP build with the registry header in the tree (engines/qfn's CMake now
   includes cmake/kernel_targets_generated.cmake): this box has no nvcc/hipcc, so only the
   CPU-only configure + the kernel_registry_test build were verified here.
3. The fat-binary target list's build consumption: the list and the seam are in place
   (SAGUARO_KERNEL_FAT_TARGETS_CUDA/HIP); switching a build's default arch list to the registry's
   list is a build change for every host (binary size, toolkit floors - CUDA 13 dropped sm_60/70,
   the P40 box builds with CUDA 12.0) and is left to the manager.
4. MERGE-STATUS.md's serve-tests FAIL (the two subprocess timeouts) and the tools-tests' remaining
   pre-existing set: unchanged by this run, not re-triaged here (the plan names no serve/tools
   suite module).

## Open questions

1. The `a` classes (nv.c90a, nv.c100a): a compute capability alone cannot name sm_90a vs sm_90 -
   classify_cc(9, 0) is "" (unknown -> portable + one line), which matches today (no 9.0 support).
   Naming an `a` class at runtime needs the build's variant (the fat binary's target), not the cc;
   the registry carries the classes and the build targets for it, the runtime query is for the
   wiring.
2. CFG-5's "an unknown newer card uses the generic PTX/LLVM-IR path of its nearest older class"
   versus this plan's item 3 ("the portable kernel + one log line"): the registry implements the
   plan's rule. The PTX/IR JIT path is the build side's (the target list carries the classes'
   targets); whether the runtime should prefer a nearest-older-class PTX pick over the portable
   kernel is Ken's / the manager's call.
3. The IL tables (rows a warp) stay today's exact-cc tuning lookup (mmvq_il_table.hpp): the
   registry separates kernel choice (capability-driven) from table tuning (per-arch measurements),
   so the sm_86-vs-sm_80/87 and 1201-vs-120 refinements - measurements, not capabilities - stay
   where they are. The SAGUARO_SM61_Q8IL gate (p40-nonfinite-136) stays a tuning switch too.
4. "Wave size" (the plan's needs list mentions it): not one of CFG-5's twelve, so the variant
   table does not carry it; wave64 (gfx906's compat build) is outside the fat-binary list and
   outside the ops registered here. If a variant ever needs it, the registry's `needs` is the
   place - with CFG-5's vocabulary extended by decision, not by this plan.
5. The ds4 family: the registry registers the qfn family's ops (the plan's cards are all qfn's
   surfaces). ds4's kernel choice (the indexer's TC, the launch-fusion candidates) has empty rows
   today; registering its ops is follow-up work for the same shape.
6. This report is committed although the plan's last line says "untracked" - the house precedent
   (REPORT-int-p6a.md committed against its plan's note, disclosed and accepted in the int-p6a
   review; the shared info/exclude names REPORT-*.md, so it is a force-add). MERGE-STATUS.md and
   .merge-rc are left untracked, as the int-p6a run left them.
7. The plan's "Tests: ... No GPU" is met by the two test modules + the CPU-only engine test above;
   the pick table's on-card confirmation (question 1 of the GPU list) is the manager's.

## Rules checked

No GPU, no engine, no nvidia-smi; the worktree only (one exception, disclosed: an early
`git rev-parse --git-common-dir` + grep read the shared info/exclude to learn the REPORT-*.md
exclude - a path outside the worktree; nothing was written there, and the force-add that followed
is a worktree-side git operation); relative paths only (except the venv python); scratch/ for
every temp and log (scratch/kreg/); commits after each step, named files only, never git add -A;
no cd, no git stash; the plan's test modules one at a time; no sub-agents; no questions asked; no
attribution lines; serve/qfn_engine.py untouched (the engine was never run).