# FIX-REPORT.md - p9-comm-bench: re-review 2's response (REVIEW-RESULT.md e25456bc5a, verdict FIX-FIRST)

This report responds to re-review 2 (REVIEW-RESULT.md, commit e25456bc5a). Its verdict is FIX-FIRST on exactly
one standing ground: the plan's required "compile check CUDA 13.1 sm_75" is still deferred by the coder. The
re-review found **no new finding of any severity**, re-verified N1 fixed (e9efc04647) and F1-F4 standing fixed,
and stated outright: "If the manager runs REPORT item 1's sm_75 command (or waives it in writing), this diff
needs no further change from the coder."

**No code was changed this round, deliberately.** The sole FIX-FIRST finding is the deferred compile check,
which cannot be run in this worktree: there is no CUDA/HIP compiler on this box's PATH and no toolkit inside
the worktree (both re-verified below), and invoking a path outside the worktree is forbidden by this run's
instruction - such a command is refused and ends the run. The review itself names the fix path: the manager
runs REPORT item 1's command or waives it in writing. Every observation (O1-O10) was read against the "cheap
nits" instruction; each is a disclosed design choice, an inherent limitation, a pre-existing issue independent
of this branch, or a re-verified-clean state - none is cheaply fixable inside the worktree. The record below
is finding by finding. Everything run for this report was CPU-only: no GPU binary of any kind, no engine, no
`nvidia-smi`; temp output under `scratch/` (scratch/rv4-*). No path outside the worktree was read, listed or
written; relative paths only; the plan's test module run one at a time; no sub-agents; `serve/qfn_engine.py`,
`engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` untouched (0-line diff - no code was
edited at all this round, so no extractor run is owed).

## The FIX-FIRST finding

### The required "compile check CUDA 13.1 sm_75" - NOT FIXABLE HERE, owed to the manager (unchanged)

What the review found (REVIEW-RESULT.md, the one FIX-FIRST ground): the plan's required compile check is still
deferred by the coder (REPORT deviation 1; the prior FIX-REPORT's "NOT FIXABLE HERE, owed to the manager"), and
per the review's binding plan-conformance rule a required item deferred by the coder is FIX-FIRST whatever the
reason. The reason is real and the review re-verified it: `command -v nvcc` rc 1, `command -v hipcc` rc 1, the
toolkit lives outside the worktree, and invoking a path outside the worktree is forbidden by this run's
instruction.

Why it was not fixed here (re-verified in this run, CPU-only):

- `command -v nvcc` rc 1 and `command -v hipcc` rc 1 - no compiler on this box's PATH.
- No compiler or toolkit inside the worktree: a worktree-wide search for `nvcc` and for any `cuda*/bin/*`
  returns nothing, and `third_party/` carries only beellama.cpp, exllamav3, ggml and wheels - no CUDA/HIP
  toolkit.
- The only toolkit path the tree names (`/usr/local/cuda-13.1/bin/nvcc`, REPORT item 1) is outside the
  worktree; invoking it would read paths outside the worktree, which this run's instruction forbids (the one
  allowed outside-path exception is the venv Python interpreter - not a compiler).
- A waiver is the manager's to grant in writing, not the coder's to self-issue; the review requires "the
  manager running REPORT item 1's command or waiving it in writing."
- The check's result is not something this run can produce honestly; the disclosed stand-in is the worktree-side
  stub `-fsyntax-only -Werror` check, re-run below (rc 0 all four).

What was done instead - the maximum the worktree allows:

- Re-ran the disclosed stand-in: stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of
  `tools/bench/comm_bench/comm_bench.cpp`, all four configurations rc 0 - CUDA+NCCL (the configuration that
  compiles the N1 path), HIP+RCCL, CUDA-only, HIP-only. Stub toolkit headers under `scratch/{cuda,hip,nccl}_stub`
  (compile-only, never linked or run). Logs: scratch/rv4-stub-cuda-nccl.log, scratch/rv4-stub-hip-nccl.log,
  scratch/rv4-stub-cuda.log, scratch/rv4-stub-hip.log (all empty = no warning, no error).
- Re-ran the other half of the plan's item 10: `tools/check_hip_compat.py` rc 0 (scratch/rv4-hip-compat.log;
  the `<string>:1` SyntaxWarning is pre-existing and the script is untouched by this branch).
