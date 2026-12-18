VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p9-comm-bench re-review (after the fix commits)

Re-review of `git diff 531dda67a956c012d6073f77fca33bb06a109f49..HEAD` (9 commits: 84505ac67e the bench,
683cfd9160 the CPU test + wiring, 9f71f38d61 the toolkit-path fixes, 9a9a3a65c4 the report, 47dd026c40 the
prior review, 8a8b28f327 fix F3, baa095824e fixes F1+F2, 1574f9e4ef fix F4, b78617796f FIX-REPORT.md)
against PLAN-p9-comm-bench.md, REPORT-p9-comm-bench.md and FIX-REPORT.md. Everything marked "re-verified"
was re-run or re-checked in this worktree, CPU-only: no GPU binary of any kind, no engine, no `nvidia-smi`;
builds and temp output under `scratch/` (scratch/review2-build, scratch/review2-f3.json).

Why FIX-FIRST:

1. **A new high finding (N1): the F1+F2 fix does not fix F1.** The NCCL group's "process-lifetime leak"
   (baa095824e) is a run_bench-lifetime leak - `leaked_groups` / `leaked_backends` are locals of `run_bench`
   (bench_core.hpp:726-727), destroyed at its `return r;` (966) - so a worker detached on the timeout/fail
   path that is still inside `ncclCommInitRank` when `run_bench` returns (the very scenario the 60 s deadline
   exists for) is freed under: the same use-after-free as F1, with a larger window. Details under Findings.
2. **The plan's required "compile check CUDA 13.1 sm_75" is still deferred by the coder** (REPORT deviation
   1; FIX-REPORT's own section: "NOT FIXED HERE, owed to the manager"). Per this review's binding
   plan-conformance rule, a required item deferred by the coder is FIX-FIRST whatever the reason given. The
   reason is real and unchanged - nvcc is absent from this box (re-verified: `command -v nvcc` rc 1) and the
   toolkit lives outside the worktree - so the fix path is the manager running REPORT item 1's command or
   waiving it in writing.

The prior review's F3 (JSON row escaping) and F4 (citation) are genuinely fixed and re-verified here; F2's
hang is fixed; the CPU-verifiable core (size table, pair rule, row set, verifications, table/JSON shape,
`--fake` flow, refusals) remains sound; no test was weakened.

## Plan conformance

PLAN-p9-comm-bench.md is one paragraph; its requirements are listed below as items 1-11. The plan names
ref/PLAN-migration.md P9 item 3 ("each engine switched only where its G3 is at least today's",
ref/PLAN-migration.md:305) as the binding context; no PLAN-UPDATE or RCA file exists for this change
(checked - none in the tree).

