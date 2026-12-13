# REVIEW-RESULT-dp4a-tab-byvalue

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (4 commits: `f1c9f6d7f2` fix, `a2b9fce640` test,
`ba039976fe` docs, `6966ecaa03` report) against `PLAN-dp4a-tab-byvalue.md` and `REPORT-dp4a-tab-byvalue.md`.
Read-only review: no code edited, no GPU touched, nothing outside the worktree read, written or listed.

## Findings

### Nits (no action required to merge)

1. **`engines/qfn/src/kernels/dp4a_tab_test.cpp:150`** - the file has no trailing newline (the diff carries
   `\ No newline at end of file`; the file ends `...return 0;}`). Cosmetic.
2. **`REPORT-dp4a-tab-byvalue.md:91`** cites `gemm.cu:1123-1126` for `hgemm_sm60_for`; the file is
   `engines/qfn/src/prefill/gemm.cu:1123-1126` (line numbers right, directory missing). Related: the report's
   recipe at `:113` for the host-branch syntax check ("-D__HIPCC__ with `__host__`/`__device__`/`__global__`
   stubbed") is incomplete - `dp4a.hpp:49-55` also needs `__forceinline__` and `__nanosleep` stubbed (I added
   both to reproduce a clean compile; the check itself is clean).
3. **`docs/DIVERGENCE.md:613`** still says the tiles are "aimed at the FP16-dequant read path the sm_61 audit
   found compute-bound", which the corrected `docs/SETTINGS.md:2461` now walks back for a P40. The report
   discloses this and the plan named only SETTINGS.md and the CHANGELOG, so it is in scope as left - but the
   two documents now read differently on the same switch.

### Observations (verified, not defects)

4. **The new capacity check is unreachable today** (`engines/qfn/src/prefill/moe_mmq.cu:607-610`):
   `MMQ_GROUP = 16` (`engines/qfn/src/prefill/prefill.cpp:1361`) `== kGatherGroupMax == kTabMax`, and the
   pointer-table launch below makes the same refusal (`moe_mmq.cu:638-641`). Defensive, consistent, and exactly
   what the plan asked for ("apply the same p.n <= kGatherGroupMax check").
5. **`set_tab` truncates silently at `kTabMax`** (`engines/qfn/include/strata/kernels/dp4a_mmq.hpp:325`); the
   only caller checks capacity first (`moe_mmq.cu:607-611`) and the doc comment (`dp4a_mmq.hpp:322-323`) states
   the contract. Fine as is.
6. **Inherent test gap, disclosed**: `dp4a_tab_test` pins `set_tab`/`expert_base`/shape - the functions the
   kernel calls - but cannot pin that `tile_kernel` takes `Tab` by value or that `moe_mmq.cu` passes it; that
   half is the manager's compile check (GPU list 1). The `static_assert` at `moe_mmq.cu:27-28` ties the
   capacities, and the branch's host half compiles clean under g++ (verified, below).

## What I verified (with file:line)

**The bug is real, at the base commit.** `engines/qfn/src/kernels/cuda/dp4a_mmq.cu:149` (base) dereferenced
`tab[e]` on the device; `engines/qfn/src/prefill/moe_mmq.cu:598` (base) handed it `p.tab->p` - the address of
the prompt path's host stack local (`engines/qfn/src/prefill/prefill.cpp:5813` `mmq::WeightTab tgu, td;`,
filled at `:5863-5870`, attached at `:5946`/`:5975` only under `direct`). The llama.cpp branch beside it copies
into a by-value argument (`moe_mmq.cu:643-644`, `moe_mmq_tab.cuh:76-87`). The reporter's analysis checks out.

**The fix is correct and complete.**
- `Launch` now owns `Tab { const void* p[16]; }` + `has_tab`
  (`engines/qfn/include/strata/kernels/dp4a_mmq.hpp:288-318`), moved outside the CUDA-only block;
  `Tab` is `static_assert`ed trivially copyable (`:299`).
