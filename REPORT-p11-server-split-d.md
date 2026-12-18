# REPORT-p11-server-split-d - 1.4 P11 item 1, part D: serve/queue.py + serve/driver/ out of serve/server.py

Base: int-p5b (0befbe9e0d). Plan: PLAN-p11-server-split-d.md; ref/ARCH-16-server-split.md's serve/queue.py and
serve/driver/ lines. Parts A, B (passed) and C (running) are parallel branches off the same base - this branch
touches only the two modules below. Two move-only commits (one per module), no cleanup commit (nothing to
clean - see below), the serve suite green after each code commit. CPU-only throughout: no GPU, no engine, no
nvidia-smi, no CUDA/HIP binary built or run.

## Step 0 - the plan's first step: which of the moved functions the active branches change

Method: `git diff saguaro/q1-int-p5b...saguaro/q1-<b> -- serve/server.py` per branch; for each hunk the OLD-side
range of its +/- lines (context excluded) checked against the moved functions' ranges in the merge-base's
server.py (int-p3d's merge-base differs from int-p5b's, so its ranges were computed in its own coordinates;
split-c and int-p11a branch off this very HEAD).

| branch | merge-base | server.py diff vs the two lines | verdict |
|---|---|---|---|
| saguaro/q1-p5-conv-identity | a8b29c9a0f | ZERO - the branch never touches serve/server.py (its commits are the wire schema, the codecs, conv_identity.hpp, generate.cpp and their tests) | nothing stays because of it |
| saguaro/q1-int-p3d | 8136ddd990 | edits `ensure_engine` (merge-base 4562-4577: the docstring's MEM-9 clause + the `self._check_card_room()` call) and `_queue_wait` (7329-7342: the docstring's deadline clause + the `WaitExpired` check in the wait loop) | `ensure_engine` and `_queue_wait` STAY |
| saguaro/q1-p11-server-split-c | 0befbe9e0d (this HEAD) | hunks at old 4531-4569, 7250-7315, 7490-7525, 7592-7614 - the families row only; none of them touches a queue/driver-line function (verified per changed line) | nothing stays because of it; its regions are disjoint from this branch's edits |
| saguaro/q1-int-p11a | 0befbe9e0d (this HEAD) | deletes the bodies of `_restart_with` (4955-4963) and `_restart_on_port` (5081-5087) - the admin split moves them into serve/admin.py as functions of the Service | `_restart_with` and `_restart_on_port` STAY. (Its hunks near `unload` (4701-4850) and `_restart_busy` (5237-5262) are context-only - neither function is changed by the branch, so both stayed movable: `unload` moved, `_restart_busy` moved.) |

So four functions stay put, each because an active branch edits it: `ensure_engine` and `_queue_wait`
(int-p3d), `_restart_with` and `_restart_on_port` (int-p11a). Everything else on the two lines moved.

## What moved

### serve/queues.py (the plan's serve/queue.py line - see D1 for the name) - commit a6287e5c90

Functions of the Service (part C's shape), bodies verbatim (`self.` -> `svc.`, the mechanical diff against the
base checked - only the signature lines differ, as they must):

- `start_queue_watch` - the queue watchdog thread (the QUEUE_* constants it reads are lazy-imported from
  serve/server.py, the house pattern).
- `set_conv_priority` - the conversation's own queue priority (the control's reordering); `priority_level` /
  `PRIORITY_NAMES` lazy-imported the same way.
- `_progress` - the server window's progress line.
- `_turn` - the engine's turn for one request, the `@contextlib.contextmanager`; the Service delegator returns
  the module's context manager (an earlier shape that kept the decorator on the delegator double-wrapped it -
  see the process note below).

`_queue_wait` stays (int-p3d edits it - above).

### serve/driver/ (the engine lifecycle half of ARCH-16's driver line) - commit 43e24ef997

The package's `__init__.py`, same shape, bodies verbatim (same mechanical check):

- `close_for_restart`, `_engine_ready`, `unload` (its one server.py name - `wait_gpu_release` - lazy-imported),
  the idle unload (`idle_limit`, `start_idle_unload` - its loop calls `svc.idle_limit()` / `svc.unload()`
  through the Service, so test_exit_save's instance-level `svc.unload` patch holds), and the `_restart_*`
  guards and spawners (`_restart_busy`, `_restart_into`, `_restart_for_models` - the thread target goes through
  `svc._restart_for_models`).
- The package's own imports (json, os, threading, time, Path, serve.models, serve.update's RESTART_EXIT) cycle
  nothing: none of them imports serve.server. serve/engine_client.py already declares itself the serve-side half
  of the same target; wiring EngineClient into the server is later engine work (GPU-side), not this move-only part.

