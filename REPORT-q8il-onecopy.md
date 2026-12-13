# REPORT-q8il-onecopy.md - GitHub issue #15 (ksanislo/saguaro): SAGUARO_SM61_Q8IL=1 gives non-finite logits on the P40

Role: coder, unattended, code-only on the cardless box (mangonel). Plan: `PLAN-q8il-onecopy.md`. Worktree
`/data/llm/saguaro-q1-q8il-onecopy`, branch `saguaro/q1-q8il-onecopy`, base `cde67168cb`. No GPU touched, nothing
outside the worktree, scratch only under `scratch/`, no sub-agents, `serve/qfn_engine.py` untouched (the generated-file
rule never came up: no Python-side change).

## Verdict on the issue

CONFIRMED, with the reporter's cause right and the tree's 1.3.6 attribution wrong. `native_mmvq_il` had no registry /
planes lookup at all: for an eligible Q8_0 matrix the one-copy path (`SAGUARO_Q8_ONE_COPY`, the Qwen4 default on
Pascal) uploads ONLY the packed planes and makes that pointer the matrix's `native_data`
(`engines/qfn/src/core/native_dense.cpp:383-404`, published at `:529-538`), and the verify window's IL arms pass
`native_data` straight to the kernel (`engines/qfn/src/core/verify.cpp:1756`, `:1837`, `:2085`). `IlQ8_0` walks the
pointer as 34-byte GGUF `Q80Block`s - over the planes it reads int8 quant bytes as fp16 block scales, so every dot is
garbage and the logits go non-finite at position 0. The kernel's arithmetic was never the problem (bitwise the
per-row kernel's, `q8il_rows_test`; the reporter's own `mmvq_il_parity` passed because it feeds GGUF-layout weights
only), so the 1.3.6 SETTINGS.md line "the cause is this card's execution of the batched kernel" was wrong - the
pointer was. Full chain at file:line in `scratch/q8il-onecopy/CAUSE.md` (commit `7017b2f30e`).

## The fix (commit `8ad343d1dd`, step 2)

- `engines/qfn/include/strata/kernels/native_mmvq.hpp`: the one-copy reader list now names `native_mmvq_il`, and the
  decline is a pure rule beside its declaration - `native_mmvq_il_declines_planes(int ggml_type, bool planes_key)`
  is true only for type 8 with a key `native_q8_0_planes_of()` recognizes (the header's contract, stated where the
  next reader will look).