- `set_tab` copies the addresses by value (`dp4a_mmq.hpp:324-327`); `expert_base` is the one addressing
  expression, called by the kernel itself (`dp4a_mmq.hpp:331-333`, `dp4a_mmq.cu:151`).
- `tile_kernel` takes `Tab tab, bool use_tab` by value (`dp4a_mmq.cu:123`); `run()` passes `l.tab, l.has_tab`
  (`dp4a_mmq.cu:242`). 13 arguments against 13 parameters, in order (counted both sides); ~224 bytes of kernel
  parameter including the 128-byte table - far under any sm_61 limit.
- The dp4a branch copies through `set_tab` with the same capacity refusal as the pointer-table launch
  (`moe_mmq.cu:604-612` vs `:638-641`); `kTabMax == kGatherGroupMax` is `static_assert`ed
  (`moe_mmq.cu:27-28`, HIP-guarded like the include at `:14-16` and the branch at `:594`).
- HIP stubs still see `Launch` (`dp4a_mmq.cu:22-31`); the only production constructor is `moe_mmq.cu:602`
  (the CPU test constructs one too, via a namespace alias - it never launches).

**Feature OFF is byte-identical.** The branch is guarded by `dp4a::active() && supported(p.type)`
(`moe_mmq.cu:595`; `active()` is env + all-cards-cc-6.x, `dp4a_mmq.cu:259-275`); with the switch unset the
code below runs exactly as at base. The header move is additive (pure data, no CUDA names), the static_assert
is compile-time, the CMake change only adds a test target (`engines/qfn/CMakeLists.txt:1971-1976`), and the
docs/CHANGELOG have no runtime effect. With DIRECT off, `has_tab == false` takes the `w + e * expert_bytes`
arm - the old `tab == nullptr` arm, same addresses.

