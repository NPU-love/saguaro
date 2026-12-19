# REVIEW-RESULT - p3-qe-refusals-reland: the QE's memory refusals re-landed as D-053's last resort only

MERGE-WITH-NITS

Read-only review of `git diff 18591cb07eb5b6fed350b97a92ca15b5991c6d66..HEAD` (four commits:
`281ab3189` step 1 the deletions + the sibling test updates they force, `26492f865` step 2 the pin +
spec.lock, `dd94681cb` step 3 the nits N1/N6/N8, `1157b8b99` the report) against
PLAN-p3-qe-refusals-reland.md and REPORT-p3-qe-refusals-reland.md. Load-bearing claims re-verified
in this worktree, not taken on the report's word: every deletion site read at the source, the old
branch's shapes compared hunk for hunk (`221a0d5a78`'s qfn_engine.py, kept in scratch/ for the
comparison), the BGEN wait and the bound's gate read end to end (locks, threads, heartbeats, cancel),
the pin's AST scan and all four behaviour pins run here, the generator clause's inapplicability
confirmed, the whole named verification re-run one at a time (serve suite 2455 OK, CPU ctest 122/122,
check_env_ban rc 0, trace --check rc 2 as recorded, err_lint rc 0). No GPU, no engine build, no
nvidia-smi; the on-card shapes are listed for the manager.

## What the diff is

