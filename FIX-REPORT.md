# FIX-REPORT.md - p9-comm-bench: the re-review's fixes (REVIEW-RESULT.md d3c64b64ec, verdict FIX-FIRST)

This report covers the re-review's findings - N1 (high) and the standing plan-conformance item (the required
"compile check CUDA 13.1 sm_75"). The prior round's fixes (F1-F4) are in the previous FIX-REPORT.md (commit
b78617796f, still in the history) and were re-verified fixed by the re-review; nothing here touches them.
Everything run for this report was CPU-only: no GPU binary of any kind, no engine, no `nvidia-smi`; builds and
temp output under `scratch/` (scratch/build, the worktree-side stub headers scratch/{cuda,hip,nccl}_stub, the
test log scratch/n1-fake-test.log). No path outside the worktree was read, listed or written; relative paths
only; the plan's test module run one at a time; no sub-agents; `serve/qfn_engine.py`, `engines/qfn/serve/
server.py` and the extractor untouched (the diff is one header).

## The findings, one by one

### N1 (high) - the "process-lifetime leak" is a run_bench-lifetime leak - FIXED (e9efc04647)

What the review found: `leaked_groups` / `leaked_backends` were **locals of `run_bench`** (bench_core.hpp),
destroyed at its `return r;` - so the F1+F2 fix (baa095824e) did not fix F1. A worker detached on the timeout
path or on a timed-out bounded join is precisely the worker that may still be inside `ncclCommInitRank` - a
call with no bench-controllable deadline, blocking until a peer that never arrives - when `run_bench` returns
(it has already been stuck past the 60 s deadline, and the later pairs' measurement does not synchronise with
it). `~NcclGroup`'s `shutdown()` joins only joinable threads and cannot wait for it, the `unique_ptr`s were
deleted, and the Backend's shared_ptr copies were all gone at the same return - so the worker's eventual
cleanup wrote the freed `raw[r]` / `comms[r]`, read the freed `id` and called through the freed `backend`:
F1's use-after-free with a larger window. The comment, the commit message and the prior FIX-REPORT all claimed
a process-lifetime leak that the code did not deliver.

What changed (bench_core.hpp, the review's fix direction exactly):

- The two keep-alive vectors are heap-allocated with `new` and **never deleted**: `auto* leaked_groups = new
  std::vector<std::unique_ptr<NcclGroup>>();` (same for `leaked_backends`); the pushes go through the
  dereferenced pointers. The raw pointers are locals with trivial destructors; the pointees are freed by
  nothing, so a leaked group and the `leaked_backends` shared_ptr copies that keep the `Backend` alive outlive
  `run_bench`'s return, and the documented contract ("leaked for the process's lifetime") now holds.
- The function-local-`static` alternative was considered and rejected, per the review: its destructor runs at
  exit, while detached workers may still be running then too.
- The comment at the declaration now states why the heap allocation is required (the detached worker may still
  be running at the return; `shutdown()` cannot wait for it; a static's destructor races exit), and the
  comment at the push site says the keep-alive outlives the return too. The leak stays bounded and
  intentional (at most n*(n-1)/2 pairs).
- No behaviour change anywhere else: the success path, the fail path whose workers all finish inside the
  deadline (`workers_detached` stays false, the group is freed normally - the workers are finished, join
  returned), and the whole CPU fake flow are untouched. The `workers_detached` / `join_bounded` comments
  describe the caller's leak obligation, which the fix now discharges; they stand as written.

Verification, per the review's "verify by close read plus the stub configurations": close read (above) plus
the stub `-fsyntax-only -Werror` re-run - all four configurations rc 0, CUDA+NCCL first (the configuration
that compiles this path; table below). The path remains compiled-but-not-executed on this box (it is behind
`SAGUARO_EXEC_NCCL`; no test drives a detached worker - the review's O9); the mangonel compile is where it
first really builds, and N1 is now fixed **before** that run (the review's item 2 gate).

### The standing FIX-FIRST item - the required "compile check CUDA 13.1 sm_75" - NOT FIXABLE HERE, owed to the manager

The review's second FIX-FIRST ground is the plan's required compile check, still deferred by the coder
(REPORT deviation 1; the prior FIX-REPORT's "NOT FIXED HERE, owed to the manager"). The review itself states
the fix path: "the manager running REPORT item 1's command or waiving it in writing" - it is not a code fix.
It cannot be run in this worktree and was not attempted: `command -v nvcc` re-verified rc 1 in this run (and
`hipcc` rc 1), the toolkit lives outside the worktree, and invoking `/usr/local/cuda-13.1/bin/nvcc` would read
paths outside the worktree, which this run's instruction forbids. The exact command is REPORT "GPU work owed
to the manager" item 1, quoted below. The worktree-side stub `-fsyntax-only -Werror` check (rc 0 all four,
re-run after the N1 rework per the review's item 6) remains the disclosed stand-in until then.

```
printf '#include "bench_core.hpp"\nint main() { return 0; }\n' > scratch/cb_cuda_check.cpp
/usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -std=c++20 -DSAGUARO_EXEC_CUDA \
    -I runtime/exec/include -I tools/bench/comm_bench \
    -Xcompiler -Wall,-Wextra -c scratch/cb_cuda_check.cpp -o scratch/cb_cuda_check.o
