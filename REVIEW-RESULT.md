# REVIEW-RESULT - ctx-bar-unbacked

VERDICT: FIX-FIRST

Reviewed `git diff 84a81a62e8c653d7147b586b2893d9c32ee22b8a..HEAD` (4 commits: 0bfd97f6bb step 1, 9dd703f760 step 2,
bdebc74bfa step 3, dbe38f4637 report; 7 files, +396/-8) against PLAN-ctx-bar-unbacked.md (which carries UPDATE 1,
identical to PLAN-UPDATE-1-ctx-bar-unbacked.md) and REPORT-ctx-bar-unbacked.md. Read-only: this file is the only
thing written and committed; nothing else edited. Tests re-run: `serve.test_context_panel` 42 OK,
`serve.test_dashboard` 104 OK (TMPDIR=scratch, CPU only, one module at a time).

## Why FIX-FIRST

**UPDATE 1 (PLAN-ctx-bar-unbacked.md:21-28, binding) is entirely missing and the report never mentions it.** The
report covers items 1-5, the CHANGELOG bullet and "Rules checked", but says nothing about UPDATE 1 - not done, not
deferred, not even an open question. Per the brief's binding conformance rule a missing required item is FIX-FIRST
whatever the reason. Timeline fact for the manager: PLAN-UPDATE-1-ctx-bar-unbacked.md's mtime (13:52:53) predates
the coder's first commit (14:06:05); the report commit is 14:17:23.

The three UPDATE 1 requirements, each missing:

1. **The formula.** UPDATE 1: `unbacked = max(0, (need - K/V host copies the engine already holds) - room)`, with
   `room = MemAvailable less the headroom PLUS the part of our own expert RAM tier that can give way` (the elastic
   K/V host copy give path: the tier beyond what is registered for the GPU). The code computes the pre-UPDATE
   `need - room`: `room = max(0, avail - CTX_UNBACKED_HEADROOM)` and `bytes = min(max(0, need - room), need)`
   (serve/server.py:6432-6433). Neither the held-copy subtraction nor the give-way add-back is there. The engine
   already reports both numbers UPDATE 1 names - held K/V is the HMEM line's `pinned` (`qsa_kv_host_bytes()`,
   engines/qfn/src/program/generate.cpp:16975) and per-slot held bytes (`session_host_backed`,
   generate.cpp:16976-16979), parsed at serve/qfn_engine.py:1450-1457 into `context_ram.pinned`/`slots`; the
   give-way-able tier is the KMEM line's per-card `givable` (generate.cpp:16971-16973, "what the expert cache can
   still give"), parsed at serve/qfn_engine.py:1459-1466. The server uses neither (givable surfaces only in the
   KMEM total at serve/web/monitor.js:349) - so UPDATE 1's "if the engine does not report ... yet, add one INFO
   line / metric" clause is moot, but the naming and the use are required and absent.
2. **Name the engine/server numbers used (file:line) for the new formula.** The report names numbers for the old
   formula (REPORT-ctx-bar-unbacked.md:16-24); nothing for held K/V or the give-way tier.
3. **The three behavioural cases and their tests** (PLAN-ctx-bar-unbacked.md:26-28): another program frees RAM ->
   the red shrinks or goes on the next refresh; something else grows -> it comes back; our own conversation growing
   moves in-use right WITHOUT growing the red. No test covers any of the three. Cases 1-2 follow naturally from the
   per-refresh MemAvailable read (serve/server.py:6430-6432, no caching) but are untested; case 3 is not guaranteed
   by the current formula (it grows `need` un-netted against what the engine already holds) and is untested.

## Findings by severity

### Major

- **M1 - UPDATE 1 missing in full** (all three sub-items above; serve/server.py:6415-6433 is the pre-UPDATE
  arithmetic; no held/give inputs, no INFO line or metric, no tests). The fix should: subtract the held K/V host
  copies (HMEM `pinned` / per-slot `slots`, serve/qfn_engine.py:1453-1457) from `need`, add the give-way-able
  expert tier (KMEM `givable`, serve/qfn_engine.py:1465) to `room`, name both file:line in the report, and add the
  three tests. Note the report's own open question 1 (REPORT-ctx-bar-unbacked.md:108-119) flags a related
  false-red risk (the missing `elastic` guard of the load check on the paul-kv-180k line) - UPDATE 1's held-copy
  subtraction is the plan's answer to the same class of problem, which makes its absence the more conspicuous.

