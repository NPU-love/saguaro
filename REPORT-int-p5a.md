# REPORT-int-p5a.md - P5 wave A integration (scripted merge)

Base: `saguaro/q1-int-14b` = 8136ddd990. Line: `saguaro/q1-int-p5a` (worktree `saguaro-q1-int-p5a`).
This is a prepared P5 line: a plain merge line to be rebased/merged onto int-p3* when P3 completes
(PLAN-migration order P3 -> P5). Nothing here rewrites history; every branch landed as a merge commit.

## What was merged (all four branches are ancestors of the tip)

| branch | merge commit | conflicts |
|---|---|---|
| saguaro/q1-p5-wire-schema | 84fde2d2c2 | none (clean) |
| saguaro/q1-p5-handshake | e7d92a66d8 | none (clean; built on p5-wire-schema) |
| saguaro/q1-p5-errors-envelope | 9014139b5f | REVIEW-RESULT.md modify/delete (resolved: kept deleted) |
| saguaro/q1-p5-rank-counters | 217fc4191a | serve/server.py content + REVIEW-RESULT.md modify/delete |

The first three merges plus the rank-counters conflict discovery predate this run (MERGE-STATUS.md,
untracked, recorded the state at 07:29 PST: three merged, rank-counters CONFLICT serve/server.py,
no merge in progress when this run resumed). This run completed the rank-counters merge.

Each branch entered reviewed: its tip carries its own REVIEW-RESULT.md commit
(wire-schema: via handshake's diff review chain; errors-envelope: d57350a58f MERGE-WITH-NITS after
the FIX-FIRST round; rank-counters: 2c374ff249 MERGE-WITH-NITS). All branches were verified as
merge candidates before merging.

## Conflicts and how resolved (rule: keep both sides' intent)

1. **serve/server.py import line** (rank-counters merge, the only content conflict in the line):
   HEAD had `errors` (from p5-errors-envelope), the branch added `expert_counters` - same alphabetical
   import slot. Resolution keeps both: `from serve import ds4_vision, errors, expert_counters,
   file_cache, ...`. Verified after resolution: `ast.parse` OK, no conflict markers anywhere,
   `expert_counters.` used at 5 sites (ledger ctor :4251, /metrics :6704-6705, prometheus :6846,
   the counted-request wiring :8700), `errors.` used 121 times.
2. **REVIEW-RESULT.md modify/delete** (both the errors-envelope and rank-counters merges): the
   branches' own review artifacts vs the integration line's state, where ed66777b53 (rel-1310-rc3)
   removed the agent working files from the tree. Resolved as deleted in both merges - the errors-
   envelope merge (a prior run) had already resolved it that way (-150 lines in 9014139b5f's diff
   against its branch parent); the rank-counters merge follows the same resolution. The review
   records ride in the branch commit messages and git history, not the tree.

No other file conflicted: expert_counters.py, test_expert_counters.py, REPORT-p5-rank-counters.md
and the errors/wire/handshake content were clean carries.

## Files changed by this run (the rank-counters merge, 217fc4191a)

