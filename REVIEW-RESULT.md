# REVIEW-RESULT - ctx-bar-unbacked (cycle 2, after the fix run)

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff 84a81a62e8c653d7147b586b2893d9c32ee22b8a..HEAD` (9 commits: the run's 4, this cycle's review
3af0053e8d, the fixes 4b228f3bc4 / 869b7a0759 / b773f14058, and FIX-REPORT f62cf800d8) against
PLAN-ctx-bar-unbacked.md (identical to PLAN-UPDATE-1-ctx-bar-unbacked.md, read here as the binding plan),
REPORT-ctx-bar-unbacked.md and FIX-REPORT.md. Both named test modules re-run here, CPU only, one at a time:
`serve.test_context_panel` **Ran 47, OK**; `serve.test_dashboard` **Ran 104, OK** (under
`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`). No GPU code built or run, no test binary,
no engine, no nvidia-smi.

## Plan conformance (binding)

Every numbered item the PLAN and its UPDATE 1 require, done (commit) or missing:

| item | status |
|---|---|
| 1. Red segment anchored at the RIGHT edge, grows leftwards; NOT appended after the in-use; where they meet, in-use drawn on top | **done** - 9dd703f760 + N1 fix b773f14058: the tail `<i class="c-unbacked">` is out of the flex flow, `position: absolute; right: 0; z-index: 0` under the in-use's `position: relative; z-index: 1` (serve/web/monitor.css:156-158, serve/web/monitor.js:456-458); the Free segment's transparent background lets the tail show through |
| 2. Recomputed live on each /metrics refresh (not only at load); room = MemAvailable less the headroom; need = the engine's pinned K/V for every session at --max-context; expose `saguaro_context_unbacked_bytes` (+ need/room) in /metrics | **done** - 0bfd97f6bb + 4b228f3bc4: `Service._context_unbacked()` (serve/server.py:6415-6447) read on every call, from `_engine_context()` (serve/server.py:6534) and `prometheus()` (serve/server.py:6794-6805); the three gauges `saguaro_context_unbacked_bytes` / `_need_bytes` / `_room_bytes`, absent with the figure |
| 3. No new text rows; only the colour plus the short hover title ("not backed by free RAM: a conversation that grows into this may swap") | **done** - monitor.js:457-458 (title, no cell); the UI test pins four legend cells as ever, no `sw c-unbacked`, headline and in-use widths unmoved (serve/test_dashboard.py:2547) |
| 4. Hidden (width 0) when everything fits; Metal and CUDA/HIP alike where the numbers exist | **done** - nothing rendered at `ubTok == 0` or with no figure (monitor.js:456-457); no platform branch anywhere in the path; the test pins `[0, 0]` hidden counts across the width-0 and no-figure renders |
| 5. Tests: the width math (fits, short, need 0, room negative), the right-anchored layout in the UI test, the metric | **done** - fits `test_everything_fits_is_no_red`, short (Paul's 17.02-vs-14.82 pair) `test_short_is_the_part_over_the_room`, need 0 `test_no_whole_context_figure_claims_nothing` (both the no-HMEM and whole=0 arms), room-below-headroom clamp `test_a_room_under_the_headroom_leaves_the_whole_need_unbacked` (a negative room is impossible by the `max(0, ...)` clamp at serve/server.py:6446, so the clamp IS the negative-room case); right-anchored layout: the markup test over the real mangonel payload + the CSS pin (serve/test_dashboard.py:2547, :2602); the metric `test_the_panel_and_the_metrics_carry_it` (panel, /metrics, prometheus, and absence with the figure) |
| UPDATE 1 formula: `unbacked = max(0, (need - held) - room)`, room = MemAvailable less headroom PLUS the give-way-able expert tier | **done** - 4b228f3bc4: serve/server.py:6438-6447 (`held` off `context_ram.pinned`, `give` summed from `slot_memory[].givable` onto the room); the pre-UPDATE upper clamp was dead weight and is gone (with `held >= 0`, `room >= 0` the result can never exceed `need`) |
| UPDATE 1: name the engine/server numbers used (file:line) | **done** - FIX-REPORT.md's table, verified here against the tree: `need` = generate.cpp:16975 (`qsa_kv_host_reserved_bytes()`, HMEM's second figure) parsed at serve/qfn_engine.py:1450-1457, used at serve/server.py:6432-6435; `held` = generate.cpp:16975 (`qsa_kv_host_bytes()`, HMEM's first figure; per-slot `session_host_backed` at :16976-16979) parsed the same, used at serve/server.py:6439-6440; `giveable` = generate.cpp:16971-16973 (the KMEM per-card bytes above `give_floor`) parsed at serve/qfn_engine.py:1459-1466, summed at serve/server.py:6441-6445 |
| UPDATE 1: "if the engine does not report held K/V or the give-way-able tier yet, add one INFO line / metric" | **done (moot, correctly)** - the engine already reports both: the HMEM `pinned` and KMEM `givable` parses exist at the base commit (verified with `git show 84a81a62:serve/qfn_engine.py`), and the engine emits the lines (generate.cpp:16960-16990, under `eslots_on`); nothing to add, and the coder added none - right |
| UPDATE 1: the three behavioural cases and their tests | **done** - 869b7a0759: `test_another_program_frees_ram_and_the_red_shrinks`, `test_something_else_grows_again_and_the_red_comes_back`, `test_our_own_conversation_growing_moves_the_in_use_without_growing_the_red` (the third through the real `_engine_context`: in-use moves, `unbacked` identical), plus the two formula tests `test_the_held_copies_come_off_the_need` / `test_the_give_way_tier_adds_to_the_room` |
| CHANGELOG bullet under the unreleased 1.3.11 heading | **done** - bdebc74bfa + 4b228f3bc4's rewording: the bullet sits under `### Saguaro 1.3.11 (unreleased)` (CHANGELOG.md:22, bullet :36-54) and carries UPDATE 1's formula |
| REPORT-ctx-bar-unbacked.md with "Rules checked" | **done** - dbe38f4637 (+ FIX-REPORT.md f62cf800d8 for the fixes) |
| No GPU | **done** - nothing in the diff touches a GPU path; the only readings are /proc/meminfo and the cgroup files through tools/host_mem.py, in tests (patched) and the code path |