### Nits (the implemented part is sound)

- **N1 - the CSS anchoring applies to every `.sbar`, not only when the tail exists** (serve/web/monitor.css:149-150,
  155): `.sbar { position: relative }` and `.sbar > i { position: relative; z-index: 1 }` also hit the fallback
  per-request context bar (serve/web/monitor.js:488) and the Experts card's bar (serve/web/monitor.js:641). The
  rendering is visually identical (position:relative does not move flex items; z-index only matters on overlap),
  but it is a shared-path change with the feature OFF; scoping the two rules to a class present only with the tail
  would keep the OFF path byte-identical.
- **N2 - two RAM reads per scrape cycle**: `prometheus()` calls `_context_unbacked()` (serve/server.py:6780)
  separately from the panel's call (serve/server.py:6520), so a `/metrics` + `/metrics/prometheus` visit reads
  /proc/meminfo and the cgroup files twice (serve/server.py:3422-3430 -> tools/host_mem.py:203-211). Harmless at
  refresh rates, but one shared read would be tidier.

## Checks that passed (with file:line)

- **Correctness of the implemented math**: `need` from `context_ram.whole` with bool/type/zero guards
  (serve/server.py:6427-6429); `room` floored at 0, `bytes` clamped 0..need (serve/server.py:6432-6433); None
  (segment hidden) when no whole-context figure or no RAM reading (serve/server.py:6428-6431). JS width: `kbt=0`
  guarded via `capBytes`, `ubTok` capped at `capTok`, width <= 100% (serve/web/monitor.js:435, 450-451, 456).
- **Right-anchored layout**: tail `position: absolute; right: 0; z-index: 0`, in-use `position: relative;
  z-index: 1`, out of the flex flow so it takes no gap share, in-use painted on top where they meet
  (serve/web/monitor.css:149-156); rendered before the in-use segments in the markup
  (serve/web/monitor.js:455-458); Free segment transparent so the tail shows through (monitor.css:162). Pinned by
  serve/test_dashboard.py:2602-2613.
