# REPORT-port-zerocopy-combine

**Plan:** `PLAN-port-zerocopy-combine.md` (base `cde67168cb` on `saguaro/q1-rel-137`, VERSION 1.3.7-rc1; the plan
heads 1.3.8, shortlist-138 item 2).  Code-only port of the `STRATA_ZERO_COPY_COMBINE` half of Strata PR #9539
(open, Niko1221/Strata; read via `gh pr diff` - scratch/pr9539.diff).  The `STRATA_ADAPT_FETCH_DMA` half is N/A:
this tree has no ADAPT_FETCH (no `fetch_admit` anywhere in engines/qfn/src).
**Branch:** `saguaro/q1-port-zerocopy-combine`.  **Commits:** `0fc0808966` (kernel), `74d11e19e9` (wiring),
`79f9b0e823` (parity test), `7bb4a2df5c` (NOTICE credit).

## What changed

**Kernel - `engines/qfn/src/kernels/cuda/native_moe.cu` + `include/strata/kernels/native_moe.hpp`** (commit
`0fc0808966`): `combine_topk_vec4_hits` (native_moe.cu:106) now takes a hit row's part as `0.0f + hit` and never
reads `parts4` for it (:135, :147).  Bitwise unchanged for the existing fused path: the window's copy left the hit
rows `+0.0` (`copy_rows_from_mapped_kernel` writes +0.0 for them, elementwise.cu:259-260) and `0.0f + hit` is that
add's rounding - the same form the tree already uses in `combine`'s ZADD (native_moe.cu:49-51) and in
`native_moe_combine_multi_hits`.  It is what lets the zero-copy combine point `parts` at the pinned `m_ymiss_`
block: the hit rows there must not cross PCIe (they hold anything - see below - and reading them would cost PCIe
bandwidth for nothing).  The header's contract comment names the new reading.

**Wiring - `engines/qfn/src/core/verify.cpp`** (commit `74d11e19e9`):

