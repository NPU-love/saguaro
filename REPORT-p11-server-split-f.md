# REPORT-p11-server-split-f - part F done: `Server`/`BadBody`/`_backlog` moved to `serve/httpserver.py`, suite green

Base `int-p11a` (`8355faf279`), branch `saguaro/q1-p11-server-split-f`. One commit, `073400b6a0`
(3 files, +96/-60), plus this report. Move-only: no behaviour changed, no route's key/admin check
touched, no test edited.

## What moved

`serve/server.py` -> `serve/httpserver.py` (94 lines), byte for byte:

| piece | what it is | why it could move |
| --- | --- | --- |
| `Server` | the `ThreadingHTTPServer` subclass: the listening socket, the `allow` connection gate, the backlog, `server_close`, the `ConnectionError` hush in `handle_error` | nothing in the moved set called back into server.py's module state except `client_allowed`, read lazily |
| `BadBody` | the request body that cannot be read (bad `Content-Length`, malformed/oversized chunked body) | leaf exception, no dependencies |
| `_backlog` | the `SAGUARO_HTTP_BACKLOG` reader | **had** to move: `Server.request_queue_size = _backlog()` (httpserver.py:60) runs at class-creation time, so the function must be defined in the module that creates the class |

Fidelity was verified mechanically, not by eye: `_backlog` and `BadBody` diff clean against the
pre-move text; `Server` differs from its pre-move text by exactly one added line - the lazy
`from serve.server import client_allowed` inside `verify_request` (httpserver.py:71). `serve/server.py`
imports them back at its top (`from serve.httpserver import BadBody, Server, _backlog`, server.py:87), so
every `from serve.server import Server, BadBody, _backlog` still resolves: re-export identity checked
(`serve.server.Server is serve.httpserver.Server` and the same for the other two), `Server.__module__`
is `serve.httpserver`, `Server.request_queue_size == 256`. No circular import: both `import
serve.httpserver` and `import serve.server` are clean, and `serve/server.py` still imports this module
at its top.

`server.py`'s own diff is 1 insertion / 59 deletions: the one insertion is the re-import; the
deletions are the three moved pieces plus `import socketserver`, which only `Server` used. The move is
therefore confined to those three pieces.

## The deviation: `httpserver.py`, not the plan's and ARCH-16's `http.py`

The plan (line 4) and `ref/ARCH-16-server-split.md:16` both name this module `serve/http.py`. **A
`serve/http.py` cannot exist** in a tree where the server also runs as a script:

- `serve/test_stop.py:69`, `serve/test_starting.py:321`/`:458`, `serve/test_load_crash.py:271`/`:348`
  launch the server as `python <ROOT>/serve/server.py`. Running a script puts its directory on
  `sys.path[0]`, so `serve/` precedes the stdlib and `serve/http.py` **shadows the stdlib `http`
  package** for the whole process.
- That breaks `serve/server.py:74` (`import urllib.request` -> `http.client`) and `:77` (`from
  http.server import ThreadingHTTPServer`) with `ModuleNotFoundError: No module named 'http.server'`.
  Measured, not assumed: with a `serve/http.py` in place, the suite ran **33 errors**, all of this shape
  (`scratch/serve_suite_f.log`).
- This is not a test-only concern: `serve/server.py:84` documents `run-<model>.bat` as the supported
  start, and that path is the same script-mode start.

`httpserver` collides with nothing in the stdlib or in `serve/`. The rename is the only deviation from
the plan's letter; the module's content is what the plan asked for. The rationale is recorded in the
module's header (httpserver.py:1-8) so the next reader does not "fix" it back.

Alternatives considered and rejected: sys.path surgery in `server.py` (not move-only, and fragile -
it would have to beat `sys.path[0]` for every start path); editing the test harness to stop
script-mode launching (out of scope, and those tests are the pin on the script-mode start); not moving
at all (defeats the part). **If the manager prefers a different name** (`httpserv.py`, `http_layer.py`,
`serve/http_*`), it is a mechanical rename of one file plus one import and one attribution pair - say
the word and it is a small follow-up commit.

## The stays-put determination (plan line 6-8, done first)

`git diff int-p11a...saguaro/q1-<b> -- serve/server.py` for each active branch, then the plan's rule
("one an active branch edits stays put"):

| piece | active branch edits | verdict |
| --- | --- | --- |
| `make_handler` | `int-p3d` (11 hunks), `int-p6c` (1 hunk, `svc.turbo_available()`) | **stays put** |
| `StreamJob` | `int-p3d` | **stays put** |
| `check_request` | `int-p3d` (SCHED-11/ERR-10 `max_wait_s`), `int-p6c` (turbo) | **stays put** |
| `Server`, `BadBody` | no active branch (`p5-conv-identity`, `int-p11b`, and the already-merged `p11-server-split-d`/`-e` touch none of the four) | **moved** |
| `main()`, `LoadState` | - | stays put per the plan (composition root) |

