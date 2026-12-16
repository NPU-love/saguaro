# REPORT-ctx-bar-unbacked

Plan: PLAN-ctx-bar-unbacked.md (Ken 12-16: the Monitor's context bar shows the part of the configured context the
host cannot back). `./ref/` was read: nothing in it bears on this plan (no ctx-bar / unbacked / Paul-figure file),
so the plan's own numbers (Paul 2x512K: 17.02 GiB of pinned K/V against 14.82 GiB of room) are the ones used.
Three commits, six files. **No GPU was touched**: no CUDA/HIP build, no test binary, no engine, no `nvidia-smi`;
everything here is Python and web-asset work, run under `/opt/llm/saguaro/.venv/bin/python` with `TMPDIR=scratch`.

## What changed, by the plan's items

### 1 + 2 - the numbers, live (commit 0bfd97f6bb, serve/server.py)

`Service._context_unbacked()` (serve/server.py:6415) is the one arithmetic, called from `_engine_context()` on
every `/metrics` refresh - not only at the load:

- **need** = the engine's pinned K/V for every session at `--max-context`: its `HMEM` line's `whole` field, which
  `serve/qfn_engine.py:1450` folds into `engine.info["context_ram"]` and which the engine fills from
  `qsa_kv_host_reserved_bytes()` (engines/qfn/src/program/generate.cpp:16975) - the addresses every session
  holder's copy reserves for the whole context, i.e. the same figure the engine's load-time context check judges.
- **room** = `ram_available_bytes()` (serve/server.py:3422) less `CTX_UNBACKED_HEADROOM` (serve/server.py:307,
  4 GiB - the headroom the engine's host RAM plan keeps beside every consumer, `host_ram_plan.hpp`'s
  `kReserveBytes`, and `--resident-budget-gib`'s default). `ram_available_bytes()` is
  `tools/host_mem.py`'s `host_ram_available_bytes()`: MemAvailable under this process's cgroup limits, the rule
  every other RAM reading in the tree takes, so a container with a limit sizes from the room it may use.
- **bytes** = `need - room`, clamped to `0..need` - a room under the headroom (MemAvailable below 4 GiB) leaves
  the whole need unbacked; `room` itself is floored at 0.
- **None** (and so no segment) when the engine reports no whole-context figure - no `HMEM` line, which today means
  no `SAGUARO_ELASTIC_SLOTS`, and every engine but QFN - or when the RAM cannot be read.

`_engine_context()` carries it as the context section's `unbacked: {bytes, need, room}` (serve/server.py:6540),
and `prometheus()` exports `saguaro_context_unbacked_bytes` with `saguaro_context_unbacked_need_bytes` and
`saguaro_context_unbacked_room_bytes` (serve/server.py:6777-6789), absent with the figure.

### 3 + 4 - the bar (commit 9dd703f760, serve/web/monitor.js, serve/web/monitor.css)

`ContextCard`'s engine bar draws one more `<i class="c-unbacked">` (serve/web/monitor.js:451-458): its width is
the unbacked bytes over the bar's own bytes (`capTok * kv_bytes_token`, the same conversion the file-cache cell
already uses), capped at the bar. It is rendered **before** the in-use segments in the markup and anchored by CSS
(serve/web/monitor.css:149-156): `.sbar` is `position: relative`, the tail is `position: absolute; right: 0`
with `z-index: 0`, and the in-use segments are `position: relative; z-index: 1`. So the tail is out of the flex
flow (it takes no share of the in-use segments and no `gap`), it fills the unusable tail **from the right**, and
where the two meet the in-use is drawn on top - a conversation that reaches into the red is still shown as in
use, which is the risky state. The `Free` segment is `background: transparent`, so the tail shows through it.

No new text row and no legend cell (Ken: the monitor stays clean): `var(--st-danger)`
(serve/web/monitor.css:167, defined per theme in tokens.css:60 and :110) and the hover title *"not backed by
free RAM: a conversation that grows into this may swap"* are all it gets - the headline, the aria-label and the
four legend cells are untouched. Nothing is rendered at all when the server says nothing or everything fits
(width 0), on Metal and on CUDA/HIP alike: no platform branch anywhere in the path.

### 5 - the tests

- **serve/test_context_panel.py:498** (`Unbacked`, six tests) - the width math and the metric: everything fits
  (17 GiB of need against a 17 GiB room: `bytes` 0), Paul's own pair short (17.02 vs 14.82 GiB: 2.2 GiB over), a
  room under the headroom (the whole need unbacked, `room` 0), no whole-context figure, no RAM reading, and the
  figure reaching `_engine_context`, `/metrics` and `/metrics/prometheus` (and its absence with the figure).
- **serve/test_dashboard.py:2547** (`PageLogic`) - the right-anchored layout in the UI test, over the real
  mangonel payload: one tail, its width a quarter of the bar's bytes as a quarter of its width, before the in-use
  segments, its hover title, four legend cells as ever and no `sw c-unbacked`, the in-use widths and the headline
  unmoved, and nothing drawn at `bytes: 0` or with no figure. **serve/test_dashboard.py:2602** pins the half the
  markup cannot show - the CSS: the bar anchors, the in-use paint above, the tail `right: 0`, red with no `.sw`
  rule (so no swatch can grey it out).

### The changelog (commit bdebc74bfa)

One bullet under the existing `### Saguaro 1.3.11 (unreleased)` heading (CHANGELOG.md:36-52), no names.

## Tests run (CPU only, one module at a time)

| module | result |
|---|---|
| `serve.test_context_panel` | **Ran 42, OK** (the six new `Unbacked` tests among them) |
| `serve.test_dashboard` | **Ran 104, OK** (the two new `PageLogic` tests among them; the pre-existing `SyntaxWarning` at :2414 and the `ResourceWarning`s from telemetry are not mine) |

