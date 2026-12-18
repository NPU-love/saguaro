VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p9-comm-bench re-review 3 (after the coder's response 7348e4d2cf)

Re-review of `git diff 531dda67a956c012d6073f77fca33bb06a109f49..HEAD` (14 commits: 84505ac67e the bench,
683cfd9160 the CPU test + wiring, 9f71f38d61 the toolkit-path fixes, 9a9a3a65c4 the report, 47dd026c40 the
first review, 8a8b28f327 fix F3, baa095824e fixes F1+F2, 1574f9e4ef fix F4, b78617796f FIX-REPORT.md,
d3c64b64ec the re-review, e9efc04647 fix N1, 6eff901fcd FIX-REPORT.md, e25456bc5a re-review 2, 7348e4d2cf the
coder's response) against PLAN-p9-comm-bench.md, REPORT-p9-comm-bench.md and FIX-REPORT.md. HEAD's last commit
changes no code - it is the FIX-REPORT responding to re-review 2. Everything below marked "re-verified" was
re-run or re-checked by me in this worktree, CPU-only: no GPU binary of any kind, no engine, no `nvidia-smi`;
builds and logs under `scratch/` (scratch/rv5-*).

Why FIX-FIRST - on exactly one ground, the standing one, unchanged by the response:

1. **The plan's required "compile check CUDA 13.1 sm_75" is still deferred by the coder** (REPORT deviation 1;
   FIX-REPORT "NOT FIXABLE HERE, owed to the manager"). Per this review's binding plan-conformance rule, a
   required item deferred by the coder is FIX-FIRST whatever the reason given. The reason is real and I
   re-verified it myself: `command -v nvcc` rc 1, `command -v hipcc` rc 1 - no GPU compiler on this box's PATH;
   a worktree-wide search for `nvcc` returns nothing and `third_party/` carries only beellama.cpp, exllamav3,
   ggml and wheels - no toolkit inside the worktree. The disclosed stand-in (stub `-fsyntax-only -Werror`,
   four configurations) I re-ran myself: rc 0 all four, zero warnings - including CUDA+NCCL, the
   configuration that compiles the N1 path. The fix path is the manager running REPORT item 1's command or
   waiving it in writing; neither has happened in the tree. The coder cannot close this item from inside this
   worktree, and re-arguing it a third time changes nothing: the verdict routes it to the manager, which is
   where it belongs.

**The code itself is otherwise merge-quality**: no new finding of any severity on a close re-read of the whole
diff - the N1 fix (e9efc04647) and F1-F4 all stand fixed, re-verified below; every CPU check the plan names
passes; no test weakened; feature-OFF unchanged; the generated-file rule untouched. If the manager runs
REPORT item 1's sm_75 command (or waives it in writing), this diff needs no further change from the coder.

## The standing finding - the deferred compile check (detail)

What the plan requires (PLAN-p9-comm-bench.md, last sentence): "CPU tests for --fake; compile check CUDA
13.1 sm_75 + check_hip_compat." The CPU test and check_hip_compat are done (items 9 and 10 below); the sm_75
compile check is deferred. The deferral's premises, each re-verified in this run:

- `command -v nvcc` rc 1, `command -v hipcc` rc 1 (corroborates deviation 1's premise a third time).
- No compiler or toolkit inside the worktree: `find` for `nvcc` (excluding scratch/ and .git/) empty;
  `third_party/` = beellama.cpp, exllamav3, ggml, wheels.
- The one toolkit path the tree names (`/usr/local/cuda-13.1/bin/nvcc`, REPORT item 1) is outside the
  worktree; invoking it reads paths outside the worktree, which this run's instruction forbids (the sole
  allowed outside-path exception is the venv Python interpreter - not a compiler). Compiling GPU code is
  otherwise allowed by this review's brief; there is simply no compiler to invoke inside the worktree.
- The check's result is not something this run can produce honestly; the stub check is a disclosed stand-in,
  not the plan's item. A waiver is the manager's to grant in writing, not the coder's to self-issue.

What the coder did instead is the maximum the worktree allows and stands: the stub `-fsyntax-only -Wall
-Wextra -Werror` check in four configurations (it found two of the fix commit's three real errors), and the
exact command for the manager is REPORT item 1, quoted in FIX-REPORT. The item remains open until the manager
acts.

## Plan conformance

PLAN-p9-comm-bench.md is one paragraph; its requirements are listed as items 1-11. The plan names
ref/PLAN-migration.md P9 item 3 (line 305, "Each engine switched only where its G3 is at least today's") as
binding context; no PLAN-UPDATE or RCA file exists for this change (none in the tree).

| # | Plan item | Status |
|---|---|---|
| 1 | Build tools/bench/comm_bench - C++ target, CUDA + HIP builds | done (84505ac67e): CMakeLists.txt +50/-0, `comm_bench` target with `MAYA_COMM_BENCH_CUDA` / `_HIP` / `_NCCL`; CUDA+HIP together FATAL_ERROR. Re-verified: fresh configure rc 0, both targets build clean under maya_warnings |
| 2 | For each card pair, time all-reduce / all-gather / send-recv | done (84505ac67e): bench_core.hpp:737-972 pair loop; the four ops at 835-888; NCCL/RCCL collectives via the two-rank NcclGroup (290-501) |
| 3 | At the engines' real message sizes - read from the engines' code and listed | done (84505ac67e + 1574f9e4ef): sizes.hpp, five message classes each carrying its file:line. I re-checked every citation against the sources myself this round - prefill.cpp:1709 (`chunk * D * 4`), prefill.cpp:161 (D = kN * kHC), prefill.cpp:427 (SAGUARO_HANDOFF_PIPE), compiled_geo.hpp:35 (kHC = 4) and select()'s `kN = qwen4 ? 2048 : 2560`, generate.cpp:4161 ("2048-token chunks" verbatim) and :4175 (`? 2048 :`), ds4_model.cu:18596 (hmap ep_res, kWin * D), :18608 (dalloc P.x, kWin * D), :28222 (allreduce(d.ao, T * D)), :28453 (allreduce(d.moe_out, T * D)), ds4_kernels.cuh:22 (kWin = 16), :634/:649 (FP16 partials, ar_host_sum), ds4_host_ar.cpp:1 ("the members' FP16 partials"), ik2_main.cu:3793 (cudaMemcpyPeerAsync), peer_experts.cpp:56 (p2p_copies_data) - all correct, line numbers exact |
| 4 | Through each exec::Comm implementation | done (84505ac67e + 9f71f38d61 + baa095824e): NCCL/RCCL rows (NcclGroup) and PeerComm/HostBounceComm via make_comm (bench_core.hpp:789-791); the collectives answer false on the point-to-point links and draw no row (tested, fake_test.cpp:168-178) |
| 5 | AND through the engine's current path where it can be called standalone | done (84505ac67e): `engine/peer-copy` (893-913, the ik2_main.cu:3793 / peer_experts.cpp's p2p_copies_data shape) and `engine/ds4-host-ar` through the engine's own `ar_host_sum` (916-957; the restated prototype at :49 matches ds4_kernels.cuh:649 and the definition at ds4_host_ar.cpp:66 - re-verified); both verified to land before timing (the pattern copy; 1.0 + 1.0 = 2.0) |
| 6 | Print a table + JSON (median of 200, warm-up 20) | done (84505ac67e; F3 fixed 8a8b28f327): defaults 200/20 (test_defaults pins them); the row serializer escapes every string field and builds from strings (568-604) - my F3 reproducer re-verified: `--fake --size 'a"b=1024' --json` + python `json.load` rc 0, the `a"b` ID intact, 36 results |
| 7 | A --fake mode runs the whole flow on the CPU fake device for tests | done (84505ac67e): FakeDevice/FakeBackend, wired at 644-646; the ctest entry `comm_bench_fake` runs the real binary's --fake flow (passed, 12.3 s) |
| 8 | Card runs are the manager's (mangonel / mortar / Paul) | done within the coder's scope - the plan assigns the runs to the manager; exact commands in REPORT "GPU work owed to the manager" items 2-5, re-read against the CMake flags |
| 9 | CPU tests for --fake | done (683cfd9160 + 8a8b28f327): tools/bench/comm_bench/fake_test.cpp + the two ctest entries. Re-verified here: 557 checks OK rc 0; ctest -R comm_bench 2/2 passed (17.81 s) |
| 10 | Compile check CUDA 13.1 sm_75 + check_hip_compat | check_hip_compat done (re-verified rc 0; its scan covers src/, include/, tests/ only, so tools/bench/ is outside, as disclosed; the SyntaxWarning is pre-existing and the script is untouched). The CUDA 13.1 sm_75 compile check is deferred by the coder (REPORT deviation 1; FIX-REPORT "owed to the manager"): nvcc/hipcc absent from this box (re-verified rc 1 / rc 1), no toolkit inside the worktree (re-verified); the stub `-fsyntax-only -Werror` check is the disclosed stand-in, re-run rc 0 all four here. Under this review's binding rule the deferred required item is FIX-FIRST whatever the reason; the fix path is the manager running REPORT item 1's command or waiving it in writing |
| 11 | REPORT-p9-comm-bench.md with the exact card run commands | done (9a9a3a65c4; citation corrected 1574f9e4ef). Tracking: the plan's word was "untracked"; committed past the shared exclude, disclosed (REPORT deviation 4) per the run instruction - a disclosed deviation from the plan's wording, not a missing item |
| - | Binding context: ref/PLAN-migration.md P9 item 3 (engine switch only where G3 >= today's) | scope honoured: the diff touches no engine and no runtime code (name-only diff re-verified: CMakeLists.txt, spec.lock, the three reports, and 4 new files under tools/bench/comm_bench/ only; nothing under engines/, runtime/, src/, include/, tests/); serve/qfn_engine.py, engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py all 0-line diff (re-verified) - no generated file changed, so no extractor run is owed. The bench is the decision input; the switching decision is the card runs' |

No test was changed from "answered" to "refused/fails" and no assertion was weakened: no existing test file
is in the diff (name-only re-verified); fake_test.cpp is new and additive within the branch (550 -> 557
checks, the F3 regression additions at fake_test.cpp:263-290); spec.lock's one-line change strengthens the
PLAT-3 pin (gains tools/bench/comm_bench/fake_test.cpp, the same form as the two entries beside it, with the
`// @rule PLAT-3` tag at fake_test.cpp:1), the pending list untouched.

## Findings (by severity, file:line)

None new. Prior findings all stand fixed, re-verified by me this round:

- **N1 (high, e25456bc5a's standing ground): fixed (e9efc04647), re-verified.** The two keep-alive vectors are
  heap-allocated with `new` and never deleted (bench_core.hpp:732-733), the pushes go through the dereferenced
  pointers (775-776), the raw pointers are locals with trivial destructors, and the `leaked_backends`
  shared_ptr copies keep the `Backend` pointee alive past run_bench's return - so a worker detached on the
  timeout path (345-357) or the timed-out bounded join (363-371 -> 370) finds the group (id, raw[], op, the
  atomics) and the backend alive when its cleanup runs (472-480). The non-detached fail path is unaffected
  (workers joined inside the deadline; `group.reset()` at 778 joins nothing). The success path is unaffected
  (the group drops at 961 only after every run() returned). The leak is bounded (at most n*(n-1)/2 pairs) and
  documented (722-731). The path compiles: my stub CUDA+NCCL configuration (the one that compiles it) rc 0.
- **F1 (high): fixed (baa095824e), stands** - the failure paths no longer free the group under its detached
  workers (769-780).
- **F2 (high): fixed (baa095824e), stands** - join_bounded (422-437) bounds the join at 60 s; a worker that
  does not finish is detached and the group leaked (workers_detached), the bench proceeds instead of hanging.
  The joiner's `done` flag is a shared_ptr, so the detached joiner cannot free it under itself.
- **F3 (medium): fixed (8a8b28f327), re-verified** - to_json escapes every string field (595-600) and fmt_ms
  uses its own buffer (562-566); my reproducer round-trips through python's json.load with the `a"b` ID intact
  (36 results), and fake_test.cpp:263-290 pins the row path plus a 2000-char ID (no truncation).
- **F4 (low): fixed (1574f9e4ef), re-verified** - the qfn-handoff chunk citation names generate.cpp:4161/4175,
  text verbatim at both lines; --list-sizes prints the corrected source (re-run here).

Close re-read of the whole NCCL block beyond the fixes found nothing new: the op publication's ordering is
sound (the driver's writes to op.* precede the seq_cst gen.fetch_add; the worker's acquire load of gen
happens-before its reads of op; `enqueued` is stored after one(r) completes, so the next op cannot race the
previous op's reads), `elapsed[]` is driver-written only, the gather buffers' dealloc is unconditional
(871-878, so a partial gather-alloc failure leaks nothing), and a worker that fails early returns without
touching a partially-initialised comm.

### Observations (not findings)

- O1. The `pick` column remains informational: `p2p_gbs` filled with a placeholder 10.0 where
  can_access_peer says yes, no NVLink figure (bench_core.hpp:681-696) - disclosed (REPORT deviation 7);
  `pick_comm` reads > 0 only and the implementations are measured whatever the pick says.
- O2. PeerComm/HostBounceComm's single-pointer unified addressing vs the engines' one-allocation-per-card
  shape: disclosed and measured both ways (bench_core.hpp:15-19; REPORT open question 1). The card runs decide.
- O3. `--warmup 0` / `--iters 0` are refused at the CLI (comm_bench.cpp:48-56 requires a positive integer)
  though `Options` expresses warmup 0 - unchanged; the refusal is the tested CLI behaviour.
- O4. `tools/spec/trace.py --check` exits 2 - ref/SPEC-saguaro.md missing (re-verified rc 2; the file is
  absent from this branch and plans/arch-next/ does not exist in this worktree). Pre-existing and independent
  of this branch; pin/tag consistency verified by inspection instead (spec.lock:114 vs fake_test.cpp:1).
- O5. Behaviour with the feature OFF is unchanged: the diff is additive (two new executables, two new ctest
  entries, one spec.lock pin file); no runtime/engine code is touched; the generated files are 0-line diffs.
  `comm_bench` builds unconditionally but is a new target - nothing existing changes.
- O6. The report discloses one path outside the repo read: git's shared exclude file (`core.excludesFile`)
  grepped once to confirm the report's tracking status. Disclosed; git config, not repo content. No secrets
  in the diff (my grep's only hits were the words "2048-token" / "single token" in prose) and no absolute
  paths in the code.
- O7. Locks/threads/stdout: no mutexes anywhere (grep re-verified - atomics only), so the brief's
  nested-acquire check passes trivially. Worker threads never print (no printf/fprintf in NcclGroup or the
  worker/one paths - re-verified by grep; the table prints once, single-threaded, at the end).
- O8. The bench links the engine's own CPU half (src/ds4/ds4_host_ar.cpp), so the engine/ds4-host-ar row
  measures the engine's real sum, not a copy.
- O9. Unchanged: the NCCL failure paths are compiled by the stub configurations but never executed by any
  test on this box - the mangonel run is their first real exercise, and N1 is fixed before it.
- O10. The timeout-path single-op edge (a worker that slips past the `stop` check can execute one op alone and
  block in NCCL): inherent to NCCL having no abort, safe (the keep-alive holds everything the worker touches),
  no bench-side fix available; noted for the mangonel run's awareness.
- O11. New this round, minor: run_bench's early error returns (e.g. bench_core.hpp:744-754 - buf[0] allocated
  when buf[1]'s alloc fails, or a pinned row failing mid-loop) leak the allocations already taken. Harmless -
  main prints the error and exits 1 immediately, the process frees everything - noted only for completeness;
  not worth a code change for a short-lived bench tool.

## Verifications re-run here (CPU-only, one at a time)

| What | Result |
|---|---|
| cmake configure (scratch/rv5/build, -DMAYA_BUILD_TESTS=ON, default flags) | rc 0 |
| cmake --build comm_bench + comm_bench_fake_test | rc 0, no warnings (log grep clean) |
| comm_bench_fake_test (the plan's CPU test module) | "557 checks OK", rc 0 |
| ctest -R comm_bench (both entries) | 2/2 passed (17.81 s) |
| Stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror`, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub headers under scratch/, compile-only, never linked or run) | rc 0 all four, logs all empty |
| tools/check_hip_compat.py | rc 0 (the SyntaxWarning is pre-existing; the script is untouched by this diff) |
| tools/spec/trace.py --check | rc 2 - ref/SPEC-saguaro.md missing (pre-existing, O4) |
| F3 reproducer: `--fake --iters 2 --warmup 1 --fake-cards 2 --size 'a"b=1024' --json` + python `json.load` | rc 0, the size ID `a"b` intact, 36 results - F3 verified fixed |
| CLI: --list-sizes / --size bad / --bogus | rc 0 / rc 2 / rc 2; the five sizes and the corrected qfn-handoff source printed - matches sizes.hpp |
| `command -v nvcc` / `command -v hipcc`; worktree search for nvcc; third_party/ listing | rc 1 / rc 1; find empty; beellama.cpp, exllamav3, ggml, wheels - the sm_75 check cannot run on this box (corroborates deviation 1's premise) |
| Citation re-check | every cited engine file:line re-verified against the sources, line numbers exact (list under plan item 3) |
| Generated-file check | serve/qfn_engine.py / engines/qfn/serve/server.py / tools/saguaro/extract_qfn_engine.py: 0-line diff |
| Diff scope | name-only: CMakeLists.txt, spec.lock, REPORT/FIX-REPORT/REVIEW-RESULT, 4 new files under tools/bench/comm_bench/ - nothing else |
| Commit hygiene | 14 commits, no Co-Authored-By / Claude-Session / Assisted-by trailers (grep clean) |
| Locks/stdout greps | no mutexes; no prints in the worker paths |
| tools/review_lint.py | run against this file after writing (below) |

Not run, by this review's constraint: any GPU binary, the engine, nvidia-smi, the real toolkit's compile (the
manager's). The full-tree build and full ctest were not run (only the plan's named module, per the brief).

## GPU work owed to the manager (listed per this review's brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing and only FIX-FIRST item; run REPORT item 1's
   command, or waive it in writing. Unchanged by anything since re-review 2 (the response commit changes no
   code); everything else in this diff is merge-ready.
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The sequencing gate is cleared: N1 is fixed (e9efc04647)
   and the stub configurations re-run rc 0. This build is where the failure paths first really compile and
   run (O9); a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive holds
   for it (O10 for the run's awareness).
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so the N1 path is not compiled there;
   the one-card no-op is tested on the CPU flow (test_one_card_noop).
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; the N1 path not compiled.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\`
   safely; add them with `--size hy4-tp=<bytes>` and the like on every run above.

Rules checked: PLAT-3 (fake_test.cpp:1's `@rule` tag and spec.lock:114's pin - extended with fake_test.cpp, a
strengthening, pending list untouched), PLAT-5 (the bench reports and refuses, never guesses - the CPU-build
refusal bench_core.hpp:657-663 tested in fake_test.cpp; the CLI refusals re-verified rc 2; the pick column's
placeholders labelled), VER-1/VER-3 (the pin strengthened per spec.lock's format; the `@rule` tag present in
the pinned form), ARCH 6 (ref/ARCH-saguaro.md:707 "Metal: single device, no Comm" - the one-card no-op at
bench_core.hpp:676-679, tested; the collectives are NCCL/RCCL's and the point-to-point links draw no
collective rows - tested). ref/SPEC-saguaro.md is absent from this branch and plans/arch-next/ does not exist
in this worktree (pre-existing, O4), so the rule ids are cited from spec.lock and ARCH-saguaro.md.

Compliance: REVIEW-RESULT.md is the only file written and committed; no code edited; no GPU, no engine, no
`nvidia-smi`; no path outside the worktree read, listed or written; relative paths only; scratch under
`scratch/`; the plan's test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no
`git stash`, no `git add -A`; no attribution lines.