VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p9-comm-bench review

Reviewed `git diff 531dda67a956c012d6073f77fca33bb06a109f49..HEAD` (4 commits: 84505ac67e the bench,
683cfd9160 the CPU test + wiring, 9f71f38d61 the toolkit-path fixes, 9a9a3a65c4 the report) against
PLAN-p9-comm-bench.md and REPORT-p9-comm-bench.md. Every claim below marked "re-verified" was re-run or
re-checked in this worktree, CPU-only: no GPU binary of any kind was run, no engine, no `nvidia-smi`; builds
and temp output under `scratch/` (scratch/review-build).

Why FIX-FIRST and not MERGE / MERGE-WITH-NITS: the plan's required "compile check CUDA 13.1 sm_75" was not
run by the coder - it is deferred to the manager (REPORT deviation 1; "GPU work owed to the manager" item 1).
Per this review's binding plan-conformance rule, a required item deferred by the coder is FIX-FIRST whatever
the reason given - and the reason here is real (nvcc is absent from this box's PATH - re-verified:
`command -v nvcc` rc 1 - and the toolkit lives outside the worktree), so the fix path is the manager running
REPORT item 1's command, or waiving it in writing. Independently of that rule there are three code findings:
two failure-path bugs (F1 use-after-free, F2 unbounded join hang) in the NCCL block the manager's NCCL card
build compiles and runs, and one reproducible JSON-escaping bug (F3) on the CPU-testable path. The
CPU-verifiable core - the size table and its citations, the pair rule, the row set, the two verifications,
the table/JSON shape, the `--fake` flow, the refusals - is sound, and the test pins are strengthened, not
weakened.

## Plan conformance

PLAN-p9-comm-bench.md is one paragraph; its requirements are listed below as items 1-11. The plan names
ref/PLAN-migration.md P9 item 3 ("each engine switched only where its G3 is at least today's",
ref/PLAN-migration.md:305) as the binding context; no PLAN-UPDATE or RCA file exists for this change (checked).