- `engines/qfn/src/kernels/cuda/native_mmvq.cu`: inside `native_mmvq_il`, right after the existing
  `native_mmvq_il_supported` fallback and before any launch, a key `native_q8_0_planes_of()` recognizes declines and
  runs `native_mmvq` instead - bitwise the non-IL path's outputs (its `q8_packed_mmvq` reads the planes; a one-copy
  key never falls back to the GGUF-layout kernels, `:2139`/`:2145`). The decline is logged once
  (`g_q8il_declined`, the X11 idiom's counter): "saguaro q8 rows: the interleaved Q8_0 kernel declines the one-copy
  matrices (packed planes only, #15): their rows run native_mmvq's packed kernel (SAGUARO_Q8_ONE_COPY=0 keeps both)".
  The two-copy GGUF key (`SAGUARO_Q8_PACKED=1`, or `SAGUARO_Q8_ONE_COPY=0`) is not in `q8_planes_only()` and keeps
  the kernel, so `q8il_note`'s counter and "on" line are untouched there.
- Placement verified against every path that could launch `IlQ8_0`: the decline sits after the `supported()`
  fallback (which itself honours `g_tune_rows`, so a test's forced-rows call declines too) and before the
  `switch (ggml_type)` launch. HIP's `native_mmvq_il` is a stub that always falls back, and
  `native_q8_0_one_copy()` returns false under `__HIPCC__`, so the bug is unreachable there today.

## The audit (commit `3aa54e4b43`, step 3)

Every reader of `native_data` / the packed registries for Q8_0, traced in `scratch/q8il-onecopy/AUDIT.md`:
`native_mmvq_il` was the ONLY reader that could meet a one-copy key. The rest are registry-aware
(`native_q8_0_mmvq`/`q8_packed_mmvq`, `native_mmvq_pair` declines any registry key), planes-aware (the prompt
path's `dequant_f16` -> `dequant_bf16.cu`'s planes-aware `launch()`), throw loudly (`native_q8_0_f32`), or cannot
meet one (the main head keeps a separate packed copy, `native_head.cpp:82-83`; the PLE is excluded from packing;
Metal's stubs never register; the top-level Maya tree has no one-copy mechanism). Two observations and one
carry-forward recorded there: (1) the MTP draft head's in-place pack (`mtp.cpp:1047-1050`) registers in
`q8_packed_registry()` only, NOT in `q8_planes_only()` - a future IL caller over `dhead_` would need the same
decline and `native_q8_0_planes_of` would not recognize the in-place key; (2) with non-default `g_multi_exact=false`
the `:2145` decline plus the missing `:3266` throw could walk planes as GGUF in `native_q8_0_mmvq`; (3) carry-forward
for gfx12-q8-onecopy: `Gemm::native_mmq` (`prefill/gemm.cu:1616-1679`, HIP-only, `SAGUARO_DENSE_MMQ=1`) assumes
GGUF blocks and would meet the same bug if one-copy ever ships there (today the IL stub and the two-copy default
make it unreachable).

## The tests (commit `8c6f74e770`, step 4)

- `engines/qfn/src/kernels/mmvq_il_parity.cpp` gains `run_one_copy`, run for every Q8_0 case after its parity case:
  the packed planes alone, registered with `native_q8_0_planes_register` as the matrix's pointer (exactly the
  one-copy layout), must make `native_mmvq_il` decline - bitwise the `native_mmvq` fallback's outputs at every T
  (1-8, `MMVQ_IL_TMAX` honoured) and every rows choice (0/1/2/4), all finite, and `native_mmvq_sm61_q8il_taken()`
  must not move across the call. A two-copy GGUF key beside it (registered to the same planes) keeps the kernel:
  where `native_mmvq_il_supported` says the IL path is live, the control run's counter must move. Cleanup unregisters
  both keys and asserts `native_q8_0_planes_of` no longer answers. The header comment and the OK line
  ("...the table and the one-copy decline, bitwise") say so. This test needs a GPU - it is on the manager's list
  below.
- `engines/qfn/src/kernels/q8il_one_copy_select_test.cpp` (new, registered in `engines/qfn/CMakeLists.txt` after
  `q8il_rows_test`): the rule's pure half, CPU-only - `native_mmvq_il_declines_planes`' truth table ((8,true) ->
  true, (8,false) -> false, the other IL types 23/12/13/14/11 -> false). Runs green off-card two ways: through the
  project's own build (cmake configure with `-DSAGUARO_NATIVE_EXPERTS=OFF` - no network ggml fetch needed for a
  header-only CPU test - `ninja q8il_one_copy_select_test`, `ctest -R q8il_one_copy_select_test` -> Test #67 Passed)
  and directly (`g++ -std=c++20 -Wall -Wextra -Werror`, stricter than the project's `SAGUARO_WERROR=OFF` default).

## The docs (commit `c75989d8b0`, step 5)

- `CHANGELOG.md`: a new "### Saguaro 1.3.8 (unreleased)" section above 1.3.7-rc1 with the issue #15 bullet - the
  plan titles this work 1.3.8 while the branch's top section is 1.3.7-rc1 (`VERSION` = `1.3.7-rc1`), so the section
  is marked unreleased and the manager renames/dates it at release. The bullet says the switch does nothing for
  one-copy matrices, names both tests, and records that the sm_61 default stays off until the P40 check.
- `docs/SETTINGS.md:2493` (`SAGUARO_SM61_Q8IL` row): the wrong "this card's execution" attribution is replaced with
  the pointer cause (issue #15, fixed in 1.3.8), and the row now says the switch does nothing for one-copy matrices -
  their rows run the packed kernel whatever it says; `=1` only opts Q8_0 rows in where the weights are two-copy.

## Off-card checks, run here (the plan's list, with what this host could not do)

- `q8il_one_copy_select_test`: built and passed through cmake/ninja and ctest (above); also green under
  `g++ -Wall -Wextra -Werror`.
- `mmvq_il_parity.cpp` (modified): `g++ -std=c++20 -fsyntax-only` clean against the REAL CUDA headers
  (`-I /usr/local/cuda/include`) and against the Metal `metal_compat` stubs - all names and signatures resolve;
  the bitwise run itself needs the card (manager's list).
- `native_mmvq.cu` (modified): the plan names `nvcc -fsyntax-only (sm_61)`. Two facts about this host: nvcc has no
  `-fsyntax-only` option at all (CUDA 13.1: "nvcc fatal: Unknown option"), and CUDA 13.1 dropped sm_61 (the oldest
  arch is `compute_75`; the P40's build path is CUDA 12.0, which this box does not have). The strongest equivalent
  run here: `nvcc -std=c++20 --ptx -arch=sm_75 -I engines/qfn/include .../native_mmvq.cu` -> rc 0, a 31 MB PTX out,
  148 warnings all at the single pre-existing line 1260 (a `Q5KTraits` instantiation this work does not touch; no
  warning or error near the change). The sm_61 compile is the manager's (below).
- `tools/check_non_linux.py`: 30 of 31 sources clean (Linux and non-Linux worlds define the same `strata::`
  symbols), rc 0. One SKIP, named not hidden: `src/core/mtp.cpp` includes `ggml.h` and this worktree has no
  llama.cpp checkout (`engines/qfn/third_party/ggml` is headers only); the qfn-metal CI job compiles it with the
  real ggml. None of this work's files are in the Metal host-source set, so the check is a clean baseline, not a
  verdict on the change.

## The P40 card check (the manager's; the plan requires it here)

On the CUDA 12.0 / sm_61 box, from this branch (`saguaro/q1-q8il-onecopy`):

1. The plan's sm_61 compile (the off-card item this host could not run):
   `nvcc -std=c++20 --ptx -arch=sm_61 -I engines/qfn/include engines/qfn/src/kernels/cuda/native_mmvq.cu -o /dev/null`
   (or `-c` to a scratch object; nvcc has no `-fsyntax-only`). Expect rc 0.
2. Build the engine and the two test targets, then run the parity test on the P40:
   `SAGUARO_SM61_Q8IL=1 ./mmvq_il_parity` (build dir as usual). Expect the OK line
   "mmvq_il_parity: OK (every case, T 1-8, rows 1/2/4, the table and the one-copy decline, bitwise)", and on stderr
   exactly one decline line ("saguaro q8 rows: the interleaved Q8_0 kernel declines the one-copy matrices ...") plus
   the kernel's "saguaro q8 rows sm61: on - ..." line from the GGUF-key control (the switch is on for the process,
   cc 6.1). A FAIL line would name the case, T and rows.
3. The reporter's failure case, end to end: the Qwen4 Q8_0 model with `SAGUARO_SM61_Q8IL=1` (one-copy on by
   default). Expect: finite logits from position 0 and a greedy run bitwise the `SAGUARO_SM61_Q8IL` unset run's (the
   one-copy matrices' rows run `native_mmvq`'s packed kernel either way); on stderr the decline line once and NO
   "saguaro q8 rows sm61:" line (the kernel takes no call on a one-copy load - `native_mmvq_sm61_q8il_taken()`
   stays 0).
4. The control that already worked for the reporter, still working: `SAGUARO_Q8_ONE_COPY=0 SAGUARO_SM61_Q8IL=1`
   (two-copy). Expect the "saguaro q8 rows sm61: on - ..." line (the kernel takes calls), finite output, and the
   rows-a-warp speed applies; optionally `./mmvq_il_parity --bench --emit-table` to retune (two-copy only - the
   decline means one-copy shapes measure the packed kernel, by design).
5. If 2-4 are green, the manager may decide whether to turn the sm_61 default back on (out of this plan's scope;
   the CHANGELOG bullet and the SETTINGS row both say the default stays off until then).

## Follow-up idea (report-only, per the plan)

An IL variant over the planes - `IlQ8_0` reading the qs plane with dp4a and the separate fp16 d plane instead of
walking GGUF blocks - would let `SAGUARO_SM61_Q8IL` speed up one-copy matrices instead of declining them (the decline
buys correctness, not speed, for those shapes). Not implemented here; it needs its own parity case (a planes-key
input, bitwise against `q8_packed_mmvq`'s outputs) and the MTP-head observation above settled first (an in-place key
is not a `q8_planes_only()` key).

## Constraints honoured

No GPU touched (nothing compiled for execution ran here; the PTX compile and the checks above are CPU-only); every
path inside the worktree except the sanctioned `/opt/llm/saguaro/.venv/bin/python` (used for
`tools/check_non_linux.py`); relative paths only; temp files under `scratch/` only (`scratch/q8il-onecopy/`,
`scratch/build-q8il-onecopy/` - both gitignored); one commit per plan step, each staging exactly its files (no
`git add -A`); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; no attribution
trailers on any commit; `serve/qfn_engine.py` not edited. `scratch/q8il-onecopy/CAUSE.md` and `AUDIT.md` and this
report are force-added past the gitignored `scratch/` (`.gitignore:22`) and the shared exclude that names
`REPORT-*.md`, the house way.