# REVIEW-RESULT - p11-server-split-d (P11 item 1, part D: serve/queues.py + serve/driver/ out of serve/server.py)

MERGE-WITH-NITS

Read-only review of `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (base int-p5b; 3 commits:
a6287e5c90 queues move, 43e24ef997 driver move, 914cac4908 the report; 4 files, +517/-190) against
PLAN-p11-server-split-d.md and REPORT-p11-server-split-d.md. Every load-bearing claim re-verified in this
worktree myself (commands and logs under scratch/, gitignored); the two report inaccuracies below are the
reason this is not a bare MERGE - the code is sound, the report's record needs the corrections N1/N2 before
the manager plans the merges from it. No GPU, no engine, no nvidia-smi, no CUDA/HIP binary built or run
anywhere in this review; CPU-only.

## What the diff is

A move-only split of two Service lines out of serve/server.py, per ref/ARCH-16-server-split.md:10-11.
serve/queues.py (the plan's serve/queue.py line - see D1/N4 below): `start_queue_watch`,
`set_conv_priority`, `_progress`, `_turn` (serve/queues.py:29-186). serve/driver/__init__.py (the engine
lifecycle half of the driver line): `close_for_restart`, `_engine_ready`, `unload`, `idle_limit`,
`start_idle_unload`, `_restart_busy`, `_restart_into`, `_restart_for_models` (serve/driver/__init__.py:32-139).
Twelve one-line delegators in serve/server.py keep the Service surface; `_queue_wait`, `ensure_engine`,
`_restart_with`, `_restart_on_port` stay (an active branch edits each - the plan's rule), plus
`_reload`/`_save_context`/`reloading` and the module-level `_restart_after_answer` (not this line's; the
report's O4 reading is right - ARCH-16's two `_restart_*` ranges, ref/ARCH-16-server-split.md:10, are
Service-class ranges and serve/server.py:11589 sits outside the class).

## Findings

### Blocking

None. No correctness bug: all twelve moved bodies are byte-identical to the base modulo the mechanical
`self` -> `svc` + dedent (my line-by-line AST comparison, scratch/verbatim.py, all twelve VERBATIM); the
lazy imports are the only lines the move adds; locks, threads and prints are untouched (bodies verbatim);
the delegators pass every argument positionally in signature order and `_turn`'s delegator correctly drops
`@contextlib.contextmanager` and returns the module's context manager (both call sites,
serve/server.py:7019 and :7997, use `with`); the lazy reads resolve (QUEUE_TICK_S/QUEUE_WEDGED_S/
QUEUE_WARN_S serve/server.py:337-339, PRIORITY_NAMES :403, priority_level :406, wait_gpu_release :235);
no circular import (serve/driver imports serve.models + serve.update, neither imports serve.server;
serve/queues imports stdlib only; `import serve.server, serve.queues, serve.driver` with
CUDA_VISIBLE_DEVICES empty: OK); the lazy imports all run at function top before any lock is held, so no
non-reentrant lock is nested and no lock is held across an import; the moved bodies reach other Service
methods only through `svc`, so every test patch holds (test_exit_save.py:474,480 instance `svc.unload`;
test_models.py:877,897 instance `svc.close_for_restart`; test_model_api.py:173 class `Service.unload`,
:184 class `Service._restart_into`; test_switch_who.py:51; test_wrong_model.py:211). The only caller of a
moved method outside serve/server.py is serve/update.py:344 `svc.close_for_restart()` - through the
delegator, unchanged. No test file touched, no assertion weakened (the diff is 4 files, none a test); the
suite really exercises the move (test_server.py:3094-3112 and test_response_jobs.py:105-134 drive `unload`
and the idle path directly; test_priority.py and test_load_progress.py drive the queue four). No secrets,
no out-of-repo paths. Generated file: serve/qfn_engine.py 0-line diff, and the generator route is
inapplicable in this tree - engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py are absent
(ls fails), the file self-declares "This file is the source: edit it directly" (serve/qfn_engine.py:3);
nothing was hand-edited. Commits: named paths only (each code commit touches exactly its module +
server.py; the report commit touches only the report); no Co-Authored-By / Claude-Session / Assisted-by
lines in any of the three messages. Feature-OFF behaviour: there is no feature flag - the move is
unconditional and behaviour-preserving by construction (verbatim bodies + thin delegators); the suite
counts match the int-p5b baseline exactly (2286 ran, skipped=24).

### Nits / observations (non-blocking; N1 and N2 are report-record corrections the manager should carry)

- **N1 - the report's step-0 row for p5-conv-identity is factually wrong (REPORT-p11-server-split-d.md:18).**
  It says "ZERO - the branch never touches serve/server.py (its commits are the wire schema, the codecs,
  conv_identity.hpp, generate.cpp and their tests)". The branch does touch serve/server.py: commits
  80e7e48b9a (2026-12-18 06:02) and de5772f20d (08:21 - seven minutes before the report commit 914cac4908,
  so the report was stale as written) edit `turn_fact` (serve/server.py:4043), `RequestStat.__init__` (:4055),
  `_turn_record` (:5661) and `_admission_wait` (:12504) - BPLACE's mode/tier riding the request's live
  record. None of the four is a function on the two lines, so the step-0 conclusion stands (nothing stays
  because of it; my hunk map of the branch's diff against serve/server.py confirms no moved or stayed
  function is touched) and a read-only merge-tree check (true base a8b29c9a0f) shows part D adds no new
  conflict with that branch: 33 conflict markers with or without part D - all pre-existing between
  p5-conv-identity and the int-p5b line itself, p5-conv-identity's own integration business. But the
  manager must not plan from "p5-conv-identity never touches server.py".
- **N2 - the report's O3 claim that split-c "merges clean" is wrong at the import line
  (REPORT-p11-server-split-d.md:155).** split-c's first hunk edits the same `from serve import ...` line
  (serve/server.py:86; adds `families` plus a `from serve.families import qwen, qwen4` line) exactly where
  this branch adds `driver` and `from serve import queues as srv_queue` (serve/server.py:86-87). Read-only
  merge-tree (base 0befbe9e, both true merge-bases): part D + split-c = exactly one conflict, that line -
  the trivial union O3 does disclose for int-p11a (merge-tree also confirms: part D + int-p11a = 1, the
  import line; part D + int-p3d = 29 markers, identical with and without part D, all pre-existing). The
  function-body regions are indeed disjoint - I mapped split-c's hunks (4531-4568, 7250-7314, 7490-7524,
  7592-7613) against every moved and stayed function: none is touched - so "verified per changed line"
  holds for the bodies and fails for the import line. One trivial union conflict, same shape as int-p11a's.
- **N3 - trivial precedent misattribution (REPORT-p11-server-split-d.md:82).** "serve/families/count_tokens'
  lazy ENGINE_VISION read": count_tokens.py exists in neither this tree nor saguaro/q1-p11-server-split-c;
  the lazy read meant is serve/families/__init__.py:91 on split-c (`from serve.server import ENGINE_VISION`
  - "(it stays serve/server.py's; lazy: it imports this module)"). The pattern is real; the file is not.
- **N4 - D1 (the rename) accepted, with the record note.** serve/queues.py instead of the plan's
  serve/queue.py is technically forced: a serve/queue.py shadows the stdlib `queue` for every process with
  serve/ on sys.path - server.py's own `import queue` (serve/server.py:63) would bind to it and `queue.Queue`
  dies in exactly the script-run processes the two subprocess-spawning test modules use (the coder's second
  suite run demonstrated the failure mode: 33 failures + 3 errors, all test_legacy_driver + test_stop). The
  rename follows part A's gpu_map.py precedent and the plan's binding green-suite gate outranks its filename
  note; it is disclosed (D1) and recorded in the module docstring (serve/queues.py:4-8). Carried action for
  the manager: ref/ARCH-16-server-split.md:11's serve/queue.py line and any later part's plan text should
  read serve/queues.py (the report's O1) - and the same trap applies to any future serve/ module named after
  a stdlib module.
- **Observation - my full-suite run hit the documented flaky pair; the plan's own rule covers it.** The
  final tree's suite: Ran 2286 in 1286.7 s, errors=2, skipped=24 - the two errors are exactly the plan's
  two load-flaky real-subprocess tests (serve/test_load_crash.RealCrash.
  test_a_direct_start_stands_with_the_crash_page, serve/test_starting.RealStart.
  test_a_failed_load_stands_with_the_error_and_offers_the_last_config; both `subprocess.TimeoutExpired ...
  timed out after 15 seconds` on the wrapper). They are the only failures, so per the plan I re-ran them
  alone, one at a time: test_load_crash Ran 18 OK (3.8 s), test_starting Ran 24 OK (25.1 s). The gate is
  satisfied under the plan's rule; the coder's two final runs had them pass outright (their record, my run
  is a different draw of a documented environmental flake). The intermediate commit a6287e5c90's green run
  is taken on the report's word (its delta is a subset of the final tree, which passes; D3 discloses the
  two failed runs that gated never-committed states).

## Plan conformance

| # | PLAN item | Status |
|---|---|---|
| P1 | Base: int-p5b | done - HEAD = 0befbe9e0d + a6287e5c90 + 43e24ef997 + 914cac4908 (verified) |
| P2 | Read ref/ARCH-16-server-split.md | done - the report works from its serve/queue.py + serve/driver/ lines (ref/ARCH-16-server-split.md:10-11, verified present and quoted) |
| P3 | Touch only the two lines: serve/queue.py (`_turn`, `_queue_wait`, `_progress`, `start_queue_watch`, `set_conv_priority`) and serve/driver/ (`ensure_engine`, `_engine_ready`, `close_for_restart`, `unload`, the idle unload, the `_restart_*` group) | done - diff is serve/server.py + serve/queues.py + serve/driver/__init__.py + the report only; no other module touched; D1's rename (serve/queues.py) accepted, N4 |
| P4 | First, list which of the two lines' functions the active branches change; one an active branch edits stays put (say which) | done - the table (REPORT:16-21) covers all four branches; the four stays verified by my own hunk maps: `ensure_engine` (serve/server.py:4644) + `_queue_wait` (:7256) stay for int-p3d (its MEM-9 `_check_card_room` call and SCHED-11 `WaitExpired` hunks confirmed at merge-base 8136ddd990), `_restart_with` (:4904) + `_restart_on_port` (:5030) stay for int-p11a (body deletions confirmed; its hunks near `unload` and `_restart_busy` are context-only, confirmed); one factual error in the p5-conv-identity row - N1 - the decisions themselves all correct |
| P5 | Rules as part A: thin delegators on Service | done - twelve one-line `return <module>.<fn>(self, ...)` delegators, def line + docstring kept (verified in the diff) |
| P6 | One move-only commit per module | done - a6287e5c90 (serve/queues.py + server.py only), 43e24ef997 (serve/driver/__init__.py + server.py only), git show --stat verified |
| P7 | Cleanup separate | done (N/A) - no cleanup commit; the report discloses nothing to clean (AST scan; the four flagged names pre-existing or externally used); spot-checked: RESTART_EXIT, contextlib, the stdlib queue import, models.SWITCH_FILE all still used in serve/server.py, no import left unused, both new files end with a newline |
| P8 | Serve suite green after each commit; the 2 load-flaky real-subprocess tests re-run alone if they are the only failures | done - the coder's runs 3-4 gate both commits (2286 OK skipped=24 each, on the report's word, D3 discloses the two failed intermediate runs); my own full run on the final tree: 2286 ran, the only 2 errors the documented flaky pair, both pass on the plan's alone re-runs (Observation above) |
| P9 | REPORT-p11-server-split-d.md untracked | done via disclosed deviation D2 - committed (914cac4908, force-added past the shared info/exclude that names REPORT-*.md, verified) because the run instruction says commit it; tracking status only, no code effect |

Nothing left behind by the coder, nothing parked for later; D1/D2/D3 all disclosed in the report. No test
changed from answered to refused/fails and no assertion weakened anywhere in the diff.

## Tests run by me (CPU-only, one at a time, TMPDIR=scratch, CUDA_VISIBLE_DEVICES empty)

- Serve suite (the plan's named gate), final tree: `python -m unittest discover -s serve -p "test_*.py" -t .`
  - Ran 2286 in 1286.7 s, errors=2, skipped=24 (scratch/serve-suite-review.log); the 2 errors are the
    documented flaky pair, Observation above.
- serve.test_load_crash alone: Ran 18, OK. serve.test_starting alone: Ran 24, OK (the plan's re-run rule).
- tools/lint/err_lint.py rc 0; tools/lint/layering.py rc 0 - 7 edge classes, 106 sites, identical to the
  report's claim (scratch/layering-review.log).
- Import check (serve.server + serve.queues + serve.driver, CUDA_VISIBLE_DEVICES empty): OK; the stdlib
  `queue` intact for script runs; all twelve delegators present on Service.
- Read-only merge checks: git merge-tree per active branch with each true merge-base, with and without
  part D (N1/N2 above). No test module beyond the plan's suite + the two allowed alone re-runs was run.

## GPU owed to the manager

None new from this diff: a CPU-only Python move - no engine-side code, no CUDA/HIP binary, no nvidia-smi
in the diff or in any run I did. The int-p5b review's list stands unchanged (REVIEW-RESULT.md at 0befbe9e0d:
the merged tree's CUDA + HIP gfx906 builds, the wire-3 paused/resumed/bwait emission with its builds and
the frame mode's live end-to-end, the rank key's landing on card + card-side rank behaviour + /metrics,
the migration's P5 exit items); part D touches serve/ only and changes none of them. The EngineClient-into-
server wiring serve/driver/ will eventually carry is engine-side, GPU-side, future work (the report's
reading, agreed).

Rules checked: none touched - the diff is serve/server.py + the two new serve/ modules + the report; no
SPEC file is touched by it, and plans/arch-next/SPEC-saguaro.md is absent from this worktree (as at the
int-p5b review, whose REVIEW-RESULT.md records the same); no generated file touched (serve/qfn_engine.py
0-line diff, the extract rule inapplicable here - N/A above); tools/review_lint.py run on this file: OK.

REVIEW-RESULT.md the only file written (and committed, named-path add - the int-p5b house pattern); no
code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree (temp files under scratch/);
no sub-agents; no questions asked; relative paths only (the venv interpreter the one allowed exception);
no cd, no git stash, no git add -A; no attribution lines.