**No other host-pointer table reaches a kernel** (plan step 2 - I re-ran the coder's scan independently):
`scratch/scan_kernel_tables.py` finds 40 pointer-to-pointer kernel parameters, 39 in `src/ik2/`
(`ik2_kernels.cu`, `ik2_off.cu`) + 1 in `tests/ik2_pascal_bench.cu`, **zero in `engines/`** - and the scan
regex does match the old dp4a signature (tested). The ik2 tables are safe by construction: built on the device
(`src/ik2/ik2_kernels.cu:9009` `grp_fill_kernel`) or `cudaMemcpy`'d up before the launch
(`src/ik2/ik2_main.cu:2692`, `Layer::tab_blob`). Every pointer-table struct elsewhere is passed by value:
`GroupArgs` (`moe_mmq.cu:89-93`), `GuardTab` (`moe_mmq.cu:312`), `mmq_x_tab` unrolled into 16 `const char*`
parameters (`moe_mmq_tab.cuh:76-87`). The dp4a branch was the only offender, as the report says.

**The docs' second-finding claims check out** against the pinned llama.cpp checkout the configure fetched
(`scratch/build-dp4a-tab/_deps/strata_llamacpp-src`, inside the worktree):
- `mmq-config-pascal-dp4a.cuh` carries tile configs for Q4_K/Q5_K (22 CASE lines), Q5_1 (`:62-72`), Q6_K
  (`:136+`), Q8_0 (`:74-84`) - the five types `dp4a::kind_of()` covers (`dp4a_mmq.cu:61-70`).
- `mmq.cuh:255-257` selects it for `cc >= GGML_CUDA_CC_DP4A` (= 610, `common.cuh:51`).
- The Q6_K Pascal config is nthreads 256 / I 64 / J 8..64 per the `CASE` macro signature (`mmq.cuh:206`).
- `hgemm_sm60_for` defaults to `cc == 60` (`engines/qfn/src/prefill/gemm.cu:1123-1126`); `SAGUARO_MMQ_KQ`
  defaults on (`moe_mmq.cu:54-57`); a missing `libsaguaro_kq` is logged and sends those experts to the FP16
  path (`engines/qfn/src/prefill/mmq_kq_loader.cpp:114-116`); K-quants ride `kq::run` under the standard build
  (`moe_mmq.cu:680-688`, `SAGUARO_KQ_DSO` at `engines/qfn/CMakeLists.txt:2456`), Q8_0 through the engine's own
  instance (`moe_mmq.cu:668`). So on a P40 the defaults are MMQ (itself dp4a on Pascal), not the FP16 dequant
  path - the corrected SETTINGS.md row and CHANGELOG entries are right.

**Housekeeping.** `serve/qfn_engine.py` untouched (absent from the diff). No secrets, no paths outside the
repo (the test uses synthetic `0x7f00...` addresses and never dereferences them). `scratch/` is git-ignored
(0 tracked files). Commits are scoped per step (fix / test / docs; step 2 - the scan - produced no code
change), each `git add`ing only its files; no Co-Authored-By/Assisted-by lines. The working tree is clean.

## Tests I ran (the plan's modules, one at a time, CPU-only)

| check | result |
|---|---|
| `cmake` configure + `ninja dp4a_tab_test` in `scratch/build-dp4a-tab` | clean, up to date |
| `ctest -R ^dp4a_tab_test$` | **Passed** - test #67, 97 checks, rc 0 (matches the report) |
| the test under `g++ -std=c++20 -Wall -Wextra -Werror -fsanitize=address,undefined` | clean, 97 checks (reproduces the report's sanitizer run) |
| `g++ -fsyntax-only` on `dp4a_tile_parity.cpp`, `dp4a_tile_bench.cpp` (the changed header's other consumers) | clean |
| `g++ -fsyntax-only` on `scratch/moe_mmq_dp4a_branch_check.cpp` (the branch's host half, `-D__HIPCC__` + stubs) | clean |
| `python3 tools/check_non_linux.py` | **rc 0** - 30 of 31 sources, 1 skipped (`src/core/mtp.cpp`: no llama.cpp checkout) - matches the report |
| `python3 scratch/scan_kernel_tables.py` (re-run of the coder's scan) | 40 hits, none in `engines/` - matches the report |

`nvcc` is not on this box (checked), so the plan's `nvcc -fsyntax-only` could not be run here - as the report
says; it is GPU-list item 1 below. `tools/test_settings_doc.py` and `tools/test_qfn_cmake.py` were not run:
the plan does not name them (same reason as the report's note).

## GPU tests left to the manager (none run here)

1. **The engine build** - `nvcc -fsyntax-only -arch=sm_61` (or the real build) on
   `engines/qfn/src/kernels/cuda/dp4a_mmq.cu` and `engines/qfn/src/prefill/moe_mmq.cu`. The kernel signature,
   the 13-argument launch and the host half are hand- and g++-checked here, but only the card box compiles the
   device half.
2. **The crash is gone** - the reporter's failing configuration: 2x Tesla P40, UD-Q6_K, context 1048576,
   `SAGUARO_MMQ_DIRECT=1 SAGUARO_SIDE_MIXER=2 SAGUARO_ARGMAX_ROWS_SM61=1 SAGUARO_MMQ_DP4A=1`, then a >= 2K-token
   prompt. Expect the `saguaro: prompt expert products on int8 dp4a tiles` line, no `prefill copy_i32`, no Xid 31
   in `dmesg`. Then the same with `SAGUARO_MMQ_DIRECT=0`.
3. **The per-quant A/B** from the report's tables A/B on Paul's P40 (the plan's second finding): the five covered
   quants with DP4A on/off under DIRECT=1 and DIRECT=0, plus the FP16-path cases (`SAGUARO_MMQ_KQ=0`,
   `SAGUARO_PREFILL_MMQ=0`, a P100 if one is to hand).
4. Optionally `dp4a_tile_parity` on the card box (regression check; the arithmetic is unchanged by this run).
5. Optionally `tools/test_settings_doc.py` and `tools/test_qfn_cmake.py` (the report flagged both as worth a
   pass; they cover the two doc/build files this run edited).