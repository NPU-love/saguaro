# REVIEW-RESULT.md - p3-binding-probe review (pass 10)

VERDICT: FIX-FIRST

Review of `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `55b7a3cd2a`; 13 files, +1197/-2) against
`PLAN-p3-binding-probe.md`, `REPORT-p3-binding-probe.md`, the fix rounds' `FIX-REPORT.md` and the manager's
`PLAN-UPDATE-manager-remap-verdicts.md` (12-17, which re-scopes item 1(b) and says "Reviewers: grade 1(b) against
THIS text" - honored below). Since the pass-9 review (`b4a843215c`) the only commit is the pass-9 fix round's
`FIX-REPORT.md` (`55b7a3cd2a`) - **no code changed** (`git diff --stat b4a843215c..HEAD` = FIX-REPORT.md only) - so
this pass re-verified every load-bearing claim first-hand against the tree and the git history (not from prior
rounds' memory) and re-ran the plan's test list CPU-only, one test at a time.

The verdict is the brief's binding conformance rule on the same single remaining item as passes 7-9: **PLAN item
2(b)** - "move the shared code into a header both use rather than copy it" - is half-done: the shared core
`runtime/mem/include/saguaro/mem/binding_selftest_core.hpp` exists and is used by the engine's self-test and its CPU
test, but the bench that must adopt it (`tools/bench/vmm_remap_bench.cu`) **is not in this worktree**. A required
item the coder left deferred is FIX-FIRST per the brief, whatever the reason. The resolution is a manager act,
spelled out in F1. Nothing in the tree since the last review changes that.

## Findings by severity

### F1 (HIGH, required PLAN item not done - the sole blocker): 2(b) "a header both use" - the bench never adopts the shared core

- The plan (`PLAN-p3-binding-probe.md:12-13`): "the 10-iteration map / graph replay checksum / unmap test, sharing
  the bench's core (move the shared code into a header both use rather than copy it)". The header exists
  (`binding_selftest_core.hpp:1-17` names the bench as the intended second consumer) but only one consumer uses it
  (`runtime/mem/src/binding_selftest.cpp:13`); the bench does not.
- Re-verified first-hand this round: `git ls-tree HEAD tools/` lists no `bench` entry; the bench lives only on the
  unmerged sibling `saguaro/q1-p25-remap-bench` (`git ls-tree saguaro/q1-p25-remap-bench tools/bench/` = `README.md`
  + `vmm_remap_bench.cu`); the sibling's tools have zero `binding_selftest` references (`git grep -c binding_selftest
  saguaro/q1-p25-remap-bench -- tools` = no match - adoption has not happened there either); and `REPORT-vmm-remap.md`
  - the report the verdict rows would be filled from - exists nowhere in the repo's history (`git log --all --
  '*REPORT-vmm-remap*'` = 0 commits). `ref/P3-BREAKDOWN.md` Q1 (re-read this round) lists p3-binding-probe as
  waiting on REPORT-vmm-remap.md with Deps = **P2.5** - the plan was dispatched on a base where 2(b)'s second half
  could not be satisfied, and closing it needs the sibling merge or a re-scope, both manager acts. The sibling
  bench's `selftest()` is a richer on-card variant (captured-graph replay, kernel-side checksum, configurable n, the
  bench's own driver-API wrappers) per the pass-4/7/9 first-hand reads, so adoption is an integration judgment at
  P2.5's merge, not a drop-in; the manager's PLAN-UPDATE re-scoped 1(b) only, not 2(b).
- **Resolution (manager act, one of):** (a) merge P2.5 and have the bench adopt
  `binding_selftest_map_checksum_unmap()` (`binding_selftest_core.hpp:110`), deciding the fate of its richer on-card
  steps - the bench then inherits the device pin (`:116-137`) and the pin fail-fast (`:123-137`) for free; or (b)
  re-scope 2(b) with a PLAN-UPDATE as was done for 1(b). Until then, no coder round inside this worktree can close
  it; queueing another coder/reviewer round here would not change the tree.

### Code review - no new defects found

Re-verified against the tree this round (not from memory):

- `choose()` encodes ARCH 5.5's three conditions + Q11's matrix exactly: remap only on VMM + verdict `ok` +
  self-test pass; else `pointer_table` where the backend has the path, else `copy`
  (`runtime/mem/include/saguaro/mem/binding.hpp:132-167`, `has_pointer_table_path` `:124-127`). Corners pinned by
  `runtime/mem/tests/binding_test.cpp:102-143`, including the Windows-CUDA-measured-ok -> remap corner
  (`:138-139`) and the Metal-degenerate VMM-claimed corner (`:129-130`).
- The verdict table ships all five rows `RemapVerdict::unknown` + "not measured" (`binding.hpp:102-113`), the
  unlisted-pair default reads unknown (`:115-119`), and Unknown never remaps (`:147-155`) - the conservative state
  per the manager's PLAN-UPDATE. `binding_test.cpp:76-100` checks the table's STRUCTURE (one row per known pair, no
  duplicates, none outside, the lookup reads each row's own verdict, an unlisted pair reads unknown, every Unknown
  row lands on the documented fallback even with VMM claimed) per the override; the structure checks survive the
  manager's future row-fill by design (the Unknown-conditional check at `:91-97` skips a filled row).
- Self-test: the DeviceGuard pins/restores the current device for `dev >= 0` and a pin that cannot be taken fails
  fast with a naming reason before any cycle (`binding_selftest_core.hpp:116-137`); `~VmmRange` releases the window
  on every exit path so a mid-cycle failure leaks nothing; the scratch buffers are caller-owned (no per-cycle
  allocation, `:50-55`). The CPU test drives the unpinnable-device path via the fake's one-device shape
  (`binding_selftest_fake_test.cpp:52-70`).
- Probe dormancy: the self-test runs only where `vmm_supported && verdict == ok`
  (`runtime/mem/src/binding_selftest.cpp:41-45`), so while the table is all-Unknown the load does no VMM probing.
- Metal link fix stands: `binding_selftest.cpp` joins `strata_metal_host` beside `vmm.cpp`
  (`engines/qfn/metal/CMakeLists.txt:141-142`), resolving within one archive; the probe answers `copy` on Metal via
  `vmm.cpp`'s no-VMM stubs.
- CUDA/HIP engine wiring: `binding_selftest.cpp` joins `strata_engine` under its `SAGUARO_ENABLE_CUDA OR
  SAGUARO_ENABLE_HIP` guard beside `vmm.cpp` (`engines/qfn/CMakeLists.txt:1000-1001`).

### Behaviour with the feature OFF - unchanged (byte-identical paths)

- Nothing consumes the chosen binding yet (`generate.cpp:8637-8646` prints the line and discards the result); the
  all-Unknown table never remaps; the self-test is dormant. The only load-path change is the required per-device
  **stderr** line (`generate.cpp:8642-8644`), so the stdout protocol is untouched. `binding_probe`'s fact-gathering
  is read-only (`vmm_available` queries one device attribute under `std::call_once` and caches it - pre-existing
  `vmm.cpp`, unchanged by this diff).
- No locks added, no nested acquire of a non-reentrant lock, no threads, no stdout interleaving: grep over the diff's
  added code lines for mutex/lock_guard/thread/atomic/call_once/getenv = no hits (the only `Threads::Threads` is the
  fake test's link, the house pattern for the fake tests, and the test spawns no thread); every added print in the
  engine path is `fprintf(stderr, ...)`; the two `printf`s are in the test binaries, not the engine. No new
  `SAGUARO_*` env (the `SAGUARO_*` names in the diff are build macros and CMake variables, not env reads).

### Generated file / repo hygiene

- `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py`: 0-line diffs (`git diff --stat
  edc1808e66..HEAD -- serve/ tools/saguaro/` empty) - the generated-file rule does not apply to this change.
- No test changed from passing to failing; nothing weakened by the coder. Every test file in the diff is new. The
  one test-content change of note - `binding_test.cpp`'s specific-verdict pins replaced by structure checks - is
  manager-mandated (PLAN-UPDATE: "checks the table's STRUCTURE ... not specific verdicts"), and the conservative
  property is still pinned, generalized (every Unknown row is checked to land on the documented fallback), so with
  all five rows Unknown the "no backend remaps" property holds under test.
- No paths outside the repo in code, no secrets: grep over the diff's added lines for `/tmp/`, `/opt/`, `/data/`,
  `/home/`, password/secret/token/api_key = 4 hits, all in REPORT/FIX-REPORT prose describing the review's own
  containment rules - zero in code. No new `SAGUARO_*` env.
- Commits: 25 in range, one per plan step + one per fix round + the reports, named paths, no attribution trailers
  (`git log --format=%B edc1808e66..HEAD | grep -icE 'Co-Authored-By|Claude-Session|Assisted-by'` = 0). The four
  plan-step commits cited below (`2eba1e8b7a`, `d594673dd0`, `f8407d94f3`, `dd423717c1`) re-verified as ancestors of
  HEAD this round.

## Plan conformance

Per the brief: every numbered item the PLAN (and the PLAN-UPDATE it names as binding) requires, done (commit) or
missing. 1(b) is graded against the manager's `PLAN-UPDATE-manager-remap-verdicts.md` text per that document's own
instruction.

| item | requirement | status |
|---|---|---|
| 1(a) | `binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` gated on (a) VMM supported, (b) compiled verdict, (c) self-test | done - `2eba1e8b7a`, refined `d594673dd0` (`binding.hpp:29-33`, `:132-167`) |
| 1(b) | verdict table populated from `REPORT-vmm-remap.md`, re-scoped by the manager's PLAN-UPDATE (12-17) to: all rows Unknown + "not measured", Unknown = conservative fallback, structure-not-verdict tests, TODO-free note naming REPORT-vmm-remap.md as the CB0 fill source | done - `d594673dd0` (`binding.hpp:79-113`, `binding_test.cpp:76-100`; graded against the PLAN-UPDATE text per its instruction) |
| 1-fallback | otherwise `pointer_table` where the backend has that path, else `copy` (Q11: Metal, Windows) | done - `2eba1e8b7a` (`binding.hpp:124-127`, `:147-164`; pinned `binding_test.cpp:65-70`, `:121-139`) |
| 2 | 10-iteration map/checksum/unmap self-test in `binding_selftest.cpp`, sharing the bench's core - "a header both use rather than copy it" | half done - self-test + shared core done (`f8407d94f3`, `binding_selftest_core.hpp`); the bench adopting the header is **missing** - the bench is not in this worktree (F1; resolution is the manager's) |
| 3 | call once per device at QFN load, one line `binding CUDA<n>: ... (why)`; nothing consumes the result yet | done - `dd423717c1` (`generate.cpp:8637-8646`, stderr; `engines/qfn/CMakeLists.txt:1000-1001`) |
| 3-tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done - `mem_binding_test` (79 checks OK), `gpu_fake_binding_selftest_test` (10/10 + unpinnable-device fail-fast + probe -> pointer_table, verdict Unknown), both re-run green this round (direct + ctest 2/2) |
| run list | Run ONLY the new tests + `tools/check_hip_compat.py` | done - re-run this round, one at a time, all CPU: both tests PASS (direct + ctest), `check_hip_compat.py` PASS (rc 0; the `<string>:1 SyntaxWarning` is pre-existing - the tool is untouched by this diff) |
| report | `REPORT-p3-binding-probe.md` with "Rules checked" (PERF-7, D-025) + the GPU smoke left to the manager (CB1) | done - `REPORT-p3-binding-probe.md` ("Rules checked" section at :101, "GPU work left to the manager (CB1)" at :125) |

The single missing half of item 2 is what makes this FIX-FIRST per the brief's binding rule (a required item left
deferred is never MERGE / MERGE-WITH-NITS). It is closable only by a manager act (F1).

## GPU work left to the manager (CB1 - none run here)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` in `strata_engine` + the load line in `generate.cpp` are
   not compiled on this CPU-only box (the fake-compat compile - the `gpu_fake_binding_selftest_test` build, which
   compiles `binding_selftest.cpp` + `vmm.cpp` against the CUDA-shaped fake API - is a proxy, not a substitute).