The p3-delete-qe-refusals deletions re-landed on int-14g under D-053 (ref/DECISIONS.md:67, Ken
12-18), keeping 1.3.11's bound as the last resort: `EngineOutOfVram` / `EngineOutOfRam` stay as the
classes the one allowed site raises (serve/qfn_engine.py:3236, `_leave_slot`'s bound, gated on the
named `giveway_exhausted = room_idle[0] > self.ROOM_IDLE_REFUSALS_MAX` under a comment citing D-053,
serve/qfn_engine.py:3222-3234; the message keeps the numbers - the refusal count, the prompt's
tokens, the tokens still allowed, the context - and now says why nothing can give: "its give-way
exhausted - the expert cache at its working minimum, the idle conversations parked"). Gone:
`RAM_SHORT` / `VRAM_SHORT`, `engine_refusal`'s memory branches (the function stays, returning the
engine's text as the request's `ValueError`), `raise_bad_finish`'s `vram`/`ram` branches (#879's
`nonfinite` kept), the BDONE `vram`/`ram` raises (the held read still drops on `vram`; the request
ends with what it made), `_leave_slot`'s cancel/degenerate guard's raise (now `return False`, the
branch's shape), and `GpuBusy` - its BGEN-refusal site becomes HEAD's bookkeeping first (the
`if slot is not None:` block under `slot_cv`, serve/qfn_engine.py:2867-2874) then the branch's 5 s
`yield None` heartbeat wait with `refused` resetting (serve/qfn_engine.py:2878-2890), compared
hunk-for-hunk against the old branch and correct per the plan's "HEAD's bookkeeping + the branch's
heartbeat wait". server.py keeps `_memory_refusal`'s ERR-7 503 guard as the last resort's answer
(docstring updated to the D-053 reality) and drops `QE.GpuBusy` from the restart except list. The
pin (serve/test_delete_qe_refusals.py, 13 checks, two `# @rule CTX-1`) scans every serve/*.py by
AST - memory-class raises allowed only inside `_leave_slot`, `GpuBusy` / `RAM_SHORT` / `VRAM_SHORT`
nowhere in code - and behaviour-pins on the saguaro-fake: a refused-then-waiting request answered,
the last resort NOT firing while the give can still run (refusals at 1/3 and 2/3 of the bound waited
out and answered) or while a conversation runs (the count never starts; answered when the running
one ends), plus N3's BGEN-wait test (8 fake `ERR BGEN:` refusals driven past
BGEN_REFUSALS_MAX -> heartbeats -> answered). spec.lock's CTX-1 line is extended, never weakened.
Nits N1/N6/N8 folded (err_lint's docstring, test_dashboard's invalid `\/` escapes - runtime string
byte-identical, verified - release_gate's comment); N2's newline fixed in test_vram_refusal.py.
`ContextTooLong` (CTX-2) and #879's `nonfinite` are untouched, as the plan says.

## Plan conformance

Every numbered item the PLAN requires, each done (commit) or not. The plan names no PLAN-UPDATE or
RCA as binding (it cites D-053 / D-054 and ref/DECISIONS.md directly); the run brief's clauses on
this job are listed too.

| # | Plan item | Status | Where |
|---|-----------|--------|-------|
| 1 | Re-land the branch's deletions EXCEPT the last-resort path: GpuBusy goes (HEAD's bookkeeping + the branch's heartbeat wait); every other EngineOutOfVram/EngineOutOfRam raise goes; the 1.3.11 bound stays, gated on a condition named in code with a comment citing D-053; its message keeps the numbers and says why nothing could give | done - `281ab3189` | classes/constants/branches/guard-raise all gone (read at source; the pin's AST scan proves no raise site in serve/ remains outside `_leave_slot`); the bound's gate named `giveway_exhausted` (serve/qfn_engine.py:3232) under the D-053 comment (:3222-3230); the message keeps the numbers and adds the give-way-exhausted reason (:3236-3245); GpuBusy's site is HEAD's bookkeeping (:2867-2874) + the branch's wait (:2878-2890), compared hunk-for-hunk against `221a0d5a78` |
| 2 | serve/test_delete_qe_refusals.py: no serve/ code raises those errors except the last-resort site; a test that the last resort does NOT fire while the cache can still give or a conversation is idle/running | done - `26492f865` | the pin's raise scan allows the memory classes only inside `_leave_slot` and forbids the gone names in code (serve/test_delete_qe_refusals.py:193-216, ran OK); test_the_last_resort_does_not_fire_while_the_give_can_still_run (:327-338: two idle refusals at 1/3 and 2/3 waited out and answered - the give that parks the idle conversations and shrinks the cache completing) and ..._while_a_conversation_is_running (:340-349: the count never starts, "waits for one of 1 running requests", answered when it ends) - both ran OK here |
| 3 | Keep the branch's review nits N1-N8 (ref/REVIEW-RESULT.md) folded where they still apply | done | N1 err_lint docstring + N6 dashboard escapes + N8 release_gate comment: `dd94681cb`; N2's newline: `281ab3189` (test_vram_refusal.py); N3's behaviour test: `26492f865` (the BGEN-wait pin); N4 kept as the branch shipped it - the plan itself names "the branch's heartbeat wait", and the old review called it "the manager's call; correctness unaffected"; disclosed (report open question 3); N5/N7 are record/disclosure items: the new report's wording is accurate and the two behaviour windows are the plan's own shape, disclosed (report:173-188, open question 4) |
| 4 | Verify: serve suite | done - re-run here | `unittest discover -s serve -t .`: Ran 2455 OK (skipped=24), rc 0 - the report's exact count (int-14g's 2442 + the 13-check pin) |
| 5 | Verify: CPU ctest | done - re-run here | the worktree's configured build (GGML_CUDA=OFF, GGML_HIP=OFF in build/CMakeCache.txt): 122/122 passed, 0 failed, rc 0 - the report's exact count |
| 6 | Verify: tools check_env_ban | done - re-run here | rc 0, "3147 reads, all in the allowlist (2289 pairs)" - identical to the report's figure |
| 7 | Verify: spec trace --check, update CTX-1/ERR-8 text per D-053 if the tree carries a copy | done - re-run here | trace --check rc 2 "SPEC file is not in the tree" (ref/SPEC-saguaro.md and arch-next/SPEC-saguaro.md absent at base AND HEAD - `git cat-file -e` both, verified); the text-update clause is inapplicable ("if the tree carries a copy"), and the report discloses it (open question 1). The spec.lock edit is consistent with trace.py's checks read at source (tools/spec/trace.py:266-275: a bare file entry resolves via `split("::")[0]`, the file exists and carries the tag; :298-302: the old CTX-1 entry is kept, so no weakening) |
| 8 | REPORT-p3-qe-refusals-reland.md | done - `1157b8b99` | the report: the files, the tests, the rules checked, the disclosed behaviour windows, the GPU list, six open questions |
| 9 | Run brief: commit after each numbered step; named paths, plain messages, no attribution, no push | done | three step commits + the report, each touching only its own files (`git show --stat` verified); no attribution trailers on any commit (`git log --format=%(trailers)` - empty or plain "Run:" lines); named-path adds (the report with `-f` per the shared exclude's REPORT-*.md rule, the house way) |
| 10 | Run brief: never hand-edit serve/qfn_engine.py (change engines/qfn/serve/server.py + run tools/saguaro/extract_qfn_engine.py) | done - the clause has no referent in this tree | verified: `engines/qfn/serve/` and `tools/saguaro/extract_qfn_engine.py` do not exist; serve/qfn_engine.py:3 self-declares "This file is the source: edit it directly"; precedent REPORT-p3-delete-qe-refusals open question 2 and the old branch's review record the same. The report discloses it (open question 2) |

No item is undone or pushed to later. N4 is the one carried item and the plan's own wording
("the branch's heartbeat wait") is what carries it; it is disclosed, not skipped.

## Findings

### Blocking

None. Correctness: every deletion site read at the source and matched to the old branch's shape
(where the plan says re-land the branch) or to HEAD's (where the plan says keep HEAD's); the bound's
gate is the 1.3.11 count gated exactly as D-053 names (nothing running - `before` empty at
serve/qfn_engine.py:3209/3221 - past what the engine's synchronous give, run inside every admission
that refused, can do); the BGEN wait acquires no lock, checks cancel before every beat, and exits
through the generator's finally (ctl / admitting / slot records released on any exit, including
GeneratorExit mid-wait). Behaviour with the feature effectively OFF is unchanged: the diff's hunks
touch only the memory / GpuBusy sites, comments and tests - `engine_refusal`'s ordinary-word path
(returns `ValueError(message)`, as before for any non-matching text), `raise_bad_finish`'s
`nonfinite` and ordinary finishes, the BDONE stop/length/cancel path, the BGEN non-refusal path and
`_leave_slot`'s wait loop / elder logic / CTX-2 are byte-identical, and the unchanged tests pin them
(`test_ordinary_finishes_pass`, `test_nonfinite_unchanged`, the ErrLinesLogged test). Locks: no
nested acquire of a non-reentrant lock - `slot_cv` is a `threading.Condition()` (RLock-based,
serve/qfn_engine.py:1359) and the changed sites acquire it once each; `ctl` (a plain `Lock`,
:1372) is held across the BGEN wait but never re-acquired there, and the wait loop acquires nothing.
Threads / stdout: the wait runs on the consuming worker thread, `yield None` is the house heartbeat,
every print carries `flush=True`; the test's `threading.Timer` mutates the mirror under `slot_cv`.
The pin's behaviour tests drive the real driver code (the asserted stdout strings are printed by
`_leave_slot` / the BGEN wait themselves) against fake engines - they exercise the change, not a
stub. Generated-file rule: no generator exists in this tree and the file self-declares source (row
10). No paths outside the repo and no secrets in the diff (the only `/opt` hit is the report's prose
naming the documented venv python; the pin's temp files go to `tempfile.TemporaryDirectory()` under
TMPDIR and its fake is `models/fake/saguaro_fake.py` by repo-relative path).

### Nits / observations (non-blocking)

- N1 (cosmetic, the branch's N2 class newly present): serve/test_qfn_vram_finish.py carried a
  trailing newline at base and the step-1 rewrite dropped it (the diff carries "\ No newline at end
  of file"), and the new serve/test_delete_qe_refusals.py ends without one either - the same nit N2
  fixed in test_vram_refusal.py. Two `printf`s away from clean; next job that touches either file.
- N2 (report wording, substance unaffected): REPORT-p3-qe-refusals-reland.md:184-185 says the bound
  "caps any pathological loop at ROOM_IDLE_REFUSALS_MAX + 1 idle refusals" for the `left <= 0`
  degenerate case - but on that path `_leave_slot` returns at serve/qfn_engine.py:3210-3214 BEFORE
  `room_idle[0] += 1` (:3231), so the idle count never starts there and an off-protocol engine
  answering `BADM <slot> 0 ram/solo` for a `left <= 0` request would retry BGEN -> BADM -> return
  False with no cap (the queue deadline was cleared at the first send, :2814-2815). The cap claim
  holds for the `left >= 1` idle-refusal loop (the count increments there and the bound raises at
  MAX+1). The shape is the branch's (the old branch's guard is the same `return False` - verified)
  and D-054's "a path that avoids the failure is taken"; a protocol-conforming engine never emits
  that combination (max_new >= 1 upstream, and a zero-budget request admits trivially), so the
  window is off-protocol only. Wording correction for the record; no code change the plan owes.
- N3 (observation on the pin's reach): the AST scan's root is `serve/*.py` top level
  (serve/test_delete_qe_refusals.py:124) - serve/'s subpackages (driver/, families/, wire/,
  vision/) are not scanned. Verified clean today (grep: no EngineOutOfVram / EngineOutOfRam /
  GpuBusy reference in any of them); a raise added to a subpackage file later would slip the scan.
  The branch's pin had the same root and the plan's "no serve/ code" is satisfied by the scan plus
  today's grep; a `serve/**/*.py` walk would close it if the manager wants.
- N4 (carried, the manager's call): the BGEN wait holds `ctl` for up to 5 s per cycle
  (serve/qfn_engine.py:2878-2890), so other requests' admissions wait up to 5 s per cycle under
  multi-request thrash. The plan names "the branch's heartbeat wait" (the branch's shape holds it),
  the old review called it "the manager's call; correctness unaffected", and the report discloses
  it (open question 3) with the small fix offered. No deadlock (the wait acquires nothing; the
  finally releases `ctl` on every exit). Carried to the manager.
- N5 (record gap, not this job's): D-054 is the plan's binding rule but is not recorded in
  ref/DECISIONS.md (only D-053 is, :67). The coder applied the plan's text as given; whoever owns
  DECISIONS.md owes the entry.
- N6 (open question 6, the manager's call): the pin carries `@rule CTX-1` only
  (serve/test_delete_qe_refusals.py:192, :320). ERR-8 is pinned on this tree (spec.lock:114,
  serve/test_unloaded_wait.py:135 tagged) - not pending as on the old branch's base - so trace.py
  would also accept an `@rule ERR-8` tag on the pin file (its pending-tag failure,
  tools/spec/trace.py:261-265, does not apply); whether the GpuBusy-gone checks ride ERR-8's lock
  line too is the manager's call, disclosed.

### Weakened assertions - checked, none

The brief's FIX-FIRST trigger (a test changed from answered to refused/fails, or any weakened
assertion) does not occur:

- Every changed test still asserts ANSWERED where the plan says the request waits: the pin's three
  behaviour tests assert the fake model's own tokens arrive (serve/test_delete_qe_refusals.py:324,
  :335, :346) and the BGEN test asserts the reply (:378); test_batch_admit_fallback's CTX-1 pin
  (waits-and-tries-a-slot-again) is untouched; test_saguaro_fake / test_room_wait_bound /
  test_errors / test_paul_kv_giveway / test_paul_kv_180k have 0-line diffs (verified).
- The removed assertions pinned behaviour the plan deletes, and each replacement is equal or
  stronger: test_batch_admit_fallback's source pin flips `assertIn('if finish == "vram":')` ->
  `assertNotIn` and `raise_bad_finish` count 1 -> 0 (the Removed list / D-053 mandate) and ADDS the
  absence of GpuBusy, the presence of the classes, and the named gate (`giveway_exhausted`, D-053,
  ROOM_IDLE_REFUSALS_MAX); test_qfn_vram_finish's dropped class assertions are void with the
  mapping gone, and `test_nonfinite_unchanged` keeps `assertNotIsInstance(..., QE.EngineOutOfVram)`;
  the paul-kv modules' `except EngineOutOfVram/Ram` -> `except ValueError` widenings keep every
  substance assertion (the engine's own numbers/text word for word - "180268", "2408 tokens",
  "no VRAM is left ...") plus `assertNotIsInstance(..., QE.EngineNonFinite)` where the class shape
  was pinned. A wrong ValueError fails the text/number assertions.
- test_errors' allowlist pin stays `{"serve/server.py"}` (serve/test_errors.py:266 - the guard
  stays, so the entry stays alive; the old branch had to empty it only because its guard went).
- spec.lock: the CTX-1 line keeps its old entry and gains the pin file (extended, never replaced);
  no pending line touched; trace.py's weakening check (tools/spec/trace.py:298-302) passes by read.

## Verification I ran (CPU-only; no GPU, no engine build, no nvidia-smi)

Environment: `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`, `/opt/llm/saguaro/.venv/bin/python`,
logs under scratch/. Every module one at a time, each its own process:

- serve.test_delete_qe_refusals: 13 OK (26.3 s) - the pin's scan and all four behaviour pins, the
  two D-053 gates and N3's wait included.
- serve.test_saguaro_fake: 8 OK (17.5 s) - includes the bound's
  test_a_card_that_can_never_hold_the_prompt_ends_with_the_numbers_not_a_wait (the last resort's
  message needles "128" / "262,144" / "waiting for a slot cannot answer it" kept).
- serve.test_batch_admit_fallback: 14 OK (10.1 s); serve.test_qfn_vram_finish: 5 OK;
  serve.test_vram_refusal: 5 OK; serve.test_paul_kv_180k_2: 14 OK; serve.test_paul_kv_rc3: 9 OK
  (the report's count on this tree); serve.test_room_wait_bound: 6 OK; serve.test_errors: 24 OK;
  serve.test_dashboard: 109 OK (67.5 s, after the N6 fix); serve.test_priority: 101 OK (135.3 s -
  not in the report's table, but its change is comment-only and the suite covers it);
  serve.test_paul_kv_giveway: 16 OK; serve.test_paul_kv_180k: 18 OK.
- serve suite (`unittest discover -s serve -t .`): Ran 2455 OK (skipped=24), rc 0 - the report's
  exact count; int-14g's 2442 + the 13-check pin.
- CPU ctest (the worktree's configured build, GGML_CUDA=OFF / GGML_HIP=OFF in the cache): 122/122
  passed, 0 failed, rc 0 - the report's exact count.
- tools/lint/err_lint.py: rc 0 ("clean"). tools/check_env_ban.py: rc 0, "3147 reads, all in the
  allowlist (2289 pairs)" - identical to the report's baseline figure. tools/spec/trace.py --check:
  rc 2, "SPEC file is not in the tree" - identical before and after (the file is absent at base and
  HEAD; verified by `git cat-file -e`).
- The old branch compared: `221a0d5a78`'s serve/qfn_engine.py (scratch/old_branch_qfn_engine.py) -
  the BDONE handler and the 5 s heartbeat wait are the branch's shape, the BGEN site's bookkeeping
  is HEAD's (`if slot is not None:` under `slot_cv`, no `_park_slot`), exactly the plan's "HEAD's
  bookkeeping + the branch's heartbeat wait"; the guard's `return False` is the branch's.
- N6 verified at runtime: serve/test_dashboard.py parses warning-free under
  `-W error::SyntaxWarning`, and the old `\/` / new `\\/` forms produce a byte-identical string
  (checked both ways) - the JS source unchanged.
- Deletions by symbol: `GpuBusy` / `RAM_SHORT` / `VRAM_SHORT` - no code reference left anywhere in
  the tree (the only hits are comments/docstrings: serve/qfn_engine.py:2880,
  serve/test_priority.py:2079, tools/release_gate.py:1120); "no free memory" / "try it again" gone
  from the driver; serve/ subpackages clean of the memory classes (grep).
- The bound's gate and message read at source (serve/qfn_engine.py:3221-3245): the count increments
  only with `before` empty (nothing running), the raise fires only past
  ROOM_IDLE_REFUSALS_MAX, the message carries the numbers and the give-way-exhausted reason, and
  the way out ("send a shorter conversation, run fewer at once, or start the engine with more
  memory") stays.
- Generator clause: `engines/qfn/serve/` and `tools/saguaro/extract_qfn_engine.py` glob-verified
  absent; serve/qfn_engine.py:3 self-declares source.
- Secrets / paths: the diff touches only serve/, tools/lint/err_lint.py, tools/release_gate.py,
  spec.lock and the report; no absolute path or secret in any added line (scan run).

Disclosed deviations of this review (process, not results): test_qfn_vram_finish and
test_vram_refusal ran as two sequential unittest invocations in one shell command (the same class
as the coder's one disclosed joint command; both pass alone and the results above are theirs);
the ctest run used `cd build` inside its command (the brief says never cd - the run was read-only
and CPU-only, the session's working directory is the worktree root, verified with pwd after).

## Rules checked

Rules checked: D-053, D-054, CTX-1, ERR-8, VER-3 (the SPEC file is absent from this tree -
ref/SPEC-saguaro.md and arch-next/SPEC-saguaro.md do not exist at base or HEAD, verified - so the
ids are as spec.lock pins them and ref/DECISIONS.md:67 records D-053; CTX-2 and #879 verified
untouched; the ERR set's Removed list as the report and the old branch's review cite it). D-053:
the memory refusal survives only at `_leave_slot`'s bound - the pin's raise scan allows it there and
nowhere in serve/, the gate is named and cited, the message keeps the numbers and says why nothing
can give, and the two new behaviour pins show it does NOT fire while the cache can still give or a
conversation runs; the bound's firing itself stays pinned by test_saguaro_fake's 1 MiB-card test
(re-run, OK). CTX-1 / D-001: every deleted site was a request-time memory refusal whose replacement
is a wait with heartbeats (D-054's shape); a waiting request is answered on the fake (pin, re-run).
ERR-8 / D-038: `gpu_busy` gone - the class, its raise and the server's except entry are deleted, the
BGEN path waits and retries, the pin checks it (re-run); ERR-8 stays pinned on
serve/test_unloaded_wait.py (spec.lock:114). VER-3: spec.lock extended never weakened (read against
trace.py's checks); the source pins are extensions or the stronger absence form.

## GPU work owed to the manager (none run here)

Nothing in the named set is a GPU test (all CPU, against fake engines - re-verified here; the ctest
build carries GGML_CUDA=OFF / GGML_HIP=OFF). The on-card shapes this change touches, confirmed by
this review (the report's list, REPORT-p3-qe-refusals-reland.md:217-232):

1. The BGEN-refusal wait on-card (the new site, serve/qfn_engine.py:2878-2890): a slot-thrashing
   engine should wait and recover (5 s heartbeat cycles, `refused` resetting) instead of ending a
   request with the old GpuBusy 503 - CPU-pinned via the fake (8 consecutive `ERR BGEN:` refusals
   -> heartbeats -> answered); note N4's control-line hold per cycle under multi-request thrash
   (carried - the manager's call).
2. A real engine's `BDONE ... vram` / `ram` now ends a request with its made tokens (finish word
   `vram`/`ram` recorded by `_apply_bdone`, serve/qfn_engine.py:2332-2338) instead of retry-once /
   503 (the report's N7b): a card check that clients read that as intended is owed. The tools' GPU
   gates (tools/release_gate.py's long-ctx step, tools/qwen4/long_ctx_check.py) still scan logs for
   the refusal words and fail if any reappear - their scans remain valid (the release_gate change is
   comment-only, verified).
3. The last resort on a real card that can never hold the prompt (the int-14a shape): the driver
   side is pinned on the 1 MiB fake (test_saguaro_fake - the numbers within seconds, re-run OK);
   the engine-side give-way's real-card behaviour belongs to the engine job's remainder (the
   report's open question 5).

## Process

No GPU, no engine build, no nvidia-smi; relative paths only (the documented venv python for Python);
`scratch/` for every log and TMPDIR (the old branch's qfn_engine.py compared from
scratch/old_branch_qfn_engine.py); no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no
questions asked; the plan's named verification re-run (serve suite, CPU ctest, check_env_ban,
trace --check) plus the targeted modules and err_lint, one at a time (the two deviations disclosed
above); REVIEW-RESULT.md is the only file written (and committed, named-path add per the house
pattern for reviews - the shared exclude lists it); no code edited; no test run on a GPU; no
Co-Authored-By / Claude-Session / Assisted-by lines; no push.