- The exact command for the manager is REPORT-p9-comm-bench.md "GPU work owed to the manager" item 1, quoted
  below under "GPU work owed to the manager". Until the manager runs it (or waives it), the stub check above
  remains the disclosed stand-in.

## The prior findings - all stand fixed, nothing owed

### N1 (the re-review's high finding) - fixed before this round (e9efc04647), re-verified by the re-review

The re-review verified N1 fixed and re-checked the whole failure path (REVIEW-RESULT.md, "N1 ... FIXED
(e9efc04647), re-verified"). Re-checked in this run that the fix is present at HEAD: the two keep-alive vectors
are heap-allocated with `new` and never deleted - `auto* leaked_groups = new
std::vector<std::unique_ptr<NcclGroup>>();` and the same for `leaked_backends` (bench_core.hpp:732-733) - the
pushes go through the dereferenced pointers (bench_core.hpp:775-776), the raw pointers are locals with trivial
destructors, and the comment at bench_core.hpp:722-731 states the process-lifetime contract. No code change:
the review found the fix complete and correct, and the O10 edge it notes is inherent to NCCL having no abort
and is safe under the keep-alive (the review: "no bench-side fix available").

### F1-F4 - stand fixed (re-verified by the re-review), nothing owed

The re-review re-verified all four fixed: F3's row serializer escapes every string field and its reproducer
round-trips through python's `json.load` with the `a"b` ID intact (fake_test.cpp covers the row path); F4's
qfn-handoff chunk citation is verbatim at generate.cpp:4161/4175; F1+F2's failure paths no longer free the
group under its detached workers and no longer join them unbounded. All 13 cited engine file:lines were
re-checked correct by the re-review. Nothing in this round's runs contradicts that; no code change.

## The observations (O1-O10) - read against the "cheap nits" instruction; none cheaply fixable; none changed

The re-review labels its observations "not findings" and lists no nits; each was still read against the "cheap
nits" instruction:

- O1 (`pick` column's `p2p_gbs` placeholder 10.0 where can_access_peer says yes but there is no NVLink figure,
  bench_core.hpp:681-696): the placeholder stands because the box exposes no NVLink figure; filling it needs the
  card runs' measurements (the manager's items 2-4). Inventing a figure would be guessing, which PLAT-5 forbids
  ("report and refuse, never guess"). `pick_comm` reads > 0 only and the implementations are measured whatever
  the pick says, so the column is informational as disclosed (REPORT deviation 7). Left as is.
- O2 (PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape, bench_core.hpp:15-19): disclosed and measured both ways (the `engine/peer-copy` row); the card runs
  decide. Not a worktree fix. Left as is.
- O3 (`--warmup 0` / `--iters 0` refused at the CLI though `Options` expresses warmup 0): the refusal is the
  tested CLI behaviour (`parse_long` requires a positive integer, comm_bench.cpp:48-56) and `Options` carrying
  warmup 0 is the test's internal shape. The prior FIX-REPORT decided this trivial and the re-review marked it
  unchanged; changing tested CLI behaviour for no measured benefit is not a cheap win. Left as is.
- O4 (`tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing): pre-existing and independent of
  this branch (the review re-verified the file exists only on unmerged commit dda06010ee, not an ancestor of
  HEAD). Fixing it here would mean importing another branch's spec file into this diff - out of scope and not
  this branch's call; fabricating a SPEC would be worse than the missing file. Pin/tag consistency stands
  verified by inspection (spec.lock:114 vs fake_test.cpp:1). Left as is.
- O5 (behaviour with the feature OFF unchanged - the diff is additive, no runtime/engine code touched): a
  re-verified-clean state. Nothing to fix.
- O6 (the report's one disclosed outside-repo read: git's shared exclude `core.excludesFile`, grepped once to
  confirm the report's tracking status): git config, not repo content; the tracking decision stands as
  disclosed (REPORT deviation 4). Nothing to change.
- O7 (locks/threads/stdout clean - no mutexes, atomics only; worker threads never print; the table prints once
  single-threaded): a re-verified-clean state. Nothing to fix.
- O8 (the bench links the engine's own CPU half, src/ds4/ds4_host_ar.cpp, so the `engine/ds4-host-ar` row
  measures the engine's real sum, not a copy): a positive, re-verified state. Nothing to fix.
- O9 (the NCCL failure paths are compiled by the stub configurations but never executed by any test on this
  box): not fixable on this box - executing them needs the real NCCL and a card pair; the mangonel run is their
  first real exercise (the manager's item 2), and N1 is fixed before it. Left as is.
- O10 (the timeout-path single-op edge: a worker that slips past the `stop` check can execute one op alone and
  block in NCCL): the re-review itself - "inherent to NCCL having no abort, safe (the keep-alive holds
  everything the worker touches), no bench-side fix available." Left as documented for the mangonel run's
  awareness.

## Verifications run here (CPU-only, one at a time)

| What | Result |
|---|---|
| `command -v nvcc` / `command -v hipcc` | rc 1 / rc 1 - no compiler on this box's PATH (corroborates deviation 1's premise) |
| Worktree search for a compiler/toolkit (`nvcc`, any `cuda*/bin/*`, `third_party/` listing) | nothing - no CUDA/HIP toolkit inside the worktree |
| `comm_bench_fake_test` - the plan's CPU test module (scratch/build, current binary, Release, all toolkit flags OFF) | "557 checks OK", rc 0 (scratch/rv4-fake-test.log) |
| Stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of comm_bench.cpp, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub headers under scratch/, compile-only, never linked or run) | rc 0 all four (scratch/rv4-stub-*.log, all empty) |
| `tools/check_hip_compat.py` | rc 0 (scratch/rv4-hip-compat.log; the SyntaxWarning is pre-existing, the script untouched by this branch) |
| `cmake --build scratch/build --target comm_bench comm_bench_fake_test` | rc 0, both targets already built (scratch/rv4-build.log) - the tree is current, nothing to rebuild |
| N1 fix presence at HEAD | bench_core.hpp:732-733 (heap-allocated, never-deleted keep-alive vectors), 775-776 (pushes through the pointers), comment 722-731 - present, matching the re-review's description |

Not run, per this run's constraints: any GPU binary, the engine, `nvidia-smi`, the real toolkit's compile (the
manager's), the full-tree build and full ctest (only the plan's named module, per the brief).

## GPU work owed to the manager (listed per the brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing and only FIX-FIRST item; run REPORT item 1's command,
   or waive it in writing. Unchanged by anything in this round (no code changed):
   ```
   printf '#include "bench_core.hpp"\nint main() { return 0; }\n' > scratch/cb_cuda_check.cpp
   /usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -std=c++20 -DSAGUARO_EXEC_CUDA \
       -I runtime/exec/include -I tools/bench/comm_bench \
       -Xcompiler -Wall,-Wextra -c scratch/cb_cuda_check.cpp -o scratch/cb_cuda_check.o
   ```
   (with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>` - the N1 path compiles under that flag, as the
   stub CUDA+NCCL configuration above demonstrated with the host compiler.)
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The sequencing gate is cleared: N1 is fixed (e9efc04647) and
   the stub configurations re-run rc 0. This build is where the failure paths first really compile and run
   (O9); a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive now holds for
   it. Exact command in REPORT-p9-comm-bench.md item 2.
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so the N1 path is not compiled there; the
   one-card no-op is tested on the CPU flow. Exact command in REPORT-p9-comm-bench.md item 3.
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; the N1 path not compiled. Exact command in
   REPORT-p9-comm-bench.md item 4.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\` safely;
   add them with `--size hy4-tp=<bytes>` and the like on every run above.

## Commits

| Commit | What |
|---|---|
| (this one) | FIX-REPORT.md - re-review 2's finding-by-finding record. No code commit: the sole FIX-FIRST item (the CUDA 13.1 sm_75 compile check) is the manager's to run or waive and cannot run in this worktree; every observation was read and left, each for a stated reason; N1 and F1-F4 stand fixed, so nothing else is owed by the coder |

No test was weakened or changed; no existing behaviour changed; no code was edited this round. The PLAT-3 pin
(spec.lock:114) and fake_test.cpp:1's `@rule` tag are untouched. The diff against the reviewed base is unchanged
from e25456bc5a apart from this report: no engine, no runtime code, no generated file - no extractor run owed.

## Compliance

FIX-REPORT.md is the only file written and committed; no code edited; no GPU, no engine, no `nvidia-smi`; no
path outside the worktree read, listed or written; relative paths only; scratch under `scratch/`; the plan's
test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no `git stash`, no `git add -A`;
no attribution lines. `serve/qfn_engine.py`, `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py` are untouched (0-line diff).