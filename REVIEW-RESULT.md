# REVIEW-RESULT - ctx-overalloc-notice

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff c6eeb5493b94f2cf9a0dce53872880c41ccf8d89..HEAD` (5 commits: the run's 4 + its report) against
PLAN-ctx-overalloc-notice.md and REPORT-ctx-overalloc-notice.md. Both named test modules re-run here, CPU only,
one at a time: `serve.test_dashboard` **Ran 107, OK** and `serve.test_context_panel` **Ran 47, OK** (under
`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`), matching the report's table; the three new
tests re-run individually and pass. No GPU code built or run, no test binary, no engine, no nvidia-smi.

## Plan conformance (binding)

Every numbered item the PLAN requires, done (commit) or missing:

| item | status |
|---|---|
| 1. Red notice at the TOP of the Monitor page, shown ONLY while unbacked > 0, one line with the live numbers (same values as the red segment), the explicit exception to "no new text rows", hidden when it fits | **done** - 5b6e019b01: `Banners` opens with the notice (serve/web/monitor.js:136-139), one line `gb(ub.need, 1)` / `gb(ub.room, 1)` - the same `context.unbacked` values that size the tail - `role="alert"` in the existing `callout--danger` style (monitor.js:167), rendered above the first card (monitor.js:1311); gated on `ub && ub.bytes > 0`, so hidden at bytes 0, with no `unbacked` and with no `context`; nothing else added (the test pins the four legend cells) |
| 2. The bar: in-use drawn over the red (in-use from the left, red from the right), with a UI test for the overlap case | **done** - 7395dc018c: the layout needed no change and the coder's claim checks out - the tail renders first in the markup (serve/web/monitor.js:467-469) and the CSS paints the in-use over it (`.sbar--tail > i` z-index 1, `.sbar--tail > i.c-unbacked` absolute right z-index 0, serve/web/monitor.css:156-158), width capped at the bar (monitor.js:462); the overlap UI test (serve/test_dashboard.py:2699) pins the 75%-vs-45.7% meet, the markup order, the unmoved in-use widths, the 100% cap and both CSS rules |
| 3. /health gets "over_allocated": true/false + the two numbers | **done** - e359ce4aca: the loaded service's `/health` (serve/server.py:10270, :10291-10293) carries `over_allocated` always (`bool(ub and ub["bytes"] > 0)`) plus `unbacked_need_bytes` / `unbacked_room_bytes` when there is a figure, from the same live `Service._context_unbacked()` (serve/server.py:6415) that feeds the panel and the gauges; the starting service's /health (serve/server.py:11756) untouched |
| Tests for show/hide, the numbers, /health | **done** - serve/test_dashboard.py:75 (the /health HTTP test: false + no figures with no whole-context figure; true with (20, 14) GiB against a patched 18 GiB available; the flag clearing and the room growing on freed RAM), :2647 (show/hide across bytes 0 / no `unbacked` / no `context`, the exact line and figures, role, top position, exactly one danger callout), :2699 (item 2's overlap case). All three re-run and pass |
| CHANGELOG bullet (1.3.11) | **done** - b93fdf6858: one bullet under `### Saguaro 1.3.11 (unreleased)` (CHANGELOG.md:56-66), after the base branch's red-tail bullet, no names |
| REPORT-ctx-overalloc-notice.md | **done** - 47ff73d0b9, with a "Rules checked" section |
| No GPU | **done** - nothing in the diff touches a GPU path; the only RAM readings are /proc/meminfo + cgroup via tools/host_mem.py, patched in the tests |

Nothing missing, nothing deferred by the coder. No test was changed from "answered" to "refused/fails": the diff
only ADDS tests (three new methods); no pre-existing assertion was touched or weakened.

## Correctness

- The notice's gate and figures read right (serve/web/monitor.js:136-139): `gb` is lib.js:15's binary-GB helper,
  `ub.need` / `ub.room` are the tail's own values from the server's `unbacked` (serve/server.py:6447); a missing
  `unbacked`/`context` yields no line, and `(m.context || {}).unbacked` cannot throw on a null context.
