# REPORT-port-lane-mgpu-race

**Plan:** `PLAN-port-lane-mgpu-race.md` (1.3.8, shortlist-138 item 10; base `saguaro/q1-rel-137` tip `cde67168cb`,
VERSION 1.3.7-rc1 - the plan's "rc7" is the branch's seventh state, the tree's VERSION says rc1).
**Branch:** `saguaro/q1-port-lane-mgpu-race`.  **Commits:** `2ef18432dd` (fix 1: the lane mutex + the test + CMake/CI),
`66a329f686` (fix 2: Ling's atomics + s_xfer), `06ce3ae312` (NOTICE credit), this REPORT.
**Upstream:** Project Maya `ac58f5ce41` ("ling: serialize hy4::Lane::parallel_for and fix multi-GPU stage_worker
races"), read from this repo's own git history (`git show`; the plan's `/data/llm/ref` was not touched - it is outside
the worktree and the commit is reachable here).  Diff kept at `scratch/maya-ac58f5ce41.diff` (git-ignored).

## The race (verified in our tree first, as the plan asks)

Every cited file:line checked before porting:

- `src/hy4/hy4_lane.cpp:485` - `Lane::parallel_for` writes the shared job state with NO caller-level lock:
  `p->f = &f` at :522, `p->gen.fetch_add` at :525 (plus `direct_n`/`items`/`next`/`done`/`last_end`/`spin_us` around
  them).  Our tree has no `parallel_for_cfg` twin (upstream's config-carrying variant) - the fix lands in
  `parallel_for` itself, lock after the `n == 1` / no-workers inline return exactly where upstream's sits.
- `src/ling/ling_model.cu:5443` - the pipelined prefill's `stage_worker` lambda (one thread per GPU, spawned :5544,
  `use_stage_pipe` at :5127: ngpu >= 2 && n_blocks >= 2 && no --ep-prefill) reaches the lane concurrently:
  :3161 `run_cpu_entries`'s SSD-read `parallel_for` and :4506 the prefill expert staging's `parallel_for`.  Two
  GPUs fetching RAM/SSD experts in one block window race the Lane's job state - upstream's failure mode: SIGSEGV,
  one caller cleared `p->f` while another's workers dereferenced it.
- The cross-GPU host-bounce copies (:5509-5510 pre-fix) ran the neighbour GPU's H2D leg on `gn.s_copy` - the very
  stream that GPU uses to stage its experts - so the bounce and the neighbour's staging raced on one stream's
  ordering as well.

Deadlock audit before adding the lock: no job function nests a `parallel_for` on the same lane anywhere in the tree
(the lane-internal callers at hy4_lane.cpp:776-854 are sequential; `cpu_experts`/`q4x_probe`/`place_experts`/
`warm_experts` and ling's/ik2's call sites are all top-level).  The hy4 engine's own pre-existing `pp_lane_mu`
(hy4_model.cu:931, HY4_PP's two stage threads) nests OUTSIDE the new lock (pp_lane_mu -> call_mu, one order, the
lock is a leaf) - no inversion.  `call_mu` covers the whole call as the plan asks; the single-GPU path is unchanged
bar an uncontended lock (the s_xfer stream is only touched by the ngpu >= 2 bounce, created/destroyed always).

## What changed

**Fix 1 - `src/hy4/hy4_lane.cpp`** (`2ef18432dd`): `Lane::Impl` gains `std::mutex call_mu` (beside `mu`, upstream's
comment) and `parallel_for` takes `std::lock_guard<std::mutex> call_lk(p->call_mu)` after the inline fast path -
concurrent callers serialize over the whole job-state write, dispatch, drain and clear.

**`tests/hy4_lane_concurrent_test.cpp`** (new, `2ef18432dd`): upstream's ~45-line test verbatim - 4 caller threads x
400 rounds x 32 items, each caller's items tagged `(c+1)*100000 + r` and checked to have survived the lane - plus
the `#include <algorithm>` its `std::fill` needs (upstream relies on a transitive include).

**`CMakeLists.txt`** (`2ef18432dd`): the test registered in the `MAYA_NATIVE_EXPERTS` -> `MAYA_BUILD_TESTS` CPU block
beside `ling_gu_clamp_test` (the same guard nest - our `hy4_lane.cpp` pulls the `iqc::` rows of
`src/hy4/ds4/ds4_iq_cpu.cpp`, whose `iq_cpu_fmt` needs `native_expert.cpp`, so the test cannot live in a
native-experts-off configure), compiled with `src/hy4/hy4_lane.cpp` + the two hy4 iq CPU sources, the includes and
the `MAYA_DS4_IQ_ONLY DS4_IQ_MIN_FORMS` definitions `hy4_lane_bench` uses, `maya_kernels_cpu` + `Threads::Threads`
linked.  A `TIMEOUT 120` on the ctest registration: measured here, the PRE-fix failure mode is a hang (a caller's
`done` crossing another's job - the no-lock build spun past 300 s and had to be killed), so a future regression that
removes the lock fails as a timeout instead of burning the six-hour CI job.

**`.github/workflows/tests.yml`** (`2ef18432dd`): the cpu-ctest job's comment count "76 on a Linux runner" corrected
to 84 - `ctest -N` in the identical no-GPU configure (`-DMAYA_BUILD_TESTS=ON -DMAYA_GGML_DIR=...`, experts.bin
absent) registers 84 with this test, 83 before it; the 76 was stale before this run (disclosed below).  Upstream's
separate bare-`c++` CI step was NOT ported: it compiles the lane without the iq sources, which cannot link here (the
`iqc::` rows), and that job has no ggml checkout for them - the CMake registration above is this tree's CI coverage
(cpu-ctest builds every non-excluded target and runs ctest).

**Fix 2 - `src/ling/ling_model.hpp` / `src/ling/ling_model.cu`** (`66a329f686`), upstream's Ling half adapted:

- `Gpu::s_xfer` - a dedicated non-blocking stream per GPU, created beside `s_d2h` (ctor), synchronized and destroyed
  in the dtor; the pipelined prefill's cross-GPU host-bounce H2D leg (pre-fix :5509) and its sync move from
  `gn.s_copy` to `gn.s_xfer`, so a bounce never shares a stream with the neighbour's expert staging.  The
  `transfer_bytes` event-chained path (:3273-3277, on `dst.s`) is untouched - upstream leaves it, the race's trigger
  is the pipelined prefill's bounce.
- `cpu_lane_picks_`, `cpu_admitted_`, `ram_fetch_picks_`, `ssd_fetch_picks_` -> `std::atomic<unsigned long long>`
  (the two fetch counters stay `mutable`); the concurrent-path sites use `fetch_add(1 / entries.size(), relaxed)`
  (read_expert_blob x2, run_cpu_entries, the prefill staging lambda), `stats()` loads relaxed.  The four
  `++cpu_admitted_` and two `cpu_lane_picks_ +=` sites need no edit - `operator++`/`operator+=` on `std::atomic`
  are the RMW (upstream leaves its equivalents untouched too).  `graph_captures_`/`launches_per_tok_` stay plain
  (decode-thread-only, as upstream).
- `last_kernel_` -> `std::atomic<const char*>{""}`; the three writes become `store(..., relaxed)` KEEPING this
  tree's `(!o_.tp || l.dev_idx == 0)` guard (upstream's writes lack it - the one real divergence), and
  `check_route_and_fault`'s read becomes the null/empty-checked `load(relaxed)` upstream's.

## Licence call (the plan's step 1, taken this run)

The plan leaves credited-port vs idea-only to the manager; the run is unattended, so the call was taken here and is
recorded for the manager to ratify or reverse: **credited port**, per the #941/#1590 precedent the plan itself cites
(the crash-class fix in fork-shared files; upstream's commit is by the project's own maintainer, in this repo's
history, under the project's MIT LICENSE).  NOTICE.md carries the credit (`06ce3ae312`), naming the adaptations.  If
the manager rules idea-only, the code would have to be re-derived without upstream's diff - the hunks are near-identical
by construction, so reversal is costly; flagged as open question 1.

## Tests run and their results (off-card, one module at a time, no GPU)

Build: `scratch/build` (CPU-only configure - no CUDA/HIP, `-DMAYA_BUILD_TESTS=ON`,
`-DMAYA_GGML_DIR=scratch/llama.cpp`; the ggml checkout is a shallow clone of the pinned commit
`3cf03257f2` into `scratch/llama.cpp`, both git-ignored).  No GPU, no engine, no `nvidia-smi` of any kind.

- **`hy4_lane_concurrent_test`** (the plan's named module): built and run - **PASS (4 callers x 400 rounds x 32
  items), 0.02 s** via `ctest -R "^hy4_lane_concurrent_test$"` (test #79 of 84).  Red-check: with the `call_mu`
  lock_guard commented out and everything else identical, the rebuild **hangs** (a caller spins on `done` forever -
  killed at the 300 s command timeout, no stray process left); the lock restored, green again.  The test has teeth.
- `g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -pthread -fsyntax-only`: `src/hy4/hy4_lane.cpp` and
  `tests/hy4_lane_concurrent_test.cpp` - clean.
- `tools/check_non_linux.py --ggml-dir scratch/llama.cpp`: **31 of 31 sources checked, rc 0** (the bare run skips
  `engines/qfn/src/core/mtp.cpp` for want of a ggml checkout; with the clone, all 31 pass).
- `tools/check_hip_compat.py`: **rc 0** - every CUDA name the edited files use has its HIP mapping (the edits add no
  new API: `s_xfer` uses the same stream calls as `s`/`s_copy`/`s_d2h` already in the file).
- `ctest -N`: 84 registrations in the identical configure (the count the workflow comment now carries).
- **Not run:** ling's CPU test modules - `ling_unit_test` and friends do not include `ling_model.hpp` (model-free,
  GPU-free by design), so they verify nothing about fix 2, and the plan names no ling test module.  The plan's
  "ling's stats paths" have no CPU-testable surface: `stats()` reads device counters via `cudaMemcpyAsync`.
- **Not possible here:** `nvcc`/`hipcc -fsyntax-only` on `src/ling/ling_model.cu` - no toolkit on this box (`which`
  finds neither).  Fix 2 is therefore UNCOMPILED off-card; its verification is the line-by-line diff against
  upstream's hunks, the grep audit (no stale non-atomic use of any renamed member; `s_xfer` at exactly its six
  sites) and the manager's engine build (card list below).

## The manager's card tests (a 2-GPU box; <= 5 min)

1. **Engine build - the compile gate for fix 2** (uncompiled off-card): build `saguaro-ling` as usual (CUDA; the HIP
   box's ling build too if one is to hand).  Pass = it compiles; the atomics/`s_xfer` edits are mechanical and the
   hip-compat gate is green, so a break here would be a surprise worth a bug report.
2. **The race's trigger regime** (the plan's item 4): ling with `--gpus 0,1` (ngpu >= 2), pipelined prefill live
   (a prompt of 8k+ tokens so `n_blocks >= 2`; no `--ep-prefill`), experts NOT host-pinned or SSD-backed (the lane
   staging path - small VRAM or the SSD tier does it), then serve 10-20 such prompts back to back.  Pass = no
   SIGSEGV/crash/restart, answers sane, and the stats' fetch counters (ram_fetch/ssd_fetch/cpu_lane/admitted) move
   and report.  Pre-fix this is the regime that SIGSEGVs; post-fix the callers serialize.
3. **Single-GPU unchanged**: the same prompts with `--gpus 0` only - identical behaviour to before (the lock is
   uncontended there; `s_xfer` is created but never used by the single-GPU path).
4. Optional, seconds: `ctest -R hy4_lane_concurrent_test` in any configured build tree.

## Open questions

1. The licence call (credited port) is taken, not the manager's - ratify or reverse (reversal is costly; see above).
2. Reachability (the survey's open question 5): no shipped config runs ling with ngpu >= 2 - `configs/` carries only
   ik2/hy4 configs (the `grep -rln ling configs/` hits are substrings - "Inkling", "sampling" - not the engine), and
   server.py passes `--gpus` through for ling without adding one.  The race needs an operator-run 2-GPU ling in the
   item-4 regime; the port ships regardless, as the plan says.
3. The cpu-ctest comment's "76" was stale before this run (83 registrations measured, 84 with the new test); the
   comment now says 84 - if the CI runner's configure ever registers a different count, the comment needs a re-check
   (the same class as the review's INFO-1 stale-refs nit).
4. The pre-fix test failure mode is a hang, not a clean mismatch (measured); the 120 s ctest TIMEOUT is this run's
   containment - a different bound is the manager's if preferred.
5. Upstream's bare-`c++` CI step has no this-tree equivalent (it cannot link our lane without the iq/ggml sources,
   and that job has no ggml checkout); if a standalone step is wanted, the job would need the llama.cpp checkout
   added - the cpu-ctest registration covers the test either way.

## House-keeping

No paths outside the worktree read or written (the plan's `/data/llm/ref` and the Maya clones untouched - the upstream
diff came from this repo's own history into `scratch/`); no secrets; relative paths only, no `cd`, no `git stash`, no
`pkill -f`/`pgrep -f` (the hung no-lock test binary was found with `ps -eo` and killed by PID - it had already exited
with the tool timeout); no sub-agents; no questions asked; `serve/qfn_engine.py` untouched (no generated-file change
owed - the engine's C++ is the source here); per-part commits touch exactly their named files; no attribution
trailers; the PLAN stays uncommitted; `scratch/` (ggml clone, build tree, the upstream diff) stays out of git; this
REPORT force-added past the shared `info/exclude` that names `REPORT-*.md` (line 1165 - the house way).