# FIX-REPORT.md - p9-comm-bench: the REVIEW-RESULT.md fixes

Fixes for REVIEW-RESULT.md's findings (verdict FIX-FIRST) against the branch's 4 commits. Three code
commits, one per fix group, then this report. Everything run here was CPU-only: no GPU binary of any kind,
no engine, no `nvidia-smi`; builds and temp output under `scratch/` (scratch/build, the worktree-side stub
headers scratch/{cuda,hip,nccl}_stub, the JSON reproducers scratch/fix-f3.json). No path outside the
worktree was read, listed or written; relative paths only; the plan's test module run one at a time; no
sub-agents; `serve/qfn_engine.py` and the extractor untouched (no generated file changed).

## The findings, one by one

### F1 (high) - use-after-free on the NCCL init-timeout path - FIXED (baa095824e)

What the review found: on the 60 s init timeout `start()` detached both workers and returned false; the
caller's `group.reset()` then destroyed the `NcclGroup` while the detached workers still touched it (the op
poll reads `op` / `comms[r]` / `streams[r]`; a rank blocked inside `ncclCommInitRank` - the very case the
detach exists for - reads the freed `id` and writes the freed `raw[r]` when it returns, then cleans up
through the freed `backend`).

What changed (bench_core.hpp):

- `NcclGroup` gains `workers_detached`, set on the timeout path when the workers are detached.
- `run_bench` no longer resets a group whose workers were detached: it moves the group into a
  `leaked_groups` list and the `backend` into `leaked_backends` - an intentional, bounded (at most
  n*(n-1)/2 pairs) process-lifetime leak, the review's first suggested direction. A late-returning worker's
  cleanup (`raw[r]`, `id`, the atomics, `backend->set_device` / `event_destroy` / `stream_destroy`) now
  lands in live memory.
- `backend` became a `std::shared_ptr<Backend>` so the leak can hold it alive (the worker's exit path uses
  the backend pointer after `run_bench` would otherwise have returned).

### F2 (high) - unbounded join on the NCCL init-failure path - FIXED (baa095824e, same commit)

What the review found: on fail=1 / fail=2 the surviving rank can be blocked inside `ncclCommInitRank`
waiting for a peer that never arrives; the branch `join()`ed both workers with no bound - the 60 s limit
covered only the ready poll, not the join - so the bench hung instead of reporting "a pair NCCL will not
form is measured without it".

What changed (bench_core.hpp): the fail path joins through a new `join_bounded()` helper - `join()` itself
cannot be interrupted, so the join runs on a joiner thread and, past a 60 s deadline, the joiner is left
detached (it completes the join when the worker eventually returns) and the group + backend are leaked the
same way as F1. A fail path whose workers all finish inside the deadline still frees the group normally
(`workers_detached` stays false, the old `group.reset()` path). The bench proceeds with the pair's nccl
rows missing, as the code promises.

F1+F2 were verified the way 9f71f38d61 verified its fixes - close read plus the stub `-fsyntax-only
-Werror` configurations (below). The stub check earned its keep again: the first attempt caught a
const-lambda capture error in `join_bounded` (`th.join()` on a const captured `std::thread`), fixed before
the commit. These paths first really build in the manager's mangonel NCCL compile.

### F3 (medium) - the JSON row serializer does not escape the row's string fields - FIXED (8a8b28f327)