- `serve/server.py` - import line resolved (both sides kept); the branch's other +28/-1 hunks
  (counters ctor, /metrics expert_ranks/expert_totals, /metrics/prometheus saguaro_expert_* rows
  behind the `if expert_rows:` gate, the finally's record_request wiring) auto-merged cleanly.
- `serve/expert_counters.py` - new (the monotonic per-rank expert ledger), clean carry.
- `serve/test_expert_counters.py` - new (21 tests), clean carry.
- `REPORT-p5-rank-counters.md` - the branch's report, clean carry.
- `REVIEW-RESULT.md` - kept deleted (house state, above).
- `REPORT-int-p5a.md` - this report (committed per the run's instruction; see Deviations).

`serve/qfn_engine.py`: 0-line diff across the whole line (`git diff 8136ddd990..HEAD --
serve/qfn_engine.py` empty at the rank-counters merge; the generator route - engines/qfn/serve/server.py
+ tools/saguaro/extract_qfn_engine.py - does not exist in this tree, deleted at ancestor
3b064de7d9, and serve/qfn_engine.py:3 declares itself the source, so the brief's regeneration rule
is inapplicable; nothing was hand-edited either way).

## Tests run (CPU-only, one module at a time) and results

The plan names no test modules (scripted-merge plan), so this run executed the merged branch's own
modules plus the checks the errors-envelope branch mandated on every server.py change:

| check | result |
|---|---|
| `python -m unittest serve.test_expert_counters -v` | 21 tests, OK |
| `python -m unittest serve.test_errors` | 24 tests, OK |
| `python tools/lint/err_lint.py` | clean, rc 0 (server.py changed in this merge) |
| `git diff HEAD -- serve/qfn_engine.py` at the merge | 0 lines |
| conflict-marker sweep over the merged files | none |

Interpreter: /opt/llm/saguaro/.venv/bin/python. No GPU code was built or run, no engine started,
no nvidia-smi.

## Checks that fail on int-14b too: listed, not fixed

None encountered. The three checks above all pass on the merged tip; no pre-existing failure
surfaced in anything this run executed, so the plan's "failing also on int-14b" clause had no
application. (The prior run's three merges are recorded in MERGE-STATUS.md without test results;
their branch reviews each re-ran their own module lists green - e.g. errors-envelope's 24 OK +
err_lint 0, rank-counters' 21 OK twice.)

## GPU work owed to the manager (not run here, by rule)

- The p5-rank-counters branch review's optional card-side end-to-end: drive live requests against a
  loaded engine and read /metrics' expert_ranks / expert_totals and /metrics/prometheus'
  saguaro_expert_* rows (CPU-only plan; pure server-side Python - no card check is required).
- The p5-handshake branch review's engine-side CUDA + HIP builds owed with P5 item 3 (unchanged
  by this integration; listed here for completeness).
- Nothing in this merge changes feature-OFF behaviour: the counters are additive on /metrics
  (byte-identical prometheus output until the first counted request), and the errors/wire/handshake
  content entered earlier with their reviews' OFF-path verifications.

## Deviations / open questions

1. The plan's line "REPORT-int-p5a.md untracked" vs the run instruction "write ./REPORT-int-p5a.md
   (...) and commit it": committed, per the run instruction (precedent: int-1311b's report made the
   same disclosed deviation, REPORT-int-1311b.md:88-90). The file had to be force-added past the
   shared info/exclude that names it (line 1641), the house way.
2. MERGE-STATUS.md and .merge-rc remain untracked script artifacts (left as found; MERGE-STATUS.md's
   CONFLICT line is now stale - the conflict it records is resolved and committed).
3. Nits carried from the branch reviews, unresolved by design (non-blocking, the manager may act):
   - rank-counters N1: /metrics reads the ledger in two acquisitions (snapshot() then totals()), so
     a record between them makes the exposed pair disagree transiently (self-heals next poll).
   - rank-counters N2: the wiring call site (server.py:8700) is exercised by no test.
   - rank-counters N3 / O4: no bool-rank test case in the file; ik2 byte figures arrive as 0 until
     its stats parser grows.
   - errors-envelope N1-N5: envelope()'s extra could replace a kind's own fields; from_exception()
     would KeyError on a string .kind (latent); the switch 503s' error.type moved to server_error;
     the seven modules it updated were re-run by the fix round, not the re-review; docs/API.md does
     not exist (SCHED-11a's doc clause).
4. The P3 -> P5 rebase onto int-p3* is a later, separate step (PLAN-migration order) - not part of
   this plan, not done here.

## Rules checked

No GPU, no engine, no nvidia-smi, no CUDA/HIP binaries built or run; worktree containment (only
relative paths; nothing read, listed or written outside the worktree - the one absolute path used is
the sanctioned /opt/llm/saguaro/.venv/bin/python); scratch/ for any temp output (none needed);
commit after the step, named-path staging, no git add -A; no git stash; no sub-agents; no questions
asked; no cd, no pkill -f/pgrep -f; only the modules this run named above, one at a time; no test
weakened; serve/qfn_engine.py 0-line diff and never hand-edited; no attribution lines.