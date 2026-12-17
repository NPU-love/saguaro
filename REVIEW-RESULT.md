MERGE-WITH-NITS

# REVIEW-RESULT.md - p5-rank-counters review (read-only; this file is the only one written)

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (4 commits on the int-14b head: the counters
ledger `99d768f6c0`, the server wiring `7e22124256`, the tests `ac0d4cbb91`, the report `fe4d05b0bb`; +458/-1 over
4 files - `serve/expert_counters.py` new (119), `serve/server.py` +28/-1, `serve/test_expert_counters.py` new
(179), `REPORT-p5-rank-counters.md` new) against `PLAN-p5-rank-counters.md` and `REPORT-p5-rank-counters.md`.
Working tree clean before this review. All runs CPU-only: the plan's one test module,
`/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_expert_counters -v` - **21 tests, OK** (0.31 s), re-run
by this review twice (the second with `CUDA_VISIBLE_DEVICES=`); the module imports no GPU code (pure server-side
Python; `serve/server.py` + a SimpleNamespace engine). No GPU: no CUDA/HIP binary, no engine, no nvidia-smi.

## Verdict

**MERGE-WITH-NITS.** No correctness bug found; no required plan item skipped (all 10 below done, none deferred by
the coder); no test weakened (the diff adds one new test file and touches no existing test); behaviour with the
feature off unchanged (there is no switch - the counters are unconditional - and every existing surface is
verified additive: `/metrics` gains two keys, `/metrics/prometheus` is byte-identical until the first counted
request, the record path cannot raise and prints nothing); locks clean (one leaf lock, single acquisitions, no
nested acquire, no cycle); the generated file untouched (0-line diff; the generator does not exist in this tree -
O1); nothing outside the repo, no secrets. The nits are a transient pair-disagreement window on `/metrics`, an
untested wiring call site (the pattern to test it exists in-tree), and a report claim one test case over what the
test file carries.

## Findings

### Blocking

None.

### Nits

- **N1 (`/metrics` reads the ledger in two acquisitions - a transient pair disagreement).**
  `serve/server.py:6674-6675` exposes `"expert_ranks": self.expert_counters.snapshot()` and
  `"expert_totals": self.expert_counters.totals()` as two separate lock acquisitions. A `record_request` landing
  between the two calls makes the exposed pair disagree (totals ahead of the ranks' sum) until the next poll. Each
  rank's row is copied atomically (`serve/expert_counters.py:88-98`), so no half-updated rank is ever exposed and
  the module invariant (the ranks sum to `totals()`) holds within either call - this is a transient exposure
  artefact, not a ledger defect, and it self-heals on the next poll. If one consistent reading is wanted, the
  counters could return the pair under a single acquisition. The report's claim "a reading is a copy, so
  `/metrics` never sees a half-updated rank" (`REPORT-p5-rank-counters.md:24-25`, `serve/expert_counters.py:57-58`)
  is true per rank but does not cover the pair.

- **N2 (the wiring call site is exercised by no test).** The record sits in the request's `finally`
  (`serve/server.py:8670`, inside `if counted:` under `status_lock`, beside the totals update). The tests cover
  the module thoroughly and the exposure over the real `Service.metrics()` / `Service.prometheus()`
  (MetricsExposure, `serve/test_expert_counters.py:136-175` - the `test_mem_ledger` MetricsSection pattern,
  verified the same construction), and `RequestStatHasNoRank` pins the wiring's assumption, but no test drives a
  request through the completion path to show `record_request` fires - once, with the request's own `last`. The
  pattern exists in-tree: `serve/test_priority.py` drives real requests through a `Service` over a fake engine
  (its `generate` harness; `Service` at `serve/test_priority.py:621`), so a wiring test (one request carrying
  hits/lookups, then `svc.expert_counters.totals()` moved under rank 5) is feasible. The risk is low - the call
  cannot raise (every input path is absorbed: `_int` catches TypeError/ValueError and floors negatives at 0,
  `rank_of` handles every label, the misses clamp at 0 - `serve/expert_counters.py:33-38,77-86,108-119`) and sits
  where the request's own DONE is confirmed counted - so this is a testability gap, not a correctness risk. The
  plan's two required tests are module-level and both present, so this is a nit, not a conformance failure.

- **N3 (the report claims a bool test the file does not carry).** `REPORT-p5-rank-counters.md:75-76` lists "bool"
  among the rank fallbacks the tests carry; `serve/test_expert_counters.py:39-45` covers `"five"`, `3.5`, `[]`,
  `{}`, `-1`, `10`, `99`, `-100` - no bool case. The code handles bool correctly (`serve/expert_counters.py:45`
  excludes bool before the int/float check, so `True`/`False` fall to the default), but the claimed coverage is
  one case over what the test file pins. Cosmetic.

### Observations (for the manager, not defects of this change)

- **O1 (the `serve/qfn_engine.py` rule is inapplicable in this tree - verified).** The brief's rule (never edit
  `serve/qfn_engine.py` by hand; change `engines/qfn/serve/server.py` and run `tools/saguaro/extract_qfn_engine.py`)
  has no object here: `tools/saguaro/extract_qfn_engine.py` and `engines/qfn/serve/` were deleted at `3b064de7d9`
  ("QFN: serve/qfn_engine.py is the source; delete Strata's dead server", an ancestor of HEAD - verified with
  `git merge-base --is-ancestor` and the commit's stat), and `serve/qfn_engine.py`'s own header declares "This
  file is the source: edit it directly." The file is untouched (0-line diff), so the rule's intent (do not
  hand-edit a generated file) is satisfied vacuously. The report discloses the same
  (`REPORT-p5-rank-counters.md:89-96`).

- **O2 ("ledger exposure" - the disclosed reading is sound).** SCHED-7 itself (`ref/SPEC-saguaro.md:128`) requires
  the counters "in `/metrics`" only. The one other "ledger" surface in the tree is the memory ledger
  (`serve/mem_ledger.py` - the engine's `owner@device:bytes` report), where expert hits/misses have no row shape
  and folding them in would corrupt that surface's own tests; the counters module is itself the ledger (monotonic,
  append-only per rank) and is exposed on `/metrics` + `/metrics/prometheus`. The report discloses the reading
  (`REPORT-p5-rank-counters.md:97-101`).

- **O3 ("the counts add up to the existing totals" - verified there is no other total to reconcile against).** The
  server keeps no cumulative expert hit/miss/byte figure: `Service.totals` (`serve/server.py:4208-4216`) carries
  requests / prompt_tokens / reused / output_tokens / prompt_ms / decode_ms / the four peaks, and the engine's
  `hits`/`lookups` live in the per-request `engine.last`, replaced at each DONE (`serve/server.py:2385`). The
  breakdown-against-total invariant the test pins (`serve/test_expert_counters.py:49-59`) is the meaningful check;
  the report discloses the reading (`REPORT-p5-rank-counters.md:102-106`).

- **O4 (ik2 byte figures arrive as 0 until its parser grows - disclosed, out of scope).** The ik2 "decode stats"
  parser keeps only hits/lookups (`serve/server.py:1209-1212`), so its "GiB copied" never reaches `engine.last`;
  `_moved_bytes` then counts 0 for an ik2-style request unless a `bytes`/`file_mb` field is present
  (`serve/expert_counters.py:108-119`). The report discloses this (`REPORT-p5-rank-counters.md:107-111`); extending
  the parser is engine-side work outside item 8's scope ("this job adds only the counters and their ... exposure").

- **O5 (the report was committed past its "(untracked)" note - the house way).** `PLAN-p5-rank-counters.md:6` ends
  "REPORT-p5-rank-counters.md (untracked)"; the coder wrote and committed it (`fe4d05b0bb`, force-added past the
  shared `info/exclude` that names `REPORT-*.md`). That matches house practice: `REPORT-int-14b.md` is tracked,
  and the int-14b review committed its `REVIEW-RESULT.md` the same way. The report is present and maps plan to
  commits.

- **O6 (the record inherits the existing per-request `last` semantics; deaths count nothing in effect).** The
  record uses the same `last` dict the history row's hit-rate/reused/generated figures use
  (`serve/server.py:8610-8611` -> `8670`): the identity check against `engine_last0` is pre-existing bookkeeping
  the counters faithfully ride, so the ledger is consistent with the rest of the per-request figures under any
  engine. On a death/error/disconnect after admission `counted` is True but `last` is `{}` (engine.last still
  `engine_last0`), so the record adds zeros and the ledger does not move - the report's "a death / error /
  disconnect counts nothing" holds in effect.

### Checks the brief names, and their results

- **Feature-off behaviour unchanged (byte-identical paths).** There is no feature switch - the counters are
  unconditional - so the check is that every existing surface is unchanged: `/metrics` gains exactly two keys
  (`serve/server.py:6674-6675`; the `serve/server.py` diff is +28/-1 and the one deleted line is the import line,
  everything else additive); `/metrics/prometheus` is byte-identical until the first counted request (the
  `if expert_rows:` gate, `serve/server.py:6817`, pinned by
  `test_prometheus_has_no_expert_series_before_any_request`, `serve/test_expert_counters.py:171-175`); the request
  path's existing bookkeeping is untouched (the call sits beside the totals update and cannot raise - N2);
  `Service.__init__` gains one attribute with no side effect (`serve/server.py:4221`); the import list stays
  alphabetical and `serve/expert_counters.py` imports only `threading` - no cycle. No existing test asserts an
  exact `/metrics` key set or exact prometheus text (the others use assertIn/assertNotIn on their own names, e.g.
  `serve/test_mem_ledger.py:186-200`), and none of them counts a request, so nothing existing can break - the
  coder ran only the plan's module, per the brief.
- **Locks.** One `threading.Lock` guards the table; every public method acquires it exactly once and the lock is
  a leaf (no method calls code that takes another lock), so there is no nested acquire of the non-reentrant lock:
  `ledger_rows()` -> `snapshot()` and `record_request()` -> `record()` are single acquisitions via the callee
  (`serve/expert_counters.py:66-105`). The only ordering in the tree is `status_lock` -> expert lock (the record
  runs under `status_lock`, `serve/server.py:8603,8670`); `metrics()`/`prometheus()` read the counters outside
  `status_lock` (`serve/server.py:6674-6675` is outside the `with` block; `6816` is after it) - and even inside,
  the direction is the same. No cycle.
- **Threads and stdout interleaving.** No new print anywhere in the change; the record is pure computation under
  `status_lock`; the existing done-line and the `finally`'s prints are untouched.
- **Tests really exercise the change.** The plan's two required tests are present, lead the module, and pass
  (re-run: 21 OK); MetricsExposure runs the real exposure code; `RequestStatHasNoRank` pins the wiring's
  assumption. The one gap is the wiring call site itself - N2.
- **Generated file.** `serve/qfn_engine.py`: 0-line diff; the generator and `engines/qfn/serve` do not exist in
  this tree (O1).
- **No paths outside the repo, no secrets.** The diff is clean: no absolute path the code reads (the tests use
  ROOT-relative paths, `serve/test_expert_counters.py:19-24`), no key or token; the only absolute path in the
  change set is the sanctioned venv interpreter named in the report's "Tests run" line.
- **Commits.** Per part, one file each (`99d768f6c0`, `7e22124256`, `ac0d4cbb91`, then the report `fe4d05b0bb`);
  named-path adds; no Co-Authored-By / Claude-Session / Assisted-by lines (verified over the four commits' full
  messages and trailers).

## Plan conformance

`PLAN-p5-rank-counters.md` is one paragraph; its requirements enumerated below (it names no PLAN-UPDATE or RCA;
its binding references `ref/SPEC-saguaro.md` SCHED-7 and `ref/PLAN-migration.md` P5 item 8 were read in-tree and
conformance checked against their text):

| # | plan item | status |
|---|-----------|--------|
| 1 | Base: int-14b | done - the diff's base `8136ddd990` is the int-14b review commit (the int-14b head the plan names); the four commits sit directly on it |
| 2 | CPU only (fake GPU / unit tests) | done - the coder ran CPU-only (the plan's module, 21 OK); this review re-ran the module CPU-only, GPU-masked (21 OK); the module imports no GPU code |
| 3 | Read `ref/SPEC-saguaro.md` SCHED-7 and `ref/PLAN-migration.md` P5 item 8 | done - both cited and honoured: SCHED-7's per-rank hits/misses + expert copies on `/metrics` (`serve/expert_counters.py:1-7`), P5 item 8's scope "counters only in P5" (`ref/PLAN-migration.md:24,238`); item 4's rank machinery left to item 4 as the plan says; the S-7 weighting conditional (`ref/PLAN-migration.md:246`) correctly not built here |
| 4 | Adds only the counters and their `/metrics` + ledger exposure, keyed by rank | done - `serve/expert_counters.py` (`99d768f6c0`) + the exposure in `serve/server.py` (`7e22124256`: `/metrics`'s `expert_ranks`/`expert_totals` and the `saguaro_expert_{hits,misses,bytes}_total{rank}` series); "ledger exposure" read as the ledger itself on `/metrics` (O2, disclosed at `REPORT-p5-rank-counters.md:97-101`) |
| 5 | Every request counted at rank 5 (the default) until item 4 lands | done - `serve/server.py:8670` reads `getattr(stat, "rank", None)`; a `RequestStat` carries no rank attribute (`serve/server.py:4010-4071`), so every request counts under `DEFAULT_RANK` 5; pinned by `test_a_request_with_no_rank_counts_under_5` and `RequestStatHasNoRank` |
| 6 | Counters: expert hits/misses and bytes moved per rank, reset-free (monotonic), on `/metrics` | done - `ExpertCounters` keeps hits/misses/bytes per rank 0-9 (`99d768f6c0`); monotonic by construction (every increment non-negative: `_int` floors at 0, the misses clamp at 0, `_moved_bytes` never negative - `serve/expert_counters.py:33-38,85,108-119`; pinned by `test_the_counters_are_monotonic`); exposed on `/metrics` + `/metrics/prometheus` (`7e22124256`) |
| 7 | Tests: the counts add up to the existing totals | done - `test_the_counts_add_up_to_the_totals` (`ac0d4cbb91`): the per-rank snapshot's ranks sum to `totals()` for all three figures; "existing totals" read as the breakdown-against-total invariant (O3 - verified no other cumulative expert total exists in the server; disclosed at `REPORT-p5-rank-counters.md:102-106`) |
| 8 | Tests: a request with no rank counts under 5 | done - `test_a_request_with_no_rank_counts_under_5` + `test_a_request_stat_carries_no_rank_so_it_counts_under_5` (`ac0d4cbb91`) |
| 9 | Commit per part | done - three code commits, one part each: `99d768f6c0` (counters), `7e22124256` (wiring), `ac0d4cbb91` (tests); each touches only its own file; named-path adds, no `git add -A` |
| 10 | `REPORT-p5-rank-counters.md` | done - `fe4d05b0bb`; present, maps plan to commits, discloses its interpretations (O1-O4 above) and the rules it checked; the plan's "(untracked)" note read as the shared `info/exclude` state and the report committed the house way (O5) |

Every item done; the plan's P5 exit criterion this item serves ("counters present", `ref/PLAN-migration.md:243-244`)
is met by the counters' presence on `/metrics` + `/metrics/prometheus`. No item was left by the coder as a design
call the plan required it to decide; the four disclosed interpretations are recorded above (O1-O4) and none of
them drops a required item.

Rules checked: SCHED-7, OBS-3 (`ref/SPEC-saguaro.md:128,205` - the two rules the change cites and implements:
per-rank expert counters in `/metrics`, and per-rank expert hits inside OBS-3's coverage list; this review itself
written under the VER-6/R24 contract `tools/review_lint.py` enforces; `plans/arch-next/SPEC-saguaro.md` is not in
this worktree - the SPEC is `ref/SPEC-saguaro.md`).

## GPU tests left to the manager

None required by the plan: it frames the job "CPU only (fake GPU / unit tests)", and the change is pure
server-side Python (no compiled code, no engine, no device) - the counters tally figures the engine already
reports over stdout. Optional card-side end-to-end, if the manager wants one: run the engine, drive requests, and
check `/metrics`'s `expert_ranks`/`expert_totals` move under rank 5 and the `saguaro_expert_*_total{rank}` series
appear - nothing in this change requires it. No GPU test was run or owed by the coder, and this review ran none.

---

Review process: read-only apart from this file; relative paths only (the one permitted absolute path:
`/opt/llm/saguaro/.venv/bin/python`, the test interpreter); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`;
no sub-agents; no questions asked (unattended); the plan's test module run one at a time, twice (the second GPU-
masked); no GPU, no engine, no nvidia-smi; nothing outside the worktree read, listed or written; no code edited;
this file the only file written and committed (named-path add).