Stays put beyond the four above: `_reload` / `_save_context` (the reload pair - set_context's, the admin split's),
`reloading` (a status read) and the module-level `_restart_after_answer` (it serves the crash / last-good pages'
`start_again` / `start_last_good` flow beside LoadState - the composition root ARCH-16 keeps; ARCH-16's two
`_restart_*` ranges, old SRV 4847-4980 and 5322-5329, are Service-class ranges and neither covers it).

### The Service's delegators

Twelve thin delegators in serve/server.py (def line + docstring where the method had one - part A's shape), each
a one-line `return <module>.<fn>(self, ...)` with a pointer comment; the import line extended
(`from serve import ds4_vision, driver, errors, ...` - int-p11a's pattern - plus a separate
`from serve import queues as srv_queue` line, aliased because server.py's own `queue` name is the stdlib's,
imported at its line 63 and used throughout). The moved bodies call the Service's other methods through `svc`
(the delegators), so the tests' class- and instance-level patches hold (test_exit_save's `svc.unload`,
test_models' `svc.close_for_restart`, test_model_api / test_switch_who / test_wrong_model's
`Service._restart_into`, test_model_api's `Service.unload`).

## Files and commits

- a6287e5c90 - step 1: serve/queues.py (new, 186 lines) + serve/server.py (+5/-116).
- 43e24ef997 - step 2: serve/driver/__init__.py (new, 139 lines) + serve/server.py (+9/-74).
- Cleanup: NO commit - there was nothing to clean. An AST scan of serve/server.py for names whose only readers
  were the moved bodies found none new: the four names it flags (`annotations`, `engine_environment`,
  `key_list`, `serve`) are pre-existing (identical in the base; `serve` is imported by serve/test_server.py,
  `engine_environment` / `key_list` are base-dead too - out of this move's scope). The QUEUE_TICK_S /
  QUEUE_WEDGED_S / QUEUE_WARN_S constants stay in server.py by design (serve/queues.py lazy-reads them - the
  same pattern as serve/families/count_tokens' lazy ENGINE_VISION read); no import became unused; no stale
  comment; both new files end with a newline.
- Whole-branch diff vs int-p5b: 3 files, +339/-190 (serve/server.py +14/-190: the 12 delegator lines and the
  2 import lines added, 190 body lines moved out). serve/qfn_engine.py: 0-line diff (the extract rule never
  engaged - engines/qfn/serve and tools/saguaro/extract_qfn_engine.py are absent from this tree, the file
  self-declares the source at serve/qfn_engine.py:3, and nothing here touched it).

## Tests run and their results (CPU-only, one at a time, TMPDIR=scratch, CUDA_VISIBLE_DEVICES empty)

The plan's gate is the serve suite: `python -m unittest discover -s serve -p "test_*.py" -t .` on
/opt/llm/saguaro/.venv/bin/python (scratch/serve-suite-*.log).

1. First run (intermediate state, never committed): HUNG - killed at the 1 h guard. The `_turn` delegator had
   kept its `@contextlib.contextmanager` decorator, so `self._turn(...)` returned a context manager of a
   generator that itself returned the module's context manager: every request path through `_answer` died with
   `TypeError: '_GeneratorContextManager' object is not an iterator` (the log's E's) and FIFO-waiting tests
   deadlocked. Fixed before any commit (the delegator now returns the module's context manager). Process note:
   the suite caught it, as the gate exists for.
2. Second run (with serve/queue.py, never committed): Ran 2286, FAILED (failures=33, errors=3, skipped=24) -
   every failure in serve/test_legacy_driver and serve/test_stop. Root cause, one: a serve/queue.py shadows the
   stdlib `queue` for every process that runs with serve/ on its sys.path - `python serve/server.py`
   (test_stop's server_cmd) and `python serve/fake_legacy_engine.py` (test_legacy_driver's spawn) both hit
   `AttributeError: module 'queue' has no attribute 'Queue'` at import and died, the handshakes came eof.
   Fixed by the rename below (D1) before the first commit.
3. After step 1 (serve/queues.py, commit a6287e5c90): **Ran 2286, OK (skipped=24)** - 1299 s.
4. After step 2 (serve/driver/, commit 43e24ef997 - the final tree): **Ran 2286, OK (skipped=24)** - 1175 s.

The counts match the int-p5b base review's exactly (2286 OK, skipped=24); the plan's two load-flaky
real-subprocess tests (serve/test_load_crash's RealCrash, serve/test_starting's RealStart - the documented
`p.wait(15)` TimeoutExpired pair) passed in both final runs, so no once-rerun is owed. No test file was
touched or weakened: the move adds no test and changes none.

Inline exercises (scratch scripts, not test modules) over the real delegators on a stub Service: the queue
four - `_turn`'s plain / queued / exception paths and the `stat.fifo_prio` release naming, `_progress`,
`start_queue_watch`'s once-only thread start, `set_conv_priority`'s 404 / 400 / regrade-through-the-row; the
driver eight - `_engine_ready`, `idle_limit`'s three shapes, `unload`'s unsupported / not loaded / busy /
unloaded paths, `_restart_busy`'s two guards, `_restart_into`'s switch note + thread through the Service,
`close_for_restart`'s ending-anyway. All passed.

Lints: tools/lint/err_lint.py rc 0 (clean); tools/lint/layering.py rc 0 - 7 edge classes, the same classes the
tree carries (kernels->runtime 64, server->tools 18, server->root 11, server->engine 10, artifact->runtime 1,
kernels->families 1, runtime->tests 1; 106 sites) - serve/queues.py and serve/driver/ add no new class (their
imports are serve-internal, the serve.server read lazy). stdout_lint is C/C++-only, not engaged.

## Deviations (disclosed)

- **D1 - the module is serve/queues.py, not the plan's serve/queue.py.** A serve/queue.py shadows the stdlib
  `queue` for every process with serve/ on its sys.path (server.py run as a script, the fake engines spawned as
  scripts): `import queue` finds it and `queue.Queue` dies - run 2 above proved it (33 failures + 3 errors,
  all in the two subprocess-spawning modules). The rename is forced, and follows the house's precedent for a
  forced rename (part A's D1, nvml_pids -> gpu_map.py). serve/queues.py shadows nothing; the plan's and
  ARCH-16's name is recorded in the module docstring. ARCH-16's serve/queue.py line and any later part's plan
  text should read serve/queues.py.
- **D2 - the report is committed, against the plan's "untracked" note.** The run instruction says commit it;
  the shared info/exclude names REPORT-*.md (the house way past it is `git add -f`, as parts A, B and C did);
  tracking status only.
- **D3 - the suite cadence is complete, with two failed runs disclosed.** The plan wants the suite green after
  each commit: runs 3 and 4 gate the two commits exactly. Runs 1-2 (the hung run and the shadowing run) gated
  intermediate states that were never committed; both their causes are above and fixed in the committed state.

## Open questions

- **O1 - the rename's reach.** serve/queues.py is this tree's fact; if the manager keeps ARCH-16's serve/queue.py
  name anywhere, the integration has to carry the rename (the module docstring says why). The same trap applies
  to any future part: a serve/ module name that is also a stdlib module name (queue, types, copy, signal, ...)
  shadows it for the script-run processes.
- **O2 - int-p3d's landing.** `ensure_engine` and `_queue_wait` stay in serve/server.py; int-p3d's hunks (the
  `_check_card_room` call, the `WaitExpired` deadline) apply as they are. If int-p3d lands before a later split
  part revisits these two, they may become movable then - the plan's rule is per the branch state at the move.
- **O3 - int-p11a's merge.** Its admin split calls `svc._restart_busy` / `svc._restart_into` /
  `svc._restart_for_models` - all three are now serve/driver/ delegators, so its admin.py works unchanged.
  One expected conflict: the `from serve import ...` line at server.py:86 (int-p11a adds admin/auth, this
  branch adds driver) - the trivial union, the same shape int-p11a's own split-a+split-b merge resolved.
  split-c's regions are disjoint from this branch's edits (verified per changed line), so it merges clean.
- **O4 - `_restart_after_answer` stays.** Read: ARCH-16's `_restart_*` ranges are Service-class ranges; the
  module-level function serves the composition root's crash / last-good flow. If the manager wants it under
  serve/driver/, it is a small follow-up move (its two callers are `start_last_good` / `start_again`).
- **O5 - the QUEUE_* constants stay in server.py** (serve/queues.py lazy-reads them, the ENGINE_VISION pattern).
  Moving them to serve/queues.py would put them beside their only reader; left as they are to keep the diff
  move-only. The manager's call.

## GPU owed to the manager

None from this diff: a CPU-only Python move - no CUDA/HIP binary built or run, no engine started, no
nvidia-smi. The int-p5b report's GPU list (the merged tree's CUDA + HIP gfx906 builds, the wire-3
paused/resumed/bwait emission with its builds and the frame mode's live end-to-end, the rank key's landing on
card, the migration's P5 exit items) is unchanged and still owed; the EngineClient-into-server wiring that
serve/driver/ will eventually carry is engine-side, GPU-side work, listed there as future work.

## Rules checked

No SPEC/plan/generated file touched (the diff is serve/server.py + the two new modules + this report); no
secrets; no path outside the worktree (scratch/ for the logs and the exercise scripts); named-path commits, no
git add -A; no git stash, no cd/cd .., no pkill/pgrep -f; no sub-agents; no questions asked; relative paths
only (the venv's interpreter the one allowed exception); no Co-Authored-By / Claude-Session / Assisted-by
lines; serve/qfn_engine.py untouched (0-line diff); only the plan's named test (the serve suite, plus the two
once-reruns the plan allows - not needed, both passed) run, one at a time.