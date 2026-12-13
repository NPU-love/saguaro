# REVIEW-RESULT - port-lane-mgpu-race (1.3.8, the multi-GPU lane-serialization fix)

**Verdict: MERGE.**

Scope: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` - 4 commits (`2ef18432dd` fix 1: the lane mutex +
the concurrent test + CMake/CI; `66a329f686` fix 2: Ling's atomics + `s_xfer`; `06ce3ae312` the NOTICE credit;
`472e20e3d3` the REPORT), 8 files, +249/-20 - reviewed read-only against PLAN-port-lane-mgpu-race.md and
REPORT-port-lane-mgpu-race.md. No correctness bug; no code-level nit. Findings below are INFO.

## What was verified (this run: CPU-only, no GPU of any kind)

**The fix matches upstream.** Project Maya `ac58f5ce41` is in this repo's own history (`git show`); the port is
hunk-for-hunk faithful - the lane mutex (upstream's `parallel_for_cfg`; this tree has no `_cfg` twin, so the lock
lands in `parallel_for` itself, src/hy4/hy4_lane.cpp:492, after the `n == 1`/no-workers inline return exactly where
upstream's sits), the four atomic counters + `last_kernel_`, the per-GPU `s_xfer` on the non-P2P host-bounce, and
the ~45-line test (verbatim, plus the `<algorithm>` include its `std::fill` needs). The two divergences are the ones
the REPORT and NOTICE.md:253-263 name: our `last_kernel_` writes keep this tree's `(!o_.tp || l.dev_idx == 0)`
guard (upstream's are unguarded), and the CMake registration lives in this tree's NATIVE_EXPERTS block instead of
upstream's bare `MAYA_BUILD_TESTS` block.

**Every cited file:line checked against the base tree** (`cde67168cb`): hy4_lane.cpp:485 `parallel_for`, :522
`p->f = &f`, :525 `gen.fetch_add` (no caller-level lock pre-fix); ling_model.cu:5443 the `stage_worker` lambda,
:5544 its spawn, :3161 and :4506 the two `parallel_for` sites it reaches, :5509-5510 the bounce on `gn.s_copy`;
hy4_model.cu:931 `pp_lane_mu`. One exception, INFO-1.

**Locks/threads - no nested acquire of a non-reentrant lock, no inversion** (the brief's check):

- `call_mu` (src/hy4/hy4_lane.cpp:144) is taken once (hy4_lane.cpp:492) and covers the whole call - job-state
  write, dispatch, drain, clear. Inside it the only other lock is `mu` (the sleeper notify at hy4_lane.cpp:529, and
  `watch_load` -> `set_limit` at :170): one order, and `mu` is a leaf - the dtor's `mu` (:421-428) releases before
  joining, and nothing takes `call_mu` under `mu`.
- hy4's pre-existing `pp_lane_mu` (src/hy4/hy4_model.cu:931) nests OUTSIDE the new lock: the three `pp_live` sites
  (hy4_model.cu:9618, :9672, :9959) take it, then call `parallel_for`/`cpu_experts`; no job function takes
  `pp_lane_mu` or `call_mu` (all job lambdas audited - hy4_lane.cpp:770-860's and hy4_model.cu:7846/8005/8377/8561/
  9012's are memcpy/compute; Ling's `rd`/`cp` at src/ling/ling_model.cu:3163/4501 are reads/memcpy). One order, no
  inversion - the REPORT's deadlock audit reproduces.
- No job function anywhere calls `parallel_for` on the same lane (all 40 call sites audited: hy4_lane.cpp:778-856's
  are sequential within `cpu_experts`; ik2_lane.cpp:814/826 and ling_parity.cpp:257/280 are top-level compute;
  mm3's `CpuLane` is a different class) - the new lock cannot self-deadlock.
- The atomics, by grep audit of every site: the concurrent-path counters use `fetch_add(relaxed)`
  (ling_model.cu:3112/3121/3135/4505), `stats()` loads relaxed (:6494-6497), the fault read is null/empty-checked
  (:3094-3097), and the `++cpu_admitted_` / `cpu_lane_picks_ +=` sites (:600/:3548/:4916/:5920, :3613/:5967) are
  atomic RMW via `operator++`/`operator+=` - no edit needed, as the REPORT says. No stale non-atomic use of any
  renamed member. `s_xfer` at exactly its six sites (src/ling/ling_model.hpp:357; ling_model.cu:1177 ctor, :2532
  dtor sync, :2603 dtor destroy, :5513-5514 the bounce) - created per GPU in the ctor loop, destroyed in reverse
  creation order, used only by the non-P2P bounce; the `transfer_bytes` event-chained path is untouched, as upstream
  leaves it.

**Feature OFF / single-GPU unchanged**: the port has no switch (upstream's has none; the plan says "Exact: none -
serialization only"). With one GPU the lock is uncontended and `s_xfer` is created but never used - the only deltas
are the uncontended `lock_guard` and one extra stream per GPU, both disclosed (REPORT:32-33) and both
upstream-identical. No new output line anywhere in the diff (stdout interleaving: moot).

**Generated files**: `serve/qfn_engine.py` untouched - and in this tree it is the source, not a generated file (its
own header, serve/qfn_engine.py:2: "This file is the source: edit it directly"); the generator rule is moot.

**Tests that really exercise the change** (the plan's named module, run here, one at a time):

- `hy4_lane_concurrent_test` re-run in the CPU-only configure (`scratch/build`, CUDA/HIP off): **PASS, 0.02 s** via
  `ctest -R "^hy4_lane_concurrent_test$"` (test #79 of 84).
- **Independent red-check** (scratch-only; no tracked file edited): the lane rebuilt without the `lock_guard`
  (scratch/review/) - the binary **hangs** (`timeout 60` -> rc 124: the REPORT's hang-not-mismatch failure mode);
  the locked control passes in 0.02 s. The test has teeth - it cannot pass without the mutex.
- **Extra**: a ThreadSanitizer build of the test + lane + the two iq sources - PASS, **0 TSAN warnings**.
- `ctest -N` = 84 in the identical configure - the corrected workflow comment's count (.github/workflows/tests.yml:112)
  reproduces; 83 before the test, as claimed.
- `g++ -std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror -pthread -fsyntax-only` clean on hy4_lane.cpp + the test (the
  CMake include set); `tools/check_non_linux.py --ggml-dir scratch/llama.cpp`: 31/31 rc 0;
  `tools/check_hip_compat.py`: rc 0.
- `nvcc`/`hipcc` confirmed absent on this box (`which` rc 1) - fix 2 is uncompiled off-card exactly as the REPORT
  says; the manager's engine build is its gate.
- The REPORT's "ling's stats paths have no CPU-testable surface" verified: no `tests/ling_*.cpp` includes
  `ling_model.hpp` (the `.cu` tests need a GPU).

**Hygiene**: per-part commits touch exactly their named files (`2ef18432dd`: the 4 fix-1 files; `66a329f686`: the 2
ling files; `06ce3ae312`: NOTICE.md; `472e20e3d3`: the REPORT); working tree clean; the PLAN untracked via the
shared info/exclude (:1164); `scratch/` (the ggml clone, the build tree, the upstream diff, this review's binaries)
git-ignored (.gitignore:22); no absolute paths or secrets in the committed diff (the REPORT's `/data/llm/ref`
mention is the disclosure of a path NOT touched); no attribution trailers.

## Findings

No correctness bug, no nit at code level. INFO observations:

- **INFO-1** (REPORT-port-lane-mgpu-race.md:20): the pre-fix race section cites `use_stage_pipe` at :5127 - that is
  the post-fix line; in the base tree it is :5123 (verified both). Every other cited line checks out at the base.
  Cosmetic.
- **INFO-2** (REPORT:45-47, the `2ef18432dd` message): "beside `ling_gu_clamp_test` (the same guard nest)" is
  imprecise - the new test is in `MAYA_NATIVE_EXPERTS` -> `MAYA_BUILD_TESTS` (CMakeLists.txt:2444-2455) but OUTSIDE
  `MAYA_CPU_X86`, which `ling_gu_clamp_test` sits inside. The substantive claim holds (hy4_lane.cpp's `iqc::` rows
  need `native_expert` - src/hy4/ds4/ds4_iq_cpu.cpp:10/:1572 - so the test cannot live in a native-experts-off
  configure), and the outside-the-X86-guard placement is safe: the iq sources' intrinsics are
  `IQ_X86`/`__x86_64__`-guarded (ds4_iq_cpu.cpp:33/:42). CI is x86-only regardless.
- **INFO-3** (tests.yml:112): the "84 on a Linux runner" count reproduces in this box's identical configure; if a CI
  runner's configure ever registers a different count the comment needs a re-check (the REPORT's own open question 3).
- **INFO-4** (process, disclosed): the plan leaves the licence call (credited port vs idea-only) to the manager; the
  unattended run took it here - credited port per the plan's own #941/#1590 precedent - and recorded it for
  ratification (REPORT:78-85, open question 1; NOTICE.md:253-263). The manager should ratify or reverse; the REPORT
  is right that reversal is costly.
- **INFO-5** (src/ling/ling_model.cu:6498-6499): `graph_captures_`/`launches_per_tok_` stay plain non-atomic
  counters read by `stats()` - pre-existing and upstream-identical (their writes, :3941/:6267, are decode-path-only,
  as the REPORT says); noted only because the diff atomics their neighbours. Not introduced here.

## The manager's card list

Stands as written (REPORT:112-124) and is complete: the engine build (fix 2's compile gate - uncompiled off-card),
the race's trigger regime (ling `--gpus 0,1`, a prompt of 8k+ tokens so `n_blocks >= 2`, no `--ep-prefill`, experts
unpinned/SSD-backed, 10-20 prompts back to back - pre-fix this is the SIGSEGV regime), single-GPU unchanged, and
optionally `ctest -R hy4_lane_concurrent_test`. This review adds nothing to it.

## House-keeping

REVIEW-RESULT.md is the only file written and committed; nothing else edited or committed. No GPU of any kind (no
CUDA/HIP test binary, no engine, no `nvidia-smi`); the GPU-side verification stays with the manager (card list
above). No sub-agents; no questions asked. Relative paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`
(the red-check binary ran under `timeout`, gone on its own); scratch files (the no-lock lane copy, the two binaries,
the TSAN objects and log) under `scratch/review/`, git-ignored; nothing outside the worktree read, listed or
written.