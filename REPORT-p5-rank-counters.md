# REPORT-p5-rank-counters.md - P5 item 8: per-rank expert counters (SCHED-7)

Plan: `PLAN-p5-rank-counters.md` (base int-14b; read `ref/SPEC-saguaro.md` SCHED-7 + OBS-3 and `ref/PLAN-migration.md`
P5 item 8). Role: coder. CPU only (unit tests, fake engine). Carried out step by step; one commit per part.

## What the plan asked

> Ranks 0-9 come in P5 item 4; this job adds only the counters and their /metrics + ledger exposure, keyed by rank,
> with every request counted at rank 5 (the default) until item 4 lands. Counters: expert hits/misses and bytes moved
> per rank, reset-free (monotonic), on /metrics. Tests: the counts add up to the existing totals; a request with no
> rank counts under 5. Commit per part; REPORT-p5-rank-counters.md.

Done: a monotonic per-rank expert ledger (hits, misses, bytes moved per rank 0-9), every request counted at rank 5
until item 4 gives requests a rank, exposed on `/metrics` and `/metrics/prometheus`, with the plan's two tests (and
more) passing CPU-only.

## What changed

- **`serve/expert_counters.py`** (new, 119 lines) - the counters, the ledger itself:
  - `DEFAULT_RANK = 5`, `RANK_MIN/RANK_MAX = 0/9`, `RANKS = 0..9`.
  - `rank_of(rank)`: the rank a request counts under - `rank` when it is an integer in 0..9, else `DEFAULT_RANK`. A
    missing, string, list, dict, **fractional (3.5)**, bool or out-of-range rank falls back to the default: never an
    error, never a drop, and never a truncation of a bad label into a real rank (3.5 is not silently counted as 3).
  - `class ExpertCounters` - one lock guards the table (the server answers on many threads); a reading is a copy, so
    `/metrics` never sees a half-updated rank.
    - `record(rank, hits, misses, nbytes)` - add one request's figures to a rank's row (monotonic; returns the rank).
    - `record_request(last, rank)` - pull a finished request's figures out of the engine's per-request report (the
      DONE / BDONE hit fields the drivers parse into `engine.last`): hits + lookups give the hits and the misses
      (`lookups - hits`, clamped at 0); bytes moved are the engine's byte report (an explicit `bytes`, else its
      `file_mb` of expert blobs read in MiB), else 0.
    - `snapshot()` - the per-rank table for every rank 0-9, in rank order.
    - `totals()` - the sum across the ranks (the snapshot's ranks add up to this - the invariant the breakdown is
      checked against).
    - `ledger_rows()` - the non-empty rows `[(rank, hits, misses, bytes)]`, for the Prometheus exposition.
- **`serve/server.py`** (modified, +28/-1) - the wiring, all additive:
  - import `expert_counters` (the one changed line: the `from serve import ...` list).
  - `Service.__init__`: `self.expert_counters = expert_counters.ExpertCounters()`.
  - the request's end (the `finally`'s `if counted:` block, beside the totals update):
    `self.expert_counters.record_request(last, rank=getattr(stat, "rank", None))`. No request carries a rank until
    P5 item 4, so `stat.rank` is absent (a `RequestStat` has no rank) and the request counts under rank 5; once item
    4 gives requests theirs, the same line counts each under its own rank - no further change. The record sits where
    the request's own DONE is already confirmed counted, so a death / error / disconnect counts nothing.
  - `/metrics`: two new keys, `"expert_ranks"` (the per-rank table) and `"expert_totals"` (the sum across the ranks).
  - `/metrics/prometheus`: three new counter series - `saguaro_expert_hits_total{rank}`,
    `saguaro_expert_misses_total{rank}`, `saguaro_expert_bytes_total{rank}` - one HELP/TYPE block per figure, then one
    sample per rank that has a count; absent until a request has been counted.
  - No existing figure changes: the totals, the history rows and the hit-rate line are untouched; the counters are an
    addition beside them.
- **`serve/test_expert_counters.py`** (new, 179 lines) - the tests (below).

## Files (commits, per part)

| commit | file | part |
|---|---|---|
| `99d768f6c0` | `serve/expert_counters.py` | the counters (the ledger) |
| `7e22124256` | `serve/server.py` | the wiring: every request counted, on /metrics + prometheus |
| `ac0d4cbb91` | `serve/test_expert_counters.py` | the tests |
| (this commit) | `REPORT-p5-rank-counters.md` | the report |

`serve/qfn_engine.py`: **untouched** (0-line diff vs base) - see "The qfn_engine.py rule" below.

## Tests run and their results

Run CPU-only, the plan's test module only, one at a time (no GPU, no engine, no nvidia-smi):

- `python -m py_compile serve/expert_counters.py serve/server.py serve/test_expert_counters.py` - clean.
- `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_expert_counters -v` - **21 tests, OK** (0.34 s).

The plan's two tests lead:
- `test_the_counts_add_up_to_the_totals` - the per-rank snapshot's ranks sum to `totals()` for hits, misses and bytes
  (the breakdown never loses or doubles an entry).
- `test_a_request_with_no_rank_counts_under_5` - `record_request(..., rank=None)` counts under rank 5, and
  `rank_of(None)` is 5.