- `zero_copy_combine_on()` (:459) - `SAGUARO_ZERO_COPY_COMBINE`, opt-in, default off (upstream's
  `STRATA_ZERO_COPY_COMBINE`; the tree's switches carry the `SAGUARO_` prefix - no `STRATA_*` read exists here).
- In the verify window's `post` (:2640-2679, the plan's cited :2646/:2667/:2672 shape): `fuse_rows` hoisted above
  the `device_plan_` branch, `combine_hits_ok` added with the `hit_out` 16-byte alignment check upstream added, and
  `zc_here` (:2648) - on when the switch is on, the group is a hybrid CPU+GPU one (`!device_plan_`, not gated, not
  remote/profiling, `dec_batch`, `n > 1`), `m_ymiss_` exists, the fused-rows copy is not running (its folded wait
  would not gate the combine's read) and `native_moe_combine_hits_supported` accepts the pinned block as `parts`.
  On `zc_here` the window's copy (`copy_rows_from_mapped*`) is skipped entirely (:2666) and `parts_out` is
  repointed at `m_ymiss_ + tb * K * N` (:2679), so `native_moe_combine_multi_hits_added` (:2693, was
  `parts_ + tb * K * N`) reads the CPU's missed rows straight from the pinned block and the GPU's hits from
  `hit_out`.  The flag wait still runs before the combine (zc requires `!fuse_rows`, so the `if (!fuse_rows)` wait
  at :2659 executes) - same ordering the copy had.  One launch per group-window and the `parts_out` VRAM
  round-trips (copy's PCIe read -> VRAM write, combine's VRAM read) are gone; the combine's own miss-row reads
  cross PCIe once instead of the copy doing it and the combine re-reading.

**Parity test - `engines/qfn/src/kernels/native_multi_parity.cpp`** (commit `79f9b0e823`): the plan's named gate
(the existing MoE combine parity gate) gains a block (:192) pinning `native_moe_combine_multi_hits_added` bitwise
against the window's old path (hit rows zeroed + `moe_hit_add` + `native_moe_combine_multi`) and against the
contract's host replay, from BOTH sources: the fused path's zeroed VRAM parts, and the zero-copy one's mapped
pinned block like `m_ymiss_` whose hit rows hold NaN - the kernel must never read them; one read would poison the
sum and fail the memcmp.  n = 1..8, random hit subsets per window, weights never 0 (a Turbo-dropped pick's row is
never read; expert 0 can never be a drop - drops are repeats within a token, elementwise.cu:252-254 - and
expert 0's row is always a real value or a hit).

**Switch registries** (commit `74d11e19e9`): the new read classified `NEUTRAL` in
`tools/test_repeatable_switches.py:759` (like `SAGUARO_FUSE_HITS`/`SAGUARO_FUSE_WAIT` - a perf switch `--repeatable`
does not touch), `serve/env_switches.py` regenerated (+1 line, :1891).

**Credit - `NOTICE.md`** (commit `7bb4a2df5c`): the combine half of Strata PR #9539 credited (MIT, the Strata
contributors), their DMA half named N/A, their 0-ULP / +1.9-6.2% measurements named as theirs - the plan's
"credit in NOTICE when MIT code is ported" rule.

## Why 0-ULP (the exactness argument, then the card run decides)

- Hit rows: old `parts(+0.0) + hit`, new `0.0f + hit` - the same IEEE add.  The pool memsets `m_ymiss_`'s hit rows
  to +0.0 anyway (expert_source.cpp:5468-5475, "y_miss is a REUSED pinned buffer, so the row must be written"),
  and the copy zeroed them in `parts_out` - so no existing path's values move.
- Miss rows: the copy was a 1:1 row move (`dst[row] = src[row]`, elementwise.cu:262-263); the combine now reads
  the same `m_ymiss_[row]` values in place.
- Dropped/Turbo rows: never read (`w == 0` continue for expert >= 1; expert 0 cannot be a repeat).
- Ordering: the combine is queued on the same stream after `wait_flag_ge` on the pool's flag - the same gate the
  copy ran behind.
- Upstream measured 100% bit-exact on VRAM-constrained cards (their PR table, r17-confirm-ab.log).  Our parity
  run below is the ours-decides half.

## Tests + results (off-card, CPU only, one module at a time)

No GPU touched; no engine run.  CUDA 13.1 toolkit (`/usr/local/cuda-13.1`), no hipcc on this box.

- `native_moe.cu` compiled with nvcc 13.1: `-arch=sm_75` (T4) rc 0, `-arch=sm_120` (the CMake default) rc 0.
  `sm_61` (P40) is unsupported by this toolkit - the UNTOUCHED base file fails identically (scratch check), so it
  is a toolkit limit, not the port; the P40 build uses the card box's toolkit.
- `g++ -fsyntax-only -std=c++20` (CUDA 13.1 headers): `verify.cpp` rc 0, `native_multi_parity.cpp` rc 0.
- `tools/check_non_linux.py`: 30 of 31 sources checked clean (Linux and non-Linux worlds define the same strata::
  symbols), 1 skipped - `mtp.cpp` (no llama.cpp checkout for its ggml.h; pre-existing, untouched by this port).
  `verify.cpp` is in the checked set (metal/CMakeLists.txt:97), so the change compiles in both worlds.
- `python3 -m unittest tools.test_repeatable_switches`: 5 tests OK - the new switch is classified, no stale names.
- `tools/gen_env_switch_table.py --check`: rc 0 (serve/env_switches.py current).
- `tools/check_hip_compat.py`: rc 0 (no unmapped CUDA name; the kernel edit adds only `make_float4`/`fmaf`, both
  HIP-portable, and the same file is the HIP build's - engines/qfn/CMakeLists.txt:855).
- `native_multi_parity` (the plan's named gate, now with the hits-added block): NOT run - it needs a card
  (`cudaMalloc`).  It is the first item of the manager's list below.

## Manager GPU list (each run <= 5 min; `--expert-cache <N>` pinned fixed for the bitwise arms - their note:
## auto slot counts shift with module size)

1. **Engine build (CUDA and HIP):** compile the engine on the card boxes (off-card only nvcc-compiled the touched
   kernel; no hipcc here - the HIP compile of `native_moe.cu` is owed there).
2. **`native_multi_parity`** (build + run): expect `native_multi_parity OK` / `native_multi: 0 failures`, the new
   line `combine hits-added == old path == host replay (fused + zero-copy) bitwise (8 cases)`.
3. **0-ULP parity A/B - T4 and P40 RAM-expert decode** (partial-VRAM + RAM experts, the port's exact shape): the
   standard decode workload, `SAGUARO_ZERO_COPY_COMBINE` unset vs `=1`, `--expert-cache <N>` fixed for both arms;
   compare tokens/logits bitwise (expect exact).
4. **Decode tok/s A/B:** the same two arms, report tok/s (upstream: +1.9-6.2% on their VRAM-constrained cards;
   ours unmeasured - the parity/speed run decides).
5. **9070 XT (gfx1201), if run:** set `SAGUARO_FUSE_WAIT=0` on BOTH arms - on HIP gfx12 `fuse_wait_on` defaults
   on, which makes `fuse_rows` on, and `zc_here` excludes `fuse_rows` (upstream's own condition): with the default
   config the switch would silently do nothing there.
6. **House rule:** default on only if exact AND faster; until the numbers above, `SAGUARO_ZERO_COPY_COMBINE`
   stays default off (as shipped).

## Open questions

- **Our gain is unmeasured.**  Upstream's +1.9-6.2% is an RTX 3060 Ti number; T4/P40/9070 XT shapes differ (the
  plan says theirs are unmeasured here).  Step 4 decides; the switch ships default-off either way.
- **gfx12 interaction:** zero-copy and the fused wait+copy are alternatives by construction (`zc_here` requires
  `!fuse_rows`).  Whether RDNA4 should ever prefer zc over the fused copy (drop the copy entirely vs fold the
  wait) is a card-numbers question, not a code one.
- **The kernel edit is unconditional** (like upstream's): it is bitwise-identical on every existing path (the
  hit-row invariant above), but the guarantee rests on that invariant - `native_multi_parity`'s new block pins the
  fused path's result, and the card parity run (step 3) pins the window end to end.
- **Full engine build + HIP compile were not run off-card** (no GPU here; no hipcc) - the same disclosure as the
  slot-picture-saves report; the card boxes own it (steps 1-2).
- The plan's "~40 launches per window" is upstream's count for their shape; in this tree the dropped work per
  hybrid group-window is the one `copy_rows_from_mapped*` launch (n*K row blocks) plus the `parts_out` VRAM
  round-trips - the report states the mechanism, the tok/s run states the size.

## Notes

Off-card only: no engine run, no card test, no `nvidia-smi`.  Stayed inside the worktree (the PR diff fetched with
`gh` into scratch/); scratch files under `scratch/` (pr9539.diff/json, the nvcc objects, the base-file comparison).
Relative paths only; no `cd`, no `git stash`, no `git add -A`, no sub-agents.  `serve/qfn_engine.py` untouched (no
re-extraction owed).  The PLAN stays untracked (info/exclude names it, the house way); this REPORT is force-added
past the shared info/exclude (`REPORT-*.md`) as the branch's reports were.