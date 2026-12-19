# REPORT-p3-qe-refusals-reland - re-land p3-delete-qe-refusals on int-14g under D-053: the QE's memory refusals are the last resort only

## Summary

- **Base:** int-14g (`18591cb07`, the 1.4.0-beta.6 integration tip). **Branch:**
  `saguaro/q1-p3-qe-refusals-reland`. CPU only - no GPU, no engine build, no nvidia-smi; every test ran with
  `CUDA_VISIBLE_DEVICES` empty and `TMPDIR=scratch`, against fake engine processes.
- **What the int-14g integrator left out and why (REPORT-int-14g):** `saguaro/q1-p3-delete-qe-refusals` deletes
  EngineOutOfVram / EngineOutOfRam / GpuBusy while the base carries 1.3.11's bound (d07d9fa2c3: after
  ROOM_IDLE_REFUSALS_MAX idle room refusals `_leave_slot` raises EngineOutOfVram/EngineOutOfRam with the numbers
  instead of waiting forever - the int-14a hang). Taking the branch as it was: NameError + the base's bound test
  fails; dropping the bound: the hang returns. This job re-lands the branch's deletions EXCEPT the last-resort
  path, under D-053 (ref/DECISIONS.md, Ken 12-18): a memory refusal is allowed ONLY when nothing could make the
  request viable - every give-way exhausted (the expert cache at its working minimum, the idle conversations
  parked, nothing running that will finish and give memory back) and the only other outcome is an OOM kill. 1.3.11's
  bound stays as that last resort. D-054 (any path that avoids the failure, even slower, is taken and logged) is
  the shape of every deleted site's replacement: waits with heartbeats, never a refusal while any path could still
  make room.
- **The generator route in the run brief is inapplicable in this tree, as REPORT-p3-delete-qe-refusals open
  question 2 and REPORT-int-14d 3.5 recorded:** `engines/qfn/serve/` and `tools/saguaro/extract_qfn_engine.py` do
  not exist (glob-verified), and `serve/qfn_engine.py:3` self-declares "This file is the source: edit it directly".
  The file was edited directly, per its own declaration.
- **Commits:** `281ab3189` (step 1: the deletions + the sibling test updates they force - the deletion alone leaves
  the old tests red, the order the old branch disclosed too), `26492f865` (step 2: the pin + spec.lock),
  `dd94681cb` (step 3: the review nits N1/N6/N8 - N2 rode with the step-1 rewrite, N3's test with the step-2 pin),
  this report.

## What changed, file by file

### serve/qfn_engine.py (step 1)

- `EngineOutOfVram` / `EngineOutOfRam`: **stay** as D-053's last-resort classes; docstrings rewritten (the one site
  that raises them is `_leave_slot`'s bound; a DONE / BDONE's word or an ERR / BRE's memory text is NOT this - the
  engine waits and pauses for memory, BWAIT / BPAUSE, and those words reach the request as the engine's own
  ValueError).
