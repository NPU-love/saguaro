# REPORT-metal-mapped-copy-q4

**Plan:** `PLAN-metal-mapped-copy-q4.md` (base `saguaro/q1-rel-137`, v1.3.7-rc1 `da6bf91c61`; this worktree started at the
q1-rel-137 tip `cde67168cb`, which is v1.3.7-rc1 plus the merged slot-picture-saves fix). 1.3.7 release blocker.
**Branch:** `saguaro/q1-metal-mapped-copy-q4`.  **Commit:** `f075af5b59` (the fix; the sweep part found nothing to change).
**Host:** mangonel, code-only.  No GPU was touched: no engine run, no CUDA/HIP/Metal binary, no `nvidia-smi`.  The
syntax checks below are `-fsyntax-only` / preprocess / symbol-compare, all CPU-only.

**Bottom line:** the plan's fix is committed (`f075af5b59`) - both MTP draft-capture copy sites
(`capture_round`, `capture_step`) now take the separate-copies arm on Metal, the Metal arm compiles, and CUDA/HIP are
byte-unchanged (the plan's stated bar is met).  **But** the separate copies it routes Metal to (`copy_i32_from_mapped`,
`copy_from_mapped`) are themselves missing Metal stubs, and `capture_round` goes on to call four more that are missing
too - so at runtime the exit 86 most likely just moves to `copy_i32_from_mapped` rather than disappearing.  The plan's
stated goal (no exit 86 at a `--mtp` load) is therefore probably **not** reached by this change alone; the likely real
fix is to skip the (dead-on-Metal) MTP graph capture entirely.  See open questions 1-2 - this is flagged for a decision,
not fixed here, because the plan names the separate-copies-arm fix explicitly.

## The failure

The Mac's rc1 gate (`~/llm/gate-137rc1`): `strata metal: strata::kernels::copy_from_mapped_multi has no Metal
implementation yet` -> engine exit 86 at every load with `--mtp`.  `missing()` (`engines/qfn/metal/src/engine/missing.cpp`)
prints that line and `_Exit(86)` unless `SAGUARO_METAL_STUBS=log`.  The call is at `engines/qfn/src/core/mtp.cpp:1628`
(the draft round's seven inputs, `copy_from_mapped_multi(in, 7, cs_)`) and `:1667` (the chain step's two,
`copy_from_mapped_multi(in, 2, cs_)`), both in the `#else` arm of a `#if defined(SAGUARO_USE_HIP)` guard - i.e. compiled
on every non-HIP build, CUDA and Metal alike.  Metal has only the missing stub (`metal/src/engine/stubs.cpp:144`).

What made it reachable on Metal at load time is `f1f534f448` "qfn metal: the Mac's batch slots draft - the gate is
lifted, the draft round is synchronous" (Ken Sanislo, 2026-12-11, in v1.3.7-rc1): it lifted the `--batch-mtp` refusal
on Metal, so the batch-slot MTP setup now runs there - `prepare_rounds` (`generate.cpp:12383`) -> `MtpDrafter::
capture_round` -> `copy_from_mapped_multi`.  (The calls themselves predate v1.3.6; see below.)

## The call's origin (the plan's step 1)

`git log -S copy_from_mapped_multi` plus `git blame` on the two call lines attribute them to
**`23a38a0bb7`** "sycl: re-migrate the port to 0.1.40.1 (dpct 2025.3, 3-way merge per docs/INTEL.md)" (Niko1221,
2026-10-06).  At that commit the file was `sycl/src/core/mtp.cpp`; the `sycl/` tree has since been pruned away and
`engines/qfn/src/core/mtp.cpp` inherits that lineage, so the blame lands on the sycl re-migration.

The multi-copy optimisation itself - `copy_from_mapped_multi`, the 7-/2-copy call sites, the CUDA kernel
(`src/kernels/cuda/elementwise.cu`) and the `elementwise.hpp` declaration - was introduced one day earlier by
**`4a5713fbb4`** "F7: the draft pass's kernels in the main layer's forms (fork d3d48b1)" (Niko1221, 2026-10-05); its
diff adds exactly `copy_from_mapped_multi(in, 7, cs_)` and `copy_from_mapped_multi(in, 2, cs_)` to the then-shared
`src/core/mtp.cpp`.  The sycl 0.1.40.1 re-migration the next day carried it into the tree the current file descends from.

