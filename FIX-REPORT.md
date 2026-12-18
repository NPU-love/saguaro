# FIX-REPORT.md - p9-comm-bench: re-review 3's response (REVIEW-RESULT.md 0bf548e3eb, verdict FIX-FIRST)

This report responds to re-review 3 (REVIEW-RESULT.md, commit 0bf548e3eb - the review's own commit is HEAD's
parent chain tip this run started from). Its verdict is FIX-FIRST on exactly one standing ground: the plan's
required "compile check CUDA 13.1 sm_75" is still deferred by the coder. The re-review found **no new finding
of any severity**, re-verified N1 (e9efc04647) and F1-F4 all standing fixed, labelled its eleven observations
"not findings", listed **no nits**, and stated outright: "If the manager runs REPORT item 1's sm_75 command
(or waives it in writing), this diff needs no further change from the coder."

**No code was changed this round, deliberately.** The sole FIX-FIRST finding cannot be closed from inside this
worktree - the review says so itself ("The coder cannot close this item from inside this worktree ... the
verdict routes it to the manager, which is where it belongs") - and its premises were re-verified below. The
review lists no nits: every observation O1-O11 is a disclosed design choice, an inherent limitation, a
pre-existing issue independent of this branch, or a re-verified-clean state; the one code-adjacent item (O11)
the review itself calls "not worth a code change". The record below is finding by finding: what was changed
(here: nothing, with the reason) or why not. Everything run for this report was CPU-only: no GPU binary of any
kind, no engine, no `nvidia-smi`; temp output under `scratch/` (scratch/rv6-*). No path outside the worktree
was read, listed or written; relative paths only; the plan's test module run one at a time; no sub-agents;
`serve/qfn_engine.py`, `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` untouched
(0-line diff - no code was edited at all this round, so no extractor run is owed).

## The FIX-FIRST finding

### The required "compile check CUDA 13.1 sm_75" - NOT FIXABLE HERE, owed to the manager (unchanged)

What the review found (REVIEW-RESULT.md, the one FIX-FIRST ground): the plan's required compile check is still
deferred by the coder (REPORT deviation 1; the prior FIX-REPORT's "NOT FIXABLE HERE, owed to the manager"), and
per the review's binding plan-conformance rule a required item deferred by the coder is FIX-FIRST whatever the
reason. The review re-verified the premises a third time and re-ran the disclosed stand-in itself.

Why it was not fixed here (premises re-verified in this run, CPU-only):

- `command -v nvcc` rc 1 and `command -v hipcc` rc 1 - no CUDA/HIP compiler on this box's PATH
  (scratch/rv6-toolchain-probe.log).
- No compiler or toolkit inside the worktree: a worktree-wide search for `nvcc*` / `hipcc*` (excluding .git/
  and scratch/) returns nothing; the only `cuda*` directories in the tree are source directories
  (`src/kernels/cuda`, `engines/qfn/src/kernels/cuda`, `engines/qfn/tests/cuda`) with no `bin/`;
  `third_party/` carries only beellama.cpp, exllamav3, ggml and wheels - and `third_party/wheels/` is nine
  `py3-none-any` pure-Python wheels, no toolkit (scratch/rv6-toolkit-search.log).
- The only toolkit path the tree names (`/usr/local/cuda-13.1/bin/nvcc`, REPORT item 1) is outside the
  worktree; invoking it would read paths outside the worktree, which this run's instruction forbids (the one
  allowed outside-path exception is the venv Python interpreter - not a compiler).
- A waiver is the manager's to grant in writing, not the coder's to self-issue; the review requires "the
  manager running REPORT item 1's command or waiving it in writing", and notes neither has happened in the
  tree.
- The check's result is not something this run can produce honestly; the disclosed stand-in is the worktree-side
  stub `-fsyntax-only -Werror` check, re-run below (rc 0 all four).

What was done instead - the maximum the worktree allows:

- Re-ran the disclosed stand-in: stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of
  `tools/bench/comm_bench/comm_bench.cpp`, all four configurations rc 0 with empty logs - CUDA+NCCL (the
  configuration that compiles the N1 path), HIP+RCCL, CUDA-only, HIP-only. Stub toolkit headers under
  `scratch/{cuda,hip,nccl}_stub` (compile-only, never linked or run). Logs: scratch/rv6-stub-cuda-nccl.log,
  scratch/rv6-stub-hip-nccl.log, scratch/rv6-stub-cuda.log, scratch/rv6-stub-hip.log (all 0 bytes = no
  warning, no error).
- Re-ran the other half of the plan's item 10: `tools/check_hip_compat.py` rc 0 (scratch/rv6-hip-compat.log;
  the `<string>:1` SyntaxWarning is pre-existing and the script is untouched by this branch).
