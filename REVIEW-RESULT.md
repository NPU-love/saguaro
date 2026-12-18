VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p9-comm-bench re-review 2 (after the N1 fix)

Re-review of `git diff 531dda67a956c012d6073f77fca33bb06a109f49..HEAD` (11 commits: 84505ac67e the bench,
683cfd9160 the CPU test + wiring, 9f71f38d61 the toolkit-path fixes, 9a9a3a65c4 the report, 47dd026c40 the
first review, 8a8b28f327 fix F3, baa095824e fixes F1+F2, 1574f9e4ef fix F4, b78617796f FIX-REPORT.md,
d3c64b64ec the re-review, e9efc04647 fix N1, 6eff901fcd FIX-REPORT.md) against PLAN-p9-comm-bench.md,
REPORT-p9-comm-bench.md and FIX-REPORT.md. Everything marked "re-verified" was re-run or re-checked in this
worktree, CPU-only: no GPU binary of any kind, no engine, no `nvidia-smi`; builds and temp output under
`scratch/` (scratch/rv3-fake-test.log, scratch/rv3-f3.json).

Why FIX-FIRST - on exactly one ground, the standing one:

1. **The plan's required "compile check CUDA 13.1 sm_75" is still deferred by the coder** (REPORT deviation
   1; FIX-REPORT: "NOT FIXABLE HERE, owed to the manager"). Per this review's binding plan-conformance rule,
   a required item deferred by the coder is FIX-FIRST whatever the reason given. The reason is real and
   unchanged, re-verified here: `command -v nvcc` rc 1, `command -v hipcc` rc 1 - no toolkit on this box's
   PATH, the toolkit lives outside the worktree, and invoking a path outside the worktree is forbidden by
   this run's instruction (compiling GPU code is otherwise allowed; there is simply no compiler to invoke
   inside the worktree). The fix path is the manager running REPORT item 1's command or waiving it in
   writing; neither has happened in the tree.

**The code itself is otherwise merge-quality**: N1 (the re-review's high finding) is genuinely fixed and
re-verified below; F1-F4 all stand fixed; no new finding of any severity was found on a close re-read of the
N1 diff and the whole NCCL block; every CPU check the plan names passes. If the manager runs REPORT item 1's
sm_75 command (or waives it in writing), this diff needs no further change from the coder.

## N1 (the prior review's high finding): FIXED (e9efc04647), re-verified

The fix is the review's direction exactly (bench_core.hpp:732-733): the two keep-alive vectors are
heap-allocated with `new` and never deleted (`auto* leaked_groups = new std::vector<std::unique_ptr<NcclGroup>>();`
and the same for `leaked_backends`), the pushes go through the dereferenced pointers (775-776), the raw
pointers are locals with trivial destructors, and the pointees are freed by nothing - so a leaked group and
the `leaked_backends` shared_ptr copies that keep the `Backend` alive outlive `run_bench`'s return, and the
comment's "process's lifetime" contract (316-319) now holds. Close-read verification of the whole failure
path, in this re-review:

- The detached worker's eventual cleanup (472-480: `backend->set_device`, `ncclCommDestroy(raw[r])`,
  `event_destroy` x2, `stream_destroy`, `comms[r].reset()`, plus the writes to `ev0/ev1/streams` at 476-479)
  now touches only objects the never-freed vectors hold: the group (via `leaked_groups`' `unique_ptr`), its
  members `id`/`raw[]`/`op`/the atomics, and the backend (via `leaked_backends`' `shared_ptr` copy - the
  worker's own `backend` member at 299 is a raw pointer into the pointee the shared_ptr keeps alive). No
  freed-under-worker path remains on either the timeout path (345-357) or the timed-out bounded join
  (363-371 -> 370).
- The function-local-`static` alternative is correctly rejected in the comment (727-728): its destructor runs
  at exit while detached workers may still run then too.
- The non-detached fail path is unaffected: `workers_detached` stays false, `group.reset()` (778) runs
  `shutdown()`, whose joins (380-381) return because both workers finished inside the deadline.
- The success path is unaffected; the group is dropped at 961 only after every `run()` returned, and
  `shutdown()`'s joins complete because both workers are in the yield loop or finishing cleanup of enqueued
  ops (the driver's `run()` waits for `enqueued[r] == g` before returning, 402-408).
- The leak stays bounded and intentional (at most n*(n-1)/2 pairs), as documented (729-730).
- The N1 path compiles: I re-ran all four stub `-fsyntax-only -Wall -Wextra -Werror` configurations myself
  (CUDA+NCCL - the config that compiles this path - HIP+RCCL, CUDA-only, HIP-only), rc 0 all four. The path
  remains compiled-but-not-executed on this box (behind `SAGUARO_EXEC_NCCL`; no test drives a detached
  worker - the prior review's O9, unchanged); the mangonel build is where it first really runs, and N1 is
  now fixed before that run (the prior review's item-2 gate is cleared).
- One inherent, pre-existing edge noted for the record (not a finding, not a regression of this fix): on the
  timeout path a worker that passes the `stop` check (460) just before the driver sets it (347) but reads
  `gen` after the driver's bump (348) will execute one op alone; if its peer is the stuck rank, that NCCL
  call can block the leaked thread indefinitely. Consequence: a stuck thread, no UAF - the keep-alive now
  holds everything it touches. This is inherent to NCCL having no abort; nothing in the bench can do
  better, and the fix makes it safe rather than fatal.

## Plan conformance

PLAN-p9-comm-bench.md is one paragraph; its requirements are listed below as items 1-11. The plan names
ref/PLAN-migration.md P9 item 3 ("each engine switched only where its G3 is at least today's") as the
binding context; no PLAN-UPDATE or RCA file exists for this change (checked - none in the tree).

| # | Plan item | Status |
|---|---|---|
| 1 | Build tools/bench/comm_bench - C++ target, CUDA + HIP builds | done (84505ac67e): CMakeLists.txt +50 lines, 0 removed - `comm_bench` target, `MAYA_COMM_BENCH_CUDA` / `_HIP` / `_NCCL` flags, CUDA+HIP together FATAL_ERROR as `MAYA_ENABLE_CUDA`/`_HIP` are |
| 2 | For each card pair, time all-reduce / all-gather / send-recv | done (84505ac67e): bench_core.hpp:737-972 pair loop; the ops loop 835-888; NCCL/RCCL collectives via the two-rank group (NcclGroup, 290-501) |
| 3 | At the engines' real message sizes - read from the engines' code and listed | done (84505ac67e + 1574f9e4ef): sizes.hpp, five classes each carrying its file:line. All 13 cited engine file:lines re-checked against the sources in this re-review - all correct, including F4 (generate.cpp:4161 carries the cited "2048-token chunks" text verbatim, :4175 the `? 2048 :` default chunk) |
| 4 | Through each exec::Comm implementation | done (84505ac67e + 9f71f38d61 + baa095824e): NCCL/RCCL rows (NcclGroup) and PeerComm/HostBounceComm via `make_comm` (bench_core.hpp:790-791) |
| 5 | AND through the engine's current path where it can be called standalone | done (84505ac67e): `engine/peer-copy` (893-913, the ik2_main.cu:3793 `cudaMemcpyPeerAsync` / peer_experts.cpp:56 `p2p_copies_data` shape - both re-verified) and `engine/ds4-host-ar` through the engine's own `ar_host_sum` (916-957; the restated prototype at 48-50 matches src/ds4/ds4_kernels.cuh:649 and the definition at src/ds4/ds4_host_ar.cpp:66); both verified to land before timing |
| 6 | Print a table + JSON (median of 200, warm-up 20) | done (84505ac67e; F3 fixed 8a8b28f327): defaults 200/20; the row serializer escapes every string field; the F3 reproducer re-verified here (rc 0, the `a"b` ID intact through python's `json.load`, 36 results) |
| 7 | A --fake mode runs the whole flow on the CPU fake device for tests | done (84505ac67e): FakeDevice/FakeBackend, wired at 644-646 |
| 8 | Card runs are the manager's (mangonel / mortar / Paul) | done within the coder's scope - the plan assigns the runs to the manager; exact commands in REPORT "GPU work owed to the manager" items 2-4, re-read against the CMake flags |
| 9 | CPU tests for --fake | done (683cfd9160 + 8a8b28f327): tools/bench/comm_bench/fake_test.cpp + the ctest entries. Re-verified here: 557 checks OK rc 0; ctest -R comm_bench 2/2 passed |
| 10 | Compile check CUDA 13.1 sm_75 + check_hip_compat | check_hip_compat done (re-verified rc 0; its scan covers src/, include/, tests/ only, so tools/bench/ is outside, as disclosed). The CUDA 13.1 sm_75 compile check is deferred by the coder (REPORT deviation 1; FIX-REPORT "NOT FIXABLE HERE, owed to the manager"): nvcc/hipcc absent from this box (re-verified rc 1 / rc 1), the toolkit outside the worktree; the stub `-fsyntax-only -Werror` check is the disclosed stand-in, re-run rc 0 all four here. Under this review's binding rule the deferred required item is FIX-FIRST whatever the reason; the fix path is the manager running REPORT item 1's command or waiving it in writing |
| 11 | REPORT-p9-comm-bench.md with the exact card run commands | done (9a9a3a65c4; citation corrected 1574f9e4ef). Tracking: the plan's word was "untracked"; committed past the shared exclude, disclosed (REPORT deviation 4) per the run instruction - a disclosed deviation from the plan's wording, not a missing item |
| - | Binding context: ref/PLAN-migration.md P9 item 3 (engine switch only where G3 >= today's) | scope honoured: the diff touches no engine and no runtime code (CMakeLists.txt, spec.lock, the reports, and 4 new files under tools/bench/comm_bench/ only); serve/qfn_engine.py, engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py all 0-line diff (re-verified); no generated file changed, so no extractor run is owed. The bench is the decision input; the switching decision is the card runs' |

No test was changed from "answered" to "refused/fails" and no assertion was weakened: the only test file the
diff touches is fake_test.cpp, additively (550 -> 557 checks; the prior 550 unchanged and passing), and
spec.lock:114's PLAT-3 pin gained tools/bench/comm_bench/fake_test.cpp - a strengthening, the pending list
untouched (diff re-verified: one line, the pin only) - with the `// @rule PLAT-3` tag at fake_test.cpp:1 in
the pinned form.

## Findings (by severity, file:line)

None new. The prior review's N1 is fixed and re-verified (above); F1-F4 stand fixed (re-verified in the
prior round and spot-re-verified here: the F3 reproducer round-trips, the F4 citation text is verbatim at
generate.cpp:4161/4175, all 13 engine citations re-checked against the sources - prefill.cpp:1709/161,
compiled_geo.hpp:35, select()'s `kN = qwen4 ? 2048 : 2560` at :54, ds4_model.cu:18596/18608/28222/28453,
ds4_kernels.cuh:22/634/649, ds4_host_ar.cpp:66, ik2_main.cu:3793, peer_experts.cpp:56 - all correct).

### Observations (not findings)

- O1. The `pick` column remains informational: `p2p_gbs` filled with a placeholder 10.0 where
  can_access_peer says yes, no NVLink figure (bench_core.hpp:681-696) - disclosed (REPORT deviation 7);
  `pick_comm` reads > 0 only, and the implementations are measured whatever the pick says.
- O2. PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape: disclosed and measured both ways (bench_core.hpp:15-19; REPORT open question 1). The card runs
  decide.
- O3. `--warmup 0` / `--iters 0` are refused at the CLI though `Options` expresses warmup 0 - unchanged,
  decided trivial in the prior FIX-REPORT; the refusal is the tested CLI behaviour.
- O4. `tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing (re-verified: rc 2;
  `git cat-file -e HEAD:ref/SPEC-saguaro.md` rc 128). Pre-existing and independent of this branch; the file
  exists only on an unmerged commit (dda06010ee), not an ancestor of HEAD. Pin/tag consistency verified by
  inspection instead (spec.lock:114 vs fake_test.cpp:1).
- O5. Behaviour with the feature OFF is unchanged: the diff is additive (two new executables, one new ctest
  pair, one spec.lock pin file); no runtime/engine code is touched; serve/qfn_engine.py, server.py and the
  extractor have 0-line diffs; no generated file changed. `comm_bench` builds unconditionally but is a new
  target - nothing existing changes.
- O6. The report discloses one path outside the repo read: git's shared exclude file (`core.excludesFile`)
  grepped once to confirm the report's tracking status. Disclosed; git config, not repo content. No secrets
  anywhere in the diff.
- O7. Locks/threads/stdout: no mutexes anywhere (atomics only) - the brief's nested-acquire check passes
  trivially. Worker threads never print (the table prints once, single-threaded, at the end); no stdout
  interleaving. The NcclGroup atomics' ordering on the happy path is sound, and the gather buffers are freed
  only after `event_ms` has synchronised the stream (409-413 with 871-878).
- O8. The bench links the engine's own CPU half (src/ds4/ds4_host_ar.cpp), so the engine/ds4-host-ar row
  measures the engine's real sum, not a copy.
- O9. Unchanged from the prior review: the NCCL failure paths are compiled by the stub configurations but
  never executed by any test on this box - the mangonel run is their first real exercise, and N1 is now
  fixed before it.
- O10. New this re-review: the timeout-path single-op edge described under N1 (a worker that slips past the
  `stop` check can execute one op alone and block in NCCL) - inherent to NCCL having no abort, safe (the
  keep-alive holds everything the worker touches), no bench-side fix available; noted for the mangonel
  run's awareness.

## Verifications re-run here (CPU-only, one at a time)

| What | Result |
|---|---|
| cmake build comm_bench + comm_bench_fake_test (scratch/build, Release) | rc 0, no warnings |
| comm_bench_fake_test (the plan's CPU test module) | "557 checks OK", rc 0 |
| ctest -R comm_bench (both entries) | 2/2 passed (16.99 s total) |
| Stub `-fsyntax-only -Wall -Wextra -Werror`, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub headers under scratch/, compile-only, never linked or run) | rc 0 all four |
| tools/check_hip_compat.py | rc 0 (the SyntaxWarning is pre-existing; the script is untouched by this diff) |
| tools/spec/trace.py --check | rc 2 - ref/SPEC-saguaro.md missing (pre-existing, O4) |
| F3 reproducer: `--fake --iters 1 --warmup 1 --fake-cards 2 --size 'a"b=1024' --json` + python `json.load` | rc 0, the size ID `a"b` intact, 36 results - F3 verified fixed |
| CLI: --list-sizes / --size bad / --bogus | rc 0 / rc 2 / rc 2; the five sizes and the corrected qfn-handoff source printed - matches sizes.hpp |
| `command -v nvcc` / `command -v hipcc` | rc 1 / rc 1 - the sm_75 check cannot run on this box (corroborates deviation 1's premise) |
| Citation re-check | all 13 cited engine file:lines re-verified against the sources, including the F4 fix |
| Generated-file check | serve/qfn_engine.py / engines/qfn/serve/server.py / tools/saguaro/extract_qfn_engine.py: 0-line diff |
| Commit hygiene | 11 commits, no Co-Authored-By / Claude-Session / Assisted-by trailers |
| tools/review_lint.py | run against this file after writing (below) |

Not run, by this review's constraint: any GPU binary, the engine, nvidia-smi, the real toolkit's compile
(the manager's). The full-tree build and full ctest were not run (only the plan's named module, per the
brief).

## GPU work owed to the manager (listed per this review's brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing and only FIX-FIRST item; run REPORT item 1's
   command, or waive it in writing. Unchanged by the N1 fix; everything else in this diff is merge-ready.
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The sequencing gate is cleared: N1 is fixed (e9efc04647)
   and the stub configurations re-run rc 0. This build is where the failure paths first really compile and
   run (O9); a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive now
   holds for it.
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so the N1 path is not compiled there;
   the one-card no-op is tested on the CPU flow.
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; the N1 path not compiled.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\`
   safely.

Rules checked: PLAT-3 (fake_test.cpp:1's `@rule` tag and spec.lock:114's pin - extended with fake_test.cpp,
a strengthening, pending list untouched), PLAT-5 (the bench reports and refuses, never guesses - the
CPU-build refusal bench_core.hpp:657-663 tested in fake_test.cpp; the CLI refusals re-verified rc 2; the
pick column's placeholders labelled), VER-1/VER-3 (the pin strengthened per spec.lock's format; the `@rule`
tag present in the pinned form), ARCH 6 (ref/ARCH-saguaro.md "Metal: single device, no Comm" - the one-card
no-op at bench_core.hpp:676-679, tested; the collectives are NCCL/RCCL's and the point-to-point links draw
no collective rows - tested). ref/SPEC-saguaro.md is absent from this branch (pre-existing, O4; the brief's
plans/arch-next/ path does not exist in this worktree), so the rule ids are cited from spec.lock and
ARCH-saguaro.md.

Compliance: REVIEW-RESULT.md is the only file written and committed; no code edited; no GPU, no engine, no
`nvidia-smi`; no path outside the worktree read, listed or written; relative paths only; scratch under
`scratch/`; the plan's test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no
`git stash`, no `git add -A`; no attribution lines.