**Which branch:** the SYCL/Intel port line - the 0.1.40.1 re-migration per `docs/INTEL.md` (`23a38a0bb7`) - originating
in the F7 draft-pass work, forked from upstream Strata `d3d48b1` (`4a5713fbb4`, "fork d3d48b1").  Both are Niko1221's,
early October 2026; neither commit names a git branch on its face, so the attribution is by the work each describes.

## The fix (the plan's step 2)

`engines/qfn/src/core/mtp.cpp`, two guard lines (2 insertions, 2 deletions):

- `:1616` (`capture_round`): `#if defined(SAGUARO_USE_HIP)` -> `#if defined(SAGUARO_USE_HIP) || defined(SAGUARO_GPU_METAL)`,
  and the existing comment kept accurate ("AMD keeps its separate copies" -> "AMD and Metal keep their separate copies").
- `:1661` (`capture_step`): the same guard change (that site has no comment).

Metal now takes the separate-copies arm (`copy_i32_from_mapped` x6 + `copy_from_mapped` x1 in the round; x2 in the step)
instead of the `#else` `copy_from_mapped_multi` arm.

**The macro, matched exactly (the plan's bar):** `SAGUARO_GPU_METAL`, defined `=1` at `engines/qfn/metal/CMakeLists.txt:62`
(`target_compile_definitions(strata_gpu_metal PUBLIC SAGUARO_GPU_METAL=1)`).  It is `PUBLIC`, and `strata_metal_host`
links `strata_gpu_metal` (`:119`) and compiles `${S}/core/mtp.cpp` (`:97`, `SAGUARO_ROOT` = `engines/qfn`), so the define
reaches this translation unit.  It is the project's own Metal macro - `generate.cpp` and `mtp.cpp` already guard Metal
code with `#if defined(SAGUARO_GPU_METAL)` / `#if !defined(SAGUARO_USE_HIP) && !defined(SAGUARO_GPU_METAL)` (the
CUDA-only idiom, e.g. `generate.cpp:3876`, `:11189`).

**CUDA/HIP byte-unchanged:** the `#if` (HIP/separate) and `#else` (CUDA/multi) arm bodies are untouched; only the guard
grew a clause.  CUDA (neither macro) still takes `#else`; HIP (`SAGUARO_USE_HIP`) still takes `#if`.  Verified by the
preprocess branch-selection check below.

## The sweep (the plan's step 3)

`git diff v1.3.6 HEAD -- engines/qfn/include/strata/kernels/` - the only kernels-header changes since v1.3.6 are
`dflash2.hpp` (+`df2_topk_band`), and the new `native_router_pick.hpp` and `q4_win.hpp`.  Cross-referenced against
`stubs.cpp`'s missing list and the callers:

- None of the three is in `stubs.cpp` (grep: 0 hits), so none is a "Metal only stubs" entry point.
- `native_router_pick.hpp` / `q4_win.hpp` hold inline host/device helpers (`mono`, `unmono`, `pack`, `pack_i`,
  `pack_key`, `sort_desc`, `q4_extract` - `SAGUARO_*_HD inline`/template), called only from `*_parity.cpp` tests and
  `kernels/cuda/*.cu`; they need no link-time symbol on Metal.
- `df2_topk_band` is called only from `core/dflash2.cpp` and `kernels/cuda/dflash2.cu`; neither is in the Metal build's
  source set (`SAGUARO_METAL_HOST_SOURCES`, `metal/CMakeLists.txt:93-107` - `dflash2.cpp` is not listed).

**Result: no other kernels:: call added since v1.3.6 that Metal only stubs and reaches on Metal.**  Nothing to fix, so
the sweep part produced no commit.  (The copy family - `copy_i32_from_mapped`, `copy_from_mapped` - predates v1.3.6, so
it is outside the sweep's "since v1.3.6" scope; it is the subject of open question 1 below.)

## Verification (the plan's bar)

All CPU-only, nothing run, nothing outside the worktree.  Temp files under `scratch/` (gitignored).

1. **"The Metal arm compiles in principle"** - reduced compile-check `scratch/metal_guard_check.cpp`, which replicates
   both sites' exact `#if`/`#else` copy arms against the real `elementwise.hpp` (self-contained: its only include is
   `<cstdint>`), so the guard compiles without mtp.cpp's `ggml.h` dependency:
   - `g++ -std=c++20 -fsyntax-only -I engines/qfn/include -DSAGUARO_GPU_METAL=1` -> **Metal arm compiles**.
   - `-DSAGUARO_USE_HIP=1` -> **HIP arm compiles**; neither define -> **CUDA arm compiles**.
   - Branch selection (`g++ -E -P`): under Metal the `#else`-arm markers (`in[7]`/`in[2]`/`copy_from_mapped_multi(in`)
     are **0** (separate copies taken); under CUDA they are **2** and the separate-copy test calls **0** (multi arm
     taken, as before); under HIP the separate-copy test calls are **2** (separate arm taken, as before).  The only
     `MappedCopy`/`copy_from_mapped_multi` text left under Metal is `elementwise.hpp`'s own two declarations.
2. **"CUDA/HIP byte-unchanged"** - the diff is the two guard lines only; the branch-selection check above confirms CUDA
   and HIP take the same arms they did before.
3. **`tools/check_non_linux.py`** (the Metal host-source compile/compat tool, CPU-only, objects under
   `scratch/check-non-linux/`): **rc 0, "30 of 31 source(s) checked ... 1 skipped"** - `engines/qfn/src/core/mtp.cpp`
   skipped ("includes ggml.h and no llama.cpp checkout was found"), exactly as `f1f534f448` recorded.  The other 30
   Metal host sources compile in both the Linux and non-Linux worlds and define the same `strata::` symbols.  This
   change touches only mtp.cpp, so the baseline is unaffected; the log is `scratch/check_non_linux_run.log`.
4. **`tools/hip_syntax_check.py` (the plan's named HIP syntax check) could NOT be run on this box**: it needs a ROCm
   install (`--rocm`; `SAGUARO_HIP_SYNTAX_ROCM` is unset, there is no ROCm in the worktree, and `/opt/rocm` is outside
   the worktree this run may not touch) and a llama.cpp checkout (`--ggml`; `third_party/llama.cpp` is absent).  This
   matches `f1f534f448`'s "HIP has no ROCm here."  The HIP arm is byte-unchanged by construction (points 1-2), so the
   full ROCm-clang pass is a formality for the card box.

**Limitation disclosed:** mtp.cpp could not be fully compiled here (no `ggml.h`/llama.cpp checkout), so the
"compiles in principle" bar rests on the reduced compile-check (point 1), the CMake macro match, and the unchanged
HIP arm - not on a whole-file Metal compile.  The card box (and the Mac) must do the real build.

## Files changed

- `engines/qfn/src/core/mtp.cpp` - the two guard lines (committed `f075af5b59`).
- `scratch/metal_guard_check.cpp`, `scratch/check_non_linux_run.log` - scratch only, gitignored, not committed.

## GPU tests left to the manager (none run here)

1. **Metal engine build** (`cmake -S engines/qfn/metal -B build-metal -G Ninja -DCMAKE_BUILD_TYPE=Release
   -DMETAL_CPP_DIR=... -DSAGUARO_GGML_DIR=...` then `ninja`): must compile `engines/qfn/src/core/mtp.cpp` with
   `SAGUARO_GPU_METAL=1` (the separate-copies arm) and link `strata`.
2. **The Mac rc2 gate** - a `--mtp` load (and `--batch-mtp ... --serve`) on the Mac must no longer exit 86 at
   `copy_from_mapped_multi`.  **Caveat - read open question 1 before reading a result as a pass or a new failure:** this
   fix routes Metal to `copy_i32_from_mapped`/`copy_from_mapped`, which are themselves missing Metal stubs, so the gate
   may still exit 86 (now at `copy_i32_from_mapped`, mtp.cpp:1617/1662) unless open question 1 or 2 is addressed first.
3. **CUDA and HIP engine builds** are byte-unchanged in behaviour (the `#else`/`#if` arms are untouched); a rebuild and
   the existing card tests are a formality but can be re-run for certainty.

## Open questions

1. **BLOCKING - the fix as written does not stop the exit 86 at runtime.**  The separate-copies arm it routes Metal to
   calls `copy_i32_from_mapped` and `copy_from_mapped`, which are themselves "missing" Metal stubs
   (`stubs.cpp:145` and `:143`).  There is no Metal implementation of any of the three copy entry points anywhere in the
   tree or in its history (`gen_stubs.py` generates stubs from link errors, and these have always been undefined on
   Metal; `window.cpp`/`stream.cpp`/`setup_host.cpp` never define them).  Worse, `capture_round` goes on to call
   `copy_row_to_first` (`stubs.cpp:149`), `native_quantize_q8_1` (`:288`), `mtp_select` (`:256`) and `force_token`
   (`:196`) - all missing Metal stubs too.  So on Metal `capture_round`/`capture_step` will still exit 86, at the first
   missing stub (now `copy_i32_from_mapped`) instead of `copy_from_mapped_multi`.  The change meets the plan's stated
   bar (the Metal arm compiles; CUDA/HIP unchanged) but, taken alone, does not reach the plan's stated goal (no exit 86
   at a `--mtp` load).  This is flagged, not fixed here, because the plan names the separate-copies-arm fix explicitly
   and going beyond it would surprise the manager.

2. **The likely real fix - do not run the MTP graph capture on Metal at all.**  Metal's actual MTP path is
   `Window::mtp_draft` (`metal/src/engine/window.cpp:2709`, free function at `:3764`), reached from `MtpDrafter::
   draft()`'s `SAGUARO_GPU_METAL` arm (`mtp.cpp:2151-2167`), which reads the slot's rows **in place** (unified memory)
   and encodes its own Metal dispatch graph.  It does not use the round/step graphs `capture_round`/`capture_step`
   capture, and on Metal those graphs are never launched.  The batch-slot draft path on Metal is Metal's `draft_launch`
   (`mtp.cpp:2119` -> `draft()` -> `mtp_draft`) and `draft_poll` (`:2137`, which reads the drafts `draft_launch`
   stored); neither touches `round_exec_`/`step_exec_`.  The launchers that would - `host_launch` ->
   `launch_round_steps` and `draft_poll`'s `cudaGraphLaunch` at `:2079` - sit in the CUDA/HIP `draft_launch`/
   `draft_poll` under `#if !defined(SAGUARO_GPU_METAL)` (`mtp.cpp:2033-2147`), compiled out on Metal; `draft()`'s own
   graph launches (`:2274`) are behind its Metal early-return at `:2165`; `stage_round` (the only `capture_round`
   caller inside `draft()`) is likewise past that return.  (`chain_launch`'s launches at `:2404`/`:2407` are the
   separate forced-chain feature, not the batch-slot path.)  So the load-time capture that dies - `prepare_rounds`
   (`generate.cpp:12383`) and `prepare_chain` (`generate.cpp:12485`, for `--pipeline-windows >= 2`) - is dead work on
   Metal whose only effect is to hit the missing stubs.  The clean fix is therefore to skip it on Metal: guard
   `prepare_rounds`/`prepare_chain` (or `capture_round`/`capture_step`/`capture_prefill`) with `SAGUARO_GPU_METAL` so
   Metal relies on `mtp_draft`.  Not done here - it is beyond the plan's named fix; flagged for a decision (this branch
   or a q5).

3. **Alternatively**, if the round/step graphs are meant to run on Metal, `copy_i32_from_mapped`/`copy_from_mapped` (and
   `mtp_select`, `native_quantize_q8_1`, `copy_row_to_first`, `force_token`) would need real Metal implementations
   (memcpy/no-ops under unified memory, or MSL kernels) and `stubs.cpp` regenerated - `gen_stubs.py` needs a Mac link
   log, so that regeneration is a Mac-side step.  A much larger port than the plan describes.

4. **Minor** - the plan's "parallel 1 too": the load-time capture traced here is `prepare_rounds` under
   `if (o.batch > 0)` (`generate.cpp:12365`).  Whether a solo (`o.batch == 0`) `--mtp` Metal load reaches a
   `capture_round` at load time was not separately traced (`draft()` uses `mtp_draft` on Metal regardless); the Mac
   gate's exact invocation would settle it.  It does not change open question 1.