- The exact command for the manager is REPORT-p9-comm-bench.md "GPU work owed to the manager" item 1, quoted
  below under "GPU work owed to the manager". Until the manager runs it (or waives it in writing), the stub
  check above remains the disclosed stand-in.

## The findings - none new; the prior ones stand fixed, nothing owed

### No new finding

The review's findings section reads "None new" - a close re-read of the whole diff found nothing of any
severity, and the review states the diff is otherwise merge-quality. There is nothing new to fix.

### N1 (the re-review's prior high finding) - fixed before this round (e9efc04647), re-verified by the review, presence re-checked here

Re-checked in this run that the fix is present at HEAD: the two keep-alive vectors are heap-allocated with
`new` and never deleted - `auto* leaked_groups = new std::vector<std::unique_ptr<NcclGroup>>();` and the same
for `leaked_backends` (bench_core.hpp:732-733) - the pushes go through the dereferenced pointers
(bench_core.hpp:775-776), the raw pointers are locals with trivial destructors, and the comment at
bench_core.hpp:722-731 states the process-lifetime contract. No code change: the review found the fix
complete and correct, and the O10 edge it notes is inherent to NCCL having no abort and is safe under the
keep-alive (the review: "no bench-side fix available").

### F1-F4 - stand fixed (re-verified by the review), nothing owed

The review re-verified all four fixed: F1+F2's failure paths no longer free the group under its detached
workers and no longer join them unbounded (join_bounded at 60 s, bench_core.hpp:422-437); F3's row serializer
escapes every string field (595-600) and its reproducer round-trips through python's `json.load` with the
`a"b` ID intact (fake_test.cpp:263-290 covers the row path); F4's qfn-handoff chunk citation is verbatim at
generate.cpp:4161/4175. All 13 cited engine file:lines were re-checked line-exact by the review. Nothing in
this round's runs contradicts that; no code change.

## The observations (O1-O11) - read against the "cheap nits" instruction; none is a nit to fix; none changed

The review labels its observations "not findings" and lists no nits; each was still read against the "cheap
nits" instruction:

- O1 (`pick` column's `p2p_gbs` placeholder 10.0 where can_access_peer says yes but there is no NVLink figure,
  bench_core.hpp:681-696): the placeholder stands because the box exposes no NVLink figure; filling it needs
  the card runs' measurements (the manager's items 2-4). Inventing a figure would be guessing, which PLAT-5
  forbids ("report and refuse, never guess"). `pick_comm` reads > 0 only and the implementations are measured
  whatever the pick says, so the column is informational as disclosed (REPORT deviation 7). Left as is.
- O2 (PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape, bench_core.hpp:15-19): disclosed and measured both ways (the `engine/peer-copy` row); the card runs
  decide. Not a worktree fix. Left as is.
- O3 (`--warmup 0` / `--iters 0` refused at the CLI though `Options` expresses warmup 0): the refusal is the
  tested CLI behaviour (`parse_long` requires a positive integer, comm_bench.cpp:48-56) and the review marks
  it unchanged. Changing tested CLI behaviour for no measured benefit is not a cheap win. Left as is.
