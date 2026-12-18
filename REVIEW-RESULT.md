# REVIEW-RESULT.md - review of p3-memory-modes (diff 90e6c05592..HEAD) against PLAN-p3-memory-modes.md / REPORT-p3-memory-modes.md / FIX-REPORT.md

VERDICT: FIX-FIRST

Rules checked: MEM-9, MEM-11, CTX-7, ERR-12 (ref/SPEC-saguaro.md); D-008, D-020, D-039 and the plan's closing UPDATE (D-041, Ken 12-17) per the plan's refs. D-041 is **not** a row in ref/DECISIONS.md (grep: 0 hits), and ref/SPEC-saguaro.md's MEM-11/CTX-7 rows are unamended - see F1.

This is a re-review of the post-fix tree. The first review (`2e191e4120`) was FIX-FIRST on one item - the
plan's closing UPDATE (D-041) was not implemented. The coder then landed five fix commits (F1 `b9b29c71b8`
the UPDATE; F2 `9114bce2a8`; F3 `f60490274b`; F4 `3bece6fc4e`; F5 `8fdc0fce81`) and FIX-REPORT.md
(`c648ac8669`). I re-verified every claim first-hand: the code read line by line, the three plan-named
tests rebuilt and re-run one at a time (CPU only), the feature-OFF path re-checked, and the diff scanned
for secrets/outside paths.

