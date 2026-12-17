# REPORT-ctx-overalloc-notice

Plan: PLAN-ctx-overalloc-notice.md (1.3.11: a red notice at the top of the Monitor page when the config is
over-allocated; base ctx-bar-unbacked). `./ref/` was read: nothing in it bears on this plan (no over-allocated /
notice / health file), so the plan's own wording is the one followed. Four commits plus this report, four files
(+173/-7 incl. the report's own commit aside). **No GPU was touched**: no CUDA/HIP build, no test binary, no
engine, no `nvidia-smi`; everything here is Python and web-asset work, run under `/opt/llm/saguaro/.venv/bin/python`
with `TMPDIR=scratch`.

## What changed, by the plan's items

### 1 - the red notice at the top (commit 5b6e019b01, serve/web/monitor.js)

`Banners` (serve/web/monitor.js:128-139) - the page's own "problems worth a line at the top" block, rendered at
the very top of the Monitor page above the first card - now opens with the notice: shown **ONLY while
`context.unbacked.bytes > 0`**, one line, `role="alert"` in the existing `callout--danger` style (no new CSS):

> This configuration's context needs 20.0 GB of RAM at full depth; 14.0 GB is really available - conversations
> that grow past that may swap.

with the live numbers - `gb(ub.need, 1)` and `gb(ub.room, 1)`, the same `context.unbacked` values that size the
red segment (the page's `gb()` is binary, labelled "GB" like every other row on the page; the plan's example said
GiB - the site's own unit convention won, the figures are the plan's X and Y). The plan's wording is kept
verbatim otherwise. Nothing else is added - the Context card keeps its four legend cells (the test pins it), and
the notice is hidden when it fits (bytes 0), when the server says nothing (no `unbacked`: no elastic slots / not
QFN) and on the fallback page (no `context`) - all three tested.

### 2 - the bar's overlap case (commit 7395dc018c, test only)

The layout needed **no change**: the base branch already draws in-use from the left over the red from the right -
the tail is rendered first in the markup (serve/web/monitor.js:466-469), anchored absolute at `right: 0` with
`z-index: 0`, the in-use segments `position: relative; z-index: 1` over it (serve/web/monitor.css:156-158, scoped
to `.sbar--tail`). What was missing was the plan's UI test for the overlap case, now at
serve/test_dashboard.py:2699: over the real mangonel payload, a tail wide enough to reach INTO the in-use
segments (75% of the bar against ~45.7% of in-use) keeps its 75% width, stays first in the markup before every
in-use segment, leaves the in-use widths unmoved, and a figure past the bar's whole bytes is capped at 100%; the
two CSS paint-order rules are re-pinned in the same test so the overlap case is self-contained.

### 3 - /health (commit e359ce4aca, serve/server.py)

The loaded server's `/health` handler (serve/server.py:10270, :10286-10293) now carries
`"over_allocated": bool(ub and ub["bytes"] > 0)` - always present, false when the engine reports no
whole-context figure or the RAM cannot be read - plus the two figures the notice shows,
`unbacked_need_bytes` and `unbacked_room_bytes`, present when there are some (the handler's own conditional-key
style). Both come from the same live `Service._context_unbacked()` (serve/server.py:6415) that feeds the panel's
`unbacked` section and the three Prometheus gauges - one arithmetic, read per ask, never cached; a supervisor's
/health poll adds one MemAvailable/cgroup read, the same read /metrics already takes per scrape. The starting
service's /health (the loading page's, serve/server.py:11756) is untouched: nothing is loaded to judge there.

### The tests (commits 5b6e019b01, 7395dc018c, e359ce4aca - serve/test_dashboard.py)

- **serve/test_dashboard.py:75** (`Dashboard.test_health_flags_an_over_allocated_context`) - /health over real
  HTTP: the mock engine (no whole-context figure) gets `over_allocated: false` and no figures; an engine whose
  HMEM figure says 20 GiB against a patched 18 GiB available gets `true` with (20 GiB, 14 GiB); freed RAM (24 GiB
  available) clears the flag on the next ask with the room now 20 GiB - the figures follow the box, live.
- **serve/test_dashboard.py:2647** (`PageLogic.test_the_over_allocated_notice_sits_at_the_top_only_while_the_red_is_nonzero`) -
  show/hide and the numbers, over the real mangonel payload: the one line with the tail's own figures (20.0 /
  14.0 GB), `role="alert"`, above the first card, exactly one danger callout; gone at bytes 0, with no `unbacked`,
  and with no `context`; the Context card's four legend cells unchanged.
- **serve/test_dashboard.py:2699** (`PageLogic.test_the_context_bar_draws_the_in_use_over_the_red_when_they_overlap`) -
  item 2's overlap case, as above.

### The changelog (commit b93fdf6858)

One bullet under the existing `### Saguaro 1.3.11 (unreleased)` heading (CHANGELOG.md:56-66), after the base
branch's red-tail bullet, no names.

## Tests run (CPU only, one module at a time)