- O4 (`tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing): pre-existing and independent of
  this branch (the review re-verified the file exists only on unmerged commit dda06010ee, not an ancestor of
  HEAD). Fixing it here would mean importing another branch's spec file into this diff - out of scope and not
  this branch's call; fabricating a SPEC would be worse than the missing file. Pin/tag consistency stands
  verified by inspection (spec.lock:114 vs fake_test.cpp:1). Left as is.
- O5 (behaviour with the feature OFF unchanged - the diff is additive, no runtime/engine code touched,
  generated files 0-line diffs): a re-verified-clean state. Nothing to fix.
- O6 (the report's one disclosed outside-repo read: git's shared exclude `core.excludesFile`, grepped once to
  confirm the report's tracking status): git config, not repo content; the tracking decision stands as
  disclosed (REPORT deviation 4). Nothing to change.
- O7 (locks/threads/stdout clean - no mutexes, atomics only; worker threads never print; the table prints once
  single-threaded): a re-verified-clean state. Nothing to fix.
- O8 (the bench links the engine's own CPU half, src/ds4/ds4_host_ar.cpp, so the `engine/ds4-host-ar` row
  measures the engine's real sum, not a copy): a positive, re-verified state. Nothing to fix.
- O9 (the NCCL failure paths are compiled by the stub configurations but never executed by any test on this
  box): not fixable on this box - executing them needs the real NCCL and a card pair; the mangonel run is
  their first real exercise (the manager's item 2), and N1 is fixed before it. Left as is.
- O10 (the timeout-path single-op edge: a worker that slips past the `stop` check can execute one op alone and
  block in NCCL): the review itself - "inherent to NCCL having no abort, safe (the keep-alive holds
  everything the worker touches), no bench-side fix available." Left as documented for the mangonel run's
  awareness.
- O11 (new this round: run_bench's early error returns - e.g. bench_core.hpp:744-754, buf[0] allocated when
  buf[1]'s alloc fails - leak the allocations already taken): the review itself - "Harmless - main prints the
  error and exits 1 immediately, the process frees everything - noted only for completeness; not worth a code
  change for a short-lived bench tool." Adding cleanup code would churn a diff the review calls merge-quality
  for a non-defect in a process that exits immediately; that fails the "cheap nits" bar the review set. Left
  as is, per the review's own judgement.

## Verifications run here (CPU-only, one at a time)

| What | Result |
|---|---|
| `command -v nvcc` / `command -v hipcc` | rc 1 / rc 1 - no compiler on this box's PATH (scratch/rv6-toolchain-probe.log; corroborates deviation 1's premise a fourth time) |
| Worktree search for a compiler/toolkit (`nvcc*`, `hipcc*`, any `cuda*` dir, `third_party/` + `third_party/wheels/` listing) | nothing - no CUDA/HIP toolkit inside the worktree; wheels are pure-Python (scratch/rv6-toolkit-search.log) |
| `cmake --build scratch/build --target comm_bench_fake_test` | rc 0, target already built - the tree is current with HEAD, nothing to rebuild (scratch/rv6-build.log) |
| `comm_bench_fake_test` - the plan's CPU test module (Release, all toolkit flags OFF) | "557 checks OK", rc 0 (scratch/rv6-fake-test.log) |
| `ctest -R comm_bench` (the test + the `comm_bench --fake` entry) | 2/2 passed, 18.67 s (scratch/rv6-ctest.log) |
| Stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of comm_bench.cpp, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub headers under scratch/, compile-only, never linked or run) | rc 0 all four, logs all 0 bytes (scratch/rv6-stub-*.log) |
| `tools/check_hip_compat.py` | rc 0 (scratch/rv6-hip-compat.log; the SyntaxWarning is pre-existing, the script untouched by this branch) |
| N1 fix presence at HEAD | bench_core.hpp:732-733 (heap-allocated, never-deleted keep-alive vectors), 775-776 (pushes through the pointers), comment 722-731 - present, matching the review's description |
| Diff scope + tree state | name-only vs base 531dda67a9: CMakeLists.txt, spec.lock, the reports, 4 files under tools/bench/comm_bench/ - matches the review's listing; working tree clean before this report |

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
   (with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>` - the N1 path compiles under that flag, as
   the stub CUDA+NCCL configuration above demonstrated with the host compiler.)
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The sequencing gate is cleared: N1 is fixed (e9efc04647)
   and the stub configurations re-run rc 0. This build is where the failure paths first really compile and run
   (O9); a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive holds for it
   (O10 for the run's awareness). Exact command in REPORT-p9-comm-bench.md item 2.
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so the N1 path is not compiled there;
   the one-card no-op is tested on the CPU flow (test_one_card_noop). Exact command in REPORT-p9-comm-bench.md
   item 3.
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; the N1 path not compiled. Exact command in
   REPORT-p9-comm-bench.md item 4.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\`
   safely; add them with `--size hy4-tp=<bytes>` and the like on every run above.

## Commits

| Commit | What |
|---|---|
| (this one) | FIX-REPORT.md - re-review 3's finding-by-finding record. No code commit: the sole FIX-FIRST item (the plan's required CUDA 13.1 sm_75 compile check) cannot be closed from inside this worktree - nvcc/hipcc absent (rc 1), no toolkit inside, outside-worktree invocation forbidden - and the review itself routes it to the manager to run or waive; the review lists no nits and calls every observation either clean, inherent, pre-existing, or "not worth a code change" (O11), so nothing else is owed by the coder |

No test was weakened or changed; no existing behaviour changed; no code was edited this round. The PLAT-3 pin
(spec.lock:114) and fake_test.cpp:1's `@rule` tag are untouched. The diff against the reviewed base is
unchanged from 0bf548e3eb apart from this report: no engine, no runtime code, no generated file - no extractor
run owed.

## Compliance

FIX-REPORT.md is the only file written and committed; no code edited; no GPU, no engine, no `nvidia-smi`; no
path outside the worktree read, listed or written; relative paths only; scratch under `scratch/`; the plan's
test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no `git stash`, no `git add -A`;
no attribution lines. `serve/qfn_engine.py`, `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py` are untouched (0-line diff).