**The code is correct and complete.** The UPDATE is implemented (no `force_config` is read on the pin path;
a failed dedicated pin continues SHARED with a loud line + the `pin_failed=1` fact, never stops), all five
fixes are sound, the plan's three tests pass, and the shared (feature-OFF) path is unchanged. **The verdict
is nonetheless FIX-FIRST, and not because of any code defect or any missing plan item** - see "Why FIX-FIRST"
below. The gating item is a documentation-consistency gap the change leaves open, and it is the manager's
(Ken's) to close.

## Why FIX-FIRST (read this first)

The brief's binding FIX-FIRST triggers are (a) a required PLAN item missing/deferred and (b) a test flipped
from answered to refused/fails or a weakened assertion. **Neither is met here:** all five plan items are
code-complete, the tests pass, and the `memory_modes_test` rework is faithful (it removed checks that pinned
the deleted stop/force/`ForceState` API and added a "no FORCED label" check - not a weakening).

The FIX-FIRST is a reviewer judgement on a consistency gap the change introduces, against the merge criterion
the first review set and the FIX-REPORT itself endorses. Concretely:

- The plan's UPDATE (D-041) says a failed dedicated pin **continues on SHARED** and there is **no
  force_config**. The code now does exactly that (`memory_modes.hpp:110-121`, `generate.cpp:8386-8399`).
- But the **committed** SPEC and DECISIONS say the opposite, and were not amended by this change:
  - `ref/SPEC-saguaro.md:59` (MEM-11): "A failed pin **stops** the load with the numbers and the fix.
    `force_config` is the only way past: it continues shared, labelled FORCED."
  - `ref/SPEC-saguaro.md:42` (CTX-7): "`force_config` ... is also the only way past a failed dedicated pin
    (MEM-11) ... say FORCED ...".
  - `ref/DECISIONS.md:34` (D-020): "a failed dedicated pin **stops** the load ...; `force_config` is the only
    way past (continues shared, labelled FORCED)."
- So after this change the tree is **internally inconsistent**: the engine does the opposite of what its own
  committed MEM-11/CTX-7/D-020 say, and the UPDATE that authorises the new behaviour (D-041) is ratified
  nowhere in the version-controlled docs (it lives only in the gitignored `PLAN-p3-memory-modes.md`, which has
  no git history, and D-041 is absent from `ref/DECISIONS.md`).

The first review's closing line was "Do not merge until the plan/SPEC and the code agree on one behaviour,"
and FIX-REPORT.md agrees that condition "stands: the code now agrees with the PLAN; the SPEC needs its two
rows amended to match." That condition is **still not met** - the code and the PLAN agree, but the committed
SPEC/DECISIONS contradict both. Merging now would land code that contradicts its committed spec, with the
authorising decision (D-041) unratified. That is exactly the kind of doc/code drift the conformance discipline
exists to catch, so the verdict is FIX-FIRST pending the manager's ratification. **The fix is a doc
ratification, not a code change** - the coder's work needs no rework.

## Plan conformance

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Platform lock library (`runtime/platform/.../lock.hpp` + `.cpp`): Linux mlock of 2 MiB-aligned arenas then DMA registration via the Ledger backend; ROCm `hipHostMalloc` within TTM (lock counted only when `VmPin` shows it); Windows `SetProcessWorkingSetSizeEx` + `VirtualLock` (compile-only); macOS wired-limit check (`iogpu.wired_limit_mb`) with the P10 note on the load line | done (`66ea8542b4`; `runtime/platform/src/lock.cpp`, `lock.hpp`; CMake `saguaro_platform_lock` at `CMakeLists.txt:302-306`) |
| 2 | `memory_mode: dedicated` (settings): at load lock the guarantee's host share + expert RAM tier (HostArena all-at-load), back the device share into the Ledger pool, then CHECK `VmLck` AND `VmPin` >= plan (ROCm: `VmPin`), VRAM backed == plan; failure behaviour per the plan's UPDATE (item 5) | done (`21f9e856ee`; `engines/qfn/include/strata/core/memory_modes.hpp`, `engines/qfn/src/program/generate.cpp:8288-8416`, `engines/qfn/src/core/layer.cpp`; the failure behaviour is item 5's, not the pre-UPDATE stop) |
| 3 | Dedicated: the foreign-pressure thread is not started; own give-way between our own owners uses `Ledger::retag`, never unpin; shared stays the default | done (`855e681e83`; gates at `generate.cpp:16907`, `18567`, `24488`; `memory_modes.hpp:171-174` `retag_give`) |
| 4 | Tests: lock success, partial lock -> stop with numbers, forced/failed -> shared, ROCm `VmPin` rule, retag-only give; run ONLY the new tests + `mem_ledger_test`; REPORT with "Rules checked" + CB2 mangonel steps; don't touch setup's OS prep (P11) | done (`fcce94edbb` tests, reworked by `b9b29c71b8`; `dfc0cf26d2` report; re-run by this review, all pass - see "Tests run by this review") |
| 5 | UPDATE (Ken 12-17, D-041): "there is NO force_config. A failed dedicated pin continues on SHARED with a loud load line + /metrics `saguaro_pin_failed` (p3-force does the reporting); do not add or read force_config here." | done **in code** (`b9b29c71b8`; `memory_modes.hpp:110-141`, `generate.cpp:8386-8399` - `force_config` is not read on the pin path, a failed pin continues shared, the loud line + `pin_failed=1` fact). Two follow-ons are outstanding and are the manager's: the SPEC/DECISIONS ratification (**F1 - the FIX-FIRST gate**) and the `saguaro_pin_failed` counter division (**F2**, confirm with Ken) |

## Findings

### F1 (FIX-FIRST gate - manager ratification required; NOT a code defect) - the code now contradicts the committed SPEC/DECISIONS, and the UPDATE (D-041) is ratified nowhere

Detail and evidence in "Why FIX-FIRST" above. The code (`memory_modes.hpp:110-121` `dedicated_verdict`:
pin failed -> `shared` + `pin_failed`, no stop arm; `generate.cpp:8386-8399`: the `pin_failed` branch emits
the WARNING + `INFO memory_mode=shared pin_failed=1 ...` and continues, `dedicated_run` stays false) does the
opposite of `ref/SPEC-saguaro.md:59` (MEM-11), `ref/SPEC-saguaro.md:42` (CTX-7) and `ref/DECISIONS.md:34`
(D-020), all of which still say a failed pin **stops** and `force_config` is the only way past. The UPDATE
that authorises the new behaviour is not in `ref/DECISIONS.md` (0 hits for D-041) and the SPEC rows are
unamended; the UPDATE itself lives only in the gitignored, history-less `PLAN-p3-memory-modes.md`.

**Action (manager/Ken, no code change):** ratify D-041 - amend `ref/SPEC-saguaro.md`'s MEM-11 and CTX-7 rows
and `ref/DECISIONS.md` (amend D-020's pin clause; add a D-041 row) to the UPDATE's behaviour (a failed
dedicated pin continues SHARED with a loud line + the `pin_failed` fact; no `force_config` on the pin path) -
so the committed docs, the plan and the code agree on one behaviour. If instead Ken intends the committed
SPEC/D-020 to stand, then the code (and this branch's item 5) must be reverted to the stop/force_config
behaviour. Either way the tree must not carry code that contradicts its committed spec. The first review's
criterion ("do not merge until the plan/SPEC and the code agree") is the bar; it is not yet met.

### F2 (open question - confirm with Ken) - the `/metrics saguaro_pin_failed` counter: source fact delivered, named counter left to p3-force

The UPDATE names "+ /metrics `saguaro_pin_failed` (p3-force does the reporting)". This branch delivers the
loud line (`generate.cpp:8394-8395`) and the `pin_failed=1` INFO fact (`generate.cpp:8398`), which rides the
server's existing generic key=value ingestion (`serve/server.py:1886-1891`) and reaches the metrics spread
(`serve/server.py:7026`) - so the failure is machine-readable today. The **named** `/metrics` counter
`saguaro_pin_failed` is left to p3-force (FIX-REPORT's reading of the parenthetical; the first review left it
open: "confirm with Ken"). This is a reasonable reading, but the UPDATE is ambiguous about whether this job
emits the named counter or only its source fact. **Confirm with Ken:** if this job must emit
`saguaro_pin_failed`, it is not done here; if p3-force owns the counter (as the parenthetical reads), this is
complete. Flagged so it is a conscious decision, not an oversight.

### F3 (nit, cosmetic) - stale include comment

`engines/qfn/src/program/generate.cpp:69` (the `memory_modes.hpp` include) still describes "the pin's
**stop/forced** verdict" - the pre-F1 behaviour. After F1 the verdict is `pin_failed` (no stop, no forced).
The comment is stale; cosmetic only, no behaviour impact. Worth a one-word fix when the file is next touched.

### Note (not a finding) - REPORT-p3-memory-modes.md is the pre-UPDATE record

`REPORT-p3-memory-modes.md` describes the force_config/stop behaviour and CB2 steps 2/4 that this branch no
longer has; FIX-REPORT.md explicitly supersedes those passages. Left unamended as the coder's record, which is
fine - the manager should read FIX-REPORT.md as the current state, not the original REPORT's CTX-7/D-020/CB2
sections.

## Checks that passed (evidence - the code itself is sound)

- **The UPDATE is correctly implemented**: `force_config` is not read on the pin path (the only
  `force_config` mentions in `generate.cpp` are comments at `:1068`, `:4092`, `:5557`, `:8284`, `:8384`; the
  schema key itself stays elsewhere as p3-force's hook, which the UPDATE permits - "do not add or read
  force_config **here**"). `dedicated_verdict` (`memory_modes.hpp:110-121`) has no stop arm and no
  force parameter; the `pin_failed` branch (`generate.cpp:8388-8399`) continues shared with `dedicated_run`
  left false (so shared mode's give-way gates stand), and `dedicated_run = true` only on success
  (`generate.cpp:8401`). `ForceState`/`force_state_of`/`forced_line` are gone; `pin_failed_line`
  (`memory_modes.hpp:136-141`) is the loud line.
- **Feature OFF (shared) unchanged**: the dedicated step is inside `if (o.settings.memory_mode == "dedicated")`
  (`generate.cpp:8288`; the mode defaults to shared, `memory_modes.hpp:52-54`); the settings-read dedicated
  block is gated the same way (`generate.cpp:4107-4116`); `dedicated_run` is false unless the dedicated check
  passes (`generate.cpp:8234`, `8401`), so the give-way gates' added `!dedicated_run`
  (`generate.cpp:16907`, `18567`, `24488`) is true when OFF - behaviour-identical to the base; the HostArena's
  dedicated flag defaults false; `probe_ttm_pinned_limit` is a behaviour-preserving extraction (`probe_host_facts`
  still sets `facts.ttm_pinned_limit_bytes` through it, `generate.cpp:3426`). The shared path is unchanged.
- **Fixes F2-F5 verified**: F2 - `host_arena()`'s first-use init is restored to `std::call_once`
  (`layer.cpp:1297-1318`), so the base's magic-static guarantee is back (no data race / double creation if a
  later job moves the first ensure off the main thread); `host_arena_set_dedicated` (`layer.cpp:1327-1332`)
  is called at load before first use, so its bare `g_arena_ptr` read is race-free by contract. F3 - the
  lock library's two unsynchronised globals carry load-time-single-threaded comments (`lock.cpp:257-259`,
  `302-304`). F4 - `pin_failure_line`'s Linux arm no longer blames RAM/cgroup when the failing figure is
  `VmPin`; it names the DMA-registration refusal and is limit-independent for that arm (`lock.cpp:200-208`),
  while the `VmLck`-short arms keep the plan's ERR-12 example to the digit. F5 - the device-share loop ends
  with `cudaSetDevice(primary_device)` (`generate.cpp:8335`).
- **Locks/threads/stdout**: no nested acquire of a non-reentrant lock and no new mutex in the diff;
  dedicated mode starts no new thread (the pressure thread is gated off, `generate.cpp:24488`); the new
  `protocol_printf` lines follow the existing line-oriented pattern (no stdout interleaving change).
- **Generated file**: `serve/qfn_engine.py` and `serve/server.py` are **not** in the diff. The new INFO lines
  ride the server's existing generic key=value INFO ingestion (`serve/server.py:1886-1891`) - no server
  change, as the report claims.
- **Tests really exercise the change**: `lock_test` runs the real library against the plan's fake seams and
  pins the plan's ERR-12 example to the digit (`lock_test.cpp:249-250`) and the ROCm `VmPin`-only rule;
  `memory_modes_test` runs the real planner over the paul fixtures and pins the verdict (failed pin -> shared
  + `pin_failed` + the numbers), the loud line's content (incl. **no FORCED**, `memory_modes_test.cpp:170-171`)
  and the retag-only rule with a free-counter on the fake backend (nothing unpins). The engine's dedicated
  wiring in `generate.cpp` is GPU-gated and not CPU-unit-testable - correctly listed as the manager's work.
- **No secrets, no paths outside the repo** in the diff (the scan's only hits are the FIX-REPORT's own prose
  and a `kv_bytes_per_token` test constant); setup's OS preparation untouched (P11).
- **Commits**: one per numbered step (`66ea8542b4`, `21f9e856ee`, `855e681e83`, `fcce94edbb`) + the report
  (`dfc0cf26d2`) + the review (`2e191e4120`) + one per finding (`b9b29c71b8`, `9114bce2a8`, `f60490274b`,
  `3bece6fc4e`, `8fdc0fce81`) + FIX-REPORT (`c648ac8669`); named-path adds, no Co-Authored-By / Claude-Session
  / Assisted-by trailer lines.

## Tests run by this review (the plan's three, one at a time, CPU only, `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR` under `scratch/`)

- `lock_test` - rebuilt (`scratch/build`, ninja: no work to do - the tree reflects HEAD), ctest **Passed**,
  direct run `lock_test: 67 checks OK` (65 pre-F4 + F4's 2).
- `mem_ledger_test` - rebuilt, ctest **Passed**, direct run `mem_ledger_test: 150 checks OK` (the file is
  unchanged; the plan names it beside the new tests).
- `memory_modes_test` - rebuilt (`scratch/build-qfn`), ctest **Passed**, direct run
  `memory_modes_test: 47 checks OK` (49 pre-F1; the two ForceState/forced-line checks went with the removed
  API, the verdict block 5 -> 3, the lines block reworked to pin `pin_failed_line` incl. the no-FORCED check).

No test module beyond the plan's three ran. No assertion was weakened and nothing flipped from answering to
refusing (F1's rework removes checks that pinned removed API - the review names the rework itself).

## GPU tests owed to the manager (none run here - no GPU, no engine build, no `nvidia-smi`)

As listed in REPORT/FIX-REPORT and confirmed not run: the engine's CUDA build (the `strata` target with
`lock.cpp` + the dedicated wiring) and its ctest under a GPU toolkit; the HIP build (the ROCm arm of
`engine_lock_ops`, the `VmPin`-only check, the TTM refusal path); the Metal build (the wired-limit arm + the
P10 note); the Windows build (the `VirtualLock` arm is compile-only, never compiled on this tree); the
real-mlock load on a box with `LimitMEMLOCK=infinity`; and the CB2 mangonel steps - the FIX-REPORT's reworked
list (step 2: a failed pin **continues shared**, loudly - no exit 1; step 4: the `force_config` arm is gone),
which are the right expectations for the UPDATE but should be re-checked once F1's ratification lands.

## Run discipline

Read-only review: no code edited, only `REVIEW-RESULT.md` written (and committed by named path, never
`git add -A`). No GPU anywhere (no CUDA/HIP test binary, no engine build, no `nvidia-smi`); the three
plan-named test modules ran, one at a time, CPU only. Stayed inside the worktree (relative paths only; the
one `../../../` read that resolved outside was refused and not retried). Temp files and logs under
`scratch/`. No `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked.