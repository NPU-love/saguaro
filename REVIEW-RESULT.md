# REVIEW-RESULT.md - p3-binding-probe review (pass 8)

VERDICT: FIX-FIRST

Review of `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (HEAD `63aaf2ac7f`; 13 files, +1177/-2) against
`PLAN-p3-binding-probe.md`, `REPORT-p3-binding-probe.md`, the fix rounds' `FIX-REPORT.md`, and the manager's
`PLAN-UPDATE-manager-remap-verdicts.md` (12-17, which re-scopes item 1(b) and says "Reviewers: grade 1(b) against
THIS text" - honored below). Every blocking claim re-verified first-hand this round against the tree and git history,
not from the prior rounds' memory; the plan's test list re-run CPU-only, one at a time.

The verdict is the brief's binding conformance rule on a single remaining item: **PLAN item 2(b)** - "move the shared
code into a header both use rather than copy it" - is half-done: the shared core
`runtime/mem/include/saguaro/mem/binding_selftest_core.hpp` exists and is used by the engine's self-test and its CPU
test, but the bench that must adopt it (`tools/bench/vmm_remap_bench.cu`) **is not in this worktree** (re-verified:
`git ls-tree HEAD tools/bench` empty; no remap-related tool anywhere in HEAD's tree; `git log --all --
'*REPORT-vmm-remap*'` = 0 commits). A required item the coder left "deferred to merge time" is FIX-FIRST per the
brief, whatever the reason. The resolution is a manager act, spelled out in F1.

## Findings by severity

### F1 (HIGH, required PLAN item not done - the sole blocker): 2(b) "a header both use" - the bench never adopts the shared core

- The plan (PLAN-p3-binding-probe.md:12-13): "the 10-iteration map / graph replay checksum / unmap test, sharing the
  bench's core (move the shared code into a header both use rather than copy it)". The header exists
  (`binding_selftest_core.hpp:1-17` names the bench as the intended second consumer) but only one consumer uses it
  (`runtime/mem/src/binding_selftest.cpp:13`); the bench does not.
- Re-verified first-hand this round: `tools/bench` is not in this worktree; the bench lives only on the unmerged
  sibling `saguaro/q1-p25-remap-bench`; the sibling's bench has zero `binding_selftest` references (adoption has not
  happened there either); and `REPORT-vmm-remap.md` (the bench's report product) exists nowhere in the repo's history.
  The sibling bench's `selftest()` is a richer on-card variant (captured-graph replay, kernel-side checksum,
  configurable n, the bench's own driver-API wrappers) per the pass-4/7 first-hand reads, so adoption is an
  integration judgment at P2.5's merge, not a drop-in - correctly scoped by the coder as un-fixable in this
  CPU-only, bench-less worktree, and the manager's PLAN-UPDATE re-scoped 1(b) only, not 2(b).
- **Resolution (manager act, one of):** (a) merge P2.5 and have the bench adopt
  `binding_selftest_map_checksum_unmap()` (`binding_selftest_core.hpp:110`), deciding the fate of its richer on-card
  steps - the bench then inherits the device pin (`:116-137`) and the pin fail-fast (`:122-136`) for free; or (b)
  re-scope 2(b) with a PLAN-UPDATE as was done for 1(b). Until then, no coder round inside this worktree can close
  it; queueing another coder/reviewer round here would not change the tree.

### Code review - no new defects found

Re-verified against the tree this round (not from memory):

- `choose()` encodes ARCH 5.5's three conditions + Q11's matrix exactly: remap only on VMM + verdict `ok` +
  self-test pass; else `pointer_table` where the backend has the path, else `copy`
  (`runtime/mem/include/saguaro/mem/binding.hpp:132-167`, `has_pointer_table_path` `:124-127`). Corners pinned by
  `runtime/mem/tests/binding_test.cpp:102-143`, including the Windows-CUDA-measured-ok -> remap corner and the
  Metal-degenerate VMM-claimed corner.
- The verdict table ships all five rows `RemapVerdict::unknown` + "not measured" (`binding.hpp:102-113`), the
  unlisted-pair default reads unknown (`:115-119`), and Unknown never remaps (`:147-155`) - the conservative
  state, per the manager's PLAN-UPDATE. `binding_test.cpp:72-100` checks the table's STRUCTURE (one row per known
  pair, none outside, lookup reads each row's own verdict, unlisted pair reads unknown, every Unknown row lands on
  the documented fallback even with VMM claimed) per the override; the structure checks survive the manager's future
  row-fill by design (the Unknown-conditional check at `:91-97` skips a filled row).
- Self-test: the DeviceGuard pins/restores the current device for `dev >= 0` and a pin that cannot be taken fails
  fast with a naming reason before any cycle (`binding_selftest_core.hpp:116-137`); `~VmmRange` releases the window
  on every exit path (`engines/qfn/include/strata/core/vmm.hpp:51-52` region, re-checked) so a mid-cycle failure
  leaks nothing; `kChunks` scratch buffers are caller-owned (no per-cycle allocation). The CPU test drives the
  unpinnable-device path via the fake's one-device shape (`binding_selftest_fake_test.cpp:48-70`).
- Probe dormancy: the self-test runs only where `vmm_supported && verdict == ok`
  (`runtime/mem/src/binding_selftest.cpp:41-45`), so while the table is all-Unknown the load does no VMM probing.
- Metal link fix stands: `binding_selftest.cpp` joins `strata_metal_host` beside `vmm.cpp`
  (`engines/qfn/metal/CMakeLists.txt:139-142`), resolving within one archive; the probe answers `copy` on Metal via
  `vmm.cpp`'s no-VMM stubs.
- CUDA/HIP engine wiring: `binding_selftest.cpp` joins `strata_engine` under its `SAGUARO_ENABLE_CUDA OR
  SAGUARO_ENABLE_HIP` guard beside `vmm.cpp` (`engines/qfn/CMakeLists.txt:997-1001`).

### Behaviour with the feature OFF - unchanged (byte-identical paths)

- Nothing consumes the chosen binding yet (`generate.cpp:8636-8646` prints the line and discards the result); the
  all-Unknown table never remaps; the self-test is dormant. The only load-path change is the required per-device
  **stderr** line (`generate.cpp:8642-8645`), so the stdout protocol is untouched. `binding_probe`'s fact-gathering
  is read-only: `vmm_available` queries one device attribute under `std::call_once` and caches it
  (`engines/qfn/src/core/vmm.cpp:96` region, re-checked).
- No locks added, no nested acquire of a non-reentrant lock, no threads, no stdout interleaving (the new `std::call_once`
  uses are pre-existing in vmm.cpp; the diff adds none).

### Generated file / repo hygiene

- `serve/qfn_engine.py`, `serve/server.py`, `tools/saguaro/extract_qfn_engine.py`: 0-line diffs (`git diff --stat
  -- serve/ tools/saguaro/` empty) - the generated-file rule does not apply to this change.
- No test changed from passing to failing; nothing weakened by the coder. The one test-content change of note -
  `binding_test.cpp`'s specific-verdict pins replaced by structure checks - is manager-mandated (PLAN-UPDATE:
  "checks the table's STRUCTURE ... not specific verdicts"), and the conservative property is still pinned,
  generalized (every Unknown row is checked to land on the documented fallback), so with all five rows Unknown the
  "no backend remaps" property holds under test. Every test file in the diff is new (`git diff --name-status`: all
  `A` except the CMake/generate.cpp `M`s).
- No paths outside the repo in code (grep over the diff's added lines: only build macros and report prose), no
  secrets, no new `SAGUARO_*` env (settings come from the compiled table).

## Plan conformance

Per the brief: every numbered item the PLAN (and the PLAN-UPDATE it names as binding) requires, done (commit) or
missing. 1(b) is graded against the manager's `PLAN-UPDATE-manager-remap-verdicts.md` text per that document's own
instruction.

| item | requirement | status |
|---|---|---|
| 1(a) | `binding.hpp`: `enum class Binding { remap, pointer_table, copy }` + `choose(device facts, verdict, selftest)` gated on (a) VMM supported, (b) compiled verdict, (c) self-test | done - `2eba1e8b7a`, refined `d594673dd0` (`binding.hpp:29-33`, `:132-167`) |
| 1(b) | verdict table populated from `REPORT-vmm-remap.md`, re-scoped by the manager's PLAN-UPDATE (12-17) to: all rows Unknown + "not measured", Unknown = conservative fallback, structure-not-verdict tests, TODO-free note naming REPORT-vmm-remap.md as the CB0 fill source | done - `d594673dd0` (`binding.hpp:79-113`, `binding_test.cpp:72-100`; graded against the PLAN-UPDATE text per its instruction) |
| 1-fallback | otherwise `pointer_table` where the backend has that path, else `copy` (Q11: Metal, Windows) | done - `2eba1e8b7a` (`binding.hpp:124-127`, `:147-164`; pinned `binding_test.cpp:65-70`, `:121-139`) |
| 2 | 10-iteration map/checksum/unmap self-test in `binding_selftest.cpp`, sharing the bench's core - "a header both use rather than copy it" | half done - self-test + shared core done (`f8407d94f3`, `binding_selftest_core.hpp`); the bench adopting the header is **missing** - the bench is not in this worktree (F1; resolution is the manager's) |
| 3 | call once per device at QFN load, one line `binding CUDA<n>: ... (why)`; nothing consumes the result yet | done - `dd423717c1` (`generate.cpp:8636-8646`, stderr; `engines/qfn/CMakeLists.txt:1000-1001`) |
| 3-tests | `choose()` truth table on CPU; the self-test runs on gpu::fake | done - `mem_binding_test` (79 checks OK), `gpu_fake_binding_selftest_test` (10/10 + unpinnable-device fail-fast + probe -> pointer_table), both re-run green this round |
| run list | Run ONLY the new tests + `tools/check_hip_compat.py` | done - re-run this round, one at a time, all CPU: both tests PASS (direct + ctest), `check_hip_compat.py` PASS (rc 0; the `<string>:1 SyntaxWarning` is pre-existing - the tool is untouched by this diff) |

The single missing half of item 2 is what makes this FIX-FIRST per the brief's binding rule (a required item left
deferred is never MERGE / MERGE-WITH-NITS). It is closable only by a manager act (F1).

## GPU work left to the manager (CB1 - none run here)

1. The engine's CUDA + HIP builds: `binding_selftest.cpp` in `strata_engine` + the load line in `generate.cpp` are
   not compiled on this CPU-only box (the fake-compat syntax proxies are proxies, not substitutes).
2. The Mac/Metal build+link: `strata_metal_host` now carries `binding_selftest.cpp`
   (`engines/qfn/metal/CMakeLists.txt:139-142`).
3. The on-card load-line smoke: `binding CUDA<n>: ...` once per device with the expected binding (today
   `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming the Unknown verdict) and the
   self-test NOT running while the table is Unknown; plus the multi-device pin/fail-fast once verdicts land.