- /health (serve/server.py:10270, :10291-10293): `ub` is None-safe (`bool(ub and ub["bytes"] > 0)`), the figures
  ride the handler's existing conditional-key style, and `_context_unbacked()` itself guards a missing engine,
  a missing/non-positive `whole` and an unreadable RAM (serve/server.py:6430-6438) - so the poll can neither 500
  nor invent a flag.
- Locks / threads / stdout: `_context_unbacked()` acquires no lock and is already called per-request from
  `_engine_context()` (serve/server.py:6534) and `prometheus()` (serve/server.py:6794); adding the /health call
  nests no acquire of a non-reentrant lock, adds no thread, and writes no stdout. No interleaving surface.
- Feature OFF: page side - with no `unbacked` the `Banners` output is byte-identical to the base (the push is the
  only addition, monitor.js:137-139) and no CSS changed. Server side - the `/health` payload gains
  `"over_allocated": false` on every engine, which IS the plan's item 3 (the flag is required always present),
  not a regression; the two figure keys are absent with no figure.
- Generated file: `serve/qfn_engine.py` untouched in the diff (verified), and the change reads only its HMEM/KMEM
  parses as inputs - no generator run was due. Rule upheld.
- No paths outside the repo (tests resolve through `ROOT` and the fixtures under serve/web/../fixtures), no
  secrets in the diff (the `"MY_API_KEY": "secret"` in the test setUp is pre-existing, outside the diff).
- Commit hygiene: one commit per numbered step, named paths only, no `git add -A`, no Co-Authored-By /
  Claude-Session / Assisted-by lines (checked on all five).

## Findings by severity

**Major:** none.

**Nits (non-blocking):**

1. **Indentation drift in the /health dict** (serve/server.py:10276-10293): the edit re-indented the continuation
   lines one space past the `{"status"` alignment of :10274-10275. Cosmetic only; worth straightening when the
   branch merges.
2. **`/health` is unauthenticated** (no `_authorized()` on that branch, serve/server.py:10256) and now exposes
   `unbacked_need_bytes` / `unbacked_room_bytes` to any poller, while the same figures are auth-gated behind
   `/metrics/prometheus` (serve/server.py:10231-10232). The plan mandates the fields on /health, so this is the
   plan's call, not the coder's - flagged for the manager in case the exposure matters on a shared box. (The
   endpoint already carries model, version, defaults and supervisor state.)
3. **Notice and tail can disagree in one edge case**: the notice shows on `ub.bytes > 0` (monitor.js:137) while
   the red tail additionally needs `capBytes` (monitor.js:462), so an engine reporting `unbacked` without a
   `kv_bytes_token` would show the notice with no red segment. Not reachable in practice (the figure comes only
   from QFN with elastic slots, which always reports kbt); a one-clause alignment if Ken wants belt-and-braces.
4. **One extra RAM read per /health poll** (MemAvailable + cgroup files through tools/host_mem.py) - disclosed in
   the report, the same read /metrics already takes per scrape; harmless at supervisor poll rates.
5. **GB vs GiB** (report open question 1): the plan's example says "GiB" but is prefixed "e.g.", and the page's
   own convention is binary values labelled "GB" (lib.js:15); the figures are the plan's X and Y either way.
   Disclosed decision, accepted; a one-word change if Ken wants the label.

## GPU / real-box checks left to the manager

The report's four-item list stands complete (Paul's box notice/`/health` figures, the browser layout in both
themes incl. the overlap paint order, a box with the room showing no callout and `over_allocated: false`, and the
base branch's own shrink/regrow/own-growth list); this review adds nothing to it.

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py do not exist in this
worktree; the operational rules the brief names were all upheld - worktree-only relative paths, scratch/ for temp
files and this review's diffs, CPU-only tests one module at a time, no sub-agents, no cd/git stash/pkill, no GPU,
and this file the only thing written).