Both under `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`. No other module was run: the plan
names the width math, the UI test and the metric, and those are the two files above.

## Files changed

| file | what |
|---|---|
| `serve/server.py` | `CTX_UNBACKED_HEADROOM`, `ram_available_bytes()`, `Service._context_unbacked()`, the panel's `unbacked` section, the three Prometheus gauges |
| `serve/test_context_panel.py` | the `Unbacked` class (the width math, the metric) |
| `serve/web/monitor.js` | the bar's red tail (markup + the comment block above `ContextCard`) |
| `serve/web/monitor.css` | `.sbar` anchoring, the segment z-order, `.c-unbacked`'s colour |
| `serve/test_dashboard.py` | the two `PageLogic` tests (the markup and the CSS) |
| `CHANGELOG.md` | the 1.3.11 bullet |

`serve/qfn_engine.py` was not touched and carries no copy of any of this (the driver's `HMEM` parse at :1450 is
the input, unchanged), so no generator run was due.

## GPU tests left to the manager

None of this needs a card to *work* - it is Python and CSS over numbers the engine already prints - but three
checks can only be made on a real box, and none was made here:

1. **Paul's box (2 x 512K, QFN with `SAGUARO_ELASTIC_SLOTS`)**: start it, open the Monitor, and confirm the red
   tail is the ~2.2 GiB over the room (the load line's own numbers) and that `/metrics/prometheus` carries
   `saguaro_context_unbacked_bytes` at that figure. This is the only check that the engine's `whole` figure and
   the load check's `reserved` are the same number in practice.
2. **The browser layout** (node cannot render CSS): the tail at the bar's right edge, growing leftwards, and an
   in-use segment that reaches into it drawn on top of it - in both themes (dark `--st-danger` #fb7185, light
   #e11d48).
3. **A box with the room**: the tail hidden (no element at all), the bar as before.

## Open questions

1. **The load check the plan quotes is not on this branch.** "the configured --max-context N is not guaranteed at
   load: X GiB of pinned K/V ... (Y GiB room: MemAvailable less the 4 GiB headroom)" is
   `guarantee_ctx_at_load()` (`engines/qfn/include/strata/core/kv_ctx_guarantee.hpp`, f4189040cb / e92ac95a97 on
   the paul-kv-180k line), which this worktree's HEAD does not carry - `grep guarantee` over `engines/`, `src/`
   and `serve/` is empty here. The bar therefore takes the same *inputs* by its own arithmetic rather than reading
   the check's verdict: `need` is `qsa_kv_host_reserved_bytes()` (the check's `reserved`) and `room` is
   MemAvailable-less-4-GiB (the check's `room`), so the two agree by construction. Two differences to ratify when
   the branches meet: the check's room also takes `SAGUARO_KV_HOST_MIB`'s cap (the bar's does not - the server
   does not read that env), and the check has an `elastic` guard (a copy pinned whole has committed its RAM, so
   it always "fits") that the bar's plain `need - room` lacks. That guard is unreachable today - `HMEM` is only
   printed with elastic slots, where `whole > pinned` - but it is a real false-red risk if a non-elastic engine
   ever reports a whole-context figure.
2. **Coverage.** The tail needs the engine's `HMEM` line, so today it is QFN with elastic slots only; every other
   engine (and QFN without `SAGUARO_ELASTIC_SLOTS`) shows no tail, as the plan's "where the numbers exist" asks.
   If Ken wants it everywhere, the server could derive `need` as `slots x max_context x kv_bytes_token` - but that
   is a *smaller* figure than the engine's reserved bytes (it leaves out the drafters' copies and the per-slot
   extras; on the mangonel payload 99.0 vs 120.7 GiB), i.e. a different, more optimistic number than the load
   check's. Not done: the plan says "the same numbers as the load check".
3. **The room is the plain one.** It counts no other claim on the RAM - the expert tier, the PLE row cache, the
   conversation cache - so a box whose RAM is fully committed by the tier can still read a room that the K/V
   cannot have. That is what the plan names ("MemAvailable less the headroom"); the engine's `host_ram_plan`
   order is the place a stricter room would come from.
4. **Docs.** No `docs/` row was added (the plan named only the CHANGELOG bullet); `docs/USING.md`'s endpoint table
   and `docs/SETTINGS.md`'s metric mentions were left alone.
5. **The 1.3.11 heading's merge collision** with the sibling branches (noted by the p40-dense-f32-thresholds run)
   stands: this bullet lands under the same `### Saguaro 1.3.11 (unreleased)` heading that branch created.

## Rules checked

- **No GPU**: no CUDA/HIP compile, no test binary, no engine start, no `nvidia-smi`, no NVML; the only readings
  taken are `/proc/meminfo` and the cgroup files through `tools/host_mem.py`, in the tests (patched) and in the
  code path itself.
- **The worktree boundary**: every path typed was relative; nothing outside the worktree was read, listed or
  written; temp files and command output stayed in `scratch/` (and `TMPDIR=scratch` for the test runs, so the
  tests' own temporaries land there too); no `cd`, no `cd ..`, no `git stash`, no `pkill -f` / `pgrep -f`.
- **Unattended**: no question asked, no permission sought; every plan step carried through to the committed
  report.
- **No sub-agents**: every step done in this session, one request at a time.
- **Commits**: one per numbered step, named paths only (`git add serve/server.py serve/test_context_panel.py`,
  ...), never `git add -A`; no `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **The generated-file rule**: `serve/qfn_engine.py` untouched, nothing to regenerate.
- **Tests**: only the two modules the plan's item 5 names, one at a time.
- **This report**: committed as the run's last step; `REPORT-*.md` is named by the shared `info/exclude`, so it
  is force-added the house way.