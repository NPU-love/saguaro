# REVIEW-RESULT.md - review of the q8il-onecopy branch against PLAN/REPORT-q8il-onecopy.md

**Verdict: MERGE-WITH-NITS**

The code fix is correct, the off-card tests are real and green, the audit is accurate, and the house rules
hold. One MEDIUM finding: the report's P40 card-check step 3 states two stderr/output expectations that are
wrong (the main head's IL arm takes the kernel even on a one-copy load, so the "saguaro q8 rows sm61: on"
line WILL print and `native_mmvq_sm61_q8il_taken()` will NOT stay 0; and the end-to-end "bitwise the unset
run's" greedy claim over-reaches past the dense projections). The code does not need to change - the report's
checklist does, and the manager must read step 3 with this correction before running the card check. Four
nits follow. No finding blocks the merge.

Reviewed: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (6 commits: 7017b2f30e CAUSE,
8ad343d1dd the decline, 3aa54e4b43 the audit, 8c6f74e770 the tests, c75989d8b0 the docs, c6e000440d the
report). Reviewer ran CPU-only checks only; no GPU touched; nothing outside the worktree; scratch under
`scratch/review-q8il/` (gitignored).

## What I verified myself (all CPU-only, this run)

- `q8il_one_copy_select_test`: fresh cmake/ninja link through the project's own build
  (`scratch/build-q8il-onecopy`, `-DSAGUARO_NATIVE_EXPERTS=OFF`) + `ctest -R q8il_one_copy_select_test` ->
  Test #67 Passed; also built and passed directly with `g++ -std=c++20 -Wall -Wextra -Werror`. The report's
  claims match.
- `engines/qfn/src/kernels/mmvq_il_parity.cpp` (modified): `g++ -std=c++20 -fsyntax-only -Wall -Wextra
  -I engines/qfn/include -I /usr/local/cuda/include` -> rc 0, no warnings. The file has no `<<<` launches,
  so the host syntax check is complete for it. The bitwise run needs the card (manager's list below).
- `engines/qfn/src/kernels/cuda/native_mmvq.cu` (modified): `nvcc -std=c++20 --ptx -arch=sm_75 -I
  engines/qfn/include ...` -> rc 0, a 31 MB PTX, 147 warnings - every one at the pre-existing line 1260
  (a `#pragma unroll` inside the imported template, last touched by the tree's import commit 4f780fe714),
  none near the change. The report's two host facts re-confirmed: nvcc 13.1 has no `-fsyntax-only`
  ("nvcc fatal: Unknown option") and dropped sm_61 (`--list-gpu-arch` oldest is compute_75). The sm_61
  compile stays the manager's (CUDA 12.0 box).
- `tools/check_non_linux.py` (venv python): 30 of 31 sources clean, rc 0, the same one SKIP the report
  names (`src/core/mtp.cpp` includes ggml.h, no llama.cpp checkout in this worktree). None of this work's
  files are in the Metal host-source set.
- No secrets and no out-of-repo paths in the diff (scanned the full diff; the only absolute paths anywhere
  are in the report's prose - the worktree itself, the sanctioned `/opt/llm/saguaro/.venv/bin/python`, and
  the system CUDA header dir). `serve/qfn_engine.py` is NOT in the diff (0 hits) - the generated-file rule
  never came up, as the report says. No commit in the range carries a Co-Authored-By / Claude-Session /
  Assisted-by trailer. Worktree was clean before this review.

## Verified correct (file:line)

- **The decline is in the right place and cannot be bypassed.** The rule is pure and header-side:
  `native_mmvq_il_declines_planes(ggml_type, planes_key)` = `ggml_type == 8 && planes_key`
  (`engines/qfn/include/strata/kernels/native_mmvq.hpp:198`). The consult sits inside `native_mmvq_il` after
  the `native_mmvq_il_supported` fallback and before any launch or `validate_*`
  (`engines/qfn/src/kernels/cuda/native_mmvq.cu:3745-3756`); the fallback it takes on a decline is the same
  `native_mmvq(...)` call the existing unsupported path makes (:3742-3743). `IlQ8_0` is launched from exactly
  one site, the type-8 arm of that switch (:3771) - grep finds no other `launch_il_rows<IlQ8_0>` in the
  tree - so every path that could walk a one-copy key as GGUF blocks passes the decline. The four
  `native_mmvq_il` callers are all in verify.cpp (:1756, :1837, :2085, :2879), matching CAUSE.md.
- **The predicate is sound.** Only Q8_0 ever enters `q8_planes_only()`: the only engine caller of
  `native_q8_0_planes_register` is the one-copy dense publish (`engines/qfn/src/core/native_dense.cpp:534`,
  upload at :383-404), plus two tests (`q8_one_copy_parity.cpp:96`, `mmvq_il_parity.cpp:248`).
  `native_q8_0_planes_of` answers for those keys only (`native_mmvq.cu:2422-2429`), so a two-copy GGUF key
  (`SAGUARO_Q8_PACKED=1` or `SAGUARO_Q8_ONE_COPY=0`) and every non-Q8_0 pointer keep the kernel - the
  reporter's working control. The MTP draft head's in-place pack registers in `q8_packed_registry()` only
  (`native_mmvq.cu:2459`, via `mtp.cpp:1047-1050`) and no IL caller reaches it - AUDIT item 6a's caveat is
  accurate. HIP is unreachable: `native_q8_0_one_copy()` returns false under `__HIPCC__` (:2404-2415) and
  the HIP `native_mmvq_il` stub always falls back (:3777-3785).
- **The fallback is bitwise the non-IL path's and never re-walks planes as GGUF.** `native_mmvq` ->
  `native_q8_0_mmvq` -> `q8_packed_mmvq` finds the one-copy key in the registry; both of its GGUF-fallback
  returns are gated on `!q8_planes_only().count(weights)` (:2139, :2145), so a one-copy key always ends in
  the Pascal or the exact packed kernel (ncols 1-8, :2153-2162), and a shape the packed kernels cannot take
  throws loudly instead (:3266-3267). `native_mmvq_pair` declines any registry key up front (:3240-3244) and
  `native_q8_0_f32` throws (:3286-3287) - the audit's "registry-aware / planes-aware / throws / cannot meet
  one" taxonomy checks out on spot-checks of every CUDA item.
- **Feature OFF is byte-identical in behaviour.** With `SAGUARO_SM61_Q8IL` unset, `il_rows` returns 0 for
  type 8 (`native_mmvq.cu:3615`, `:3633`) so `native_mmvq_il_supported` is false and the pre-existing
  fallback runs before the new code - the decline is unreachable for Q8_0 in production (`g_tune_rows` is
  test-only: `native_mmvq_il_tune`'s callers are the parity tests). For the other IL types the rule can
  never fire (`ggml_type == 8`), so outputs are unchanged; the only delta is one `native_q8_0_planes_of`
  lookup per IL call that passes `supported()` (see NIT-3). No new log line can print with the feature off
  (the decline note fires only on a real decline). `SAGUARO_Q8_ONE_COPY=0` keeps the kernel exactly as
  before (the key is not in planes_only).
- **Locks / threads / stdout.** No locks exist around the registries - they are function-local static
  `unordered_map`s (`native_mmvq.cu:2096-2103`) - so there is no nested-acquire hazard; the decline adds one
  more read-side lookup with the same discipline the existing `q8_packed_mmvq` readers already have
  (registration happens at load, `native_dense.cpp:529-538`). The decline note is a single
  `fprintf(stderr, ...)` + `fflush` behind a once-only relaxed atomic counter (`native_mmvq.cu:3723-3728`),
  the same X11 idiom as `q8il_note` (:3703-3719) - one line, one write, no interleaving beyond the
  codebase's existing pattern.
- **The tests really exercise the change.** `mmvq_il_parity.cpp`'s `run_one_copy` (:217-336) reproduces the
  exact one-copy layout (packed planes alone, registered via `native_q8_0_planes_register` as the matrix's
  pointer, :248) and requires `native_mmvq_il` to give `native_mmvq`'s bits at every T 1-8 and every rows
  choice 0/1/2/4, all finite, with `native_mmvq_sm61_q8il_taken()` unmoved; the GGUF key beside it must
  keep the kernel where IL is live (:296-304); cleanup asserts the key is gone (:323-327). The eligibility
  SKIP, the `sane_half` weight staging and the registry cleanup all match the helpers the file already
  uses. The CPU test pins the rule's truth table (type 8 only, planes key only; the other IL types
  false). The plan's split (parity needs a GPU, the selection test does not) is exactly what landed.
- **Docs and CHANGELOG.** The CHANGELOG's new "### Saguaro 1.3.8 (unreleased)" section sits above 1.3.7-rc1
  (`VERSION` = `1.3.7-rc1`) - the mismatch is disclosed in the report and left to the manager at release.
  The `SAGUARO_SM61_Q8IL` row (`docs/SETTINGS.md:2493`) now carries the pointer cause and says the switch
  does nothing for one-copy matrices, as the plan required.
- **House rules.** One commit per plan step, each staging exactly its files (verified per commit); no
  `git add -A`; CAUSE.md/AUDIT.md/REPORT force-added past the ignores the house way; `serve/qfn_engine.py`
  untouched.

## Findings, by severity

### MEDIUM-1 - the report's P40 card-check step 3 expectations are wrong (REPORT-q8il-onecopy.md:116-120)

Step 3 expects, for the reporter's failure case (Qwen4 Q8_0, `SAGUARO_SM61_Q8IL=1`, one-copy default):
"on stderr the decline line once and NO 'saguaro q8 rows sm61:' line (the kernel takes no call on a
one-copy load - `native_mmvq_sm61_q8il_taken()` stays 0)", and "a greedy run bitwise the
`SAGUARO_SM61_Q8IL` unset run's". Both over-reach:

- The main head is NOT one-copy. `NativeHead::load` uploads the GGUF blocks and packs a SEPARATE copy
  (`engines/qfn/src/core/native_head.cpp:82-83` -> `q8_sm60_pack_impl`, `native_mmvq.cu:2327-2360`, which
  cudaMallocs its own planes and registers under the GGUF pointer), so `head_->weights()` is a GGUF key,
  never in `q8_planes_only()` -> not declined. The head's IL arm (`engines/qfn/src/core/verify.cpp:2879`)
  fires on a one-copy load whenever T >= 2 (`g_mmvq_il()` default-on, verify.cpp:184; `sm61_table_on()`
  default-on for cc 6.1; the type-8 table row is `{0, 2, 2, 2, 2}` wherever `SAGUARO_SM61_Q8IL=1`,
  `native_mmvq.cu:3446`), `IlQ8_0` walks the head's GGUF blocks correctly, `q8il_note()` prints
  "saguaro q8 rows sm61: on - ..." on the first take and `taken()` grows. AUDIT item 5's own note - "IL-exact
  vs non-IL-Pascal-last-bits on the head is the reporter's observed mix" - can only happen if the head's IL
  arm took the call. So the manager WILL see the "on" line alongside the decline line, and `taken()` will NOT
  stay 0; read naively, that looks like the fix failed.
- Consequently "greedy bitwise the unset run's" is guaranteed only for the dense projections (decline ->
  `native_mmvq` either way); the head switches from `native_mmvq`'s packed/GGUF kernel to the IL kernel, and
  per AUDIT item 5 those can differ in last bits (pre-existing, out of scope for this fix). The end-to-end
  bitwise claim is stronger than the audit itself supports.

The fix itself is unaffected (the head's path is correct before and after - the bug was always the dense
pointers), but the checklist must be corrected before the card check: expected stderr for step 3 is the
decline line once AND the "on" line once (from the head's first take, total takes < 8192); the comparison
that proves the fix is finite logits from position 0 plus bitwise-identical DENSE rows - the head's bits may
legitimately differ in last bits, pre-existing.

### NIT-1 - the report's step 2 misattributes the "on" line (REPORT-q8il-onecopy.md:111-115)

With `SAGUARO_SM61_Q8IL=1 ./mmvq_il_parity`, the "saguaro q8 rows sm61: on - ..." line prints on the first
type-8 take, which is `run_case`'s first Q8_0 case (GGUF key, `native_mmvq_il_tune` 1/2/4 -
`mmvq_il_parity.cpp:147-150`), i.e. BEFORE `run_one_copy`'s GGUF-key control runs, not "from the
GGUF-key control". Both expected lines are present and each appears once (total takes < 8192), so the check
is still executable - only the attribution is off. Same correction class as MEDIUM-1: the line's presence,
not its source, is what matters.

### NIT-2 - missing trailing newline (engines/qfn/src/kernels/q8il_one_copy_select_test.cpp:30)

The new test file ends without a newline ("\ No newline at end of file" in the diff). Cosmetic; the file
compiles and passes.

### NIT-3 - the planes lookup is not gated on type 8 (engines/qfn/src/kernels/cuda/native_mmvq.cu:3752)

`native_q8_0_planes_of(weights, planes)` is evaluated on every `native_mmvq_il` call that passes
`supported()` - including types 23/12/13/14/11, where the rule (`native_mmvq.hpp:198`) can never fire. On a
one-copy load that is a wasted hash lookup per IL call of those types (empty-registry short-circuit
otherwise, :2423). No output change; the cost is negligible against a kernel launch; a
`ggml_type == 8 &&` gate before the lookup would be tidier. Style/perf nit only.

### NIT-4 - commit 8c6f74e770's message says "nvcc is not on this host"

nvcc 13.1 IS on this host (`/usr/local/cuda/bin/nvcc`, just not on PATH) - the report itself is accurate
("nvcc has no -fsyntax-only", CUDA 13.1 dropped sm_61; both re-verified here). Commit messages are history
and not worth rewriting; noted so the record is not misleading.

### Observations (pre-existing, recorded by the report itself - no action owed by this diff)

- The registries are lock-free statics (`native_mmvq.cu:2096-2103`); the decline adds a reader, not a new
  race class (load-time registration, decode-time reads - the existing `q8_packed_mmvq` readers have the
  same shape).
- AUDIT item 6b: with non-default `g_multi_exact=false` (test-only, `native_mmvq_set_multi_exact`, default
  true at :1160), an in-place-packed key at ncols > 1 misses `:2145`'s decline and the `:3266` throw, so
  `small_mmvq` would walk in-place planes as GGUF. Latent, pre-existing, correctly recorded as an
  observation.
- AUDIT item 6a's future-caller caveat (an IL caller over the MTP draft head would need the same decline,
  and `planes_of` would not recognize the in-place key) and the gfx12 `Gemm::native_mmq` carry-forward are
  accurate as written.

## The manager's GPU list (not run here - no GPU touched by this review)

On the CUDA 12.0 / sm_61 box, from `saguaro/q1-q8il-onecopy`:

1. The sm_61 compile this host could not run (CUDA 13.1 dropped sm_61):
   `nvcc -std=c++20 --ptx -arch=sm_61 -I engines/qfn/include engines/qfn/src/kernels/cuda/native_mmvq.cu -o /dev/null`
   (or `-c` to a scratch object). Expect rc 0.
2. Build the engine and `mmvq_il_parity`, then `SAGUARO_SM61_Q8IL=1 ./mmvq_il_parity` - expect the OK line
   ("...the table and the one-copy decline, bitwise"), one decline line, and one "saguaro q8 rows sm61: on"
   line (NIT-1: it comes from `run_case`'s first Q8_0 take, before the decline line).
3. The reporter's case end to end: Qwen4 Q8_0 with `SAGUARO_SM61_Q8IL=1` - expect finite logits from
   position 0, one decline line, and the "on" line too (MEDIUM-1: the head's IL arm takes the kernel - the
   report's "no 'on' line / taken() stays 0" expectation is wrong); greedy output should match the unset
   run's on the dense projections - head last-bit differences are pre-existing (AUDIT item 5), not a
   regression of this fix.
4. The two-copy control: `SAGUARO_Q8_ONE_COPY=0 SAGUARO_SM61_Q8IL=1` - expect the "on" line, finite output,
   and the rows-a-warp speed; optionally `./mmvq_il_parity --bench --emit-table` (two-copy only, by design).
5. The default-flip decision stays the manager's (out of this plan's scope; both docs say the sm_61 default
   stays off until this check passes - with MEDIUM-1's corrections applied).

## Bottom line

The decline is the right fix in the right place with the right predicate, feature-OFF behaviour is
byte-identical, the tests pin both halves of the change, and the audit is honest about what it found and
what it left. Merge the code; correct the report's step 2/3 expectations (MEDIUM-1, NIT-1) before the
manager's card check, or treat this review's corrections as authoritative for those two steps.