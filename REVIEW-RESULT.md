# REVIEW-RESULT.md - p9-comm-bench, re-review 6 (read-only review of git diff 531dda67a9..HEAD)

VERDICT: MERGE

Scope: `git diff 531dda67a956c012d6073f77fca33bb06a109f49..HEAD` (20 commits: 84505ac67e the bench, 683cfd9160
the --fake CPU test + wiring, 9f71f38d61 the toolkit-path fixes, 9a9a3a65c4 the report, then the review/fix
rounds - 47dd026c40/8a8b28f327/baa095824e/1574f9e4ef/b78617796f, d3c64b64ec/e9efc04647/6eff901fcd,
e25456bc5a/7348e4d2cf, 0bf548e3eb/ad1d66fb32, d83f98b7f5/42c7df3515, 0c935462a8/1f5e290f90/386dfe5561/
ba09c6eb8b/b78617796f-era FIX-REPORT commits, and the manager's resolution d478940e6a + 70bf4db201) against
PLAN-p9-comm-bench.md, REPORT-p9-comm-bench.md, FIX-REPORT.md and MANAGER-COMPILE-CHECK.md. Code diff is
CMakeLists.txt +50, spec.lock 1 line, and four new files under tools/bench/comm_bench/ - nothing else.

## Findings

None. No correctness bug found on a full close re-read of the four bench files; all prior findings stand
fixed and were re-verified here (below). No test was changed from answered to refused/fails and no assertion
weakened anywhere in the diff (the only existing file touched is spec.lock:114 - the PLAT-3 pin gains
tools/bench/comm_bench/fake_test.cpp, a strengthening; the pending list untouched; fake_test.cpp is new).
Feature-OFF behaviour is unchanged: the diff is purely additive (new tool target, new test target, one spec.lock
line); no runtime, engine or generated file is touched - serve/qfn_engine.py, engines/qfn/serve/server.py and
tools/saguaro/extract_qfn_engine.py are 0-line diff vs the base (re-checked), so no extractor run is owed.

Re-verified this review (CPU-only, the plan's test module one at a time, scratch/build-rv11):

- cmake configure rc 0; `comm_bench` + `comm_bench_fake_test` build rc 0, clean (no warning/error in the log).
- `comm_bench_fake_test`: 561 checks OK rc 0 (matches the report's figure: 550 + the 7 F3 + the 4 O12 pins).
- `ctest -R comm_bench`: 2/2 passed (the test + the `comm_bench --fake --iters 5 --warmup 2` entry, 17.55 s).
- CLI: `--list-sizes` prints the five cited sizes; `--size bad`, `--bogus` and `--iters 2147483648` refuse rc 2;
  `--fake --fake-cards 1` no-op rc 0.
- The F3/O12 reproducer: `--size $'a\rb"\\c=1024'` run rc 0 and the `--json` file round-trips through the venv
  python's `json.load` with the control-char/quote/backslash ID intact (144 results).
- `tools/check_hip_compat.py` rc 0 (the `<string>:1` SyntaxWarning pre-existing; tools/bench/ outside its scan,
  as disclosed).
- All 13 engine citations in sizes.hpp / bench_core.hpp re-checked line-exact: prefill.cpp:1709/161/427,
  compiled_geo.hpp:35, generate.cpp:4161/4175, ds4_model.cu:18608/18596/28453/28222, ds4_kernels.cuh:22/634,
  ds4_host_ar.cpp:66 (ar_host_sum's definition), ik2_main.cu:3793 (cudaMemcpyPeerAsync X1.xq16_sup), and
  peer_experts.cpp's p2p_copies_data (src/ik2/ik2_main.cu and engines/qfn/src/core/peer_experts.cpp - the
  report's bare `src/ds4/...` paths match the tree's layout, DS4 lives at src/ds4/ not engines/ds4/).
- The NCCL path's semantics read against comm_impl.hpp: the NcclBackend vtable takes bytes and converts
  (count_of, comm_impl.hpp:67-70), the bench's all_gather allocates 2x per rank (comm.hpp:91's send_bytes),
  in-place all_reduce is legal (comm_impl.hpp:141), DType::Float32 with the odd-size refusal is consistent
  (bench_core.hpp:802-803). The addressing finding (PeerComm/HostBounceComm's one-pointer same-offset copy vs
  the engines' per-allocation shape) is real but disclosed as the bench's own measured contrast + open question
  1 - not a defect of this diff.
- Threads/locks/stdout: no mutex anywhere in the bench (atomics only, no nested acquire of anything); the NCCL
  workers never print (no printf in worker()/one()); the table and JSON print after run_bench returns,
  single-threaded; the gen/enqueued handshake's acquire/release ordering is sound (bench_core.hpp:401-414,
  460-470); the bounded join (422-437) and the never-freed keep-alive vectors (748-749, 786-795 - N1's fix)
  close F1/F2's use-after-free and hang without a new one: a detached worker touches only the group and the
  backend, both of which outlive run_bench's return.
- No paths outside the repo (the bench writes only the user's --json path), no secrets (grep clean), no
  attribution trailers in any of the 20 commit bodies (grep clean), tree clean at review start.

## Plan conformance

| # | PLAN item | Status |
|---|---|---|
| 1 | Build tools/bench/comm_bench, one C++ target, CUDA + HIP builds | done - 84505ac67e; CMakeLists.txt's `comm_bench` with MAYA_COMM_BENCH_CUDA / _HIP (mutually exclusive, FATAL_ERROR) |
| 2 | For each card pair the box has, time all-reduce / all-gather / send-recv | done - 84505ac67e; bench_core.hpp's run_bench: NCCL rows for the collectives, peer/host-bounce send+recv per pair |
| 3 | The engines' real message sizes (QFN hand-off, DS4 EP pairs, TP all-reduce sizes) read from the engines' code and listed | done - 84505ac67e; sizes.hpp's five classes, every figure cited; all 13 citations re-checked line-exact this review |
| 4 | Through each exec::Comm implementation AND the engine's current path where standalone-callable | done - 84505ac67e; nccl/peer/host-bounce rows + engine/peer-copy (ik2_main.cu:3793's shape, verified) + engine/ds4-host-ar (the engine's own ar_host_sum, verified 1.0+1.0=2.0) |
| 5 | Print a table + JSON, median of 200, warm-up 20 | done - 84505ac67e; print_table / --json; Options defaults 200/20 pinned by fake_test.cpp:111-121 |
| 6 | A --fake mode runs the whole flow on the CPU fake device for tests | done - 84505ac67e; FakeBackend/FakeDevice, the pair rule (2k, 2k+1), the one-card no-op |
| 7 | Card runs are the manager's (mangonel 4 x T4, mortar no-op, Paul P40 + 1080 bounce) | done as manager-owed GPU work - REPORT items 2-4 carry the exact commands; MANAGER-COMPILE-CHECK.md notes the card numbers are card tests, not review items |
| 8 | CPU tests for --fake | done - 683cfd9160; fake_test.cpp (561 checks, re-run rc 0 here) + the two ctest entries (2/2 here) + spec.lock's PLAT-3 pin |
| 9 | Compile check CUDA 13.1 sm_75 + check_hip_compat | done - check_hip_compat rc 0 (re-run here); the sm_75 check the coder could not run (no nvcc in the worktree) was run by the manager on mangonel at 386dfe5561, rc 0 no warnings in all three configurations, recorded in MANAGER-COMPILE-CHECK.md (d478940e6a) - the plan's own MANAGER NOTE (12-18) says this is done and not to re-open it |
| 10 | REPORT-p9-comm-bench.md with the exact card run commands | done - 9a9a3a65c4 (plus the later update commits): the report exists with all five commands; it is committed rather than left untracked (report deviation 4, disclosed, the run instruction required committing - past reviews adjudicated the same) |

No PLAN-UPDATE or RCA file exists in the tree or is named as binding (grep clean). Every required item is done;
none is owed by the coder. The only standing FIX-FIRST ground of re-reviews 1-5 (item 9's sm_75 check) is closed
by the manager's own record, and the plan's MANAGER NOTE forbids re-opening it.

## Observations (not findings)

- O14 (carried, adjudicated): `time_samples`' `o.warmup + o.iters` int addition overflows only at pathological
  CLI values (both near INT_MAX); the coder disclosed it in ba09c6eb8b with the reason it is left (a widening
  fix hangs or reserves ~16 GiB; capping would invent unasked CLI policy) and the row fails loudly. Not worth a
  code change for a short-lived bench tool.
- O15 (carried): `tools/check_hip_compat.py` scans src/, include/, tests/ only, so tools/bench/ is outside its
  scan (pre-existing, disclosed in this and the p9-exec-comm reports).
- O16 (carried): `tools/spec/trace.py --check` exits 2 in this worktree - ref/SPEC-saguaro.md does not exist
  here (pre-existing, independent of this change); pin/tag consistency was verified by inspection instead
  (fake_test.cpp:1 carries `// @rule PLAT-3`, spec.lock:114's pin names the file in the same form as its
  neighbours).
- For the manager's card runs: the addressing question (report open question 1 - PeerComm/HostBounceComm's
  one-pointer unified addressing vs the engines' per-allocation shape) is the one result worth a second look on
  mangonel; keep `--size` IDs printable ASCII (O12's fix covers control chars, but the table prints them raw).

## GPU work owed to the manager (not run here, per the task's constraint)

1. mangonel (4 x T4) - the NCCL + peer + bounce numbers per pair: REPORT item 2's commands (the NCCL-gated
   collectives rows are the decision input for item 3).
2. mortar (single 9070 XT) - the one-card no-op under HIP: REPORT item 3's commands.
3. Paul (P40 + GTX 1080) - the host bounce without P2P: REPORT item 4's commands.
4. The pack-derived sizes (Hy4 / Ling / MM3 / IK2's TP widths) via `--size` on every run: REPORT item 5.
(The plan's CUDA 13.1 sm_75 compile check is done - MANAGER-COMPILE-CHECK.md - and is not owed again.)

Rules checked: PLAT-3, PLAT-5, VER-1, VER-3, ARCH 6 (ref/SPEC-saguaro.md absent from this branch - pre-existing;
rule ids cited from spec.lock and ref/ARCH-saguaro.md:682/707).

Compliance: REVIEW-RESULT.md the only file written (and committed, the house pattern); no code edited; no GPU
binary, no engine, no nvidia-smi; no path outside the worktree read, listed or written (the venv python only as
interpreter); relative paths only; the plan's test module run one at a time; no sub-agents; no questions asked;
no cd .., no git stash, no pkill -f/pgrep -f, no git add -A; no attribution lines.