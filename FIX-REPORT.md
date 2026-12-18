# FIX-REPORT.md - p3-memory-modes: the review findings, fixed

Round 2 (this round): the re-review `REVIEW-RESULT.md` (commit `4ea72a4ce1`, diff `90e6c05592..HEAD`) -
verdict FIX-FIRST on one item (F1, the doc-consistency gate) + one open question (F2) + one cosmetic
nit (F3) + one note. The round-1 record (the first review's F1-F5, commit `c648ac8669`) is kept at the
foot of this file.

## Round 2 at a glance

| finding | resolution | commit / state |
|---------|------------|----------------|
| F1 (FIX-FIRST gate) - the code contradicts the committed SPEC/DECISIONS, and D-041 is ratified nowhere in version control | RESOLVED - the ratification exists in version control (`dda06010ee`), and this branch's working tree now carries that exact ratified text | `dda06010ee` (committed on `saguaro/q1-p3-force`, reachable from `q1-int-p3c`); this worktree's `ref/` trio aligned byte-identical (hash-verified), deliberately left untracked here - see F1 |
| F2 (open question) - the `/metrics saguaro_pin_failed` counter division | CONFIRMED RESOLVED - no code change (why not, below) | the ratified D-041 (`dda06010ee`) + p3-force's server commit `1bbced4f98` (`saguaro_pin_failed` from the INFO `pin_failed=` fact) |
| F3 (nit) - the stale include comment `generate.cpp:69` ("stop/forced verdict") | FIXED | `ceba819978` |
| Note - `REPORT-p3-memory-modes.md` is the pre-UPDATE record | left as-is (the review: "fine") | - |

## F1 (FIX-FIRST gate) - the doc-consistency gap: RESOLVED

**The finding** (the review's own words): the code (since `b9b29c71b8`) does the opposite of what the
committed `ref/SPEC-saguaro.md` MEM-11 (:59) / CTX-7 (:42) and `ref/DECISIONS.md` D-020 (:34) say -
those still say a failed pin STOPS and `force_config` is the only way past - and the UPDATE that
authorises the new behaviour (D-041, Ken 12-17) is "ratified nowhere in version control". The review's
action: ratify D-041 into the SPEC/DECISIONS (amend D-020's pin clause; add a D-041 row) - "a doc
ratification, not a code change - the coder's work needs no rework".

**What I found while fixing it**: the ratification already exists, in version control - commit
`dda06010ee` ("p3-force UPDATE 1 reconciliation (Ken 12-17, D-041)", 2026-12-17 18:37:57 -0800, i.e.
109 s AFTER the review commit `4ea72a4ce1` at 18:36:08 - the review could not have seen it), on
`saguaro/q1-p3-force` (whose tip still tracks the trio, byte-identical to `dda06010ee`) and reachable
from `q1-int-p3c`. It carries exactly what the review's action asked for, and more:

- `ref/DECISIONS.md` gains the Ken-signed **D-041 row** (force_config WITHDRAWN - "a failed pin
  continues on SHARED, never dedicated - D-020's rule stands, the force way past it does not";
  `/metrics` says `saguaro_overallocated` / `saguaro_overallocation_shortfall_bytes{where}` /
  `saguaro_pin_failed`; "force_config is deleted wherever it exists; a config still naming it gets one
  warning and is otherwise ignored"), and D-019 / D-020 / D-033's force_config halves are noted
  superseded in place (the D-015 pattern - the same house pattern the review's action prescribed).
- `ref/SPEC-saguaro.md`: **CTX-7** becomes "Over-allocation is reported, never refused" (the force
  design withdrawn, no `force_config` setting, a failed dedicated pin always continues on shared);
  **MEM-11**'s failed-pin clause becomes "A failed pin is reported (`PIN FAILED: ... running shared`,
  `pin_failed`) and the load continues on shared, never dedicated (D-020, as amended by D-041)";
  OBS-3/OBS-4/SCHED-9a/MEM-5/VER-4's FORCED mentions follow.
- `ref/ARCH-saguaro.md`: 5.2a becomes over-allocation reporting (its formula now reads "a failed pin
  continues shared"); 5.7's pin-failure paragraph becomes "the load does NOT stop - a failed dedicated
  pin continues on SHARED ... (The force_config way past it is withdrawn with the setting - D-041.)".
- The trio was force-added past the shared info/exclude's `ref/` rule with named paths (the house way,
  `4928e72ec7`'s pattern; "the rest of ref/ stays out as it was").

**The ratified text matches this branch's code line for line** (re-checked first-hand): MEM-11's
"reported ... the load continues on shared, never dedicated" == `generate.cpp:8386-8399` (the loud
WARNING line + `INFO memory_mode=shared pin_failed=1 short_by=... short_where=...`, `dedicated_run`
stays false so shared's give-way gates stand); ARCH 5.7's "the force_config way past it is withdrawn"
== no `force_config` read on the pin path (`memory_modes.hpp:110-121` has no stop arm and no force
parameter); D-041's "`/metrics` says ... `saguaro_pin_failed`" == p3-force's server half
(`1bbced4f98`), fed by this branch's INFO `pin_failed=` fact. The review's merge criterion ("do not
merge until the plan/SPEC and the code agree on one behaviour") is met: the ratified docs + this
branch's plan (its closing UPDATE) + this branch's code all say one thing.

**What I changed on this branch**: the working-tree copies of `ref/SPEC-saguaro.md`,
`ref/DECISIONS.md`, `ref/ARCH-saguaro.md` are now **byte-identical to `dda06010ee`'s** (verified:
`git hash-object ref/<file>` == `git rev-parse dda06010ee:ref/<file>` for all three). Disclosure: I
first drafted the row amendments directly (the review's prescribed edits); on finding the committed
ratification I replaced those drafts with the canonical content, so the tree carries ONE ratified
wording and not a rival one - a rival wording would add/add-conflict with the integration side at
merge and recreate exactly the doc/code drift the gate exists to catch.

**Why the trio stays UNTRACKED on this branch** (a decision, not an oversight): `ref/` is on the
shared info/exclude (rule `ref/`), and `q1-int-p3c`'s committed tree does NOT track the trio - all
three of its merges (`4c1f9d2f27` p3-force, `cbf6af4a92` this branch, `126b527898` vision-loan) carry
no `ref/` entries; the integration line deliberately keeps ref/ out (the files live on in p3-force's
tip and in the history). Force-adding the trio here would re-introduce files the integration keeps
out at the next merge and fight that policy. The review's bar was "ratified nowhere in version
control" - that is no longer true: it is ratified, committed, and reachable (`git show dda06010ee
--stat`; `git show saguaro/q1-p3-force:ref/DECISIONS.md | grep D-041`). This branch's tree is
self-consistent for any reader: the on-disk docs are the ratified ones, and the code implements them.

**Parse check**: `tools/spec/trace.py --check` - ok, 129 rules, 129 DECIDED, 0 PROPOSED; D-041 now
traces (e.g. VER-4 -> D-041). The ratified SPEC parses against this branch's `spec.lock` unchanged
(`dda06010ee` touched only the three ref files; rule ids unchanged; CTX-7 / MEM-11 / ERR-12 remain
`pending: P3` in the lock).

**Residual stale spots IN THE RATIFIED DOCS themselves** (pre-existing in `dda06010ee` / p3-force's
tip - not introduced here, and not fixed here because amending them on this branch would re-diverge
from the canonical text; noted for the manager's next doc reconciliation):
1. `ref/SPEC-saguaro.md`'s ERR-12 row (line 183) still lists "MEM-11 pin failure (unless forced)"
   among the load-stops triggers - under D-041 a failed pin no longer stops (the loud line is in
   ERR-12's shape, but the load goes on).
2. `ref/SPEC-saguaro.md` line 307 (the round-2 required-tests list) still reads "A failed pin stops
   the load; forced continues shared (r2-Q3)" - historical naming; `dda06010ee` left the historical
   plan records as written ("they are records of what was decided when"), the same call.
3. `ref/ARCH-saguaro.md` 5.7's load-check table cell still ends "else stop with numbers and the fix"
   while the pin-failure paragraph directly below it says the load does NOT stop.

## F2 (open question) - the `saguaro_pin_failed` division: CONFIRMED - no code change (why not)

The review left it open - does this job emit the named `/metrics` counter `saguaro_pin_failed`, or
only its source fact? "Confirm with Ken." Unattended, decided - and the repo has since confirmed it:
the ratified D-041 (`dda06010ee`) names `/metrics` `saguaro_pin_failed` as p3-force's reporting, and
p3-force's server commit `1bbced4f98` implements exactly that (`saguaro_pin_failed 1` from the
engine's INFO `pin_failed=` fact; `/health` `pin_failed: true`; "qfn_engine.py and serve/web/
0-line diffs" - the generic ingestion carries it). So the division the review called "a reasonable
reading" is the committed one: **this branch delivers the source fact** - the loud line
(`generate.cpp:8394-8395`) and `INFO memory_mode=shared pin_failed=1 short_by=... short_where=...`
(`generate.cpp:8398`), riding the server's existing generic key=value ingestion
(`serve/server.py:1886-1891`) - **and p3-force owns the named counter**. Building the counter here
would duplicate p3-force's committed surface. Flagged so it stays a conscious decision, not an
oversight (the review's request): if Ken intended THIS job to emit the named counter, it is not done
here - but both the UPDATE's parenthetical ("p3-force does the reporting") and p3-force's landed
server code say otherwise.

## F3 (nit) - the stale include comment: FIXED (`ceba819978`)

`engines/qfn/src/program/generate.cpp:69`'s `memory_modes.hpp` include comment still described the
pre-UPDATE behaviour ("the pin's stop/forced verdict"). It now reads "the pin's verdict (ok ->
dedicated; failed -> pin_failed: the load continues shared, D-041)" and cites D-041 beside
MEM-11/CTX-7/D-008/D-020 - matching `memory_modes.hpp`'s own header (which already carried D-041)
and the ratified SPEC/ARCH. Comment-only: the diff is that one line, no code token touched;
`generate.cpp` syntax-checked rc 0 (`c++20 -fsyntax-only`, the scratch stub `cuda_runtime.h` + the
engine/runtime/src include roots - the int-p3b review's method; log `scratch/fix2-syn-f3.log`).

## Note - `REPORT-p3-memory-modes.md`: left as-is

The review: the pre-UPDATE record is "fine - the manager should read FIX-REPORT.md as the current
state". This report is that current state for the pin-path behaviour; the original REPORT's
CTX-7 / D-020 / CB2 sections stay superseded (as they were after round 1). `P3-BREAKDOWN.md`'s
p3-memory-modes row ("pin failure stops; forced continues shared") is likewise left as written -
`dda06010ee` made the same call for the historical plan records.

## Tests (CPU only, the plan's modules only, one at a time, `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR` under `scratch/`)

Re-run after this round's changes (one comment line + untracked docs; no test module's input
changed; both build dirs rebuilt clean first):

- `lock_test` - `scratch/build`: **Passed, `lock_test: 67 checks OK`** (the review's count).
- `mem_ledger_test` - `scratch/build`: **Passed, `mem_ledger_test: 150 checks OK`** (file unchanged
  since; the review's count).
- `memory_modes_test` - `scratch/build-qfn`: **Passed, `memory_modes_test: 47 checks OK`** (the
  review's count).

No test module beyond the plan's three ran. No assertion was weakened; nothing flipped from
answering to refusing. `tools/spec/trace.py --check` ok (129 DECIDED, 0 PROPOSED).

## GPU tests owed to the manager (none run here - no GPU, no engine build, no `nvidia-smi`)

Carried from round 1, with the CB2 expectations now the ratified ones (`dda06010ee`'s D-041):

- **The engine's CUDA build** (the `strata` target with `lock.cpp` + the dedicated wiring): compile +
  link, and the engine's ctest with `memory_modes_test` under a GPU toolkit.
- **The HIP build** (mortar / the gfx cards): `engine_lock_ops`'s ROCm arm, the VmPin-only pin
  check, the TTM refusal path, the HostArena's dedicated all-at-load on the TTM-capped backend, the
  bounce-ring interaction past it.
- **The Metal build** (macOS): the wired-limit check arm + the P10 note on the load line.
- **The Windows build**: the `VirtualLock` / `SetProcessWorkingSetSizeEx` arm - compile-only on this
  tree (never compiled here).
- **The real-mlock load** on a box with `LimitMEMLOCK=infinity`, and a real registration refusal
  (round 1's F4 arm) if the box can produce one.
- **CB2 mangonel steps** (test configs only, never the gate, never production):
  1. Build the engine on mangonel + the manager's usual CB2 smoke first (the shared path must not move).
  2. **A failed pin continues shared - it does NOT stop**: a dedicated test config run as a user whose
     `RLIMIT_MEMLOCK` is under the plan's host lock (the default 8 MiB does it). Expected: the load
     goes on - the loud line (the pin's numbers + the fix + "the load continues SHARED"),
     `INFO memory_mode=shared pin_failed=1 short_by=... short_where=...`, READY, and a chat round
     trip on shared mode's responses. (The ratified docs name the load line's shape "PIN FAILED: ...
     running shared" - this engine's line carries the same facts; the exact wording is the engine's,
     pinned by `memory_modes_test`. The old exit-1 / no-READY expectation is D-020's stop, superseded
     by D-041.)
  3. **The fix arm**: `LimitMEMLOCK=infinity` (or `./saguaro.sh --setup`), the same dedicated
     config: the dedicated load line, `INFO memory_mode=dedicated locked_bytes=...
     vram_backed_bytes=...`, VmLck/VmPin at or over the plan, READY, a chat round trip.
  4. **The force_config arm is gone**: a config still carrying `"force_config": true` is not read by
     the dedicated step. (On THIS branch the schema key still parses - p3-force's withdrawal of the
     key itself, `2da64ba750`, lands with p3-force's merge, where a config naming it gets one warning
     and is ignored.) The run behaves as step 2.
  5. **Shared default unchanged**: a config with no `memory_mode` behaves as 1.3.x - no lock, no
     check, no `INFO memory_mode=` line.
  6. The retag-only give arm still needs the broker wiring (p3-grow-path) - not testable on this
     base; the mechanism stays pinned by `memory_modes_test`.
- **Integration note**: `q1-int-p3c` already carries this branch through `c648ac8669` (round 1's
  FIX-REPORT); it does NOT carry the round-2 review (`4ea72a4ce1`), the F3 fix (`ceba819978`) or this
  report - a re-merge of this branch is owed. The re-merge is ref/-clean by construction: this branch
  tracks no `ref/` files, and the integration's committed tree tracks none either.

## Left as-is (decided, not overlooked)

- The trio's tracking state on this branch: untracked, as the exclusion rule and the integration's
  committed state have it (F1 above).
- The three residual stale spots in the ratified docs (F1's numbered list): the canonical text's own;
  left for the manager's next doc reconciliation - amending them here would re-diverge from
  `dda06010ee`.
- `REPORT-p3-memory-modes.md` + `P3-BREAKDOWN.md`'s p3-memory-modes row: historical records, left as
  written (`dda06010ee`'s call for the plan records).
- Round 1's open questions 1, 2, 4, 6 (the lock arena vs the live copies, the process-wide figures,
  the held device-share reserve, the Windows compile): unchanged by this round. Round 1's open
  question 3 is moot (`ForceState` removed; p3-force defines the plan-result fields, and this
  branch's `pin_failed=1` is the fact its `saguaro_pin_failed` row reports on - now committed).
- `serve/qfn_engine.py` never touched (never needed - the INFO lines ride the server's existing
  generic ingestion; `serve/server.py` unchanged; p3-force's `1bbced4f98` confirms the driver needs
  no change for the new facts). Setup's OS preparation untouched (P11).

## Run discipline

No GPU anywhere (no CUDA/HIP test binary, no engine build, no `nvidia-smi`); all file operations
inside the worktree, relative paths only (git's own plumbing references the common dir - never read,
listed or written by me directly); temp files and logs under `scratch/`; committed after each fix
(named-path `git add`, never `git add -A`); the `ref/` trio deliberately NOT committed on this branch
(the exclusion rule + the integration's committed state - the ratification is `dda06010ee`'s, cited
above); no Co-Authored-By / Claude-Session / Assisted-by lines; no sub-agents; no questions asked;
ran ONLY the test modules the plan names (`lock_test`, `mem_ledger_test`, `memory_modes_test`), one
at a time, CPU only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; `serve/qfn_engine.py` never
touched.

---

# Round 1 record (the first review's findings, fixed - commit `c648ac8669`)

Review: `REVIEW-RESULT.md` (commit `2e191e4120`, diff `90e6c05592..dfc0cf26d2` + the review) against
`PLAN-p3-memory-modes.md` incl. its closing UPDATE (Ken 12-17, D-041) and `REPORT-p3-memory-modes.md`.
Verdict FIX-FIRST on one item (F1, the missing UPDATE) + one medium (F2) + three nits (F3, F4, F5).
**Every finding is fixed**; five commits, one per finding:

| finding | commit | files |
|---------|--------|-------|
| F1 (FIX-FIRST) - UPDATE D-041 not implemented | `b9b29c71b8` | `engines/qfn/include/strata/core/memory_modes.hpp`, `engines/qfn/src/program/generate.cpp`, `engines/qfn/src/core/memory_modes_test.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp`, `engines/qfn/CMakeLists.txt` |
| F2 (medium) - `host_arena()` lost its thread-safe first-use init | `9114bce2a8` | `engines/qfn/src/core/layer.cpp` |
| F3 (nit) - unsynchronised load-time globals undocumented | `f60490274b` | `runtime/platform/src/lock.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp` |
| F4 (nit) - misleading fix line on the VmPin-short arm | `3bece6fc4e` | `runtime/platform/src/lock.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp`, `runtime/platform/tests/lock_test.cpp` |
| F5 (nit, informational) - device-share loop leaves the CUDA device on the last card | `8fdc0fce81` | `engines/qfn/src/program/generate.cpp` |

## F1 (blocking, plan conformance) - the UPDATE (D-041) is now implemented: FIXED

The plan's closing UPDATE binds: *"there is NO force_config. A failed dedicated pin continues on SHARED
with a loud load line + /metrics saguaro_pin_failed (p3-force does the reporting); do not add or read
force_config here."* The delivered code did the opposite (read `o.settings.force_config`, stopped with
ERR-12 `config_invalid` + exit 1 on a failed pin, continued shared only under `force_config`, labelled
FORCED). The rework follows the review's own sketch:

- **`memory_modes.hpp`**: `dedicated_verdict` loses the `force_config` parameter and the stop arm -
  `ModeVerdict` is now `{mode, pin_failed, short_by, short_where}`: pin ok -> dedicated; pin failed ->
  **shared, `pin_failed`**, no stop path exists. `ForceState` / `force_state_of` / `forced_line` are
  **removed** (the FORCED label and p3-force's ARCH 5.2a reporting fields were force_config's machinery;
  D-041's parenthetical assigns the reporting to p3-force, which will define the fields on the plan
  result itself). `pin_failed_line(v, pin_line)` replaces `forced_line` - the loud line: the pin's
  numbers and the fix (lock.hpp's `pin_failure_line`), the shortfall, and "the load continues SHARED";
  no FORCED label. The header's THE FAILED PIN block and the verdict/lines comments carry D-041.
- **`generate.cpp`**: the dedicated step **no longer reads `o.settings.force_config`** (the only read
  on this path; the settings schema's `force_config` key itself stays - it is p3-force's hook, and
  setup/gate/tooling still write and validate it). The stop arm (`ERR config_invalid` + `return 1`) is
  replaced by the loud continuation: `saguaro generate: WARNING: the dedicated pin failed: <pin_line> -
  short <X> GiB <where>; the load continues SHARED (...)` on stderr, and on the protocol
  `INFO memory_mode=shared pin_failed=1 short_by=<n> short_where=<w>`. `dedicated_run` stays false on
  the failed pin (the give-way gates of step 3 stand - shared mode's responses), the locked/backed
  bytes stand (nothing silently given back). The dedicated success INFO line drops the now-dead
  `forced=0` key (`INFO memory_mode=dedicated locked_bytes=... vram_backed_bytes=...`; no consumer of
  `forced` exists anywhere in serve/). Comments aligned (the dedicated-step block, the settings-read
  comment: "force_config is not read here - it stays a p3-force hook").
- **`lock.hpp` + `engines/qfn/CMakeLists.txt`**: the two comments that described the stop/FORCED
  behaviour now describe D-041's.
- **`memory_modes_test.cpp`** reworked per the review's note: the verdict block is three checks (pin
  holds -> dedicated; failed pin -> shared + `pin_failed` + the numbers; no stop arm exists to test)
  and the lines block pins `pin_failed_line` (leads with the failed pin, carries the fix and the
  shortfall, says the load continues SHARED, no FORCED). The plan's "forced -> shared" test seat is
  now "failed pin -> shared" - the behaviour the UPDATE names.

**The `saguaro_pin_failed` decision** (the review left it open: "emitted here or explicitly left to
p3-force - confirm with Ken"; unattended, so decided here): the UPDATE's parenthetical reads as
p3-force's, so the `/metrics` counter named `saguaro_pin_failed` is **left to p3-force**; what this
job delivers is its source - the `pin_failed=1` INFO fact, which rides the server's existing generic
key=value ingestion (`serve/server.py:1886-1891`) and already reaches `/metrics` through the generic
spread of `engine.info` (`serve/server.py:7026`). p3-force's row then names the counter officially.
This is the conservative reading: the failure is reported loudly and is machine-readable today, and
no p3-force reporting surface is built here. (Round 2: confirmed - `dda06010ee`'s D-041 + p3-force's
`1bbced4f98` implement exactly this division.)

**Not done here (the manager's, per the review's timing note)**: `ref/SPEC-saguaro.md`'s MEM-11 and
CTX-7 rows and `ref/DECISIONS.md` still carry the pre-UPDATE force_config behaviour (D-041 is not in
DECISIONS.md yet). The plan file's UPDATE is the later word and the brief makes plan conformance
binding, so the code was reworked to the UPDATE; the SPEC/DECISIONS amendment is a doc decision for
the manager/Ken. The review's "do not merge until the plan/SPEC and the code agree on one behaviour"
stands: the code now agrees with the PLAN; the SPEC needs its two rows amended to match.
(Round 2: done - `dda06010ee` ratified D-041 into the trio; this branch's tree aligned to it.)

## F2 (medium) - `host_arena()` thread-safe first-use init: FIXED

`engines/qfn/src/core/layer.cpp`: the bare `if (g_arena_ptr == nullptr) { ... }` check-then-create is
restored to a thread-safe first-use init - `static std::once_flag` + `std::call_once` around the
original construction (the dedicated flag and the TTM limit are still read inside the init, and
`g_arena_ptr` stays the handle `host_arena_set_dedicated`'s already-exists check reads, so the
"mode fixed at first use" semantics are unchanged). p3-mem-thread-pregrow / p3-grow-path moving the
first ensure off the main thread can no longer turn it into a data race / double creation. The
review's alternative (an explicit first-use-on-main-thread assertion) was not taken - call_once makes
the guarantee unconditional instead of conditional on a debug build.

## F3 (low) - unsynchronised load-time globals: FIXED (comments)

`runtime/platform/src/lock.cpp`: one-line comments on `aligned_maps()`' side map and
`windows_locked_total()` - both unsynchronised by design, the library's contract is load-time
single-threaded use; a future multi-threaded caller must serialise. `lock.hpp`'s `LockArena` class
note carries the same sentence (the header is where a caller looks). No behaviour change.

## F4 (low) - the misleading fix line on the VmPin arm: FIXED

`runtime/platform/src/lock.cpp` `pin_failure_line`'s Linux arm: when the failing figure is `VmPin`
(the review's case - mlock succeeded, `cudaHostRegister` refused, rlimit over the ask), the line no
longer blames the box's RAM or the cgroup's memory cap; it now says the locked pages never became
pinned bytes - the DMA registration refused them (cudaHostRegister, or the driver's pinned-memory
ceiling: ROCm's TTM limit) - and points at the driver/dmesg, noting LimitMEMLOCK is not the binding
figure for that arm (the rlimit gates the mlock, so the arm's verdict is limit-independent at any
limit). The text covers the ROCm arm's TTM refusal too (the old limit-led lines misnamed that case
as well). The `VmLck`-short arms are untouched: the plan's ERR-12 example to the digit, the
unlimited-limit cgroup/RAM arm and the sufficient-limit RAM arm keep their exact lines. `lock.hpp`'s
doc comment follows. `lock_test.cpp` pins the review's case (+2 checks): the registration refusal
fails on VmPin, and its line under a sufficient limit names the registration and not `memory.max`.

## F5 (low, informational) - the device left on the last card: FIXED (cheap)

`engines/qfn/src/program/generate.cpp`: the dedicated step's device-share loop now ends with
`cudaSetDevice(primary_device)` under the same non-Metal guard as the loop's per-card pick, so the
rest of the load sees the device state it would see without the dedicated step. The review called it
harmless on this base; it is now harmless by construction.

## Round 1's tests (CPU only, the plan's modules only, one at a time, `TMPDIR` under `scratch/`, `CUDA_VISIBLE_DEVICES=`)

- `memory_modes_test` - built (`scratch/build-qfn`) and run: **Passed, `memory_modes_test: 47 checks OK`**
  (was 49: the two ForceState/forced-line checks went with the removed API; the verdict block 5 -> 3,
  the lines block reworked 3 -> 4 + the 3 dedicated-load checks kept).
- `lock_test` - built (`scratch/build`, warning-free) and run: **Passed, `lock_test: 67 checks OK`**
  (was 65; +2 from F4's pin). The plan's ERR-12 example checks still pass to the digit.
- `mem_ledger_test` - re-run beside them: **Passed, `mem_ledger_test: 150 checks OK`** (file unchanged).
- `generate.cpp` + `layer.cpp` syntax-checked rc 0 after F1/F2/F5 (`g++ -std=c++20 -fsyntax-only`,
  the scratch stub `cuda_runtime.h` + `-DSTRATA_VERSION -DCUDART_VERSION`, the int-p3b review's
  method). No test module beyond the plan's three ran; no assertion was weakened (F1's rework removes
  checks that pinned removed API - the review names the rework itself).