What the review found: `to_json`'s row went through one `char buf[512]` with raw `%s` for `pick` / `size` /
`impl` / `op` - only `note` passed `json_escape` - so a `--size` ID containing a quote or backslash (the
flag the manager's pack-derived sizes arrive through) wrote invalid JSON, reproduced with python's
`json.load`, and a long ID was truncated mid-row by snprintf. fake_test.cpp tested `json_escape` in
isolation, not the row path.

What changed:

- bench_core.hpp: the row is built by string concatenation with `json_escape` on every string field; the
  `%.6f` figures go through a new `fmt_ms()` with its own 64-byte buffer, so no fixed buffer can truncate
  the row.
- fake_test.cpp: the regression test covers the path the review found missing - a row whose `pick` / `size`
  / `impl` / `op` / `note` each carry a quote or backslash, checked escaped in `to_json`'s output, plus a
  2000-char size ID checked untruncated (the old 512-byte buffer would have cut it).
- Verified with the review's own reproducer: `comm_bench --fake --iters 1 --warmup 1 --fake-cards 2
  --size 'a"b=1024' --json scratch/fix-f3.json` now parses - python's `json.load` rc 0, the size ID `a"b`
  intact in the output.

### F4 (low) - one citation names the wrong file - FIXED (1574f9e4ef)

What the review found: the qfn-handoff 2048-token chunk cited "prefill.cpp:4175" for text that lives at
`engines/qfn/src/program/generate.cpp:4161`, with the 2048 default chunk itself at `generate.cpp:4175`
(`own_chunk = ... ? 2048 : o.prefill_chunk`); prefill.cpp:4175 is issuer code. The figure stands.

What changed: sizes.hpp's `kQfnChunk` comment and the qfn-handoff source string now cite
generate.cpp:4161 / 4175 - re-checked against the engine sources in this worktree (the two lines quoted
above are the cited text verbatim). REPORT-p9-comm-bench.md's size table carried the same stale citation;
corrected there too, marked F4, so the manager's run document does not repeat it. `--list-sizes` prints the
corrected source.

### The FIX-FIRST verdict item - the CUDA 13.1 sm_75 compile check - NOT FIXED HERE, owed to the manager

The review's verdict is FIX-FIRST because the plan's required "compile check CUDA 13.1 sm_75" was deferred
by the coder, and the fix path is "the manager running REPORT item 1's command, or waiving it in writing".
It cannot be run in this worktree and was not attempted here: `command -v nvcc` is rc 1 (re-verified in
this run), no toolkit lives in the worktree, and invoking `/usr/local/cuda-13.1/bin/nvcc` would read paths
outside the worktree, which this run's instruction forbids. The review itself accepts this ("the reason
here is real"). The exact command is REPORT "GPU work owed to the manager" item 1, quoted below. Note the
review's sequencing note is honoured: F3 (in the always-compiled path) was fixed first and is CPU-verified,
and F1/F2 - which compile under `-DSAGUARO_EXEC_NCCL`, which item 2's command enables - are fixed before
the mangonel run.

## Observations from the review - not findings, not changed

- O3 (`--warmup 0` / `--iters 0` refused at the CLI though `Options` expresses warmup 0): left as is. The
  review itself marks it trivial and noted only so the manager is not surprised; the refusal is the tested
  CLI behaviour (parse_long requires > 0) and `Options` carrying warmup 0 is what the test uses internally.
  Changing CLI behaviour for no measured benefit would touch tested code for nothing.
- O4 (`tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing): pre-existing and independent -
  the file has never existed in any git ref (the review re-verified `git log --all` is empty). Fabricating
  a SPEC file to make the check pass would be worse than the missing file; the pin/tag consistency was
  verified by inspection instead (spec.lock:114 vs fake_test.cpp:1).
- O1, O2, O5-O8: the review marks them observations, not findings (disclosed placeholders, the disclosed
  addressing difference, unchanged feature-OFF behaviour, clean locks/threads/stdout, the engine's real
  ar_host_sum). Nothing to fix.

## Verifications run here (CPU-only, one at a time)

| What | Result |
|---|---|
| Stub `-fsyntax-only -Werror` of comm_bench.cpp, four configurations (CUDA+NCCL, HIP+RCCL, CUDA-only, HIP-only; stub toolkit headers under scratch/, compile-only, never linked or run) - the review item 6's re-run | rc 0 all four (after the `join_bounded` const-lambda fix; the first CUDA+NCCL attempt failed on it - the check caught the bug, as it did in 9f71f38d61) |
| comm_bench + comm_bench_fake_test rebuild (scratch/build, Release, MAYA_BUILD_TESTS=ON) | rc 0, no warnings |
| comm_bench_fake_test - the plan's CPU test module | "557 checks OK", rc 0 (550 before; +7 the F3 regression checks) |
| ctest -R comm_bench (both entries) | 2/2 passed (22.32 s) |
| F3's reproducer: `--size 'a"b=1024'` + python `json.load` | rc 0, ID intact (invalid JSON before the fix) |
| `--list-sizes` | rc 0, the corrected qfn-handoff source printed |
| `command -v nvcc` | rc 1 - the sm_75 check cannot run on this box (corroborates deviation 1's premise) |

Not run, per this run's constraints: any GPU binary, the engine, `nvidia-smi`, the real toolkit's compile
(the manager's), the full-tree build and full ctest (only the plan's named module, per the brief).

## GPU work owed to the manager (updated for the fixes; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the binding FIX-FIRST item; run it, or waive it in writing
   (REPORT item 1's command, unchanged by the fixes):
   ```
   printf '#include "bench_core.hpp"\nint main() { return 0; }\n' > scratch/cb_cuda_check.cpp
   /usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -std=c++20 -DSAGUARO_EXEC_CUDA \
       -I runtime/exec/include -I tools/bench/comm_bench \
       -Xcompiler -Wall,-Wextra -c scratch/cb_cuda_check.cpp -o scratch/cb_cuda_check.o
   ```
   (with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>` - F1/F2's paths compile under that flag.)
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The review's "do not run before F1/F2 are fixed" gate is
   cleared: both are fixed (baa095824e) and the stub configurations re-run rc 0 per review item 6; the
   mangonel compile is where those paths first really build.
3. **mortar (single card, HIP no-op)** - REPORT item 3; unchanged by the fixes (no NCCL flag, F1/F2 not
   compiled there).
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4; unchanged by the fixes.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed, so IDs may now carry `"` and `\` safely (the
   row path escapes them, tested); the default IDs remain quote-free and the recommendation to keep IDs
   simple stands.
6. Review item 6's stub re-run is done here (the table above); what remains of it is the mangonel compile
   in item 2.

## Commits

| Commit | What |
|---|---|
| 8a8b28f327 | F3: the JSON row serializer escapes every string field, no fixed buffer; the row-path regression test (+7 checks) |
| baa095824e | F1+F2: the NCCL group's failure paths - detach marks the group, the caller leaks group + backend; the fail path joins through join_bounded (60 s) and leaks on timeout |
| 1574f9e4ef | F4: the qfn-handoff chunk citation - program/generate.cpp:4161/4175, in sizes.hpp and the REPORT's table |
| (this one) | FIX-REPORT.md |

No test was weakened: the only test file touched is fake_test.cpp, and only additively (the F3 regression
checks; the existing 550 unchanged and passing). No existing behaviour changed except the two failure paths
the review found broken and the JSON row's escaping. The PLAT-3 pin (spec.lock:114) and fake_test.cpp:1's
`@rule` tag are untouched.