```

(with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>` - the N1 path compiles under that flag.)

### Nits and observations - reviewed, none cheaply fixable, none changed

The re-review labels its observations "not findings" and lists no nits; each was still read against the
"cheap nits" instruction:

- O3 (`--warmup 0` / `--iters 0` refused at the CLI though `Options` expresses warmup 0): left as is, as the
  prior FIX-REPORT decided and the review marked trivial - the refusal is the tested CLI behaviour
  (parse_long requires > 0) and `Options` carrying warmup 0 is what the test uses internally. Changing tested
  CLI behaviour for no measured benefit is not a cheap win.
- O4 (`tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing): pre-existing and independent of
  this branch (the review re-verified: the file exists only on unmerged commit dda06010ee, not an ancestor of
  HEAD). Fabricating a SPEC file to make the check pass would be worse than the missing file; the pin/tag
  consistency stands verified by inspection (spec.lock:114 vs fake_test.cpp:1).
- O9 (N1's path compiled but never executed by any test): not fixable on this box - executing it needs the
  real NCCL and a card pair; the mangonel run is the first real exercise, and N1 is now fixed before it.
- O1, O2, O5-O8: disclosed design choices and re-verified-clean states (the placeholder pick column, the
  addressing difference measured both ways, unchanged feature-OFF behaviour, clean locks/threads/stdout, the
  engine's real `ar_host_sum`). Nothing to fix.

## Verifications run here (CPU-only, one at a time)

| What | Result |
|---|---|
| Stub `-fsyntax-only -Werror` of comm_bench.cpp, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub toolkit headers under scratch/, compile-only, never linked or run) - the review item 6's re-run after the N1 rework | rc 0 all four |
| comm_bench + comm_bench_fake_test rebuild (scratch/build, Release, MAYA_BUILD_TESTS=ON) | rc 0, no warnings |
| comm_bench_fake_test - the plan's CPU test module | "557 checks OK", rc 0 - unchanged count, as expected: the fix is behind `SAGUARO_EXEC_NCCL`, which this build does not define |
| ctest -R comm_bench (both entries) | 2/2 passed (17.52 s total) |
| `command -v nvcc` / `command -v hipcc` | rc 1 / rc 1 - the sm_75 check cannot run on this box (corroborates deviation 1's premise) |

Not run, per this run's constraints: any GPU binary, the engine, `nvidia-smi`, the real toolkit's compile (the
manager's), the full-tree build and full ctest (only the plan's named module, per the brief).

## GPU work owed to the manager (updated for N1; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing FIX-FIRST item; run the command above (REPORT item 1),
   or waive it in writing. Unchanged by the N1 fix.
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The review's sequencing gate ("fix N1 before the mangonel
   NCCL run") is cleared: N1 is fixed (e9efc04647) and the stub configurations re-run rc 0. The mangonel
   compile is where the failure paths first really build, and its run is the first real exercise of them
   (O9) - a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive now holds
   for it.
3. **mortar (single card, HIP no-op)** - REPORT item 3; unchanged (no NCCL flag, the N1 path not compiled
   there; the one-card no-op is tested on the CPU flow).
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4; unchanged (no NCCL flag, the N1 path not compiled).
5. **The pack-derived sizes** - REPORT item 5; unchanged (F3 fixed and re-verified in the prior round; IDs may
   carry `"` and `\` safely).
6. The review item 6's stub re-run after the N1 rework is done here (the table above); what remains of it is
   the mangonel compile in item 2.

## Commits

| Commit | What |
|---|---|
| e9efc04647 | N1: the NCCL keep-alive vectors heap-allocated and never deleted - they outlive run_bench's return, so a detached worker stuck in ncclCommInitRank is no longer freed under; comments say why |
| (this one) | FIX-REPORT.md |

No test was weakened or changed; no existing behaviour changed except the lifetime of the leaked NCCL groups
and their backend on the failure paths. The PLAT-3 pin (spec.lock:114) and fake_test.cpp:1's `@rule` tag are
untouched. The diff touches one file (tools/bench/comm_bench/bench_core.hpp, +15/-8): no engine, no runtime
code, no generated file - no extractor run owed.