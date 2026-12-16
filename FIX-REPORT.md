# FIX-REPORT - ctx-bar-unbacked (the fixes REVIEW-RESULT.md asked for)

Fixes the review's one Major (M1 - PLAN UPDATE 1 missing in full) and its two nits (N1 fixed, N2 not, with the
reason). Three fix commits, this report fourth; the plan's own steps 1-3 and their commits stand untouched
(0bfd97f6bb, 9dd703f760, bdebc74bfa, report dbe38f4637). CPU only throughout: no engine built or run, no test
binary, no nvidia-smi; `serve/qfn_engine.py` untouched (the HMEM/KMEM parses are the inputs, unchanged, so no
generator run was due). Tests re-run after the fixes, one module at a time under `TMPDIR=scratch`:
`serve.test_context_panel` 47 OK, `serve.test_dashboard` 104 OK.

## M1 - UPDATE 1 missing in full (FIX-FIRST) - FIXED

### 1. The formula - changed

`serve/server.py:_context_unbacked` (:6415-6447) now carries UPDATE 1's arithmetic:

    unbacked = max(0, (need - held) - room),  room = max(0, MemAvailable - headroom) + giveable

- `need` (unchanged): the engine's whole-context K/V - `context_ram.whole`, the HMEM line's second figure.
- `held` (NEW - the K/V host copies the engine already holds): `context_ram.pinned`, the HMEM line's first
  figure - the RAM pinned for the KV-streaming host copies now, the engine's `qsa_kv_host_bytes()`
  (engines/qfn/src/program/generate.cpp:16975; the per-slot split `session_host_backed`, generate.cpp:16976-16979,
  is the same copies per slot and rides the same line). Parsed at serve/qfn_engine.py:1450-1457 into
  `context_ram.pinned` / `context_ram.slots`; subtracted from `need` at serve/server.py:6439-6440, read off the
  same parsed dict.
- `giveable` (NEW - the give-way-able part of our own expert RAM tier): the sum of the KMEM line's per-card
  `givable` - what the expert cache can still give a growing conversation, the bytes above `give_floor`
  (engines/qfn/src/program/generate.cpp:16971-16973). Parsed at serve/qfn_engine.py:1459-1466 into
  `slot_memory[].givable`; summed at serve/server.py:6441-6445 and added to the room at :6446.

Both numbers arrive through the engine's existing stdout lines and the existing parses - UPDATE 1's "if the
engine does not report held K/V or the give-way-able tier yet, add one INFO line / metric" clause is moot (the
review agrees), and nothing was added to the protocol. The docstring (:6416-6429) carries the new formula and the
three behaviours; the two Prometheus help strings (serve/server.py:6796-6804) and the CHANGELOG bullet
(CHANGELOG.md:36-54) describe it too. The old pre-UPDATE `min(max(0, need - room), need)` clamp is gone: with
`held >= 0` and `room >= 0` the new `max(0, (need - held) - room)` can never exceed `need`, so the upper clamp
was dead weight. Commit 4b228f3bc4.

This is also the plan's answer to the false-red class the report's open question 1 flagged (the missing `elastic`
guard of the load check on the paul-kv-180k line): a copy the engine already holds is no longer counted against
the box, and a non-elastic engine reporting a whole-context figure with nothing pinned still reads as before
(`held = 0`).

### 2. The engine/server numbers named (file:line) - done

