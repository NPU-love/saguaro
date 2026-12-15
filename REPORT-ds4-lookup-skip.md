# REPORT-ds4-lookup-skip — SAGUARO_DS4_SFX_SKIP: the lookup-drafter-skip for DS4's DSpark (brief 4 of ref/REPORT-ds4-qfn-ideas.md)

Carried out ./PLAN-ds4-lookup-skip.md step by step, off-card (no GPU, no engine, no `nvidia-smi`; nothing compiled
that uses one — this worktree has no CUDA toolkit). QFN is the reference: every ported piece quotes QFN's code.
Five commits, one per step, plus this report.

## What changed

**The feature.** `SAGUARO_DS4_SFX_SKIP=1` (default off; QFN's reading, `== 1`): a decode round whose prompt lookup
(`--suffix-draft`) holds a long reliable match skips its DSpark block draft launch — the lookup's proposal carries
the verify window instead. The plan follows the text while the drafts are not ready; the skipped round's lesson is
taken at the verdict (the policy observes it as a lookup window; `verify()` seeds the drafter's rings with what it
keeps, so the drafter's context still follows every token). Exact: verification keeps the same tokens whatever
window it runs — the greedy answers are byte-equal on vs off; the switch moves speed only (QFN's
`generate.cpp:7186-7194`: "Verification is exact for any window size, so the greedy tokens are identical on vs off").
Needs the prompt lookup on; drawn drafts (`SAGUARO_DS4_DSPARK_SAMPLE=1`) keep their launch, as the lookup-beside
path keeps its choice off them (`ds4_main.cpp:422-423`).

**Step 1 — `0430109715` — the ported predicates** (`include/maya/spec/suffix_drafter.hpp`). Basalt #2403's two
predicates, quoted from QFN's `engines/qfn/include/strata/spec/suffix_drafter.hpp:29-39`:
`SuffixDrafter::fill_tokens(window)` (the window's own room: `window - 1`, capped at `LONG_ORDER`) and
`SuffixDrafter::replaces_launch(match, proposals, window, policy_trusts)` (`window >= 2 && policy_trusts &&
match >= 2 * LONG_ORDER && proposals >= fill_tokens(window)`). QFN's fifth argument is the request's grammar; this
tree has no grammar-carrying requests (QFN's own comment at its `:35-36` says its tree has none either), so the
port drops it — noted in the header comment. Pure `constexpr`; no behaviour change.

**Step 2 — `191d64a648` — `Model::drafts_sampled_at(temperature)`** (`src/ds4/ds4_model.hpp`,
`src/ds4/ds4_model.cu`). `draft()`'s own reading of its arguments (`temperature > 0 && sample_drafts && pen_n <= 0`,
`ds4_model.cu:20512`) before any `draft()` ran — where the existing `drafts_sampled()` still answers the last
round's (and `verify()` clears it). The skip asks it before the DSpark launch, so a sampled request's first round
is never skipped on a stale flag.

**Step 3 — `3c898c0202` — the round decision as a pure host gate + its CPU test** (`src/ds4/ds4_sfx_skip.hpp`,
`tests/ds4_sfx_skip_test.cpp`, `CMakeLists.txt`'s maya_spec test block). `sfx_skip_round(match, proposals, window,
t_mtp, sampled, policy)` — the house pattern of the pure DS4 host headers (`ds4_draft_placement.hpp` & co.): no
GPU, no environment read. The gate composes the port over DS4's own trust:
- `SuffixDrafter::replaces_launch(...)` (step 1) — the match floor (`2 x LONG_ORDER` = 16) and the window's own room;
- over `DraftPolicy::trust(t_mtp, proposals, match)` (DS4's existing, tested mechanism for "a lookup proposal
  trusted enough to be verified alone, the drafter not run for the round" — `draft_policy.hpp:52-58`: its measured
  lookup windows (`kTrustN = 4`, decayed) at `lookup_rate >= kTrustQ = 0.90`, and `choose()` taking the lookup;
  the plan's "trust at lookup_rate >= 0.90" is `kTrustQ`);
- the skipped window is the policy's pick with no MTP window to weigh it against — `choose(1, proposals, match)`,
  QFN's `window_plan.hpp:120-130` `lookup_alone` shape ("the MTP's own first guess has to agree - unless there are
  no drafts to disagree with (a skipped launch)");
- `sfx_skip_env(value)`: `== 1` on (QFN's `SAGUARO_SFX_SKIP` reading, `generate.cpp:7192`).

**Step 4 — `e1cba7325a` — the skip wired into DS4's draft chain** (`src/ds4/ds4_main.cpp`, `NOTICE.md`). The plan
named `src/ds4/ds4_model.cu` (~`:1681`, `:571-630`) — those lines are where DSpark is defined (`spec_bufs()`,
`Geo`'s DSpark fields); where a round's drafts are actually drawn is `round()` in `ds4_main.cpp` (propose +
`m.draft()` + `m.verify()`), so that is the substitution point; the model's `draft()`/`verify()` API is untouched
apart from the step-2 accessor. In `round()`, between the lookup's proposal and `m.draft()`:
- the skip branch (`ds4_main.cpp:533-563`): on `sk.skip`, verify `lk->buf[0 .. sk.drafts)` alone (points to
  `verify()`, q 1 — its existing any-source rule, `ds4_model.cu:21230-21238`), log the round (`DS4_ROUND_LOG`
  source `lookup`), advance the counter, fill `out`, count it as the lookup's own (`lk->windows/offered/accepted`
  → the DONE line's `lk_kept`/`lk_offered`), observe the policy at the verdict (the skipped round's lesson), and
  feed `DraftCost`'s cost table the window's rows (as the `from_lk` path does, `ds4_main.cpp:613-615`).
- `Lookup::t_mtp` (the drafter's window the last round offered; `ds4_main.cpp:428-441`), set after the drafter's
  cut (`ds4_main.cpp:590`) — MM3's `Lookup` shape (`mm3_main.cpp:1331`, `:1305`); the gate weighs the lookup
  against it. 0 before any round: `choose()` reads it as one row.
- the switch read (`ds4_main.cpp:504-510`, file scope: `sfx_skip_env(saguaro_env("DS4_SFX_SKIP"))`) and the
  startup note beside the lookup's (`ds4_main.cpp:5586-5588`).
- With the switch off the branch is dead code and the path is byte-for-byte the former one; the one shared variable
  it touches (`match`) only feeds `observe(false, ...)`, whose lookup-false branch ignores its match argument
  (`draft_policy.cpp:101-119`).
- `NOTICE.md`: the Basalt #2403 credit paragraph names the DS4 port (the two predicates in
  `include/maya/spec/suffix_drafter.hpp`, the skip in `src/ds4/ds4_sfx_skip.hpp` and `round()`).

**Step 5 — `885703b2a4` — the generated switch table + the CHANGELOG.** `serve/env_switches.py` regenerated with
`tools/gen_env_switch_table.py` (one new name, `SAGUARO_DS4_SFX_SKIP`; `--check` rc 0). The CHANGELOG's 1.3.10
(unreleased) bullet beside QFN's `SAGUARO_SFX_SKIP`'s — measured-claims-only (nothing measured yet), default off,
the card A/B pending. `tools/test_repeatable_switches.py` scans `engines/qfn/src` only — no classification owed
there; `docs/SETTINGS.md` carries the dev switches' kind only where the R3 audit listed them (QFN's `SAGUARO_SFX_SKIP`
is not listed either — the source comment + CHANGELOG are the record, per the test's own header).

## Files

| file | change |
|---|---|
| `include/maya/spec/suffix_drafter.hpp` | `fill_tokens`, `replaces_launch` (Basalt #2403 via QFN) |
| `src/ds4/ds4_model.hpp` / `.cu` | `Model::drafts_sampled_at(float)` |
| `src/ds4/ds4_sfx_skip.hpp` | new: `sfx_skip_env`, `SfxSkip`, `sfx_skip_round` (pure gate) |
| `src/ds4/ds4_main.cpp` | `round()`'s skip branch, `Lookup::t_mtp`, the switch + startup note, the include |
| `tests/ds4_sfx_skip_test.cpp` | new: the plan's named CPU test |
| `CMakeLists.txt` | `ds4_sfx_skip_test` in the maya_spec test block |
| `serve/env_switches.py` | generated: `SAGUARO_DS4_SFX_SKIP` |
| `CHANGELOG.md` | the 1.3.10 bullet |
| `NOTICE.md` | the Basalt #2403 paragraph names the DS4 port |

## Tests run and their results

Run rule honoured: only the test module the plan names ("a draft-plan unit test (which round skips, the floor,
the trust gate) mirroring QFN's `mtp_pass_rows_test.cpp` shape"), one at a time. No GPU, no engine, no full suite.

- **`ds4_sfx_skip_test`** (new; the plan's named module): the switch's reading; the predicates' cases QFN's
  `engines/qfn/src/spec/suffix_drafter_test.cpp:151-159` names (less the grammar gate); trust's own conditions
  (mirroring `src/spec/draft_policy_test.cpp:62-71`: not from the prior alone, measured long matches that hold,
  withdrawn once they stop holding); the floor where `trust()`'s 12 does not bind (a 14-token match: trusted by
  `trust()`, not by the port's 16); the room one proposal short; drawn drafts keep their launch; the drafter's
  window weighed (a drafter committing its window keeps its launch against a 0.93-rate lookup, where one that
  committed a single token does not); and a round sequence over a real `SuffixDrafter`'s 20-token repeat (unmeasured
  rounds run the launch; trusted rounds skip with the policy's window; the verdict observed feeds the next round).
  - standalone `g++ -std=c++17 -Wall -Wextra -Werror` + the two `src/spec` translation units: **all passed**;
  - `cmake` configure (rc 0) + build + `ctest -R "^ds4_sfx_skip_test$"`: **1/1 passed** (re-run on the final tree).
- `tools/gen_env_switch_table.py --check`: **rc 0** (the generated table matches the scan).
- Not run (per the run rule, they are not the plan's named module): `draft_policy_test`, `suffix_drafter_test`,
  `draft_cost_test`, `controller_test`, `glm_lookup_test`, `serve/test_legacy_env_warn.py`. The step-1 header
  change is additive (`constexpr` statics nothing existing calls); `trust()`/`choose()`/`observe()` are untouched.

**Owed to the manager (GPU — none run here):**
1. **The engine build** (`maya-ds4`, nvcc/HIP): `src/ds4/ds4_main.cpp`, `src/ds4/ds4_model.cu/.hpp` are not
   compiled off-card (no CUDA toolkit in this worktree). The step-2 accessor and the step-4 wiring are small and
   quote neighbouring call shapes, but the build is the first check.
2. **The four-arm card A/B** (the plan's card test), 4x T4 EP config (`SAGUARO_DS4_EP`): `SAGUARO_DS4_SFX_SKIP`
   off/on crossed with `SAGUARO_DS4_DRAFT_COST` off/on — DS4 has no batched-draft-passes switch (that is brief #6,
   not implemented), so `SAGUARO_DS4_DRAFT_COST` (the engine's other window-sizing mechanism) is the second arm.
   Loads: 1/2/4 chats decode, plus the 32K read; greedy answers byte-compared against the off run (the switch's
   exactness claim: "the tokens verify keeps do not change"), decode not slower. Note the skip can only fire in a
   1-chat decode (the serve loop passes the lookup only when one conversation runs, `ds4_main.cpp:3499`), so the
   2/4-chat arms and the read are byte-equality checks of the unchanged path. A lookup-friendly decode (tool calls,
   code, quoted context) is what shows the gain; watch the DONE line's `lk_kept`/`lk_offered` rise and
   `DS4_ROUND_LOG`'s `lookup` rounds appear — the trust gate warms only after the engine has measured enough held
   lookup windows, so a short run may show no skips at all.
3. (optional witness) `--sampler-test`-shaped sampled run with `DS4_DSPARK_SAMPLE=1` and the switch on: no
   skipped round may appear (drawn drafts keep their launch).

## Open questions

1. **The plan's file pointer vs the real substitution point.** The plan named `src/ds4/ds4_model.cu` (~`:1681`,
   `:571-630`); those lines define DSpark (`spec_bufs()`, `Geo`), but a round's drafts are drawn in `round()`,
   `src/ds4/ds4_main.cpp` — the study was off-card and pointed at the definition, not the chain. The skip lives in
   `round()`; the model's API gained only the `drafts_sampled_at` accessor. If Ken wanted the decision inside
   `Model::draft()` itself, it would have to grow a lookup dependency the model does not have today.
2. **The floor's number.** The composed gate's effective match floor is 16 (the port's `2 x LONG_ORDER`, stricter
   than `trust()`'s `kTrustMatch = 12`), and the room test binds as QFN's does (a 16-row window asks for 8
   proposals). Whether DS4 wants the looser 12-only floor (drop `replaces_launch`'s match test, keep `trust()`) is
   Ken's call — a one-line change in `sfx_skip_round` if the card A/B shows the floor binding too hard.
3. **The four-arm's second arm.** QFN crosses its skip with `SAGUARO_MTP_DRAFT_PASSES` (batched passes — brief
   #6, not in DS4); this run crosses with `SAGUARO_DS4_DRAFT_COST`. If brief #6 lands first, re-cross.
4. **No dedicated skip-rate counter.** QFN's idle line reports "N of M drafter launches skipped"
   (`generate.cpp:19450-19451`); DS4's counterpart here is the DONE line's `lk_kept`/`lk_offered` (skipped rounds
   count as the lookup's own). A separate `sfx_skips`/`sfx_launches` pair (QFN's `generate.cpp:18664`) can be
   added if the manager wants the rate read directly.
5. **`t_mtp`'s reach.** `Lookup::t_mtp` persists across requests (the policy does by design — "one policy over
   every request of this run"); a request's first round weighs the lookup against the previous request's last
   drafter window. Exactness is unaffected (the gate only moves speed); if Ken wants the gate to reset per request,
   `Lookup::start()` is the place.

## Run notes

- Constraints honoured: stayed inside the worktree; relative paths only; no `cd`, no `git stash`, no sub-agents,
  no `git add -A`; scratch under `scratch/` (the predicate check, the test binaries, the cmake configure/build and
  its log — `scratch/` is gitignored); no GPU, no engine, no `nvidia-smi`; no hand edits to `serve/qfn_engine.py`
  (nothing there to extract — the change is DS4's); committed after each numbered step, named-path `git add`s, no
  attribution lines; the report force-added past the shared `info/exclude` that names it, the house way.
- The plan's "commit per part" read as the five steps above; this report is the last commit.