- **Feature OFF unchanged (server + JS)**: no `unbacked` key in the context section (conditional
  serve/server.py:6540), no Prometheus gauges (serve/server.py:6781-6789), the early return happens before any RAM
  read (serve/server.py:6428-6431); JS renders `null` (serve/web/monitor.js:456-457); absence tested
  (serve/test_context_panel.py:548-571, serve/test_dashboard.py:2596-2599's `hidden: [0, 0]`). The one shared-path
  leak is the CSS nit N1.
- **Locks / threads / stdout**: no new locks, no nested acquire; `context_ram` is written by the stdout reader
  thread and read by the HTTP thread through the same GIL-atomic dict pattern as the pre-existing keys
  (serve/qfn_engine.py:1457); no stdout writes added, HMEM/KMEM protocol parsing untouched.
- **Generated file**: serve/qfn_engine.py untouched (0 files matching in the diff); its HMEM parse at :1450-1457
  is the input, unchanged, so no generator run was due - the report's claim (REPORT-ctx-bar-unbacked.md:89-90)
  checks out.
- **Tests exercise the change**: the `Unbacked` tests call the real `Service._context_unbacked` / `_engine_context`
  / `metrics` / `prometheus` with only `ram_available_bytes` patched (serve/test_context_panel.py:508-516); the
  dashboard tests render the real monitor.js through node over the real mangonel fixture and assert the real CSS
  source (serve/test_dashboard.py:2547-2613). No pre-existing test was changed: the test diffs are pure additions,
  no weakened assertion, no "answered" test turned refused/failing. I re-ran both modules: 42 OK and 104 OK,
  matching the report.
- **Report citations spot-checked**: serve/server.py:307, :3422, :6415, :6540, :6777-6789; serve/web/monitor.js:450-458;
  serve/web/monitor.css:149-156, :167; tokens.css:60, :110 (`--st-danger` per theme); CHANGELOG.md:36-51 under the
  "### Saguaro 1.3.11 (unreleased)" heading at :22; serve/test_context_panel.py:498; serve/test_dashboard.py:2547,
  :2602; generate.cpp:16975. The load check `guarantee_ctx_at_load()` / kv_ctx_guarantee.hpp is indeed absent from
  this branch (REPORT open question 1 verified: no such file, no "not guaranteed at load" string in engines/, src/,
  serve/). ref/ carries nothing on ctx-bar/unbacked (REPORT's claim verified).
- **House rules**: 4 commits, one per numbered step (+ the report), named paths only, no `git add -A`, no
  Co-Authored-By / Claude-Session / Assisted-by lines; no paths outside the repo and no secrets in the diff; the
  report carries a "Rules checked" section (REPORT-ctx-bar-unbacked.md:135-151).

## Plan conformance

| item | what the PLAN requires | state |
|---|---|---|
| 1 | RED segment anchored at the RIGHT edge, growing leftwards, width = the unbacked part of the configured K/V as a fraction of the bar, in-use drawn on top where they meet | layout done (9dd703f760: serve/web/monitor.js:450-458, serve/web/monitor.css:149-156); the width FORMULA is superseded by UPDATE 1 and the implemented one (serve/server.py:6432-6433) is the pre-UPDATE `need - room` - missing per UPDATE 1 |
| 2 | Recomputed live each /metrics refresh; expose `saguaro_context_unbacked_bytes` (+ need/room) in /metrics | done for the pre-UPDATE formula (0bfd97f6bb: serve/server.py:6415-6433, :6520, :6537-6540, :6777-6789); UPDATE 1's formula missing |
| 3 | No new text rows; only the colour plus the hover title | done (9dd703f760: title at serve/web/monitor.js:456-457; four legend cells as ever and no `sw c-unbacked`, asserted at serve/test_dashboard.py:2595-2596) |
| 4 | Hidden (width 0) when everything fits; Metal and CUDA/HIP alike | done (no element at bytes 0 / no figure, serve/web/monitor.js:456; no platform branch anywhere in the path) |
| 5 | Tests: width math (fits, short, need 0, room negative), right-anchored layout in the UI test, the metric | done (serve/test_context_panel.py:498-571 - fits, Paul's pair short, room under headroom, no figure, no RAM reading, panel+metrics+prometheus; serve/test_dashboard.py:2547-2613 - markup + CSS); UPDATE 1's three cases missing |
| 6 | CHANGELOG bullet under the unreleased 1.3.11 heading | done (bdebc74bfa: CHANGELOG.md:36-51 under the heading at :22) |
| 7 | REPORT-ctx-bar-unbacked.md with "Rules checked" | done (dbe38f4637; REPORT-ctx-bar-unbacked.md:135-151) - but the report is silent on UPDATE 1, which is part of why M1 stands |
| 8 | No GPU | done (no GPU use in the diff or the runs; the report's GPU list stands, below) |
| UPDATE 1a | `unbacked = max(0, (need - held K/V copies) - (room + give-way-able expert tier))`; name the engine/server numbers (file:line); add one INFO line / metric if the engine does not report them yet | **missing** - serve/server.py:6427-6433 is `need - room`; held (serve/qfn_engine.py:1450-1457) and giveable (serve/qfn_engine.py:1459-1466) are reported by the engine but unused and unnamed |
| UPDATE 1b | The three behavioural cases (free RAM -> red shrinks; growth elsewhere -> red returns; own growth -> in-use right, red still) and tests for them | **missing** - no test for any of the three |

No required item is absent for any reason other than the UPDATE 1 omission above; nothing was weakened, and no
test turned from answered to refused/fails.

## Tests run in this review (CPU only)

| module | result |
|---|---|
| `serve.test_context_panel` | Ran 42, OK |
| `serve.test_dashboard` | Ran 104, OK |

Both under `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest ...`, one at a time. No GPU code built,
no test binary, no engine, no nvidia-smi.

## GPU tests left to the manager

The report's three-item list (REPORT-ctx-bar-unbacked.md:92-104) stands: (1) Paul's box - the red tail at the
~2.2 GiB over and the gauge at that figure; (2) the browser layout in both themes; (3) a box with the room - no
element. After the UPDATE 1 fix, add: on a real box, watch the tail shrink/regrow with a third program's RAM and
confirm our own conversation growing does not grow it (UPDATE 1's cases 1-3 on real numbers).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is not in this worktree; the change touches no SPEC
rule id I can name here).