| # | Plan item | Status |
|---|---|---|
| 1 | Build tools/bench/comm_bench - C++ target, CUDA + HIP builds | done (84505ac67e): CMakeLists.txt:314-350 - `comm_bench` target, `MAYA_COMM_BENCH_CUDA` / `_HIP` / `_NCCL` flags, CUDA+HIP together FATAL_ERROR as `MAYA_ENABLE_CUDA`/`_HIP` are |
| 2 | For each card pair, time all-reduce / all-gather / send-recv | done (84505ac67e): bench_core.hpp:676-900 pair loop; ops loop 763-816; NCCL/RCCL collectives via the two-rank group 765-808; send/recv through PeerComm/HostBounceComm 809-815 |
| 3 | At the engines' real message sizes - read from the engines' code and listed | done (84505ac67e): sizes.hpp:41-68, five classes each carrying its file:line. All 13 cited engine file:lines re-checked against the sources; one cites the wrong file for a correct figure (F4) |
| 4 | Through each exec::Comm implementation | done (84505ac67e + 9f71f38d61): NCCL/RCCL rows (NcclGroup, bench_core.hpp:283-466) and PeerComm/HostBounceComm via `make_comm` (717-719); signatures checked against runtime/exec/include/saguaro/exec/comm_impl.hpp (NcclComm ctor 134-155, Comm verbs comm.hpp:100-117, make_comm 294-312) |
| 5 | AND through the engine's current path where it can be called standalone | done (84505ac67e): `engine/peer-copy` (bench_core.hpp:821-841, the ik2_main.cu:3793 / peer_experts.cpp shape) and `engine/ds4-host-ar` through the engine's own `ar_host_sum` (844-885; prototype re-statement at bench_core.hpp:48-50 matches src/ds4/ds4_kernels.cuh:649 and the definition at src/ds4/ds4_host_ar.cpp:66); both verified to land before timing, `ok` carries the verification |
| 6 | Print a table + JSON (median of 200, warm-up 20) | done with a bug (84505ac67e): defaults bench_core.hpp:82-83 (200/20), print_table/to_json 523-582; the row serializer escapes only `note` - a `--size` ID with a quote yields invalid JSON (F3, reproduced here) |
| 7 | A --fake mode runs the whole flow on the CPU fake device for tests | done (84505ac67e): FakeBackend/FakeDevice bench_core.hpp:137-184, wired at 598-600 |
| 8 | Card runs are the manager's (mangonel / mortar / Paul) | done within the coder's scope - the plan itself assigns the runs to the manager; exact commands in REPORT "GPU work owed to the manager" items 2-4 (re-read, commands match the CMake flags) |
| 9 | CPU tests for --fake | done (683cfd9160): tools/bench/comm_bench/fake_test.cpp + the ctest entries (CMakeLists.txt:2362-2372). Re-verified here: 550 checks OK rc 0; ctest -R comm_bench 2/2 passed |
| 10 | Compile check CUDA 13.1 sm_75 + check_hip_compat | check_hip_compat done (re-verified rc 0; its scan covers src/, include/, tests/ only - tools/check_hip_compat.py:108 - so tools/bench/ is outside, as the report discloses). The CUDA 13.1 sm_75 compile check was not run: deferred by the coder (REPORT deviation 1), nvcc absent from this box (re-verified rc 1), listed as manager's owed work item 1 with the exact command; the worktree-side stub `-fsyntax-only -Werror` check (4 configs) is the disclosed stand-in and caught 2 of the 3 fixes in 9f71f38d61. Under this review's binding rule the deferred required item makes the verdict FIX-FIRST, whatever the reason given |
| 11 | REPORT-p9-comm-bench.md with the exact card run commands | done (9a9a3a65c4): commands listed. Tracking status: the plan's word was "untracked"; the coder committed it past the shared info/exclude (REPORT deviation 4, disclosed, per the run instruction to write and commit it). A disclosed deviation from the plan's wording, not a missing item |
| - | Binding context: ref/PLAN-migration.md P9 item 3 (engine switch only where G3 >= today's) | scope honoured: the diff touches no engine and no runtime code (7 files: CMakeLists.txt, spec.lock, REPORT, 4 new files under tools/bench/comm_bench/); serve/qfn_engine.py 0-line diff (verified - not in the diff); no generated file changed, so no extractor run is owed. The bench is the decision input; the switching decision is the card runs' |

No test was changed from "answered" to "refused/fails" and no assertion was weakened: the only existing file
the diff touches is spec.lock (one line, PLAT-3's pin gains tools/bench/comm_bench/fake_test.cpp - a
strengthening; the pending list is untouched, spec.lock:114), and the tag `// @rule PLAT-3` is at
fake_test.cpp:1 in the same form as the pin's other entries.

## Findings (by severity, file:line)

### High - NCCL group failure paths (GPU-only code; compiled by the manager's NCCL builds, REPORT items 2-3; not compilable or testable in this worktree - verified by close read)

- **F1. Use-after-free on the NCCL init-timeout path.** bench_core.hpp:340-348: on the 60 s timeout,
  `start()` detaches both worker threads and returns false; the caller (bench_core.hpp:708) then destroys
  the group (`group.reset()` -> ~NcclGroup -> shutdown(), bench_core.hpp:362-366 - a detached thread is not
  joinable, so nothing waits for it). The detached workers keep touching the freed NcclGroup: the op loop
  polls `stop`/`gen` and reads `op`, `comms[r]`, `streams[r]` (bench_core.hpp:423-443), and - the very case
  the detach exists for - a worker blocked inside `ncclCommInitRank(&raw[r], 2, id, r)` (bench_core.hpp:410)
  reads the freed `id` and writes the freed `raw[r]` when it returns, then cleans up through the freed
  `backend` pointer (435-443). The path that is supposed to "release the run instead of hanging the other"
  (bench_core.hpp:335-336) instead corrupts memory.
- **F2. Unbounded join on the NCCL init-failure path.** bench_core.hpp:351-357: on fail=1 (set_device,
  403-409) or fail=2 (an init error, 410-416), the surviving rank can be blocked inside `ncclCommInitRank`
  waiting for a peer that never arrives; the branch `join()`s both workers with no bound - the 60 s limit
  covers only the ready poll (337-350), not the join. The bench hangs (for NCCL's internal retry duration or
  indefinitely, per the NCCL version) instead of reporting the promised "a pair NCCL will not form is
  measured without it" (bench_core.hpp:703-704). Suggested direction for F1+F2: on the timeout path keep the
  group alive as long as detached workers may touch it (an intentional process-lifetime leak, or a bounded
  join with a fallback), and bound the fail-path join the same way. Verify by the same close-read + stub
  `-fsyntax-only` method that caught the three bugs 9f71f38d61 fixed; the mangonel NCCL compile is where
  these paths first really build.

### Medium - CPU-testable path

- **F3. The JSON row serializer does not escape the row's string fields.** bench_core.hpp:550-554: `pick`,
  `size`, `impl`, `op` go in through raw `%s`; only `note` passes `json_escape` (554). `w.size` is
  command-line-controlled (`--size ID=BYTES`, comm_bench.cpp:58-71), so an ID containing `"` or `\` yields
  invalid JSON. Reproduced here: `comm_bench --fake --iters 1 --warmup 1 --fake-cards 2 --size 'a"b=1024'
  --json scratch/review-fake.json` writes `"size": "a"b"` and python's `json.load` fails on the row; the
  devices/sizes sections escape correctly (bench_core.hpp:534, 541-542). fake_test.cpp:261 tests
  `json_escape` in isolation, not the row path - which is why the report's "the escape's round trip" claim
  did not catch it. Also `char buf[512]` (548): a long ID is truncated mid-string by snprintf - memory-safe,
  but the output is invalid JSON either way. Fix: escape the row's string fields (and build the row without
  the fixed buffer). The manager's pack-derived sizes arrive exactly through this flag (REPORT item 5).