- `RAM_SHORT` / `VRAM_SHORT`: deleted (dead with the mapping branches below; nothing in the tree referenced them
  afterwards - the gate's comment is N8).
- `engine_refusal(message)`: the `no RAM is left` / `no VRAM is left` / `no VRAM for` branches gone; the function
  stays, returning `ValueError(message)` - the ERR / BRE text is the request's word like any other engine word.
- `raise_bad_finish(finish)`: the `vram` / `ram` branches gone; `nonfinite` (#879) stays. A stray `vram`/`ram`
  raises nothing.
- `GpuBusy`: **deleted** (class + its one raise). Its site after the BGEN refusals (#1994) becomes the branch's
  wait with **HEAD's bookkeeping first** (the slot's bookkeeping goes back under `slot_cv` - HEAD's shape after
  p3-delete-solo-session, no `_park_slot`), then 5 s of `yield None` heartbeats (the moment the old Retry-After
  said; cancel ends the wait), then the slot hunt goes on and `refused` starts over (ERR-8 / D-038: gpu_busy is
  gone - such a request waits). The comment carries the phrase "gpu_busy is gone" (the pin checks it).
- `generate_batched`'s BDONE handler: `nonfinite` keeps its state-drop + `raise_bad_finish`; `vram` keeps the
  held-read drop (the engine dropped the slot's state) but raises nothing - the request ends with what it made;
  the `ram` branch (raise only) is gone.
- `_leave_slot`'s cancel/degenerate guard: the `raise_bad_finish("ram"/"vram")` becomes `return False` (the
  caller's cancel check ends a cancelled request; D-053: this is not the last-resort site).
- **The bound stays - D-053's last resort, named in code:** the increment / reset / elder logic / `ContextTooLong`
  (CTX-2) / wait loop are untouched; the raise is now gated on a named condition -
  `giveway_exhausted = room_idle[0] > self.ROOM_IDLE_REFUSALS_MAX` - under a comment citing D-053 and saying what
  the engine's own state is that makes it fire: the engine's admission's synchronous give ran inside every refusal
  that led here (it parks the idle conversations and shrinks the expert cache to its working minimum before each
  BADM), `before` is empty (nothing running that will finish and give memory back), and the refusals in a row are
  past what that give can ever do. While any of those could still run the request waits (the count never starts
  while something runs; a running request ending resets it). The message keeps the numbers (the refusal count, the
  prompt's tokens, the tokens still allowed, the context) and now says **why nothing can give**: "its give-way
  exhausted - the expert cache at its working minimum, the idle conversations parked". The two needles
  `test_saguaro_fake`'s bound test asserts ("128", "262,144", "waiting for a slot cannot answer it") are kept.
- Two `# #879 / no VRAM` comments became `# #879` (the raise sites' memory reading is gone). The tail-drain's
  `nonfinite`/`vram` state-drop (no raise there) is untouched.

### serve/server.py (step 1)

- The `_memory_refusal` guard and its ERR-7 503 branch **stay** - the old branch removed them only because the
  classes were gone; here they are the last resort's server-side answer: even the last resort is never the
  request's fault to answer as a 4xx (D-053 / D-038 / MEM-9; err_lint pins the kinds off the client-error side).
  Docstrings updated to the D-053 reality (the classes are raised nowhere else - the pin says so).
- The QFN engine class's `restart`: `except (QE.EngineDied, QE.EngineStuck, QE.GpuBusy)` becomes
  `except (QE.EngineDied, QE.EngineStuck)` (the class is gone).
- Two comments dropped the dead `GpuBusy` name (the restart's RuntimeError comment, the `_collect_wait` worker's).

### The pin (step 2): serve/test_delete_qe_refusals.py (new, 13 checks, two carry `# @rule CTX-1`) + spec.lock

- Source pins (AST over every `serve/*.py` - docstrings' history is not an offender): **no code in serve/ raises
  EngineOutOfVram / EngineOutOfRam outside the last-resort site** - every Raise node's exception is walked (the
  bound raises through an IfExp under a Call; both classes are found), and the only allowed raises are the ones
  inside `_leave_slot`; GpuBusy / RAM_SHORT / VRAM_SHORT appear nowhere in serve/'s code (Name / Attribute /
  ClassDef / FunctionDef); the driver defines the two last-resort classes and no GpuBusy; the bound is named
  (`giveway_exhausted`) and gated (`D-053` cited in the site's comment, the message keeps the numbers and says why
  nothing can give, the way out stays); `raise_bad_finish` keeps only `nonfinite`; `engine_refusal` has no memory
  branch; the driver never raises GpuBusy and says why; server.py keeps the last resort's 503 guard and names no
  busy class; BWAIT/BPAUSE are heartbeats wherever slot lines are read (`>= 4` sites).
- Behaviour pins: the branch's one kept - a request the **saguaro-fake** engine refuses one admission for
  (`BADM 0 solo`) waits and is ANSWERED with the fake model's own tokens; two added per the plan's step 2 - the
  last resort does NOT fire (a) **while the cache can still give**: two admissions refused IN A ROW with nothing
  running are the engine's own give completing (the count stays at 1/3 and 2/3 of the bound, logged), the request
  waits and is ANSWERED; (b) **while a conversation is running**: the refusal's wait sees the running conversation
  (`before` non-empty - "waits for one of 1 running requests"), the idle count never starts, the wait ends when it
  does, and the request is ANSWERED. Plus review nit N3 folded: the BGEN-refusal wait driven past
  BGEN_REFUSALS_MAX consecutive `ERR BGEN:` refusals by a fake that refuses 8 then answers - heartbeats go out for
  the 5 s the old Retry-After said, the count starts over, the request is ANSWERED.
- `spec.lock`: the CTX-1 line gains `serve/test_delete_qe_refusals.py` - kept and extended, never weakened
  (VER-3). ERR-8 is pinned on this tree (`serve/test_unloaded_wait.py`, no longer pending as on the old base), so
  the ERR set rides the CTX-1 tags + the pin's docstring as the branch's did (open question 6).

### The sibling test updates (step 1, forced - disclosed)

- `test_qfn_vram_finish.py`: `raise_bad_finish("vram"/"ram")` raises nothing; `nonfinite` unchanged and never the
  memory subclass; the memory ERR text is the engine's own ValueError word for word; the ErrLinesLogged test
  untouched. The 1.3.11 grow-or-wait docstring note is carried into the new one.
- `test_vram_refusal.py`: the wording tests assert `ValueError` (never `EngineNonFinite`); the classes check flips
  to the re-land's shape - EngineOutOfVram / EngineOutOfRam STAY (D-053's last resort), GpuBusy is gone; N2's
  trailing newline fixed.
- `test_batch_admit_fallback.py`: the source pin `test_the_memory_refusal_is_gone_from_the_wait_path` now pins the
  last-resort shape - `_leave_slot`'s ZERO `raise_bad_finish` (the guard's raise is gone), `raise ContextTooLong`,
  no `if finish == "vram":` / `"ram":`, no `class GpuBusy` / `raise GpuBusy`, the classes PRESENT, and the bound
  named (`giveway_exhausted`) + gated (`D-053`, `ROOM_IDLE_REFUSALS_MAX`); the module docstring's "never failed for
  memory" now says "while any give-way could still run" with the D-053 last resort named. The `except
  EngineOutOfVram` catches stay (the class remains; if the bound ever fired there, that is the type to catch).
- `test_paul_kv_180k_2.py` / `test_paul_kv_rc3.py`: the fake engines' ERR-text reproductions (rc2 / rc3 /
  take-back) catch/assert `ValueError` (+ `assertNotIsInstance(..., QE.EngineNonFinite)` where the old test pinned
  the class shape) - the driver no longer re-casts the engine's ERR text; the docstrings' history stays.
- `test_priority.py`: comment-only (the dead class name out of a comment); the test's plain-RuntimeError code
  unchanged.
- **Unchanged, and why:** `test_paul_kv_giveway.py` / `test_paul_kv_180k.py` / `test_errors.py` /
  `test_saguaro_fake.py` / `test_room_wait_bound.py` - the giveway and 180k fakes speak the BADM marker or the
  load refusal, not the re-cast ERR text (the old branch's widenings there were forced only by the class
  deletion); test_errors' allowlist pin `{"serve/server.py"}` stays (the guard stays, the entry stays alive);
  test_saguaro_fake's bound test pins the last resort's message (needles kept).

### tools/lint/err_lint.py + tools/release_gate.py + serve/test_dashboard.py (step 3 - the nits)

- N1: err_lint's module docstring no longer says qfn_engine.py "is generated from the engine source and never
  hand-edited" (it self-declares source); rule 2, the SKIP_FILES comment and the MEMORY_KIND_ALLOWLIST entry's
  reason updated to the D-053 reality (the classes are the last resort, raised only at the bound; server.py's
  guard - the one legitimate mention - stays, so its entry stays; the shrink ratchet still forbids re-adding).
  err_lint rc 0 ("clean") after.
- N6: test_dashboard.py's embedded JS regex carried four invalid Python escapes (`\/` - the SyntaxWarning the
  pin's AST scan surfaced); each is now `\\/` - the runtime string value is byte-identical (Python kept the
  backslash anyway), the JS source unchanged; the file parses warning-free and its 109 tests pass.
- N8: release_gate.py's comment no longer names qfn_engine.py's RAM_SHORT / VRAM_SHORT or the "no free memory"
  wording at qfn_engine.py:389 (all gone with the re-land); the gate's log-scan regexes are untouched and remain
  valid (they fail if the refusal words reappear).
- Not folded, disclosed: N2 rode with the step-1 rewrite; N3's CPU test rode with the step-2 pin; **N4** (the BGEN
  wait holds the control line - the branch's shape, "the manager's call; correctness unaffected") kept as the
  branch shipped it, per the plan's "the branch's heartbeat wait"; N5 / N7 are report wording and disclosed
  behaviour windows (below).

## Tests run and their results

Run CPU-only (`CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`, `/opt/llm/saguaro/.venv/bin/python`), the modules
one at a time (the one exception disclosed below), each its own process:

| Module / tool | Result |
|---|---|
| `serve.test_delete_qe_refusals` (new pin) | 13 OK (20.7 s) |
| `serve.test_qfn_vram_finish` | 5 OK |
| `serve.test_vram_refusal` | 5 OK |
| `serve.test_batch_admit_fallback` | 14 OK (8.8 s) |
| `serve.test_paul_kv_180k_2` | 14 OK |
| `serve.test_paul_kv_rc3` | 9 OK (HEAD's count after p3-delete-solo-session's engine-pin drift; the old branch recorded 11 on its base) |
| `serve.test_paul_kv_giveway` | 16 OK (unchanged file) |
| `serve.test_paul_kv_180k` | 18 OK (unchanged file) |
| `serve.test_saguaro_fake` | 8 OK (15.2 s) - includes the bound's `test_a_card_that_can_never_hold_the_prompt_ends_with_the_numbers_not_a_wait` |
| `serve.test_room_wait_bound` | 6 OK (12.8 s) |
| `serve.test_errors` | 24 OK (16.1 s) |
| `serve.test_dashboard` | 109 OK (59.3 s) - after the N6 escape fix |
| **serve suite** (`unittest discover -s serve -t .`) | **2455 OK (skipped=24) in 1229.8 s** - int-14g recorded 2442; +13 is the new pin |
| **CPU ctest** (top-level, `MAYA_BUILD_TESTS=ON`, CUDA/HIP/Metal off) | **122/122 passed** (rc 0) - the 11 `EXCLUDE_FROM_ALL` targets built explicitly first (int-14f's "the 11 EXCLUDE targets"); total 74.3 s. The count differs from int-14g's recorded 115/115 - a configure difference of this worktree's build (the MU-11 report records the same kind of difference, 112 vs 105), not a test lost: 0 failed, 0 not-run |
| `tools/check_env_ban.py` | rc 0 - "3147 reads, all in the allowlist (2289 pairs)", identical to the pre-change baseline |
| `tools/lint/err_lint.py` | rc 0 ("clean") |
| `tools/spec/trace.py --check` | rc 2 - "SPEC file missing: ref/SPEC-saguaro.md", **identical to the pre-change baseline** (see open question 1) |

Disclosed: `test_paul_kv_rc3` and `test_paul_kv_giveway` ran as two sequential unittest invocations in one shell
command (each its own process, results separate above) - the only deviation from "one at a time" as separate
commands. The plan names the serve suite and the CPU ctest as the verification; the module list above is the
targeted set this change touches or pins (run first for feedback, then the full suite).

## Behaviour changes (disclosed - the old branch's N7 windows, re-landed as the plan mandates)

- A legacy / off-protocol engine's ERR / BRE memory text ("no RAM is left ...", "no VRAM is left ...", "no VRAM
  for the YaRN RoPE rows") now reaches the client as a plain `ValueError` with no mapping: the
  `except ValueError` handler answers it like any other request ValueError (ERR-2 / 400 via
  `errors.from_exception`, unless the answer started or the server is stopping). Before, the mapping re-cast it
  into EngineOutOfVram / EngineOutOfRam and the guard answered ERR-7 / 503. The guard now sees only the last
  resort's raise. The window is only for an off-protocol engine (the protocol's engines wait: BWAIT/BPAUSE).
- A `BDONE` saying `vram` / `ram` (finish words the engine can still print outside the waits - grow-path's
  carried M2) now ends the request with what it made instead of retry-once / 503; the held read is still dropped
  on `vram` (the engine dropped the slot's state). CTX-1 taken literally; in the GPU list below.
- `_leave_slot`'s cancel/degenerate guard no longer raises for a `left <= 0` request with nothing cancelled: the
  request retries (and the bound caps any pathological loop at ROOM_IDLE_REFUSALS_MAX + 1 idle refusals).
- The BGEN-refusal path (the old GpuBusy's 503) now waits 5 s of heartbeats per cycle, unbounded by design (the
  count resets; cancel ends the wait) - ERR-8's shape ("such a request waits"). Under multi-request thrash the
  wait holds the control line (N4) - other requests' admissions wait up to 5 s per cycle.

## Rules checked

- **D-053** (ref/DECISIONS.md, Ken 12-18 - the plan's rule): the memory refusal survives ONLY at the last resort -
  the pin's raise scan allows EngineOutOfVram / EngineOutOfRam raises inside `_leave_slot` and nowhere in serve/;
  the bound's gate is named (`giveway_exhausted`) with the D-053 comment; its message keeps the numbers and says
  why nothing can give; and the two new behaviour pins show the last resort does NOT fire while the cache can
  still give (refusals at 1/3 and 2/3 of the bound are waited out and answered) or while a conversation is running
  (the count never starts; the request is answered when the running one ends). The bound's firing itself stays
  pinned by test_saguaro_fake's 1 MiB-card test (the numbers within seconds, the engine going on).
- **CTX-1 / D-001** (a request whose prompt + answer fits max_context is answered; never refused or truncated for
  memory): every deleted site was a request-time memory refusal whose replacement is a wait with heartbeats
  (D-054's shape); the pin carries the rule (the `# @rule CTX-1` tags on the scan and the answered-request pin;
  the spec.lock CTX-1 line extended, never weakened).
- **ERR-8 / D-038** (`gpu_busy` is gone - such a request waits): the class, its raise and the server's except
  entry are deleted; the BGEN path waits and retries; the pin checks no `raise GpuBusy` and "gpu_busy is gone",
  and N3's test drives the wait past the count. ERR-8 stays pinned on serve/test_unloaded_wait.py on this tree
  (not pending); the pin carries the ERR set through CTX-1 + its docstring (open question 6).
- **The ERR set** (section 7's Removed list): "the GPU had no free memory ... try it again" is gone from the
  driver (the grep is empty); the classes survive only as D-053's last resort (the Removed list's "A test pins
  that no memory refusal exists" is the pin, in the re-land's shape: no refusal except the last resort);
  err_lint's memory-kind allowlist keeps only server.py's guard (alive; the ratchet forbids re-adding).
- **VER-3** (spec.lock on DECIDED rules only; weakening a pinned outcome fails the build): nothing weakened - the
  CTX-1 line is extended, no pending line touched, the source pins are extensions or the stronger absence form
  (the batch-admit pin's `raise_bad_finish` count 1 -> 0 and the `if finish == "vram":` flip to NotIn are what
  D-053 / the Removed list mandate; the new pin asserts their absence plus the last resort's presence and gate).
- **CTX-2** (ContextTooLong) and **#879** (nonfinite): untouched, as the plan says.

## GPU work owed to the manager (none run here)

Nothing in the named set is a GPU test (all CPU, against fake engines - no engine binary, no CUDA/HIP test, no
nvidia-smi). The on-card shapes this change touches, for the manager's list:

1. The BGEN-refusal wait on-card (the new site): a slot-thrashing engine should now wait and recover (5 s
   heartbeat cycles, `refused` resetting) instead of ending a request with the old GpuBusy 503 - CPU-pinned via
   the fake (8 consecutive `ERR BGEN:` refusals -> heartbeats -> answered); note N4's control-line hold per cycle
   under multi-request thrash (kept as the branch shipped it - the manager's call).
2. A real engine's `BDONE ... vram` / `ram` now ends a request with its made tokens instead of retry-once / 503
   (N7b): a card check that clients read that as intended is owed. The tools' GPU gates
   (`tools/release_gate.py`'s long-ctx step, `tools/qwen4/long_ctx_check.py`) still scan logs for the refusal
   words and fail if any reappear - their scans remain valid.
3. The last resort on a real card that can never hold the prompt (the int-14a shape): the driver side is pinned
   on the 1 MiB fake (test_saguaro_fake - the numbers within seconds); the engine-side give-way's real-card
   behaviour belongs to the engine job's remainder (open question 5).

## Open questions

1. **The tree carries no copy of the SPEC.** `arch-next/SPEC-saguaro.md` and `ref/SPEC-saguaro.md` both absent
   (ref/ is untracked here and holds only DECISIONS.md + the two branch records; the file was force-added at
   dda06010e on another line and is not in HEAD's tree). So the plan's "update CTX-1/ERR-8 text per D-053 ... if
   the tree carries a copy" is inapplicable, and `trace.py --check` exits rc 2 "SPEC file missing" - identically
   before and after this change (baseline captured; the old branch's base carried the file and recorded trace's
   two pre-existing failures, MEM-14 / PERF-7a, which this tree cannot even reach). The spec.lock CTX-1 extension
   is consistent with trace.py's pinned checks as read from its source (the file exists and carries the tag).
   Whoever restores the SPEC reference docs owes the D-053 text (CTX-1 / ERR-8's refinement).
2. **The run brief's generator clause** ("change engines/qfn/serve/server.py and run
   tools/saguaro/extract_qfn_engine.py") has no referent in this tree (verified: both absent; qfn_engine.py:3
   self-declares source; precedent REPORT-p3-delete-qe-refusals open question 2, REPORT-int-14d 3.5). Flagging so
   the record shows the clause was checked, not missed.
3. **N4 kept as the branch shipped it** (the BGEN wait holds the control line): the plan names "the branch's
   heartbeat wait" and the review said "the manager's call; correctness unaffected". Releasing `ctl` before the
   sleep would be cleaner under multi-request thrash - a small change to the wait loop if the manager wants it.
4. **The legacy-engine window** (Behaviour change above): an off-protocol engine's memory ERR text now gets
   ERR-2/400 instead of ERR-7/503. If the manager wants a transitional guard (the text answered retryable without
   naming a refusal kind), it is a small addition to the `except ValueError` handler - but the pin as written
   forbids any mapping, so it would need the pin's shape decided first.
5. **The engine-side grep remainder** (REPORT-p3-delete-qe-refusals open question 1) is NOT in this plan: the
   engine strings (the expert-cache startup stderr, verify.cpp's quote, the two history comments) were not
   touched. p3-delete-solo-session (merged into int-14g) deleted the solo request path's fit and its memory ERR
   from generate.cpp (test_paul_kv_rc3 / test_paul_kv_180k_2's engine-source pins assert the absence now); the
   remaining hits are the engine job's (p3-delete-solo-session / a follow-on), per the old report's ask.
6. **The pin's rule tags:** the pin carries `@rule CTX-1` only (the branch's shape - its base had ERR-8 pending).
   This tree has ERR-8 pinned (serve/test_unloaded_wait.py). Adding serve/test_delete_qe_refusals.py to the ERR-8
   lock line would need an `@rule ERR-8` tag on the file (trace.py fails a tag on a pending rule and requires the
   pinned file to carry it) - the manager's call whether the GpuBusy-gone checks ride ERR-8's line too; the SPEC
   text needed to verify ERR-8's current wording is not in this tree (open question 1).

## Process

No GPU, no engine build, no nvidia-smi; relative paths only (the documented venv python for Python); `scratch/`
for every log and TMPDIR; no `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions
asked; the plan's named verification (serve suite, CPU ctest, check_env_ban, trace --check) plus err_lint and the
targeted modules, one at a time (the one joint shell command disclosed above); no test weakened; named-path
commits, never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines; no push.
`PLAN-p3-qe-refusals-reland.md` left untracked (the shared exclude, the house pattern for plan files); this
report committed with `git add -f` (the shared exclude's `REPORT-*.md` rule, the house way for branch reports).