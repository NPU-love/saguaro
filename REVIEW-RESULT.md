VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - ds4-lookup-skip (SAGUARO_DS4_SFX_SKIP, brief 4 of the ds4-qfn-ideas study)

Reviewed `git diff 482bf006e05f4410fa4501245d7d1528f2b0156d..HEAD` (6 commits: the five steps
0430109715 / 191d64a648 / 3c898c0202 / e1cba7325a / 885703b2a4 and the report 46cd582e66) read-only against
PLAN-ds4-lookup-skip.md and REPORT-ds4-lookup-skip.md. No correctness bug found; the feature-OFF path is
unchanged in every observable respect; the port is faithful to the QFN code it quotes; the report's claims all
re-verify (each checked item below with its file:line). Three NITs, none blocking. No GPU touched by this review:
the plan's named test module was rebuilt and re-run CPU-only, plus the generator's own `--check`; everything GPU
is listed for the manager at the end.

## FINDINGS

### NIT-1 - src/ds4/ds4_main.cpp:590 - the `t_mtp` store runs with the switch off.

`if (lk != nullptr) lk->t_mtp = keep + 1;` is not guarded by `sfx_skip`, so the off path carries one extra store
the former one did not. It is unobservable - `t_mtp` is read only inside the `sfx_skip` branch
(src/ds4/ds4_main.cpp:543, via `sfx_skip_round`) - so the off behaviour and the greedy bytes are identical; but
the report's "with the switch off the branch is dead code and the path is byte-for-byte the former one" is
strictly true only of the branch. `sfx_skip && lk != nullptr` would make the off path literally the former one.

### NIT-2 - src/ds4/ds4_main.cpp:560 - the skipped round's cost is observed without this round's `set_context`.

The drafter path calls `dc->alone.set_context(m.pos())` at src/ds4/ds4_main.cpp:574 before observing; the skip
branch returns at :561 before that line, so `dc->alone.observe_cost(sk.drafts + 1, ms)` (:560) records the round
into whatever cost band `band_` held from the last drafted round. If the context crossed a band edge (8K/64K,
src/spec/draft_policy.cpp:28) since then, the round's time lands in the wrong band. Only reachable with
`SAGUARO_DS4_DRAFT_COST` and `SAGUARO_DS4_SFX_SKIP` both on, and cost-table placement moves window sizing only -
speed, never tokens.

### NIT-3 - src/ds4/ds4_sfx_skip.hpp:55 - no newline at end of file.

Trivial style; the file ends `}  // namespace maya::ds4` without a trailing newline.

### INFO-1 - src/ds4/ds4_main.cpp:555-560 - the skip round's cost mixes two profiles into one table size.

A skipped round's `ms` excludes the DSpark draft launch (that is the point of the skip), while the from_lk path's
observation of the same window size includes it (src/ds4/ds4_main.cpp:613-614 measures the whole round after
`m.draft()`). With both switches on, DC's cost for a size is an EMA of drafted and draft-free rounds of that size;
drafted rounds re-measure it and the figure converges, so this is measurement hygiene, not a bug - but the
four-arm A/B should read DC's `cost_text()` line knowing the two profiles share a row.

### INFO-2 - the plan's file pointer vs the real substitution point (disclosed, accepted).

The plan named `src/ds4/ds4_model.cu` (~`:1681`, `:571-630`); those lines define DSpark, and a round's drafts are
drawn in `round()`, `src/ds4/ds4_main.cpp` (propose at :532, `m.draft()` at :569, `m.verify()` at :606), which is
where the coder put the skip (:540-563). The model's API gained only the step-2 accessor. The report's open
question 1 discloses this and the reasoning; accepted - putting the decision inside `Model::draft()` would grow
the model a lookup dependency it does not have.

### INFO-3 - the test exercises the gate, not the wiring (as the plan splits it).

`tests/ds4_sfx_skip_test.cpp` covers the switch reading, the ported predicates' cases, trust's own conditions,
the composed floor where `trust()`'s 12 does not bind, the room one short, withdrawal, the drafter's window
weighed, and a round sequence over a real `SuffixDrafter` - the plan's named CPU test, and it passes (re-run
here). The `round()` wiring (the verify call, the counters, the policy observation) needs the engine build and is
owed to the manager with the four-arm A/B; the report says so.

### INFO-4 - `t_mtp` persists across requests (disclosed, accepted).

`Lookup::start()` (src/ds4/ds4_main.cpp:436-441) does not reset `t_mtp`, so a request's first round weighs its
lookup against the previous request's last drafter window (report's open question 5). Exactness is unaffected
(the gate moves speed only), and `trust()`'s `kTrustN` measured-window bar (src/spec/draft_policy.cpp:124)
warms the gate before any skip can fire. MM3's counterpart behaves the same way (src/mm3/mm3_main.cpp:437).