### Low

- **F4. One citation names the wrong file (the figure is right).** sizes.hpp:33-34 and the qfn-handoff
  source string (sizes.hpp:46) cite "chunk = 2048 tokens (prefill.cpp:4175)" for "a split keeps ...
  2048-token chunks, priced into the split search" - that text is at engines/qfn/src/program/generate.cpp:4161
  and the 2048 default chunk at generate.cpp:4175 (`own_chunk = ... ? 2048 : o.prefill_chunk`);
  prefill.cpp:4175 is issuer code. The figure itself stands (the split's own-buffer default is a 2048-token
  chunk; the hand-off allocation `chunk * D * 4`, prefill.cpp:1709, uses the runtime chunk the auto scan can
  vary - the size's note covers the split-search pricing). Every other citation re-checked correct:
  prefill.cpp:1709/161/427, compiled_geo.hpp:35 (kHC = 4) and select()'s kN = 2048 for Qwen4
  (compiled_geo.hpp:54), ds4_model.cu:18596/18608/28222/28453, ds4_kernels.cuh:22/634/649,
  ds4_host_ar.cpp:66, ik2_main.cu:3793, peer_experts.cpp:56.

### Observations (not findings)

- O1. The `pick` column is informational: `p2p_gbs` filled with a placeholder 10.0 where can_access_peer
  says yes, no NVLink or host_gbs figure (bench_core.hpp:635-650) - disclosed (REPORT deviation 7);
  `pick_comm` reads > 0 only (comm.hpp:135-141, verified), and the implementations are measured whatever the
  pick says.
- O2. PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape: disclosed and measured both ways (bench_core.hpp:15-19; REPORT open question 1); the DeviceApi copy
  contract documents the same-pointer assumption (device_api.hpp:47-50). The card runs decide.
- O3. `--warmup 0` / `--iters 0` are refused at the CLI (parse_long requires > 0, comm_bench.cpp:48-56)
  though `Options` expresses warmup 0 (fake_test.cpp:212 uses it). Trivial; noted so the manager is not
  surprised.
- O4. tools/spec/trace.py --check exits 2 - ref/SPEC-saguaro.md missing. Pre-existing and independent: the
  file has never existed in any git ref (re-verified: `git log --all -- ref/SPEC-saguaro.md` is empty) and
  trace.py exits before reading spec.lock. The pin/tag consistency is verified by inspection instead
  (spec.lock:114 vs fake_test.cpp:1, the same form as the entries beside it).
- O5. Behaviour with the feature OFF is unchanged: the diff is additive (two new executables, one new ctest
  pair, one spec.lock pin file); no runtime/engine code is touched; serve/qfn_engine.py has a 0-line diff;
  no generated file changed. `comm_bench` builds unconditionally but is a new target - nothing existing
  changes.
- O6. The report discloses one path outside the repo read: git's shared exclude file (`core.excludesFile`)
  grepped once to confirm the report's tracking status (REPORT compliance note). Disclosed; git config, not
  repo content.
- O7. Locks/threads/stdout: no mutexes anywhere (atomics only) - the brief's nested-acquire check passes
  trivially; worker threads never print (the table prints once, single-threaded, at the end) - no
  interleaving. The NcclGroup atomics' ordering is sound on the happy path (op writes -> gen release bump ->
  worker acquire load -> enqueued release -> driver acquire wait, bench_core.hpp:385-398, 423-434), and the
  gather buffers are freed only after `event_ms` has synchronised the stream (393-397 with 799-806) - no
  UAF there.