| module | result |
|---|---|
| `serve.test_dashboard` | **Ran 107, OK** (the three new tests among them; the pre-existing `SyntaxWarning` and the telemetry `ResourceWarning`s are not mine) |
| `serve.test_context_panel` | **Ran 47, OK** (the base `Unbacked` class - the numbers' own module - re-run because serve/server.py changed; nothing there was touched) |

Both under `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`. No other module was run: the plan
names the show/hide, the numbers and /health, and those live in the two files above (the numbers' server-side
arithmetic is the base branch's, already tested in `Unbacked`; this run adds no new arithmetic).

## Files changed

| file | what |
|---|---|
| `serve/web/monitor.js` | the notice: `Banners` opens with the red line while `unbacked.bytes > 0` |
| `serve/server.py` | `/health`: `over_allocated` + `unbacked_need_bytes` / `unbacked_room_bytes` |
| `serve/test_dashboard.py` | the three tests (the /health HTTP one, the notice's show/hide + numbers, the bar's overlap case) |
| `CHANGELOG.md` | the 1.3.11 bullet |

`serve/qfn_engine.py` was not touched and carries no copy of any of this (the driver's `HMEM`/`KMEM` parses are
the inputs, unchanged), so no generator run was due. No CSS changed (the notice rides the existing
`callout--danger`; the bar's anchoring is the base branch's).

## GPU tests left to the manager

None of this needs a card to *work* - it is Python and web-asset work over numbers the engine already prints -
but the real-box checks can only be made there, and none was made here:

1. **Paul's box (2 x 512K, QFN with `SAGUARO_ELASTIC_SLOTS`)**: start it, open the Monitor, and confirm the red
   notice at the top carries the same ~17.0 / ~14.8 GiB figures as the load line's numbers (the base branch's
   2.2 GiB over) and that the bar's tail and the notice agree; then `/health` and confirm
   `"over_allocated": true` with `unbacked_need_bytes` / `unbacked_room_bytes` at the same figures.
2. **The browser layout** (node cannot render CSS): the notice as one red line above the first card in both
   themes, and the overlap case - a conversation grown into the red drawn on top of it - at a wide tail.
3. **A box with the room**: the notice hidden (no danger callout at all), `/health` `"over_allocated": false`
   with the figures still present.
4. **The base branch's own list stands** (REPORT-ctx-bar-unbacked.md): the engine's `whole` figure equalling the
   load check's `reserved` in practice, and the shrink/regrow/own-growth checks on a real box.

## Open questions

1. **GB vs GiB in the notice.** The plan's example says "X GiB / Y GiB"; the page renders the site's own
   binary `gb()` helper, which every other row labels "GB" (lib.js:15, "memory: binary GB, as Windows shows it").
   The figures are the plan's; the unit label follows the page. One-word change if Ken wants "GiB" on this line
   alone.
2. **The two figures are `need` and `room`, not the unbacked bytes.** The plan says "the two numbers" without
   naming them; the notice's sentence names X (need) and Y (room), so /health carries those two
   (`unbacked_need_bytes` / `unbacked_room_bytes`, matching the Prometheus gauge names' tails). The over-allocated
   amount itself (`bytes`, which also subtracts the host copies the engine already holds) stays where it has
   always been: the panel's `unbacked.bytes`, the gauges' `saguaro_context_unbacked_bytes`, and the flag's own
   predicate. Easy to add a third key if Ken wants it.
3. **`over_allocated` is false - not absent - when there is no figure.** An engine that reports no
   whole-context K/V (every engine but QFN with elastic slots) cannot be judged, and the plan's flag is a
   judgement, so it says false rather than omitting the key; the two figures are absent then (the handler's
   conditional-key style). A client that wants "unknown" vs "fits" apart can read the figures' absence.
4. **Docs.** No `docs/` row was added (the plan named only the CHANGELOG bullet); `docs/USING.md`'s endpoint
   table and any /health field list were left alone, as in the base run.
5. **The 1.3.11 heading's merge collision** with the sibling branches stands (noted by the base run and the
   p40-dense-f32-thresholds run): this bullet lands under the same `### Saguaro 1.3.11 (unreleased)` heading,
   directly after the base branch's red-tail bullet.

## Rules checked

- **No GPU**: no CUDA/HIP compile, no test binary, no engine start, no `nvidia-smi`, no NVML; the only readings
  taken are `/proc/meminfo` and the cgroup files through `tools/host_mem.py` - patched in the tests.
- **The worktree boundary**: every path typed was relative; nothing outside the worktree was read, listed or
  written; temp files and command output stayed in `scratch/` (and `TMPDIR=scratch` for the test runs, so the
  tests' own temporaries land there too); no `cd`, no `cd ..`, no `git stash`, no `pkill -f` / `pgrep -f`.
- **Unattended**: no question asked, no permission sought; every plan step carried through to the committed
  report.
- **No sub-agents**: every step done in this session, one request at a time.
- **Commits**: one per numbered step, named paths only (`git add serve/web/monitor.js serve/test_dashboard.py`,
  ...), never `git add -A`; no `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **The generated-file rule**: `serve/qfn_engine.py` untouched, nothing to regenerate.
- **Tests**: only the two modules the plan's items reach (the notice/UI//health in `test_dashboard`, the numbers
  in `test_context_panel`), one at a time.
- **This report**: committed as the run's last step; `REPORT-*.md` is named by the shared `info/exclude`, so it
  is force-added the house way.