Beside them (21 total): the rank fallbacks (0-9 kept; missing / string / list / dict / fractional 3.5 / bool /
out-of-range all to the default); `record_request`'s extraction (hits/lookups give hits and misses clamped at 0; an
explicit `bytes` wins over `file_mb`; a report with no hit fields, or a non-dict, counts nothing; lookups below hits
clamps the misses at 0); monotonicity (a later reading is never smaller, for any rank and figure); the snapshot
carrying every rank 0-9; `ledger_rows()` carrying only the ranks with a count, in rank order;
`RequestStatHasNoRank` pinning the wiring's assumption (`getattr(RequestStat(), "rank", None)` is None); and
`MetricsExposure` (a `Service` over a SimpleNamespace engine, the `test_mem_ledger` MetricsSection pattern) checking
`/metrics` carries `expert_ranks` + `expert_totals`, serialises into JSON, is all zero before any request, and
`/metrics/prometheus` carries the `saguaro_expert_*_total{rank="5"}` series once a request is counted and none before.

No test weakened. No existing test module was run (the plan names the counters tests; only that module was run).

## Interpretations and open questions

1. **The `serve/qfn_engine.py` rule is not applicable in this tree, and was honoured.** The brief says "never edit
   `serve/qfn_engine.py` by hand: change `engines/qfn/serve/server.py` and run `tools/saguaro/extract_qfn_engine.py`."
   Neither `engines/qfn/serve/server.py` nor `tools/saguaro/extract_qfn_engine.py` exists here: commit `3b064de7d9`
   ("QFN: serve/qfn_engine.py is the source; delete Strata's dead server", an ancestor of HEAD) deleted the generator
   and `engines/qfn/serve`, and `serve/qfn_engine.py`'s own header says "This file is the source: edit it directly."
   The work needed no change to `serve/qfn_engine.py` at all - the per-rank counters live in the shared server
   (`serve/server.py`), which is where requests are counted and `engine.last` is read - so the file is untouched
   (0-line diff), and the rule's intent (do not hand-edit a generated file) is satisfied.
2. **"ledger exposure".** Read as the monotonic per-rank ledger the counters module is (reset-free, keyed by rank,
   exposed on `/metrics`), not as a row in the engine's *memory* ledger (`serve/mem_ledger.py` / runtime/mem's
   Ledger). Expert hits / misses / bytes are not memory-ledger rows (`owner@device:bytes`), and folding them in would
   be wrong and could break the memory ledger's own tests. If Ken meant a separate surface (e.g. the counters beside
   the `mem` section, or a ledger file), that is a small follow-up; the `/metrics` + prometheus exposure is in place.
3. **"the counts add up to the existing totals".** Read as the invariant the counters module maintains and the test
   pins: the per-rank snapshot's ranks sum to `totals()` (the grand total). The server keeps no pre-existing
   cumulative expert hit/miss/byte total to reconcile against (the engine reports per-request hits/lookups in
   `engine.last`; `EngineLog` keeps its own log-parsed hits/lookups), so the breakdown-against-total is the meaningful
   "adds up" check. Flagged in case a different existing total was meant.
4. **"bytes moved".** The engine's byte report for the request: an explicit `bytes` field when it gives one, else its
   `file_mb` (expert blobs read from file, in MiB) in bytes, else 0. The QFN DONE/BDONE carries `file_mb`; the ik2
   "decode stats" line's "GiB copied" is not currently parsed into `engine.last` (its parser keeps only hits/lookups),
   so a ik2-style byte figure would arrive as 0 until that parser is extended - noted, not done (out of item 8's
   scope: this job adds the counters and their exposure, not new engine parsers).
5. **Ranks.** Every request counts under rank 5 until P5 item 4. The wiring reads `getattr(stat, "rank", None)`, so
   when item 4 sets `stat.rank`, each request counts under its own rank with no further change here.

## GPU work left to the manager

None for this task. The plan frames it "CPU only (fake GPU / unit tests)", and the counters are pure server-side
Python (no GPU, no engine, no compiled code): they tally figures the engine already reports over its stdout. There is
no GPU test to run or hand off. If an end-to-end check of the counters against a live engine's expert-cache behaviour
is wanted, that is card-side (run the engine, drive requests, read `/metrics`) and is left to the manager; nothing in
this change requires it.

## Rules checked

No GPU, no CUDA/HIP test binary, no engine, no nvidia-smi. Stayed inside the worktree (relative paths only; the git
dir itself is outside it and was never read or written - the exclude pattern for the report was learned from
`git check-ignore`'s output, not by reading the outside file). Temp files / command output: none needed (no scratch
artifacts). Named-path commits (`git add serve/expert_counters.py`, `serve/server.py`, `serve/test_expert_counters.py`,
`git add -f REPORT-p5-rank-counters.md`), never `git add -A`; no `git stash`; no `cd`/`cd ..`; no `pkill -f`/`pgrep -f`.
Ran only the plan's test module, one at a time. No test weakened. No sub-agents. No questions asked (unattended).
`serve/qfn_engine.py` untouched. The report is force-added past the shared `info/exclude` that names
`REPORT-*.md` (line 1627), the house way. No Co-Authored-By / Claude-Session / Assisted-by lines.