Nothing missing, nothing deferred by the coder. The previous cycle's FIX-FIRST (M1, UPDATE 1 missing in full) is
fixed in substance and in tests; N1 is fixed; N2 was declined with a reason (see nit 1 - accepted). No test was
changed from "answered" to "refused/fails": the diff only ADDS tests (the `Unbacked` class and the two `PageLogic`
tests); no pre-existing assertion was touched or weakened.

## Correctness

- The formula and its guards read right (serve/server.py:6415-6447): `need` from `context_ram.whole` only when a
  positive number, `held` off the same dict, `give` summed over `slot_memory` cards, `room` floored at 0 then the
  give tier added, result `max(0, (need - held) - room)`; None (no segment, no gauges) when the engine reports no
  whole-context figure or the RAM cannot be read - the feature-OFF path.
- `ram_available_bytes()` (serve/server.py:3422-3430) is `tools/host_mem.py`'s `host_ram_available_bytes()`
  (MemAvailable under the cgroup limits, tools/host_mem.py:203-211 - the rule every other RAM reading takes),
  with an ImportError/OSError -> None fallback; `tools/` is on `sys.path` at start-up (serve/server.py:83), so
  the import resolves in production and fails soft elsewhere.
- The JS width math is safe: `ubTok` is 0 unless both `ub.bytes > 0` and `capBytes` (so `kbt > 0`, no division by
  zero), capped at `capTok`; `capTok` is floored at 1 upstream (monitor.js:410).
- Locks / threads / stdout: no lock is acquired or nested anywhere in the diff; `_context_unbacked()` reads
  `engine.info`'s dicts the engine's reader thread writes with GIL-atomic whole-dict assignments (the same pattern
  the rest of this path uses); no stdout writes were added. No interleaving surface.
- Generated file: `serve/qfn_engine.py` is untouched in the diff (verified), and nothing in the change required a
  regeneration - the HMEM/KMEM parses it carries are the inputs, unchanged. Rule upheld.
- Feature OFF unchanged: server side - no `unbacked` key and no gauges when the engine reports no figure
  (serve/server.py:6554, :6795); page side - the base `.sbar` rule is back to its pre-feature single line and the
  anchoring is scoped to `.sbar--tail`, the class the Context card adds only with the tail (monitor.css:151-158),
  so the fallback bar (monitor.js:489) and the Experts card's bar (monitor.js:642) keep byte-identical output; the
  `.c-unbacked` colour rule (monitor.css:169) matches only the new element. The CSS test pins all of it.
- No paths outside the repo (everything relative; the tests resolve through `ROOT`), no secrets in the diff.

## Findings by severity

**Major:** none.

**Nits (non-blocking):**

1. **Two RAM reads per scrape cycle** (serve/server.py:6534 and :6794 - `/metrics` and `/metrics/prometheus` are
   separate requests, so no single cycle shares one read). The coder declined the fix with a reason (a TTL cache
   would add shared state and a staleness window against the plan's live-refresh rule); I agree it is harmless at
   refresh rates - two small file reads. Accepted as left.
2. **The gauges are not gated on the panel's VRAM-line condition**: `prometheus()` calls `_context_unbacked()`
   directly (serve/server.py:6794), so the three gauges can exist on an engine that prints no VRAM lines, while
   `/metrics`' `context.unbacked` cannot (its panel returns None first, serve/server.py:6472-6473). Harmless -
   the figures are the same - but the two surfaces can disagree in presence, if only on a non-QFN-with-HMEM
   engine. Worth a line of thought when the branches meet, not now.
3. **Stale line numbers in REPORT-ctx-bar-unbacked.md** (written before the fixes: :6540 and :6777-6789 are now
   :6554 and :6796-6804). FIX-REPORT.md carries the current ones; the report is a record of its moment, so this
   is only a pointer for the reader.
4. The report's open question 1 (the load check `guarantee_ctx_at_load()` is not on this branch; the room's
   `SAGUARO_KV_HOST_MIB` cap and the check's `elastic` guard) still stands as a ratify-when-merged item; UPDATE
   1's held-subtraction removes most of the false-red class it flagged (a held copy is no longer counted against
   the box). Not blocking.

## GPU / real-box checks left to the manager

The FIX-REPORT's four-item list stands, and I add nothing to it: (1) Paul's box - the tail at UPDATE 1's figure
against the load line's numbers, and `saguaro_context_unbacked_bytes` on `/metrics/prometheus`; (2) the browser
layout (node cannot render CSS) - the tail right-anchored, in-use on top, both themes, and the fallback/Experts
bars untouched with the feature OFF; (3) a box with the room - no element at all; (4) the real-box UPDATE 1 cases
(shrink on freed RAM, regrow on growth, own-conversation growth moves in-use without the red).

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py do not exist in this
worktree; the operational rules the brief names were all upheld - worktree-only paths, relative paths, scratch/
for temp files, CPU-only tests, one module at a time, no sub-agents, no cd/git stash/pkill, and this file the
only thing written and committed).