| number | engine source | parse | use |
|---|---|---|---|
| `need` (whole-context K/V) | generate.cpp:16975 (`qsa_kv_host_reserved_bytes()`, the HMEM line's second figure) | serve/qfn_engine.py:1450-1457 (`context_ram.whole`) | serve/server.py:6432-6435 |
| `held` (K/V host copies already held) | generate.cpp:16975 (`qsa_kv_host_bytes()`, the HMEM line's first figure; per-slot `session_host_backed` at :16976-16979) | serve/qfn_engine.py:1450-1457 (`context_ram.pinned` / `slots`) | serve/server.py:6439-6440 |
| `giveable` (expert tier that can give way) | generate.cpp:16971-16973 (per-card `givable`, the cache bytes above `give_floor`) | serve/qfn_engine.py:1459-1466 (`slot_memory[].givable`) | serve/server.py:6441-6446 (summed onto the room) |

(The line above for `need` was the old report's naming, kept; the two new rows are what M1 asked to have named.)

### 3. UPDATE 1b - the three behavioural cases and their tests - added

All in `serve/test_context_panel.py`, class `Unbacked`, against fake engines and a patched
`ram_available_bytes` - no GPU, no pack (commit 869b7a0759):

1. **Another program frees RAM -> the red shrinks or goes on the next refresh**:
   `test_another_program_frees_ram_and_the_red_shrinks` - one service, read twice: 18 GiB available gives a 6 GiB
   tail, 24 GiB on the next read gives 0 (the figure is read live, never cached).
2. **Something else grows -> it comes back**: `test_something_else_grows_again_and_the_red_comes_back` - the
   freed RAM is taken again on the next read and the tail returns to the same 6 GiB figure it had before.
3. **Our own conversation growing moves in-use right WITHOUT growing the red**:
   `test_our_own_conversation_growing_moves_the_in_use_without_growing_the_red` - through the real
   `_engine_context`: a 1000-position row vs a 9000-position one, `used.tokens` moves, `unbacked` is the same
   dict (the need is the whole-context figure either way; the growth is our own held copies, which come off it).

Plus two formula tests for the new terms - `test_the_held_copies_come_off_the_need` (need 20, held 5, room 14 ->
1 GiB, where nothing held would show 6) and `test_the_give_way_tier_adds_to_the_room` (3 GiB of givable turn
9 GiB over into 6) - and the pre-UPDATE width-math tests kept with their figures by running them with the engine
holding no copies yet (`pinned=0`: the "short" 2.2 GiB-over case, the room-under-headroom case, the
panel/metrics/prometheus carry test). The `engine()` helper grew `pinned`/`givable` parameters; no pre-existing
assertion was weakened - every changed expectation is the old formula's figure under a stated `pinned`, and the
old formula is gone from the code.

## N1 - the CSS anchoring applied to every `.sbar` - FIXED

The two shared-path rules moved to a class that exists only with the tail (commit b773f14058):

- `serve/web/monitor.css`: the base `.sbar { ... }` rule returns to its pre-feature single line (no
  `position: relative`); the anchoring is now `.sbar--tail { position: relative; }`,
  `.sbar--tail > i { position: relative; z-index: 1; }`, `.sbar--tail > i.c-unbacked { position: absolute; ... }`.
  A bar without a tail - the per-request fallback bar (serve/web/monitor.js:489) and the Experts card's bar
  (:642) - keeps the base rule, so the feature-OFF path is byte-identical to before the feature, as the review
  asked.
- `serve/web/monitor.js`: the Context card's bar carries `class=${ubTok > 0 ? "sbar sbar--tail" : "sbar"}` -
  the class rides the tail alone.
- `serve/test_dashboard.py`: the CSS test now pins the untouched base rule (no `position` in it) and the three
  `--tail` rules; the markup test pins `class="sbar sbar--tail"` on the tail's bar only ([1, 0, 0] across the
  with-tail / width-0 / no-figure renders).

## N2 - two RAM reads per scrape cycle - NOT fixed (why)

`/metrics` and `/metrics/prometheus` are separate HTTP requests, so sharing one read between the panel's call
(serve/server.py:6534) and `prometheus()`'s (:6794) would need a TTL cache: new shared state, a thread-safety
story the rest of this path deliberately does not have (the GIL-atomic dict pattern), and a staleness window
that contradicts the plan's "recomputed live (each /metrics refresh)" - a gauge served from a cached read could
be up to a refresh old. The review itself rates it harmless at refresh rates (two reads of /proc/meminfo plus
the cgroup files per scrape cycle, tools/host_mem.py:203-211). Left as is: not cheap once done properly, and
the cost of the status quo is two small file reads.

## Tests run in this fix (CPU only)

| module | result |
|---|---|
| `serve.test_context_panel` | Ran 47, OK (42 before: +2 formula, +3 behavioural) |
| `serve.test_dashboard` | Ran 104, OK |

Both under `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`, one at a time, after the fixes
(the context panel after the test commit, the dashboard after the N1 commit; the two touch disjoint files).
No GPU code built, no test binary, no engine, no nvidia-smi.

## GPU tests left to the manager

The report's three-item list stands, with item 1 reworded for UPDATE 1's formula, plus the review's addition:

1. **Paul's box (2 x 512K, QFN with `SAGUARO_ELASTIC_SLOTS`)**: start it, open the Monitor, and confirm the red
   tail is UPDATE 1's figure - the load line's ~2.2 GiB over, LESS the K/V host copies the engine already holds
   (its HMEM `pinned`) and PLUS the expert tier that can give way (its KMEM `givable`) - which on a real box may
   be smaller than the load line's number, and `/metrics/prometheus` carries `saguaro_context_unbacked_bytes`
   at that figure. This is the only check that the engine's `whole` and `pinned` figures and the load check's
   numbers agree in practice.
2. **The browser layout** (node cannot render CSS): the tail at the bar's right edge, growing leftwards, and an
   in-use segment that reaches into it drawn on top of it - in both themes (dark `--st-danger` #fb7185, light
   #e11d48); and with the feature OFF, the fallback bar and the Experts card's bar as before (N1's scoping).
3. **A box with the room**: the tail hidden (no element at all), the bar as before.
4. **The real box, UPDATE 1's cases** (the review's addition): watch the tail shrink or go when a third program
   frees RAM and come back when it grows again, and confirm our own conversation growing moves the in-use right
   without growing the red.

## Rules checked

- Stayed inside the worktree; relative paths only; temp/command output under scratch/ (`TMPDIR=scratch`).
- One commit per fix (4b228f3bc4 formula + docs, 869b7a0759 tests, b773f14058 N1), named paths only, no
  `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- `serve/qfn_engine.py` untouched (generated file; the HMEM/KMEM parses are inputs, unchanged - no generator run
  was due, as the old report claimed and the review verified).
- No GPU touched; no paths outside the repo; no secrets.
- FIX-REPORT.md is listed in the shared info/exclude, so it is force-added past it the house way (as the run's
  REPORT-ctx-bar-unbacked.md was).