# REVIEW-RESULT.md — p11-server-split-f local agent review: MERGE-WITH-NITS

Verdict: MERGE-WITH-NITS. Read-only review of `git diff 8355faf279..HEAD` (the move-only commit
073400b6a0, 3 files +96/-60, and the report commit ba6e55b117; 4 files +293/-60 in total) against
PLAN-p11-server-split-f.md and REPORT-p11-server-split-f.md. Two nits, both about the one line the
move added to moved code: N1 the lazy `client_allowed` import re-executes server.py in script mode
(inert, measured, but no test covers that path), N2 the report's script-mode test citations
overstate coverage. Every plan item is done; the two deviations (the module name, the report's
tracking) are disclosed with evidence I re-verified — the stdlib shadowing reproduced, the
stays-put determination re-derived independently, the route-auth pin byte-identical and passing,
and the serve suite green under the plan's own Real* flake rule (re-run by me). No test weakened
(no test file is in the diff at all); no finding rises above nit.

## What I verified independently (file:line throughout)

**Move fidelity, mechanically.** `_backlog` (serve/httpserver.py:38-42) and `BadBody`
(:45-50) diff clean against the pre-move text (base serve/server.py:8465-8469, :8493-8498);
`Server` (:53-94) differs from its pre-move text (base :10473-10514) by exactly one added line —
the lazy `from serve.server import client_allowed` inside `verify_request`
(serve/httpserver.py:71). `_backlog` had to move: `request_queue_size = _backlog()`
(serve/httpserver.py:60) runs at class-creation time. serve/server.py's diff is exactly the three
moved pieces out, the `socketserver` import out (only `Server` used it — the one remaining
mention is the `take_over` docstring at serve/server.py:11030, prose about library behaviour) and
the re-import in (serve/server.py:87): 12401 -> 12343 lines, 1 insertion / 59 deletions.

**Re-export and no cycle.** `serve.server.Server is serve.httpserver.Server` (and `BadBody`,
`_backlog`), `Server.__module__ == serve.httpserver`, `request_queue_size == 256` — all checked by
me. Both import orders are clean, and `python serve/server.py` reaches ready (script-mode import
rc 0). Every in-tree consumer resolves through the re-import: serve/test_server.py:4374
(`from serve.server import Server, parse_allow`) and :4361 (`client_allowed`), the `BadBody`
raise/catch sites (serve/server.py:6276, :6326, :6333, :8611-8636, :9808), the `Server(...)`
constructions (serve/server.py:10543, :11023), `SERVER_ENV`/`apply_server_env`'s recompute
(serve/server.py:10458, :10484).

**Stays-put determination re-derived independently** (plan lines 6-8; my merge-base-aware script
scratch/review-f/stays_put.py, which maps each branch's diff hunks onto the pieces in *its own*
merge-base's server.py): int-p3d edits `make_handler`, `StreamJob` and `check_request` (merge-base
8136ddd990); int-p6c edits `make_handler` and `check_request` (merge-base 3a4977c09b);
p5-conv-identity, p11-server-split-d, p11-server-split-e and int-p11b touch none of the six
pieces. No active branch edits `Server`, `BadBody` or `_backlog` — the move set is exactly what the
plan's rule allows, and the report's table (REPORT-p11-server-split-f.md:63-69) matches.
`main()`/`LoadState` stay in server.py per plan line 5 (serve/server.py:11843, :10638).

**The http.py -> httpserver.py deviation, evidence re-verified.** I reproduced the shadowing
myself: with a serve/http.py present and the server run as a script, `from http.server import ...`
dies with `ModuleNotFoundError: No module named 'http.server'; 'http' is not a package`
(scratch/review-f/shadow/). The coder's 33-error evidence log is real (scratch/serve_suite_f.log:
28 FAIL + 5 ERROR, all the shadowing shape, tracebacks pointing at the then-existing serve/http.py
line 30). The script-mode start the name would break is real and documented (serve/server.py:84,
the run-<model>.bat path). The rename is disclosed (REPORT-p11-server-split-f.md:31-56) and
recorded in the module header (serve/httpserver.py:1-8); ref/ARCH-16-server-split.md:16 is flagged
stale by the report and left unedited (ref/ house rule).

**Route-auth pin (plan line 8).** serve/test_route_auth.py is byte-identical (0-line diff vs base);
re-run by me: **8/8 OK**. No test file of any kind is in the diff; nothing was weakened.

**Locks, threads, stdout.** The move adds no lock, no thread, no print: the moved `Server` is
byte-identical except the one lazy-import line, and verify_request's refusal print keeps flush=True
(serve/httpserver.py:80-81). The lazy import takes only Python's import lock; an AST scan of
server.py's module-level statements (the code a re-import would run) finds only `sys.path.insert`,
constant assigns and `atexit.register` — no SAGUARO lock is held at import time, so no nested
acquire. ThreadingHTTPServer semantics are unchanged.

