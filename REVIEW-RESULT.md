VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - review of `git diff ad62410272..HEAD` (p9-exec-comm) against PLAN-p9-exec-comm.md / REPORT-p9-exec-comm.md

Read-only review: 3 commits - 914eaf2258 (the library), d6a5b7078f (the tests + spec.lock's pin), aed2f29911
(the report) - +1247/-1 over 7 files. I edited no code and committed only this file (tracked since
ad62410272; the shared info/exclude names REVIEW-RESULT.md at line 42 but excludes do not apply to tracked
files, so a plain add - `git check-ignore` rc 1 without --no-index). No GPU, no engine, no `nvidia-smi`; no
path outside the worktree; relative paths only; the plan's test module run one at a time; tools run:
`tools/check_hip_compat.py` and `tools/spec/trace.py --check` (the plan's gates), `tools/review_lint.py`
(the brief's gate on this review); scratch logs under `scratch/`.

## What I re-ran (CPU-only)

`ninja -C scratch/build exec_comm_test` after touching the three headers + the test: rc 0, zero warning
lines (scratch/review_build.log) - clean under maya_warnings through the `maya_exec_comm` ->
`maya_exec_choose` chain (CMakeLists.txt:310-312). `./scratch/build/exec_comm_test`: **157 checks OK**,
rc 0 - the report's figure reproduced exactly. `ctest -R ^exec_comm_test$`: 1/1, rc 0. Standalone
`g++ -std=c++17 -Wall -Wextra -Werror -I runtime/exec/include` on the test: rc 0, the binary 157 checks OK.
`python3 tools/check_hip_compat.py .`: rc 0 (the plan's HIP check). `python3 tools/spec/trace.py --check`:
rc 0, "ok (129 DECIDED rules covered or pending)" - the report's figure reproduced. Not re-run, disclosed:
the nvcc 13.1 sm_75 compile check - running nvcc reads the toolkit's headers under /usr/local/cuda-13.1,
outside this run's worktree containment; the coder ran it (rc 0, REPORT-p9-exec-comm.md:94 + deviation 5)
and the manager's card-side box can re-verify. The full-tree build and full ctest likewise not run (only
the plan's named module).

## Findings by severity

**Blocking: none.** I read all four new files line by line; the correctness holds:

- `bounce_plan`'s arithmetic (comm_impl.hpp:197-204) is right on every shape the test pins (exact
  multiples, the tail, sub-chunk, 0 bytes, the 0 chunk size): `chunks = ceil(bytes/chunk)`,
  `tail = bytes - (chunks-1)*chunk`; a 0 chunk size yields 0 chunks, so `move` refuses (comm_impl.hpp:253)
  rather than loops.
- HostBounceComm's ring: chunk i rides `slots_[i % slots_.size()]` (comm_impl.hpp:257) and both of a
  chunk's copies go on the caller's one stream in order, D2H then H2D (:260-261), so stream ordering alone
  keeps a slot from being rewritten before its H2D lands - correct even at depth 1; the depth-2 ring is
  shaped for the 2-stream pipelining the report's O1 defers. The host side carries device id -1 on both
  legs (:260-261), and the real layers only read the device ids on the peer-copy leg (device_api.hpp:82,
  125 - the async copies take a direction, not devices), so -1 is inert where it matters.
- The constructor's failure path (comm_impl.hpp:216-225): breaks at the first failed pin, unpins every
  non-null slot, clears; an invalid Comm answers false on every verb (the gates at :238, :242); the
  destructor unpins each slot once (test :369-377).
- `make_comm` (comm_impl.hpp:294-311): None -> NullComm; Nvlink without a backend -> nullptr; Peer with
  `can_access_peer` -> PeerComm, else falls through to HostBounce - the plan's one sentence made literal
  (:301-308); HostBounce without a device layer -> nullptr. Refusing is the caller's (PLAT-5), as the
  report says.
- PeerComm gates on `can_access_peer` at construction (comm_impl.hpp:165-166) and refuses a wrong peer or
  a disabled pair without queueing a copy (:171, :176); 0 bytes is a no-op true (:172, :177).
- `pick_comm` (comm.hpp:135-140): `a == b` -> None; NVLink matrix before P2P matrix before bounce - one
  step up from choose.hpp's `handoff_comm` (choose.hpp:156-164, which knows only P2P/bounce); `pair_bw`
  (choose.hpp:61-69) reads 0 for absent or out-of-range ids, so an unmeasured pair degrades to
  HostBounce exactly as the chooser's own hand-off does.
- NcclComm's in-place all-reduce passes send == recv (comm_impl.hpp:141), which NCCL allows; DType carries
  NCCL's own numbering (comm.hpp:35-46) so the backend casts straight through for RCCL too; the real
  backend's element counts guard `per == 0` and non-multiples (comm_impl.hpp:67-70).
- device_api.hpp's flag guards are mutually exclusive (CUDA under `SAGUARO_EXEC_CUDA && !MAYA_USE_HIP`,
  :28; HIP under `(SAGUARO_EXEC_HIP || MAYA_USE_HIP) && !SAGUARO_EXEC_CUDA`, :30) and `device_api()`
  answers nullptr CPU-only (:151-159) - the path the test compiles. Toolkit headers at global scope
  (:26-32) match the report's `::cudaLaunchKernel` forwarder note.

Nits (non-blocking):

- **N1 - collectives are reachable only through the Nvlink kind, but the plan's topology facts say NCCL
  engages P2P within a pair.** `make_comm` builds NcclComm only for `CommKind::Nvlink`
  (comm_impl.hpp:298-300) and `pick_comm` answers Nvlink only where the facts' NVLink matrix shows the
  pair (comm.hpp:137) - so on mangonel (4x T4, no NVLink) and Paul the pick is Peer/HostBounce, whose
  collectives answer false (the defaults, comm.hpp:82-98; pinned at comm_test.cpp:289-290), and there is
  no next option to escalate a false to for all_reduce/all_gather. The plan's own topology note
  (PLAN-p9-exec-comm.md:5-6, "NCCL engages P2P within a pair") describes mangonel's TP collectives riding
  NCCL over the pair's P2P link, and item 3's engine wiring will hit this the moment it routes a TP
  all-reduce through a Comm. Nothing in this item's text requires the mapping (the three implementations
  exist, the picker picks per pair, no engine switches here) and the report's O1-O4 do not list it, so
  this is a flag for the manager and item 3 rather than a conformance failure: either `make_comm` builds
  NcclComm for the Peer kind too (NCCL over P2P), or item 3's call sites special-case the collectives to
  NCCL regardless of the per-pair kind.
- **N2 - NcclComm's 0-byte verbs answer false where every other Comm answers true.** `count_of(0, dt)`
  is 0 (comm_impl.hpp:67-70), so each backend call returns -1 (e.g. :72-73) and a 0-byte
  all_reduce/all_gather/send/recv escalates as "not this link's op"; PeerComm, HostBounceComm and NullComm
  treat 0 bytes as a no-op true (comm_impl.hpp:172, 177, 251; comm.hpp:125-128; pinned for the first two
  at comm_test.cpp:291, :343). The edge is unreachable in practice and unpinned by the test; an early
  `bytes == 0` true would make the four implementations agree.
- **N3 - the report is committed although the plan's last line says "REPORT-p9-exec-comm.md untracked"**
  (PLAN-p9-exec-comm.md:12 vs commit aed2f29911). Same situation as the choose review's N1, verified
  here: the shared info/exclude names REPORT-*.md (line 28) and REPORT-p9-exec-comm.md explicitly (line
  1693), so the force-add was required; disclosed in the report's deviation 4 (REPORT-p9-exec-comm.md:142-145);
  the house pattern (REPORT-p9-exec-choose f34a685b6d, REPORT-p11-os-prep, REPORT-p5-fuzz-replay). Nothing
  is absent or deferred - over-delivering direction; the manager should simply know.

Checked and clean (with file:line):

- **Feature OFF unchanged / byte-identical paths:** the diff is purely additive - 3 new headers, 1 new
  test, 2 CMakeLists hunks, 1 spec.lock line (the -1 is the pin's rewrite). No existing target links
  `maya_exec_comm`: grep of every CMakeLists under engines/, src/, serve/, tests/ - no match; the only
  references are the definition (CMakeLists.txt:310-312) and the test's link (:2321), and an INTERFACE
  target compiles nothing, so a `MAYA_BUILD_TESTS=OFF` build gains no object code. `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py`, `tools/saguaro/extract_qfn_engine.py`: 0-line diff (absent from
  `git diff --stat`) - the generator rule is not engaged. No engine includes the new headers (grep of
  engines/ src/ serve/ tests/ tools/ for comm.hpp / comm_impl.hpp / device_api.hpp: rc 1).
- **No engine switched** (item 2's first sentence): verified as above - `maya_exec_comm`'s only consumer
  is `exec_comm_test` (CMakeLists.txt:2321).
- **The choose-side interfaces are unchanged** (the plan's "change them only with a note in the report"
  not triggered): choose.hpp / facts.hpp / plan.hpp / rules.hpp / choose_test.cpp all 0-line diff; the
  report's deviation 3 says the same.
- **Locks / threads / stdout:** no locks, no threads, no I/O in the library - header-only; the
  function-local statics (device_api.hpp:97-100, :140-143; comm_impl.hpp:122-125) are C++11 thread-safe
  inits; the test's only stdout write is its single summary line (comm_test.cpp:424), failures go to
  stderr (:27). No interleaving surface.
- **Tests exercise the change:** the 157 checks cover every CPU-reachable path - `dtype_bytes` all ten
  values (comm_test.cpp:183-189); `pick_comm` on all five topologies incl. both directions and `a == b`
  (:192-219); agreement with `choose()`'s within/handoff on mangonel, the V100 box, mortar and Paul's
  peer-tier expert moves (:221-251); `bounce_plan`'s five shapes (:253-267); PeerComm's recorded copy
  (devices, offset, stream), the wrong peer, the collectives false, 0 bytes (:269-293); the Peer ->
  bounce fallback (:295-302); the bounce end to end - the D2H-then-H2D sequence, slot rotation 0/1/0,
  device id -1, the tail's length, recv the other way (:304-345); the mid-bounce refusal stopping at the
  failed copy and the unpinnable ring false on every verb (:347-366); the destructor's unpin count
  (:368-377); NcclComm's in-place all-reduce, group handle, dtype, send/recv on the group dtype, the
  error code (:379-404); the factory's refusals and NullComm (:406-421). The five topologies are the
  plan's facts: mangonel 2+2 P2P-within-pair (:130-137), mortar one card (:139-144), Paul no-P2P
  (:146-151), the fake V100 NVLink box (:153-162), the fake 8-card box (:164-175).
- **No test weakened (VER-3):** choose_test.cpp untouched; the only test change is the new module;
  spec.lock:114's PLAT-3 pin gains comm_test.cpp - a strengthening, the pending list untouched;
  `trace.py --check` rc 0 (re-run). No "answered" -> "refused/fails" flip anywhere in the diff.
- **No paths outside the repo, no secrets:** grep of the diff for /data, /tmp, /opt, http, token, secret,
  password - the only match is the report's prose "EP token exchange" (REPORT-p9-exec-comm.md:133); no
  credentials or host paths in code, CMake or spec.lock. The report's one disclosed outside-worktree
  touch is the CUDA toolkit's headers through nvcc for the plan's compile check (deviation 5,
  REPORT-p9-exec-comm.md:146-148) - the plan names that check; I did not repeat it here (containment),
  and it is listed under GPU work owed.
- **Commit hygiene:** the three commits each touch only their named files (`git show --stat`: 914eaf2258
  = 3 headers + CMakeLists +12; d6a5b7078f = the test + CMakeLists +8 + spec.lock 1 line; aed2f29911 =
  the report only); no `git add -A` residue; no Co-Authored-By / Claude-Session / Assisted-by trailers
  (git log trailer grep rc 1).
- **Report figures verified:** 157 checks (reproduced); the line counts (wc -l 141/312/160/428 - the
  diff's +1 per file is the missing trailing newline, the house style for this library: choose.hpp's last
  byte is likewise not one); "129 DECIDED rules" (trace rc 0); check_hip_compat's scan scope
  (tools/check_hip_compat.py:108 scans src/include/tests - the report's disclosure that runtime/ is
  outside it, REPORT-p9-exec-comm.md:120-121, is accurate); the exclude lines 28 / 1693 / 42 (verified in
  the common git dir's info/exclude).
- **PLAT-1 / sm_70 kept:** nothing gates on compute capability; the test's `card()` fills cc 7.5/6.1 as
  facts only (comm_test.cpp:118-127); the CUDA compile check targets sm_75 as the plan names.

## Plan conformance

| # | Item (PLAN-p9-exec-comm.md) | Status |
|---|---|---|
| base | Built on p9-exec-choose's interfaces, changed only with a note in the report | done - base is ad62410272 (the choose review tip); choose.hpp / facts.hpp / plan.hpp / rules.hpp / choose_test.cpp 0-line diff, so no note was owed (the report's deviation 3 says the same) |
| read | ref/PLAN-migration.md P9 items 1-3, ref/ARCH-saguaro.md (exec::Comm / Comm / all-reduce / peer) | done - P9 at ref/PLAN-migration.md:302-307 (item 2 = "exec::Comm implementations: NCCL/RCCL, peer, host bounce"); ARCH 6's Comm sketch at ref/ARCH-saguaro.md:699-715; the plan's topology facts (mangonel 2+2, mortar one card, Paul no-P2P) are the test's fake topologies (comm_test.cpp:130-175) |
| 1a | exec::Comm interface: all-reduce, all-gather, send/recv of a buffer between two cards, on a stream | done (914eaf2258) - comm.hpp:74-118 (Stream/Buffer aliases :29-30, DType in NCCL's numbering :35-46, the four verbs with "not mine" false defaults, NullComm :122-129 for the one-card case). ARCH 6's all_to_all is not in the plan's verb list and did not land - disclosed, deviation 1 (REPORT-p9-exec-comm.md:131-135) |
| 1b | three implementations: NCCL (CUDA) / RCCL (HIP) behind their build flags | done - the NcclBackend vtable + NcclApiBackend under SAGUARO_EXEC_NCCL, one backend serving NCCL and RCCL alike (comm_impl.hpp:52-127); NcclComm :134-157. The backend's compile needs <nccl.h>, absent from this box - disclosed, on the manager's list below |
| 1c | cudaMemcpyPeerAsync/hipMemcpyPeerAsync where cudaDeviceCanAccessPeer says yes | done - device_api.hpp:82, :125 (the peer copies), :68-71, :111-114 (the probe); PeerComm gated at construction (comm_impl.hpp:165-166); the factory's Peer -> bounce fallback where the probe says no (:301-304) |
| 1d | host bounce through pinned staging otherwise | done - HostBounceComm's pinned ring + bounce_plan chunking (comm_impl.hpp:191-273); host_pin/host_unpin through the device layer (device_api.hpp:53-55, :87-90, :130-133); the 8 MiB / 2-deep defaults shaped on MM3's staging (comm_impl.hpp:285-287) |
| 1e | exec::choose picks one per card pair | done - pick_comm() (comm.hpp:135-140), the chooser's link order one step up; choose.hpp untouched (its StagePlan already carries within/handoff); pinned to agree with choose()'s answers on all five topologies (comm_test.cpp:221-251). Disclosed as landing in pick_comm(), deviation 3 |
| 2a | no engine switches to it here (item 3 does, only where measured at least today's) | done - verified: nothing links maya_exec_comm except exec_comm_test (CMakeLists.txt:2321); no engines/src/serve/tests file includes the headers (grep rc 1) |
| 2b | CPU tests with a fake device layer (choice per topology, the bounce path's chunking) | done (d6a5b7078f) - comm_test.cpp: the plan's five topologies as fake facts over FakeDevice/FakeNccl, 157 checks, re-run by me (ctest 1/1, standalone -Werror rc 0) |
| 2c | compile checks for CUDA 13.1 sm_75 and HIP (check_hip_compat) | done - check_hip_compat.py rc 0 (re-run by me); the nvcc 13.1.115 sm_75 compile rc 0 per the report's table (:94) + deviation 5 - I did not re-run nvcc (it reads /usr/local/cuda-13.1's headers, outside this run's containment); on the manager's list below |
| report | REPORT-p9-exec-comm.md | done (aed2f29911, committed) - what changed / tests + results / GPU owed / deviations / open questions / rules all present; see N3 for the committed-vs-"untracked" note |

The plan names no PLAN-UPDATE or RCA as binding (it names ref/PLAN-migration.md P9 and ref/ARCH-saguaro.md
as reads - both checked above). Nothing the plan requires is absent or postponed by the coder; the five
disclosed deviations are each either the plan's own wording (1a's verb list, 1e's landing), the house
pattern (the report's tracking status), or a disclosed environment touch (the toolkit's paths).

## GPU work owed to the manager

- **The NCCL/RCCL backend's compile:** SAGUARO_EXEC_NCCL needs <nccl.h>, which this box's CUDA 13.1 does
  not carry (the report checked); a mangonel build with NCCL, or mortar's with RCCL, is the check
  (REPORT-p9-exec-comm.md:115-118).
- **The HIP build of the device layer:** no hipcc here; check_hip_compat passes but scans src/include/
  tests only (verified :108 - runtime/ outside its scan), so the HIP-side guarantee is by construction
  until a mortar gfx build defines the flag (REPORT-p9-exec-comm.md:119-123).
- **The nvcc sm_75 compile re-verification,** if the manager wants it off the coder's box: the command the
  report's table names (REPORT-p9-exec-comm.md:94).
- **On-card runs** (item 3's gates, listed for the record): mangonel's NCCL/peer/bounce timings per pair,
  the bounce's measured bandwidth into LinkFacts::host_gbs (until then kHostBounceDefaultGbs = 15.75
  stands in, choose.hpp:42), Paul's host bounce (REPORT-p9-exec-comm.md:124-127).
- None of it blocks the merge: the change is a CPU-only library and its test; no engine switched, so no
  card-side behaviour changes with the feature off.

Rules checked: PLAT-3 (N-way and topology-aware - one factory, the five topologies as five fake inputs to
it; @rule PLAT-3 on comm_test.cpp:1; spec.lock:114's pin extended), PLAT-5 (refuse only what cannot run -
make_comm's nullptr refusals live in the caller, comm_impl.hpp:294-311), VER-1 (the pin names the test),
VER-3 (the pin strengthened, no assertion weakened, no answered-to-refused flip), PLAT-1 respected by
omission (nothing reads a compute capability); VER-6 discharged by this review's conformance table and
this line; the SPEC lives at ref/SPEC-saguaro.md in this worktree (the brief's plans/arch-next/ path does
not exist here - the same substitution the p9-exec-choose review noted); ARCH 6 (ref/ARCH-saguaro.md:699-715)
and PLAN-migration P9 item 2 (ref/PLAN-migration.md:304) checked as the plan names them.