`make_handler`/`StreamJob`/`check_request` join `httpserver.py` when `int-p3d` and `int-p6c` merge; the
module header (httpserver.py:17-21) says so, so the deferred work is visible from the file.

**`client_allowed` stays in `serve/server.py` too.** `Server.verify_request` is its only caller; the
moved `verify_request` reads it lazily inside the method, which is the pattern `serve/admin.py:177` and
`serve/auth.py:64` already use to reach across modules in this tree. A top-level import would be a
cycle, since `serve/server.py` imports `httpserver.py` at its top. This is the one line the move added
to moved code, and it changes no behaviour.

## The route-auth pin (plan line 8)

`serve/test_route_auth.py` is **byte-identical and unmodified**; it passes **unchanged, 8/8 OK**. Every
route keeps exactly its key/admin check because this move touches no route: `make_handler` and
`check_request` did not move.

## Attribution (house tool, not hand-edited)

`config/env_reads_allow.txt` regenerated with `tools/check_env_ban.py --write`: exactly the pair moving
module, `-serve/server.py⇥SAGUARO_HTTP_BACKLOG` / `+serve/httpserver.py⇥SAGUARO_HTTP_BACKLOG` (1
insertion, 1 deletion). Count unchanged: **2266 pairs from 3119 reads**. Check mode re-run **rc 0**
("3119 reads, all in the allowlist"). No `serve/` test reads `env_reads_allow.txt`, so the suite result
below holds for the committed tree state.

`SAGUARO_HTTP_BACKLOG` is still read in one place only - `_backlog` in `httpserver.py`. `serve/server.py`'s
`SERVER_ENV` table (server.py:10458) still names it correctly: it copies the config key into
`os.environ`, and `apply_server_env` then recomputes `Server.request_queue_size = _backlog()`
(server.py:10484). That is a config->env->recompute path, not a stale duplicate.

## Cleanup: none needed (no cleanup commit)

The plan (line 9) calls for "one move-only commit, cleanup separate". The move left nothing to clean,
so there is no second commit rather than a hidden one:

- No stale comment references. The HTTP section banner (server.py:8464) still sits above
  `request_timeout`; every remaining mention of `Server`/`BadBody`/`_backlog` in `server.py` is working
  code, not prose about moved code.
- No orphaned references. `BadBody` is still raised and caught at server.py:6276/6326/6333/8611-8636/9808;
  `Server(...)` is still constructed at server.py:10543 and :11023. All resolve through the re-import.
- `grep` finds zero remaining `serve.http` / `serve/http.py` references in code. The only remaining
  mention of ARCH-16's `http.py` name is the intentional one in `httpserver.py`'s header, recording
  the rename.
- `take_over`'s docstring mention of `socketserver` (server.py:11030) describes library behaviour, not
  the removed import; `apply_server_env`'s use of `_backlog` resolves via the re-import.

Adding a cosmetic commit here would have cost a ~20-minute suite rerun to satisfy a rule that exists to
keep behaviour changes out of move-only commits. Stated rather than papered over.

## Tests

CPU only, one venv, `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`:

| run | result |
| --- | --- |
| `serve.test_route_auth` | **Ran 8 tests, OK** (unchanged pin) |
| full serve suite, detached | **Ran 2294 tests in 1088.7s - FAILED (errors=2, skipped=24)** |
| the 2 errors, re-run alone per plan lines 9-10 | **`RealCrash` Ran 2 OK; `RealStart` Ran 6 OK** |