**Feature-OFF behaviour.** Pure move-only refactor, no flag; in module mode the added line is a
dict lookup. The one new runtime behaviour is the script-mode case (N1 below), measured inert.

**Generated files.** serve/qfn_engine.py: 0-line diff (not in the diff at all); engines/qfn/serve
is absent, so the extract_qfn_engine.py rule never engaged. config/env_reads_allow.txt moved via
its house tool's output: the diff is exactly the one pair (serve/httpserver.py:919 in, serve/server.py's
out); `SAGUARO_HTTP_BACKLOG` is read in one place only (serve/httpserver.py:40); the count is
unchanged (2266 pairs = 2271 lines - 5 header lines, both at base and HEAD). I verified the table
by grep/count rather than re-running check_env_ban — it is not one of the plan's named test
modules.

**Tests — re-run by me, CPU-only, one module at a time** (/opt/llm/saguaro/.venv/bin/python,
TMPDIR=scratch, CUDA_VISIBLE_DEVICES empty): serve.test_route_auth **8 OK**; the full serve suite at
HEAD (`unittest discover -s serve`, detached, scratch/review-f/serve_suite_review.log): **Ran 2294
in 1254.1s — FAILED (errors=2, skipped=24)**, the two errors exactly the plan's flagged Real* pair
(serve/test_load_crash.py:348, serve/test_starting.py:458), both `subprocess.TimeoutExpired` on the
tests' own `p.wait(15)` in their wrapper children, and the only failures; per plan lines 9-10
re-run alone: serve.test_load_crash **18 OK**, serve.test_starting **24 OK** — green under the
plan's own rule. The coder's run shows the same two errors (scratch/serve_suite_f3.log) and the
same solo passes; the flake reproduced twice under contention and passed alone twice — environmental,
as the report judges.

## Findings

**N1 (nit) — the lazy import re-executes server.py in script mode; "it changes no behaviour"
(REPORT-p11-server-split-f.md:77-78) is overstated for that path.** When the server runs as
`python serve/server.py` the running module is `__main__`, so `from serve.server import
client_allowed` (serve/httpserver.py:71) on the first connection executes the whole 12,343-line
server.py a second time, as `serve.server`. Measured (scratch/review-f/script_mode_sim.py):
+2.4 MiB RSS, ~0.01s one-time, atexit handlers 1 -> 2 — the duplicate `end_spawned` registration
(serve/server.py:11238) is inert because the copy's `_SPAWNED` is empty (script mode tracks spawns
in `__main__`, serve/server.py:11183-11190) and `end_spawned` is idempotent. Functionally correct:
verified end to end on a real script-mode server (mock engine, CPU-only) — first GET / answered 200
in 34 ms (that request carrying the re-import), /health 200, clean shutdown
(scratch/review-f/e2e/). Two consequences for the manager: nothing in the suite exercises
verify_request in true script mode (N2), so a regression on this line would not be caught; and the
cleaner alternative — moving `client_allowed` into httpserver.py, `verify_request` being its only
caller — was outside the plan's move list, while the lazy pattern itself is the tree's own
(serve/admin.py:177, serve/auth.py:64). No action owed to merge; fold into the part that next
touches the allow gate if the manager prefers.

**N2 (nit) — the report's script-mode citations overstate coverage.** REPORT-p11-server-split-f.md:36
cites serve/test_starting.py:321/:458 and serve/test_load_crash.py:271/:348 as launching the server
as `python <ROOT>/serve/server.py`; the cited lines are the WRAPPER scripts' internals, and both
wrappers launch module-mode (`import serve.server as S` — serve/test_starting.py:319,
serve/test_load_crash.py:269). The only true script-mode launcher among the files cited is
serve/test_stop.py:69 — and it issues no HTTP request, so it never reaches verify_request. The
deviation's substance is unaffected (the shadowing is reproduced independently above, and
serve/server.py:84 documents the script-mode start on its own), but the coverage picture behind N1
comes from this citation, and the report's "33 subprocess-launching serve tests" phrasing
(REPORT-p11-server-split-f.md:43) inherits the overstatement.

## Plan conformance

| # | PLAN-p11-server-split-f.md item | Status |
|---|--------------------------------|--------|
| 1 | line 3: base int-p11a; read ref/ARCH-16-server-split.md | done — base 8355faf279 is int-p11a's tip; ARCH-16 read (its :16 row is the move list's source) |
| 2 | line 4: move only the HTTP pieces — make_handler, StreamJob, Server, BadBody; check_request becomes http.py's schema validator | done with disclosed deviation — Server + BadBody (+ `_backlog`, a class-body dependency) moved byte for byte into serve/httpserver.py; make_handler/StreamJob/check_request stay per the plan's own lines 6-8 rule (re-derived independently above); the module is httpserver.py because serve/http.py shadows the stdlib http package in script mode — failure reproduced by me, rename disclosed with evidence and offered as a cheap follow-up |
| 3 | line 5: main() and LoadState stay in server.py (composition root) | done — serve/server.py:11843, :10638 |
| 4 | lines 6-8: list which pieces the active branches change; one an active branch edits stays put, say which | done — the report's table (REPORT-p11-server-split-f.md:63-69); I re-derived it merge-base-aware and it matches: int-p3d edits make_handler/StreamJob/check_request, int-p6c edits make_handler/check_request, no active branch edits the moved set |
| 5 | line 8: the route-auth table test passes unchanged — every route keeps exactly its key/admin check | done — serve/test_route_auth.py byte-identical (0-line diff); re-run by me 8/8 OK; no route code moved |
| 6 | line 9: one move-only commit, cleanup separate, serve suite green after each commit | done — 073400b6a0 (move-only, fidelity verified byte for byte above); ba6e55b117 adds only the report; no cleanup was owed (verified: zero stale `serve.http` references in code, all BadBody/Server uses resolve through the re-import); my suite run at HEAD: 2294 tests, the only failures the two plan-flagged Real* flakes |
| 7 | lines 9-10: the 2 Real* tests — re-run alone if they are the only failures | done — they were the only failures in both the coder's run and mine; I re-ran them alone per the rule: serve.test_load_crash 18 OK, serve.test_starting 24 OK |
| 8 | line 11: REPORT-p11-server-split-f.md untracked | done with disclosed deviation — the report is committed (ba6e55b117) past the plan's untracked note, following house precedent (ccf55e8e73 committed REPORT-int-p11a.md; the int-p11a review 8355faf279 accepted the same shape, and its review row 10 records report tracking as the manager's call); the report itself is written and complete; PLAN-p11-server-split-f.md itself stays untracked past the shared info/exclude, as the plan intended |

No item is left undone by the coder; the two deviations are naming/tracking of finished work, both
disclosed with evidence, neither a skipped or put-off requirement. Per the brief's binding rule I
checked specifically for items skipped or put off: there are none — the move happened, the pin
passes, the suite is green under the plan's own flake rule, and no test was edited or weakened.

## Observations for the manager (non-blocking)

- **O1** — ref/ARCH-16-server-split.md:16 is stale (still names serve/http.py); disclosed, ref/
  left unedited per the house note-don't-edit pattern. The module rename is the manager's call
  (REPORT-p11-server-split-f.md:165-167): one file + one import + one attribution pair, but
  serve/http.py specifically is not available while the script-mode start exists.
- **O2** — the report's tracking (conformance row 8) grows tools.test_repo_tidy's flagged set by
  one (it was already in the documented baseline failure set); the tracking call is the
  manager's, per the int-p11a review's row 10.
- **O3** — the Real* 15-second waits (serve/test_load_crash.py:348, serve/test_starting.py:458)
  flaked under contention in both runs and passed alone both times: a test-harness robustness
  question, carried, not this move's doing (the move touches neither test's path in module mode).
- **O4** — serve/server.py is now 12343 lines; comments citing its line numbers at or above the
  old HTTP section (~8464) are approximate. Disclosed (REPORT-p11-server-split-f.md:162-164).
- **O5** — rides unchanged: int-p3d and int-p6c will need to move make_handler/StreamJob/
  check_request into httpserver.py after they merge (recorded in the module header,
  serve/httpserver.py:17-21); split-b's O1 (the second key check at serve/server.py's
  make_loading_handler); the ARCH-16 admin-row gap.

## GPU work owed to the manager

None added — this part is CPU-only Python moves (no engine source, no C++, no generated file, no
card path). int-p5b's list rides unchanged. I ran no GPU code: no CUDA/HIP binary, no engine, no
nvidia-smi; every test run carried CUDA_VISIBLE_DEVICES empty (the one script-mode e2e probe too;
its NVML stats reader is passive monitoring, the same thread the suite's own server starts carry).

Rules checked: none touched — plans/arch-next/SPEC-saguaro.md is absent from this worktree (ref/
carries only ARCH-16-server-split.md), and the diff is serve/-internal move-only Python plus the
one attribution pair the moved read owns; the rules the content implements are the plan's own
(move-only, stays-put, pin-unchanged, suite-green-per-commit). review_lint OK.

REVIEW-RESULT.md the only file written and committed (named-path add, replacing the base's
int-p11a review copy per the house pattern); no code edited; no GPU, no engine, no nvidia-smi; no
path outside the worktree read, listed or written; no sub-agents; no questions asked; relative
paths only; no cd, no cd .., no git stash, no git add -A; no attribution lines; the plan's named
test modules run one at a time (serve.test_route_auth, the full serve suite, serve.test_load_crash,
serve.test_starting); temp files and logs under scratch/review-f/ (gitignored).