## RE-VERIFIED CLAIMS (each checked in this review)

- **Port fidelity.** `fill_tokens`/`replaces_launch` (include/maya/spec/suffix_drafter.hpp:42-47) match QFN's
  engines/qfn/include/strata/spec/suffix_drafter.hpp:31-39 term for term, the grammar argument dropped exactly as
  the header comment and NOTICE.md say (this tree's QFN copy carries `!grammar` at its :38; the port's predicate
  has no fifth argument). `LONG_ORDER = 8` on both sides.
- **The switch's reading.** `sfx_skip_env`'s `atoi(value) == 1` (src/ds4/ds4_sfx_skip.hpp:26) matches QFN's
  `SAGUARO_SFX_SKIP` reading (engines/qfn/src/program/generate.cpp:7191-7193), and the engine's read goes through
  `saguaro_env("DS4_SFX_SKIP")` -> `SAGUARO_DS4_SFX_SKIP` (include/maya/platform/saguaro_env.hpp:10-12), a pure
  getenv wrapper - safe for the file-scope `static const bool` (src/ds4/ds4_main.cpp:510), no dependency on other
  statics.
- **The `lookup_alone` shape.** The skipped window is `choose(1, proposals, match)` (src/ds4/ds4_sfx_skip.hpp:48),
  QFN's `choose(1 + w, ...)` with `w = 0` for a slot whose launch was skipped
  (engines/qfn/include/strata/program/window_plan.hpp:117-129).
- **`drafts_sampled_at` is draft()'s own reading.** `temperature > 0.0f && p_->sample_drafts && p_->pen_n <= 0`
  (src/ds4/ds4_model.cu:29440-29442) is exactly the `drafts_q` assignment draft() makes before running
  (src/ds4/ds4_model.cu:20512). A stale `drafts_q` cannot leak into a skipped round's verify: verify's drawn-q
  ("own") path requires `dq_counter == counter` (src/ds4/ds4_model.cu:21228-21229) and `counter` advances by at
  least 1 every round (src/ds4/ds4_main.cpp:550/:608/:642), so the last draft()'s counter never matches; the
  greedy branch ignores `drafts_q` entirely (src/ds4/ds4_model.cu:21211). A skip round's verify therefore takes
  the any-source point-mass-q rule (src/ds4/ds4_model.cu:21230-21238) - the report's cited lines - exactly as the
  existing from_lk and lookup-alone paths do.
- **Verify without a same-round draft() is the established pattern, and the drafter still follows.** The
  lookup-alone path already verifies with no draft() this round (src/ds4/ds4_main.cpp:632-652) and from_lk
  replaces the drafts post-draft (:592-601); verify seeds the drafter with what it keeps via
  `seed_drafter(p0, m + 1, 0, err)` (src/ds4/ds4_model.cu:21267), so the drafter's context follows every token -
  the report's claim holds. The lookup's own history follows every token through the callers' per-token appends
  (src/ds4/ds4_main.cpp:2493/:3424/:5872), independent of which branch round() took.
- **The skip window is coherent.** `choose()`'s loop is bounded by `lookup_k` (src/spec/draft_policy.cpp:80, :93),
  so `pick.t <= proposals + 1` and `sk.drafts = pick.t - 1` exactly (the `std::min` at src/ds4/ds4_sfx_skip.hpp:51
  never bites); the observed window `sk.drafts + 1` equals `pick.t`, matching the lookup-alone path's
  `observe(true, pk.t, ...)` (src/ds4/ds4_main.cpp:647). `pick.t > 1` is checked (:49), so `lkd` is never empty.
  `sk.drafts <= k <= window - 1` (propose's cap, src/ds4/ds4_main.cpp:532) stays inside `lk->buf` (sized
  `max_t`, src/ds4/ds4_main.cpp:435). The gate is unreachable at `room <= 1` (`drafter` requires `room > 1`,
  src/ds4/ds4_main.cpp:523).
- **The counters and the DONE split.** The skip branch mirrors the from_lk and lookup-alone paths: `counter +=
  acc + 1`, `out` = the accepted drafts then `next`, `offered`/`accepted`, `++lk->windows` / `lk->offered` /
  `lk->accepted` (src/ds4/ds4_main.cpp:550-559), which is what the serve loop splits into the DONE line's
  `lk_kept`/`lk_offered` (src/ds4/ds4_main.cpp:3519 and its neighbours). The round log's note matches the
  lookup-alone shape `(pos0, true, k, drafts, acc, {})` (:549 vs :641).
- **The skip can only fire in a 1-chat decode.** The serve loop passes the lookup only when one conversation runs
  (`acts.size() > 1 ? nullptr : lk`, src/ds4/ds4_main.cpp:3499); `--spec-eval` passes `nullptr`
  (src/ds4/ds4_main.cpp:4174-4175). The report's card-load note is right.
