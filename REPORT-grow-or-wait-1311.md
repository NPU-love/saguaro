# REPORT-grow-or-wait-1311 - 1.3.11 hotfix: a running answer must never be ended for memory

The plan's four steps and the CHANGELOG bullet, done and committed per step. The 1.3.10 behaviour: a decoding
batch slot whose K/V could not grow was ended - `slot_end(b, "ram" | "vram")` in `slot_grow_or_end` (and
`slot_yarn` for a YaRN row's VRAM) - and `serve/qfn_engine.py`'s `raise_bad_finish` (QE:384-391) turned that
into `EngineOutOfRam` / `EngineOutOfVram`, a 503 AFTER the answer was already streaming. Ken's binding rule
now holds on this path: a conversation within `--max-context` is never refused for memory - the engine makes
room (the expert cache gives way, idle conversations park) or the answer waits.

No GPU was touched: no CUDA/HIP build or test binary, no engine, no nvidia-smi. The decision is a new pure
header with a CPU test; the wiring in `generate.cpp` is pinned from the source (it compiles only in a GPU
build - this host has no nvcc/ROCm, and the `strata` target builds only under `SAGUARO_ENABLE_CUDA/HIP`);
the driver side is untouched and its refusal tests re-run green.

## Base and the plan's line numbers (disclosed)

This branch (`saguaro/q1-grow-or-wait-1311`) starts at 84a81a62e8 - 1.3.9 + the p40-dense-f32-thresholds work
(the CHANGELOG's `### Saguaro 1.3.11 (unreleased)` heading and VERSION 1.3.11-dev already exist from it; the
bullet goes under that heading, VERSION untouched). The plan's cites are the 1.3.10 release tree's; per its own
convention every site was re-found by symbol here: `slot_grow_or_end` (plan ~G:18590-18625) is
generate.cpp:18182, its end (plan :18624) was :18184 pre-change, and the second "vram" end (plan :18878) is
`slot_yarn`'s, :18430 pre-change (now :18547, the faults' end). The sibling wait-forever-refusal work
(d07d9fa2c3 + 18572c3e34, in this repo's history) is based on release/1.3.x (v1.3.10) - its driver-side bound
lives in the 1.3.10 `_leave_slot` (with `NO_ROOM_WAIT_S`); this branch's `_leave_slot` is the 1.3.9 variant.
The two changes touch different regions (the engine's grow path vs the driver's admission wait); the merge
order into 1.3.11 is the release owner's (open question 1).

## What changed, per step

### Step 1+2 - the wait (commit 4123239f68)

- **New** `engines/qfn/include/strata/program/grow_wait.hpp`: the decision, pure (the idle_reclaim.hpp /
  stall_watch.hpp pattern - generate.cpp passes in what it knows, applies what comes back). `decide()`: a fit
  that is Ready runs, Busy waits, and a memory short (RAM or VRAM) WAITS; `length` (the slot budget - truly at
  `--max-context`'s end) keeps its end (step 2). `kRetryMs` (500): the wait's pace - the pump ticks far faster
  than device work is worth repeating, and the watchdog's beat rides the retry.
- `engines/qfn/src/program/generate.cpp`:
  - `slot_grow_or_end`: the ram/vram `slot_end` is gone. The fit's `ram_reclaim` give-way loop is unchanged
    (idle conversations park - admission's own RAM give-way). The wait branch (a) names the wait in one stderr
    line per episode, refreshed every 30 s while it lasts ("a log line names the wait", step 1), (b) runs the
    settle give-way - `elastic_idle(k, true, b)` on the cards that may give now (`quiet(k)`), the same path
    admissions ride - at the wait's pace, (c) beats the engine's progress (`progress_beat()`) so issue #29's
    watchdog (60 s default) does not end a wait that is working, and (d) returns 2 - the hold the caller at the
    group-start loop already applies: the group holds the slot back, the card comes to rest, the window retries.
    A waiting slot refits at the wait's pace, not every pump tick (`grow_waits` per-slot state); `slot_end`
    clears it, so a slot's wait ends with the slot and a new request in it waits and says so anew.
  - `slot_yarn`: the `"no VRAM for its YaRN RoPE rows"` end becomes the same wait (same state, pace, lines).
    The `SAGUARO_TEST_YARN_REFUSE` hook and a failed move to YaRN (the slot tainted) keep their end: a fault is
    not a wait.
  - The serve loop's no-line branch sleeps 5 ms while a slot waits for room and nothing is in flight, so a long
    wait polls at a pace instead of spinning a core.
- **Step 2's enumeration - every `slot_end` caller with ram/vram** (file:line, this tree at the step's commit;
  the final tree's numbers follow the tables below): `slot_grow_or_end`'s end (changed to the wait; the
  impossible-RAM "ram" end returns in step 3), `slot_yarn`'s (changed to the wait for the memory short; the
  faults keep it), `end_slots_vram` (generate.cpp:19189 - UNCHANGED, the documented exception: a window that
  found no VRAM on its stage - the window itself, not the K/V grow; the stages before k may have run it, so it
  is not a grow-wait; P3's p3-grow-path / p3-delete-engine-refusals own it). The remaining `slot_end` callers
  are not ram/vram ends: `fl_verdict`/`pm_verdict`'s nonfinite (18795, 18933), cancel (18805) and fin -
  stop/length (18857, 18950), and the two new stopped-wait ends (18198, 18520, below).
- **Step 1 follow-up (commit 62fe4e4c75) - a stopped wait ends at once.** A waiting slot has no window coming
  to process its BSTOP (the window verdict is where a stop is acted on), so a client cancel during a memory
  wait would have hung until the wait resolved - against Ken's rule that running answers finish on stop. Both
  wait paths now end a stopped slot as the window's verdict would: `slot_end(b, "cancel", !sl.lane)` - keep
  for a decoding slot (its state stays a cache), keep=false for a lane slot (the `fl_verdict` precedent).

### Step 3 - the one case a wait can never answer (commit 7fcf930dba)

`grow_wait.hpp` gains the decision's remaining inputs and verdict: `Reclaim` (`ram_reclaim`'s answer),
`others_hold`, `produced`, and `EndMemory`. The rule: a VRAM short is never provably impossible (the card's
free VRAM can come back from outside the engine - another process leaving, the giveway band mapping chunks
back, a settle trimming an idle slot), so it always waits; a RAM short waits while the give-way ran or is
running, or while another conversation holds or runs memory; only **give-way exhausted + nothing else holding
or running + produced == 0** ends - `slot_end(b, "ram", true)` with 1.3.10's own message ("no RAM is left to
pin its context, and no idle conversation is left to give it"), the clear error BEFORE any output (nothing of
the request had streamed). Mid-answer (`produced > 0`) the wait goes on, logged - never a silent end. The
driver-side bound for a wait that can never be answered is wait-forever-refusal's, the same release (open
question 1: that work bounds the ADMISSION wait, `_leave_slot`; a mid-answer engine wait has no driver bound
on this base - Ken's rule takes precedence here, and the flag stands for the release owner).

`generate.cpp`: `slot_grow_or_end` records the `ram_reclaim` loop's answer (its `q == 2` busy path keeps
returning 2 with `ram_short` as before) and gains `room_others_hold(b)` - the room a wait can still be
answered by: another slot active / reading / partial, the slot an admission names (`admit_slot`) or one
`slot_waits` covers (queued, paused, reading, a stop pending), or any slot still holding backed cells (VRAM
ring or host copy past the step). The end branch covers `EndLength` ("length", the budget's end) and
`EndMemory` ("ram") with their 1.3.10 messages.

### Step 4 - tests (commit 81818c2481, plus the stop pin in 62fe4e4c75)

No fake-engine stand-in exists on this base (`models/fake` is the gpu-fake branch's), so the wait path is
pinned the way generate.cpp's pure decisions are pinned in this tree:

- **New** `engines/qfn/src/program/grow_wait_test.cpp` (registered beside `idle_reclaim_test` in
  `engines/qfn/CMakeLists.txt`): `decide()` over every shape - Ready runs, Busy waits, the budget's short ends
  `length`, a VRAM short waits over every give-way / others-hold / produced combination, a RAM short waits
  while the give-way ran or is running or others hold room, mid-answer never ends, and the one `EndMemory`.
- **New** `tools/test_grow_or_wait.py`: the wiring in generate.cpp as the source states it (the
  test_dense_f32_thresholds.py pattern): the decision wired and no ram/vram `slot_end` left in the grow path;
  the wait returns 2, runs `elastic_idle` + `progress_beat` at `kRetryMs`, and names the wait in its log
  lines; `length` keeps its end; `room_others_hold(b)` and `sl.produced` reach `decide()`; slot_yarn's YaRN-row
  memory short waits while its faults keep the end; `end_slots_vram`'s window-failure end is untouched;
  `slot_end` clears a waiting slot's state; the serve loop polls at a pace; a stopped wait ends at once in both
  paths; the header carries the rule.
- `serve/test_qfn_vram_finish.py`: the module docstring records the change - a running answer's BDONE no
  longer says ram/vram for a grow short; what still reaches `raise_bad_finish` is named (end_slots_vram's
  window failure, the impossible-RAM-before-output end, the admission refusals). **No assertion touched** -
  the driver's mapping is unchanged (VER-3: no test weakened).

`serve/qfn_engine.py` is untouched: the driver's handling of the remaining ram/vram sources stands, and the
task's generator rule (edit engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py) is moot - no
QE change was needed, and neither path exists on this base.

### CHANGELOG (commit 325c688f05)

The bullet under the existing `### Saguaro 1.3.11 (unreleased)` heading (the p40 bullet stays on top), no
names. VERSION stays 1.3.11-dev; the heading/VERSION pair serve/test_update.py pins is undisturbed.

## Files

- `engines/qfn/include/strata/program/grow_wait.hpp` (new)
- `engines/qfn/src/program/generate.cpp` (the wait wiring; the decision header included beside
  idle_reclaim.hpp)
- `engines/qfn/src/program/grow_wait_test.cpp` (new) + `engines/qfn/CMakeLists.txt` (registration)
- `tools/test_grow_or_wait.py` (new)
- `serve/test_qfn_vram_finish.py` (docstring only)
- `CHANGELOG.md` (the 1.3.11 bullet)

Commits: 4123239f68 (steps 1+2), 7fcf930dba (step 3), 81818c2481 (step 4), 325c688f05 (CHANGELOG),
62fe4e4c75 (step 1 follow-up: the stopped wait), d980c1964c (the P124e comment at the vram flag, corrected -
step 1 had carried slot_admit_fit's wording there by mistake). Named paths only; no attribution lines; this
report force-added past the shared info/exclude (REPORT-*.md) the house way.

## Tests run and their results (CPU only, one at a time)

| Test | Result |
|---|---|
| `g++ -std=c++20 -Wall -Wextra -Werror -fsyntax-only` over grow_wait.hpp (+ a parse TU) | clean (step 1 and step 3 forms) |
| `grow_wait_test` standalone (g++ -Wall -Wextra -Werror) | "all passed" |
| cmake configure (scratch/build-gw, Ninja, SAGUARO_BUILD_TESTS=ON) + build `grow_wait_test` + `ctest -R ^grow_wait_test$` | Test #87 Passed (1/1) |
| `python -m unittest tools.test_grow_or_wait` | 8 OK, then 9 OK after the stop pin |
| `python -m unittest serve.test_qfn_vram_finish` | 6 OK |
| `python -m unittest serve.test_vram_refusal` | 4 OK |
| `python -m unittest serve.test_batch_admit_fallback` | 12 OK (TMPDIR=scratch) |
| generate.cpp brace/paren balance vs the base commit | equal deltas (the crude counter's +1/+1 artifact is identical at HEAD and after the edits) |

generate.cpp itself cannot be compiled on this host (no nvcc/ROCm; the `strata` target needs a GPU backend) -
the compile is item 1 of the manager's list below. The scratch build dir, logs and parse files stayed under
scratch/ (scratch/build-gw, scratch/gw-cmake.log, scratch/gw_parse.cpp, scratch/gen_head.cpp); nothing was
written outside the worktree; no cd, no git stash, no git add -A.

## GPU work left for the manager

1. **The engine build** (CUDA and HIP) with generate.cpp + grow_wait.hpp: zero errors/warnings - this host
   cannot compile the translation unit.
2. **The card repro the fix is for**: a long conversation whose K/V grow outruns the card's room mid-answer
   (the 1.3.10 shape: BDONE `vram`/`ram` + a 503 after streamed tokens). Expected now: the wait line in the
   engine log ("elastic slot N waits for RAM/VRAM room ..."), the answer waiting with its heartbeats, and the
   slot resuming when room comes back ("elastic slot N grows at ...") - never a mid-answer 503 for memory.
3. **The RAM give-way on a card**: with several conversations decoding beside an idle one, a RAM short parks
   the idle conversation (the BIDLE + park lines) and the waiting slot resumes.
4. **The impossible-RAM end**: one conversation needing more pinned RAM than the pool, nothing else running,
   at its first window (produced == 0) - BDONE `ram` with the 1.3.10 message (a small host pin pool or
   SAGUARO_KV_HOST_ELASTIC sizing makes it reachable).
5. **The watchdog under a long wait**: a wait past SAGUARO_WATCHDOG_S (60 s) must NOT fire issue #29 (the
   progress beat rides the retry); a stopped wait must answer BSTOP with BDONE `cancel` within a pump tick.
6. **The YaRN path** (a YaRN config, e.g. mortar's): a YaRN row's VRAM short waits (the SAGUARO_YARN_ELASTIC
   wait line) instead of ending the slot; SAGUARO_TEST_YARN_REFUSE still ends (the hook is unchanged).
7. **The happy-path A/B**: normal batch decode unchanged (the decision runs only where a fit failed, and the
   serve-loop sleep only while a wait is active with nothing in flight) - the PR #19/#20 card set's decode
   figures as the A/B.

## Rules checked

- **Ken's binding rule / CTX-1 (no refusal within --max-context)**: a running answer is never ended for
  memory - the grow-short slot waits (step 1), the give-way runs (the expert cache's give inside `slot_fit`,
  `ram_reclaim`'s parking, the settle `elastic_idle`), and the window retries. The only ends left on the path:
  `length` (the budget / truly at --max-context), the two slot_yarn faults, and the provably impossible
  pre-output RAM case (step 3).
- **Running answers finish on stop, saves are never dropped**: a stopped wait ends at once as the window's
  verdict would ("cancel", the lane's keep semantics matched); no save path touched (the wait only reads and
  gives; `elastic_idle`'s parks save through `persist_slot` as always).
- **Heartbeats/progress continue to the client** (step 1): the driver's 10 s None heartbeats are unchanged;
  the engine beats progress per retry (issue #29's watchdog stays off a working wait); the stall detector's
  phase line names "slot grow or end"; the wait's own log line names it.
- **Step 2 (length keeps its end; the enumeration)**: done - the enumeration above (file:line).
- **Step 3 (the impossible case)**: the clear error before any output (produced == 0), never mid-answer
  silently; coordinated with wait-forever-refusal (same release) - open question 1.
- **Step 4 (tests)**: the decision on the CPU (grow_wait_test, ctest #87), the wiring pinned from the source
  (tools/test_grow_or_wait.py, 9 OK), the refusal tests' record updated with no assertion touched (VER-3: no
  test weakened - the docstring addition says why).
- **OBS-1 (no Monitor/web page change)**: none - the new facts go to the engine's stderr log only.
- **INT8 K/V, no compression**: untouched.
- **No new SAGUARO_\* env read** (the env-ban convention): none - `kRetryMs` is a header constant.
- **stdout lint**: every new line is stderr (`fprintf(stderr, ...)`); no stdout protocol line changed.
- **serve/qfn_engine.py**: untouched (the task's generator rule moot - no edit was needed).

## Open questions

1. **A mid-answer wait that can never be answered has no bound on this base.** wait-forever-refusal's
   ROOM_IDLE_REFUSALS_MAX bounds the ADMISSION wait (`_leave_slot`); a mid-answer engine wait (produced > 0,
   VRAM short, or RAM short with others holding) goes on, logged every 30 s, until stop or client cancel -
   Ken's rule takes precedence, and 1.4.0's p3-grow-path broker owns the terminal case. The sibling branch is
   based on release/1.3.x (its `_leave_slot` carries NO_ROOM_WAIT_S; this branch's does not): the release
   owner should sequence the two merges into 1.3.11 and decide whether the mid-answer wait needs a driver-side
   bound in this release too.
2. **`end_slots_vram` (generate.cpp:19189) still ends mid-answer with "vram"** (a window that found no VRAM
   on its stage - the driver's 503). It is the window itself failing, not the K/V grow, and the plan cites
   only the two grow-path ends; P3's p3-grow-path / p3-delete-engine-refusals own it. Flagged, not changed.
3. **`SAGUARO_TEST_YARN_REFUSE` still ends** (the hook's own meaning: "a test: no room for a read"); no test
   in the tree drives it behaviourally (only the two switch registries list it). If a future test wants the
   wait shape, it needs a new hook.
4. **`room_others_hold` is conservative**: slots ram_reclaim skips (queued, paused, a stop pending, the
   admission's) count as holding room, so the impossible case may not fire while admissions are pending -
   the wait-over-refusal direction, by design.
5. **`kRetryMs` is fixed at 500 ms** and the wait's re-log at 30 s: engine-policy constants in the header
   (pinnable, CPU-tested); 1.4's planner will make the pace adaptive (p3-mem-thread-pregrow's pre-grow
   removes most of the need).
6. **The base mismatch** (1.3.9 + p40 vs the plan's 1.3.10 cites): every site was re-found by symbol per the
   plan's convention; the p40 run's disclosed VERSION/heading move is already in this branch's history, so
   the 1.3.11 heading collision the p40 review flagged for the release owner stands as that run left it.