| # | Plan item | Status |
|---|---|---|
| 1 | Build tools/bench/comm_bench - C++ target, CUDA + HIP builds | done (84505ac67e): CMakeLists.txt:314-352 - `comm_bench` target, `MAYA_COMM_BENCH_CUDA` / `_HIP` / `_NCCL` flags, CUDA+HIP together FATAL_ERROR as `MAYA_ENABLE_CUDA`/`_HIP` are |
| 2 | For each card pair, time all-reduce / all-gather / send-recv | done (84505ac67e): bench_core.hpp:731-965 pair loop; the ops loop 828-881; NCCL/RCCL collectives via the two-rank group (NcclGroup, 290-501) |
| 3 | At the engines' real message sizes - read from the engines' code and listed | done (84505ac67e + 1574f9e4ef): sizes.hpp:41-69, five classes each carrying its file:line. All 13 cited engine file:lines re-checked against the sources in this re-review - all correct, including the F4 fix (generate.cpp:4161 carries the cited 2048-token-chunk text verbatim, :4175 the 2048 default chunk) |
| 4 | Through each exec::Comm implementation | done (84505ac67e + 9f71f38d61 + baa095824e): NCCL/RCCL rows (NcclGroup) and PeerComm/HostBounceComm via `make_comm` (bench_core.hpp:782-784) |
| 5 | AND through the engine's current path where it can be called standalone | done (84505ac67e): `engine/peer-copy` (bench_core.hpp:886-906, the ik2_main.cu:3793 `cudaMemcpyPeerAsync` / peer_experts.cpp:56 `p2p_copies_data` shape - both re-verified) and `engine/ds4-host-ar` through the engine's own `ar_host_sum` (909-950; the restated prototype at 48-50 matches src/ds4/ds4_kernels.cuh:649 and the definition at src/ds4/ds4_host_ar.cpp:66); both verified to land before timing |
| 6 | Print a table + JSON (median of 200, warm-up 20) | done (84505ac67e; F3 fixed 8a8b28f327): defaults 200/20 (bench_core.hpp:82-83); the row serializer now escapes every string field and builds from strings, no fixed buffer (568-604) - the prior review's reproducer re-verified here (rc 0, the `a"b` ID intact through python's `json.load`) |
| 7 | A --fake mode runs the whole flow on the CPU fake device for tests | done (84505ac67e): FakeDevice/FakeBackend bench_core.hpp:137-184, wired at 644-646 |
| 8 | Card runs are the manager's (mangonel / mortar / Paul) | done within the coder's scope - the plan assigns the runs to the manager; exact commands in REPORT "GPU work owed to the manager" items 2-4 (re-read; they match the CMake flags) |
| 9 | CPU tests for --fake | done (683cfd9160 + 8a8b28f327): tools/bench/comm_bench/fake_test.cpp + the ctest entries (CMakeLists.txt:2362-2372). Re-verified here: 557 checks OK rc 0 (the +7 are the F3 row-path regression checks, fake_test.cpp:263-290); ctest -R comm_bench 2/2 passed |
| 10 | Compile check CUDA 13.1 sm_75 + check_hip_compat | check_hip_compat done (re-verified rc 0; its scan covers src/, include/, tests/ only - tools/check_hip_compat.py:108 - so tools/bench/ is outside, as disclosed). The CUDA 13.1 sm_75 compile check was not run and is still deferred by the coder (REPORT deviation 1; FIX-REPORT: "NOT FIXED HERE, owed to the manager"): nvcc absent from this box (re-verified rc 1), the toolkit outside the worktree; the worktree-side stub `-fsyntax-only -Werror` check is the disclosed stand-in. Under this review's binding rule the deferred required item is FIX-FIRST whatever the reason; the fix path is the manager running REPORT item 1's command or waiving it in writing |
| 11 | REPORT-p9-comm-bench.md with the exact card run commands | done (9a9a3a65c4; the size table's stale citation corrected in 1574f9e4ef). Tracking status: the plan's word was "untracked"; the coder committed it past the shared info/exclude (REPORT deviation 4, disclosed, per the run instruction) - a disclosed deviation from the plan's wording, not a missing item |
| - | Binding context: ref/PLAN-migration.md P9 item 3 (engine switch only where G3 >= today's) | scope honoured: the diff touches no engine and no runtime code (the changed files are CMakeLists.txt, spec.lock, the three reports, and 4 new files under tools/bench/comm_bench/); serve/qfn_engine.py, engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py all 0-line diff (re-verified); no generated file changed, so no extractor run is owed. The bench is the decision input; the switching decision is the card runs' |

No test was changed from "answered" to "refused/fails" and no assertion was weakened: the only test file the
diff touches is fake_test.cpp, additively (550 -> 557 checks; the prior 550 unchanged and passing), and
spec.lock's PLAT-3 pin (spec.lock:114) gained tools/bench/comm_bench/fake_test.cpp - a strengthening, the
pending list untouched - with the `// @rule PLAT-3` tag at fake_test.cpp:1 in the pinned form.

## Findings (by severity, file:line)

### High - the F1+F2 fix is incomplete: the "process-lifetime leak" is a run_bench-lifetime leak (F1's use-after-free remains)

- **N1.** bench_core.hpp:726-727 declares `leaked_groups` (a `vector<unique_ptr<NcclGroup>>`) and
  `leaked_backends` (a `vector<shared_ptr<Backend>>`) as **locals of `run_bench`** (631-967). The comment at
  722-725, the commit message and FIX-REPORT all say the group and backend are "leaked for the process's
  lifetime". They are not: at `return r;` (966) both vectors are destroyed - every `unique_ptr<NcclGroup>`
  is deleted (`~NcclGroup` -> `shutdown()`, 329/378-382, which cannot wait for a detached worker: `detach()`
  leaves the thread non-joinable, 381) - and the Backend is freed too (the local `backend` shared_ptr, 642,
  and `leaked_backends`' copies are both gone at the same return).
- A worker detached on the timeout path (345-357, `workers_detached = true` at 354) or on a timed-out
  bounded join (363-371, 370) is precisely the worker that may still be inside
  `ncclCommInitRank(&raw[r], 2, id, r)` (447) - a call with no deadline the bench controls, blocking until a
  peer that never arrives, i.e. indefinitely in the fail=2 / timeout scenarios the paths exist for. When
  `run_bench` returns while that worker is still stuck - likely: it has already been stuck past the 60 s
  deadline, and the remaining pairs' measurement is not synchronised with it - the group and the backend it
  is about to touch are freed. On its eventual return the worker writes the freed `raw[r]` / `comms[r]`
  (447, 454-458) and the freed atomics, reads the freed `id`, and calls through the freed `backend`
  (472-480: `backend->set_device`, `ncclCommDestroy(raw[r])`, `event_destroy`, `stream_destroy`,
  `comms[r].reset()`) - the same use-after-free as F1, now with a larger window (everything `run_bench`
  measures after the failed pair). The fix is strictly better than the pre-fix code for a worker that
  unblocks while `run_bench` is still running (the group then outlives it), but it does not remove the UAF
  for the workers the detach exists for, and the code contradicts its own documented contract.
- Not compiled or exercised in this worktree: the whole path is behind `SAGUARO_EXEC_NCCL` (283, 721-728,
  760-774), which the CPU build does not define. The coder's stub `-fsyntax-only` configurations compile it
  but run nothing, and no test drives a detached worker - which is why the scope flaw survived the fix's
  verification. It first really builds and runs in the manager's mangonel NCCL build (REPORT item 2 /
  FIX-REPORT item 2), where "a pair NCCL will not form" is an expected scenario on a 4 x T4 box.
- Fix direction: make the keep-alive outlive `run_bench` with a true leak - heap-allocate the two vectors
  and never delete them (e.g. `auto* leaked_groups = new std::vector<std::unique_ptr<NcclGroup>>();` and
  push into `*leaked_groups`; the raw pointers are trivially-destructible locals, the pointees are never
  freed), so the comment's "process's lifetime" holds. A function-local `static` vector is not sufficient:
  its destructor runs at exit, while detached workers may still be running. Verify by close read plus the
  stub configurations; the mangonel compile is where the paths first really build.

### Status of the prior review's findings (47dd026c40)

- **F1 (high, use-after-free on the NCCL init-timeout path): NOT fixed in substance** - see N1. The window
  moved (from "immediately after `start()` fails" to "when `run_bench` returns") but the freed-under-worker
  condition remains for any worker stuck longer than the rest of the run.
- **F2 (high, unbounded join on the NCCL init-failure path): the hang is fixed.** `join_bounded`
  (422-437) runs the join on a joiner thread with a 60 s deadline; past it the joiner is detached (430) and
  the bench proceeds with the pair's nccl rows missing, as the code promises. But the fallback's leak has
  N1's scope flaw (370 -> 764-769). The joiner thread itself is safe: it holds only the moved thread handle
  and the shared `done` flag, never the group's members.
- **F3 (medium, JSON row serializer): fixed (8a8b28f327) and re-verified here.** The row is built by string
  concatenation with `json_escape` on every string field and `fmt_ms` for the figures (568-604); the prior
  review's reproducer (`--fake --size 'a"b=1024' --json`) now round-trips - python's `json.load` rc 0 with
  the ID `a"b` intact - and fake_test.cpp:263-290 covers the row path the old isolated `json_escape` test
  missed (quote/backslash in pick/size/impl/op/note, plus a 2000-char ID untruncated).
- **F4 (low, wrong citation file): fixed (1574f9e4ef) and re-verified here.** generate.cpp:4161 carries the
  cited text ("So a split keeps 0.1.29's own buffers (2048-token chunks, priced into the split search)")
  and :4175 the 2048 default chunk (`own_chunk = ... ? 2048 : o.prefill_chunk`), both verbatim;
  `--list-sizes` prints the corrected source; REPORT's table was corrected in the same commit. All 13
  engine citations re-checked in this re-review (prefill.cpp:1709/161/427, compiled_geo.hpp:35 and select()'s
  kN = 2048 at :54, ds4_model.cu:18596/18608/28222/28453, ds4_kernels.cuh:22/634/649, ds4_host_ar.cpp:66,
  ik2_main.cu:3793, peer_experts.cpp:56) - all correct.

### Observations (not findings)

- O1. The `pick` column remains informational: `p2p_gbs` filled with a placeholder 10.0 where
  can_access_peer says yes, no NVLink figure (bench_core.hpp:681-696) - disclosed (REPORT deviation 7);
  `pick_comm` reads > 0 only, and the implementations are measured whatever the pick says.
- O2. PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape: disclosed and measured both ways (bench_core.hpp:15-19; REPORT open question 1). The card runs
  decide.
- O3. `--warmup 0` / `--iters 0` are refused at the CLI (parse_long requires > 0, comm_bench.cpp:48-56)
  though `Options` expresses warmup 0 (fake_test.cpp:212 uses it). Unchanged from the prior review; left as
  is per FIX-REPORT's note - trivial.
- O4. `tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing. Pre-existing and independent
  (re-verified: rc 2; `git cat-file -e HEAD:ref/SPEC-saguaro.md` fails). One correction to the prior
  review's wording: the file has never existed *on this branch*, but it does exist on an unmerged branch -
  commit dda06010ee adds ref/SPEC-saguaro.md (325 lines) and is not an ancestor of HEAD. In this worktree's
  history it never existed; the pin/tag consistency is verified by inspection instead (spec.lock:114 vs
  fake_test.cpp:1, the same form as the entries beside it).
- O5. Behaviour with the feature OFF is unchanged: the diff is additive (two new executables, one new ctest
  pair, one spec.lock pin file); no runtime/engine code is touched; serve/qfn_engine.py, server.py and the
  extractor have 0-line diffs; no generated file changed. `comm_bench` builds unconditionally but is a new
  target - nothing existing changes.
- O6. The report discloses one path outside the repo read: git's shared exclude file (`core.excludesFile`)
  grepped once to confirm the report's tracking status (REPORT compliance note). Disclosed; git config, not
  repo content. No secrets anywhere in the diff.
- O7. Locks/threads/stdout: no mutexes anywhere (atomics only) - the brief's nested-acquire check passes
  trivially. Worker threads never print (the table prints once, single-threaded, at the end - comm_bench.cpp:
  120); no stdout interleaving. The NcclGroup atomics' ordering on the happy path is sound (op writes ->
  gen release bump -> worker acquire load -> enqueued release -> driver acquire wait, 394-415 with
  460-471), and the gather buffers are freed only after `event_ms` has synchronised the stream (409-413 with
  857-871) - no UAF there.
- O8. The bench links the engine's own CPU half (src/ds4/ds4_host_ar.cpp - pure CPU; the build compiles it
  into both targets), so the engine/ds4-host-ar row measures the engine's real sum, not a copy.
- O9. New this re-review: N1's path is compiled by the stub configurations but never executed by any test -
  the coder's verification of baa095824e is close-read + stub compile only. Worth the manager's attention:
  the mangonel run is the first real exercise of the NCCL failure paths, so N1 should be fixed before it.

## Verifications re-run here (CPU-only, one at a time)

| What | Result |
|---|---|
| cmake configure scratch/review2-build -DMAYA_BUILD_TESTS=ON | rc 0 |
| comm_bench + comm_bench_fake_test build | rc 0, no warnings |
| comm_bench_fake_test (the plan's CPU test module) | "557 checks OK", rc 0 - matches FIX-REPORT (550 + the 7 F3 regression checks) |
| ctest -R comm_bench (both entries) | 2/2 passed (6.18 s + 12.19 s) |
| tools/check_hip_compat.py | rc 0 (the SyntaxWarning is pre-existing; the script is untouched by this diff) |
| tools/spec/trace.py --check | rc 2 - ref/SPEC-saguaro.md missing (pre-existing, O4) |
| F3 reproducer: `--fake --iters 1 --warmup 1 --fake-cards 2 --size 'a"b=1024' --json` + python `json.load` | rc 0, the size ID `a"b` intact - F3 verified fixed |
| CLI: --list-sizes / --size bad / --bogus | rc 0 / rc 2 / rc 2; the five sizes and the corrected qfn-handoff source printed - matches sizes.hpp |
| `command -v nvcc` | rc 1 - corroborates deviation 1's premise; the sm_75 check cannot run on this box |
| Citation re-check | all 13 cited engine file:lines re-verified against the sources, including the F4 fix |
| Commit hygiene | 9 commits, no Co-Authored-By / Claude-Session / Assisted-by trailers; serve/qfn_engine.py / server.py / extractor 0-line diff |

Not run, by this review's constraint: any GPU binary, the engine, nvidia-smi, the real toolkit's compile.
The full-tree build and full ctest were not run (only the plan's named module, per the brief).

## GPU work owed to the manager (listed per this review's brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing plan-conformance FIX-FIRST item; run REPORT item 1's
   command, or waive it in writing. (Unchanged by the fixes.)
2. **Fix N1 before the mangonel NCCL run** (REPORT item 2 / FIX-REPORT item 2): that build compiles the
   failure paths, and a pair NCCL will not form on a 4 x T4 box is the expected scenario - until N1 is
   fixed, `run_bench`'s return frees the group and backend under a detached worker that may still be stuck
   in `ncclCommInitRank`.
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so N1 is not compiled there; the
   one-card no-op is tested on the CPU flow (fake_test.cpp:184-203).
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; N1 not compiled.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\`
   safely; the default IDs remain quote-free.
6. **After N1's rework**: re-run the stub `-fsyntax-only -Werror` configurations (the method that caught
   the three bugs 9f71f38d61 fixed and the `join_bounded` const-capture error); the mangonel compile is
   where the failure paths first really build.

Rules checked: PLAT-3 (fake_test.cpp:1's `@rule` tag and spec.lock:114's pin - extended with
fake_test.cpp, a strengthening, pending list untouched), PLAT-5 (the bench reports and refuses, never
guesses - the CPU-build refusal bench_core.hpp:657-663 tested at fake_test.cpp:293-301; the CLI refusals
re-verified rc 2; the pick column's placeholders labelled), VER-1/VER-3 (the pin strengthened per
spec.lock's format; the `@rule` tag present in the pinned form), ARCH 6 (ref/ARCH-saguaro.md:707 "Metal:
single device, no Comm" - the one-card no-op at bench_core.hpp:676-679, tested; the collectives are
NCCL/RCCL's and the point-to-point links draw no collective rows - tested at fake_test.cpp:168-178).
ref/SPEC-saguaro.md is absent from this branch (pre-existing, O4; the brief's plans/arch-next/ path does
not exist in this worktree), so the rule ids are cited from spec.lock and ARCH-saguaro.md.

Compliance: REVIEW-RESULT.md is the only file written and committed; no code edited; no GPU, no engine, no
`nvidia-smi`; no path outside the worktree read, listed or written; relative paths only; scratch under
`scratch/`; the plan's test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no
`git stash`, no `git add -A`; no attribution lines.