- **Feature-OFF.** With `sfx_skip` false the branch at src/ds4/ds4_main.cpp:540-563 is dead, `match` is untouched
  where the skip would have set it (:541), the startup note is guarded (:5586), and the only other touched line
  is NIT-1's unobserved store. The step-1 header additions are `constexpr` statics nothing existing calls;
  `drafts_sampled_at` is new and called only from the skip branch; `trust()`/`choose()`/`observe()` are untouched.
- **Generated files.** `serve/env_switches.py` carries the one new name and matches the scan:
  `tools/gen_env_switch_table.py --check` rc 0, re-run in this review (its scan covers `src/` + `engines/`, so the
  new `saguaro_env("DS4_SFX_SKIP")` read is what regenerated it - the generator's output, not a hand edit).
  `serve/qfn_engine.py` is not in the diff and nothing here needed extracting; `serve/server.py` untouched.
- **No paths outside the repo, no secrets.** The diff adds no absolute path (the test's include is repo-relative,
  tests/ds4_sfx_skip_test.cpp:7) and no credential-shaped string.
- **Locks, threads, stdout.** No new lock, thread or mutex is taken anywhere in the change (the gate and the
  policy are called from `round()`'s own thread, on the same objects the existing paths use); the only new output
  is one stderr line at startup before serving (src/ds4/ds4_main.cpp:5586-5588), no interleaving surface.
  `git diff --check` clean; no conflict markers.
- **The test's cited shapes.** The predicate cases mirror QFN's engines/qfn/src/spec/suffix_drafter_test.cpp:151-159
  (less the grammar row, as documented), and trust's cases mirror src/spec/draft_policy_test.cpp's trust block.

## TESTS RUN IN THIS REVIEW (CPU-only, one module at a time, outputs under scratch/)

- `cmake` configure (rc 0, `scratch/review-cmake`) + build of the `ds4_sfx_skip_test` target (rc 0) +
  `ctest -R "^ds4_sfx_skip_test$"`: **1/1 passed** on the HEAD tree (the plan's named module; the report's
  re-run claim reproduces).
- `tools/gen_env_switch_table.py --check`: **rc 0** (the generated table matches the scan).
- Not run (not the plan's named module, per the run rule): `draft_policy_test`, `suffix_drafter_test`,
  `draft_cost_test`, `controller_test`, `glm_lookup_test`, `serve/test_legacy_env_warn.py` (its table-vs-scan
  assertion, test_legacy_env_warn.py:35, is exactly what `gen --check` verifies).

## GPU TESTS OWED TO THE MANAGER (none run here; the worktree has no CUDA toolkit)

1. **The `maya-ds4` engine build** (nvcc/HIP): `src/ds4/ds4_main.cpp`, `src/ds4/ds4_model.cu/.hpp` are not
   compiled off-card - the step-2 accessor and the step-4 wiring are the first things this build checks.
2. **The four-arm card A/B** (the plan's card test), 4x T4 EP config (`SAGUARO_DS4_EP`): `SAGUARO_DS4_SFX_SKIP`
   off/on crossed with `SAGUARO_DS4_DRAFT_COST` off/on (DS4 has no batched-draft-passes switch - that is brief
   #6); loads 1/2/4 chats decode plus the 32K read; greedy answers byte-compared against the off run; decode not
   slower. The skip can only fire in a 1-chat decode (src/ds4/ds4_main.cpp:3499), so the 2/4-chat arms and the
   read are byte-equality checks of the unchanged path. A lookup-friendly decode (tool calls, code, quoted
   context) is what shows the gain; watch the DONE line's `lk_kept`/`lk_offered` rise and `DS4_ROUND_LOG`'s
   `lookup` rounds appear - the trust gate warms only after `kTrustN` = 4 measured held lookup windows, so a
   short run may show no skips at all. Read NIT-2/INFO-1 when interpreting DC's cost line with both switches on.
3. **(optional witness)** a `--sampler-test`-shaped sampled run with `SAGUARO_DS4_DSPARK_SAMPLE=1` and the switch
   on: no skipped round may appear (drawn drafts keep their launch, src/ds4/ds4_main.cpp:543-544 via
   `drafts_sampled_at`).

## RUN NOTES

- Stayed inside the worktree; relative paths only; no `cd`, no `git stash`, no sub-agents, no `git add -A`;
  scratch under `scratch/` (the configure/build logs, the test tree - `scratch/` is gitignored); no GPU, no
  engine, no `nvidia-smi`; no hand edits to `serve/qfn_engine.py` (nothing there to extract - the change is
  DS4's); REVIEW-RESULT.md the only file written, force-added past the shared `info/exclude` that names it, the
  house way.