- O8. The bench links the engine's own CPU half (src/ds4/ds4_host_ar.cpp - pure CPU, verified: only
  cstddef/cstdint/cstring/immintrin includes), so the engine/ds4-host-ar row measures the engine's real sum,
  not a copy of it.

## Verifications re-run here (CPU-only, one at a time)

| What | Result |
|---|---|
| cmake configure scratch/review-build -DMAYA_BUILD_TESTS=ON | rc 0 |
| comm_bench + comm_bench_fake_test build | rc 0, no warnings |
| comm_bench_fake_test (the plan's CPU test module) | "550 checks OK", rc 0 - matches the report |
| ctest -R comm_bench (both entries) | 2/2 passed (5.65 s + 12.60 s) - matches the report |
| tools/check_hip_compat.py | rc 0 (the SyntaxWarning is pre-existing; the script is untouched by this diff) |
| tools/spec/trace.py --check | rc 2 - ref/SPEC-saguaro.md missing (pre-existing, O4) |
| CLI: --list-sizes / --size bad / --bogus | rc 0 / rc 2 / rc 2 - the five sizes and figures match sizes.hpp; matches the report |
| JSON round trip | **F3 found here** - not in the report; the report's claim tested json_escape in isolation |
| `command -v nvcc` | absent (rc 1) - corroborates deviation 1's premise; the CUDA 13.1 sm_75 check cannot run on this box |
| Citation spot-checks | all 13 cited engine file:lines checked; one wrong file (F4) |
| Commit hygiene | 4 commits, no Co-Authored-By / Claude-Session / Assisted-by trailers (`git log --format=%(trailers)` empty) |

Not run, by this review's constraint: any GPU binary, the engine, nvidia-smi, the real toolkit's compile.
The full-tree build and full ctest were not run (only the plan's named module, per the brief).

## GPU work owed to the manager (listed per this review's brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - REPORT "GPU work owed" item 1's command. This is the binding plan
   item behind the FIX-FIRST verdict; run it, or waive it in writing. Note F3 is in the always-compiled path
   and should be fixed first (it is CPU-verifiable - F3's reproducer above is the check); F1/F2 compile under
   `-DSAGUARO_EXEC_NCCL`, which item 2's command enables.
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. **Do not run before F1/F2 are fixed**: those builds
   compile the NCCL group, and a pair NCCL will not form on the box - the exact scenario the failure paths
   exist for - hangs the bench (F2) or corrupts memory (F1) instead of reporting "nccl rows missing".
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag needed, so F1/F2 are not compiled; the
   one-card no-op is tested on the CPU flow (fake_test.cpp:184-203).
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; F1/F2 not compiled.
5. **The pack-derived sizes** - REPORT item 5: `--size hy4-tp=<bytes>` and the like. Until F3 is fixed, keep
   `"` and `\` out of the IDs (the default IDs are safe).
6. After any F1/F2 rework: re-run the stub `-fsyntax-only -Werror` configurations (the method that caught
   the three bugs 9f71f38d61 fixed) plus the mangonel compile.

Rules checked: PLAT-3 (fake_test.cpp:1's `@rule` tag and spec.lock:114's pin - extended, pending list
untouched), PLAT-5 (the bench reports and refuses, never guesses - the CPU-build refusal
bench_core.hpp:611-617 is tested at fake_test.cpp:265-273; the CLI refusals re-verified rc 2; the pick
column's placeholders are labelled), VER-1/VER-3 (the pin strengthened per spec.lock's header format; the
`@rule` tag present in the pinned form), ARCH 6 (ref/ARCH-saguaro.md:707 "Metal: single device, no Comm" -
the one-card no-op is implemented at bench_core.hpp:630-633 and tested; the collectives are NCCL/RCCL's and
the point-to-point links draw no collective rows - tested at fake_test.cpp:168-178). ref/SPEC-saguaro.md is
absent from this worktree (pre-existing, O4), so the rule ids are cited from spec.lock and ARCH-saguaro.md.