2. The Mac/Metal build+link: `strata_metal_host` now carries `binding_selftest.cpp`
   (`engines/qfn/metal/CMakeLists.txt:141-142`).
3. The on-card load-line smoke: `binding CUDA<n>: ...` once per device with the expected binding (today
   `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the Unknown verdict) and the
   self-test NOT running while the table is Unknown; plus the multi-device pin/fail-fast once verdicts land.
4. P2.5's CB0 card runs -> `REPORT-vmm-remap.md` -> fill `kRemapVerdictTable`'s verdict+date rows (in the same
   commit, update `binding_selftest_fake_test.cpp:83-96`'s "verdict Unknown -> pointer_table" pin - a cuda/linux ok
   row + the fake's VMM + passing self-test would make the fake's probe reach remap; `binding_test.cpp`'s structure
   checks survive the fill by design), and merge P2.5 + have the bench adopt `binding_selftest_map_checksum_unmap`
   - which closes F1. The D-025 pointer-table <= 0.5 % A/B (`p3-pointer-table`) rides with it.

## Observations

- O1 (process): this is the tenth review pass. The loop has converged on the one blocker above, which no coder round
  inside this worktree can close (the plan was dispatched on a base whose binding dependency - P2.5's outputs - did
  not exist; `ref/P3-BREAKDOWN.md` Q1 said so before dispatch). The coder's and fix rounds' answers are complete and
  correct, and the tree is in its best achievable state here: since the pass-9 review the only commit is a
  FIX-REPORT.md, exactly as O1 predicted. Recommendation, unchanged and now firmer: take the manager act (merge P2.5
  + bench adoption, or re-scope 2(b) with a PLAN-UPDATE) rather than queue another round - a eleventh review of an
  unchanged tree can only reproduce this verdict.
- O2: when the manager fills the table after CB0, the fake test's pin at `binding_selftest_fake_test.cpp:83-96` must
  be updated in the same commit (per F1's resolution item 4).

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219 - re-read this round; D-025/ARCH 5.5/20/Q11 are DECISIONS/ARCH
entries, not SPEC ids; the brief's plans/arch-next path is absent from this tree, ref/SPEC-saguaro.md +
tools/review_lint.py present - this review passes the lint).