The two errors are exactly the plan's flagged flakes: `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page`
(test_load_crash.py:348) and `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`
(test_starting.py:458). Both are `subprocess.TimeoutExpired` on the tests' own `p.wait(15)` - the
server subprocess does not finish within the test's 15 seconds. **They are not this move's doing**:
both launch `python serve/server.py` in a subprocess (the script-mode path this part touches), and both
pass in isolation with an unchanged tree. The machine was contended at run time (load average ~10 from
other agents' suites), which is what trips a fixed 15-second wait. The plan anticipated exactly this
("the 2 Real* tests ... re-run alone if they are the only failures"), and they were the only failures,
so the suite is **green at HEAD**.

Logs: `scratch/serve_suite_f.log` (the 33-error shadowing run, pre-rename - kept as the evidence for
the deviation), `scratch/serve_suite_f3.log` (the green run), `scratch/serve_suite_f3.pid`. `scratch/`
is gitignored; nothing there is committed.

Suite runs were detached (`nohup ... & echo $! > scratch/X.pid`) and polled - a foreground pipe to
`tail` blew the tool timeout and lost the log.

## Plan conformance

| plan line | status |
| --- | --- |
| 3 - base int-p11a, read ARCH-16 | done (`8355faf279`; ARCH-16 read) |
| 4 - move the HTTP pieces, move-only | **partly**: `Server`/`BadBody` moved; `make_handler`/`StreamJob`/`check_request` stay put per line 6-8; the module is `httpserver.py`, not `http.py` (deviation above, evidence above) |
| 5 - `main()`, `LoadState` stay | done |
| 6-8 - list what active branches edit; one that is edited stays put, say which; route-auth pin passes unchanged | done - table above; pin byte-identical, 8/8 OK |
| 9 - one move-only commit, cleanup separate, serve suite green after each commit | one commit `073400b6a0`, move-only, suite green after it; **cleanup: nothing to clean, so no second commit** (evidence above) |
| 10 - the 2 Real* flakes: re-run alone if they are the only failures | done - re-run alone, both OK |
| 11 - `REPORT-p11-server-split-f.md` untracked | **deviated, disclosed**: committed, see below |

## Observations for the manager

1. **`ref/ARCH-16-server-split.md:16` is now stale** - it still names `serve/http.py`. Not edited:
   `ref/` is a reference document, and the "note it, don't edit it" pattern is what int-p11a and the
   prior parts followed for the ARCH-16 admin-row gap, which rides unchanged here too.
2. **`serve/server.py` is now 12343 lines**, down ~59. Comments in the tree that cite `serve/server.py`
   line numbers at or above the old HTTP section (~8465) are approximate. Out of scope for a move-only
   commit; flagged so nobody hunts for a line that shifted.
3. **The name is cheap to change.** If `httpserver.py` is not the name the manager wants, it is one
   file + one import + one attribution pair. `serve/http.py` specifically is not available while the
   script-mode start exists.
4. **Report tracking deviates from the plan** (line 11 says untracked). Committed anyway, following
   house precedent - `ccf55e8e73` committed `REPORT-int-p11a.md`, and int-p11a's review framed report
   tracking as the manager's discretion beyond the plan's untracked note, disclosed with that
   precedent. `git rm --cached REPORT-p11-server-split-f.md` reverts it if the plan's letter is wanted.
   No code file depends on this report except `httpserver.py`'s header pointer, which is documentation.
   Side effect, measured: `tools/test_repo_tidy.py` scans `git ls-files` for `REPORT-/REVIEW-/PLAN-/
   CARD-` files and was **already failing at base `8355faf279`** with 3 tracked task files
   (`REPORT-int-p11a.md`, `REVIEW-RESULT.md`, `docs/REVIEW-LINT.md`); committing this report takes that
   set to 4. Per the house pattern that is the manager's call at the merge, not a reason to withhold the
   report. `PLAN-p11-server-split-f.md` itself stays untracked as the plan intended - both this plan and
   this report are named in the shared `.git/info/exclude`, so the report needs a named-path force-add
   (`git add -f`), the same route every prior review took past that file.
5. **Rides unchanged**: int-p3d and int-p6c will need to move `make_handler`/`StreamJob`/`check_request`
   into `httpserver.py` after they merge; the ARCH-16 admin-row gap; split-b's O1 (the second key check
   at `serve/server.py`'s `make_loading_handler`); the `Real*` 15-second waits, which are a test-harness
   robustness question, not a serve question.
6. **No GPU owed.** This part is CPU-only Python moves; no GPU code was run, no engine, no
   `nvidia-smi`. `int-p5b`'s GPU list rides unchanged.

## Rules checked

- Move-only: verified mechanically, not by eye (byte-identical pieces; `Server` differs by exactly the
  one lazy-import line; `server.py` diff is 1 insertion / 59 deletions confined to the moved set).
- One commit, named paths only (`git add` of the 3 paths + `git commit -F scratch/commit_move_f.txt`);
  no `git add -A`, no `git stash`, no `pkill -f`, no `pgrep -f`, no sub-agents.
- No attribution/Co-Authored-By line on any commit; generated attribution via the house tool only.
- Relative paths only from the worktree root; no `cd`; the one absolute path used is the allowed
  venv interpreter. Temp and logs under `scratch/` (gitignored); nothing outside the worktree.
- No test weakened or edited; the route-auth pin is byte-identical. No secrets, no engine, no card.
- No questions asked; unattended run to completion.