4. P2.5's CB0 card runs -> `REPORT-vmm-remap.md` -> fill `kRemapVerdictTable`'s verdict+date rows (in the same
   commit, update `binding_selftest_fake_test.cpp:83-96`'s "verdict Unknown -> pointer_table" pin - a cuda/linux ok
   row + the fake's VMM + passing self-test would make the fake's probe reach remap; `binding_test.cpp`'s structure
   checks survive the fill by design), and merge P2.5 + have the bench adopt `binding_selftest_map_checksum_unmap`
   - which closes F1. The D-025 pointer-table <= 0.5 % A/B (`p3-pointer-table`) rides with it.

## Observations

- O1 (process): this is the eighth review pass; the loop has converged on the one blocker above, which no coder
  round inside this worktree can close. Recommendation stands: take the manager act (merge P2.5 / re-scope 2(b))
  rather than queue another round - the coder's and fix rounds' answers are complete and correct, and the tree is
  in its best achievable state here.
- O2: when the manager fills the table after CB0, the fake test's pin at `binding_selftest_fake_test.cpp:83-96`
  must be updated in the same commit (per F1's resolution item 4).

Rules checked: PERF-7 (ref/SPEC-saguaro.md:219; D-025/ARCH 5.5/20/Q11 are DECISIONS/ARCH entries, not SPEC ids; the
brief's plans/arch-next path is absent from this tree, ref/SPEC-saguaro.md + tools/review_lint.py present - this
review passes the lint).