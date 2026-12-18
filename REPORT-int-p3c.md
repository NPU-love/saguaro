# REPORT-int-p3c - P3 integration c: the wave C branches onto int-p3b

## Summary

- **Merged: 6 branches** (the ones PLAN-int-p3c lists), one `--no-ff` merge each, in the plan's order.
  **Skipped at merge time: none.** Base `refs/heads/saguaro/q1-int-p3b` = `90e6c05592` - the int-p3b tip
  with the int-p3b reviewer's own record commit on top. All six branch tips contain the base (every branch
  was cut from the int-p3b tip), so the base's history is intact in every merge.
- **The gate sources are absent.** The plan gates on `plans/q1/CARD-BATCHES.md` / `sup/events.log` "review
  passed"; neither exists in this worktree or anywhere in git history. Substitution, disclosed per the
  plan's own obligation: the **branch-tip `REVIEW-RESULT.md` verdict** stood in for the gate.
- **The branches are live and moved during the run** (round-2/3 fixes and reviews landed 19:13-22:04 PST).
  Three branches were merged at FIX-FIRST-era tips under disclosed manager overrides; the verdict was
  re-checked at the current tips before finishing:
  - `p3-force` reached round-3 **MERGE-WITH-NITS** (`bc7aaa6cbb`) - re-merged in `758bb107d5`; the delta
    `12adde58af..bc7aaa6cbb` is documentation-only and the merge commit's tree is identical to its first
    parent's. The override is superseded by a passed verdict.
  - `p3-memory-modes` reached round-3 **MERGE-WITH-NITS** (`4a0f1ec953`) - re-merged in `7937b2eaa3`; the
    delta is one `generate.cpp` include-comment line (the F3 nit fix, D-041's verdict wording) plus the
    branch's fix report and review. The override is superseded.
  - `p3-grow-path`'s current tip (`d146f994d3`) is round-3 **FIX-FIRST** and carries the unmerged steps
    2-4 claim-book driver (`generate.cpp` +412, metal `CMakeLists.txt`, 6 files +770/-472). **Not merged -
    the gate is not passed**; listed in `MERGE-STATUS.md` per the plan's "a branch not yet passed: leave it
    out and list it" clause. The earlier merge (`d1aaf1a24d` at `8a439a1ce8`) stands under its disclosed
    override: that content is inert / feature-OFF and `grow_path_test` pins it green.
- **Conflicts: keeping both sides' intent throughout.** The densest was foreign-pressure's 5 files (below).
  No test weakened; the two integration-fix commits follow the branches' own schemas and wording. Every
  merge tree was compared against a fresh `git merge-tree --write-tree`; no conflict marker survives
  anywhere in the final tree.
- **2 integration-fix commits** - the wave's recurring gap shape (branches ran only their own modules):
  a serve test pin following the server schema's own message, and the tools schema test catching up with
  foreign-pressure's new `oom_priority` key.
- **Generated files: nothing to regenerate.** `check_env_ban.py` rc 0 (3116 reads, all allowlisted, 2263
  pairs - the allowlist is in sync; the two pairs wave C's removed opt-outs left are gone with them),
  env-switch and tuning `--check` rc 0, all three generators re-run in write mode with **zero diff**,
  `raw_alloc.py` rc 0.
- **Final tree, CPU-only (`7937b2eaa3` + the report commit):** full CPU build rc 0 (206 targets, zero
  warnings), **ctest 97/97** (re-run against the final HEAD: 6.77 s), the **15 engine CPU tests all green**
  (every int-p3b count matching to the digit, plus `memory_modes_test` 47 and `vlen_loan_test`),
  **serve 2138 tests: 0 failures after the fix, 2 errors (both the documented shutdown-timeout flakes,
  green in isolation), skipped=24**, **tools 3188 tests: 8 failures + 2 errors + 33 skipped - every one the
  pre-existing set or a documented flake, the flakes green in isolation; the two tests fixed here absent
  from the failure list**.
- **No GPU anywhere:** no CUDA/HIP test binary, no engine inference build, no `nvidia-smi`. The engine's
  GPU work is listed for the manager below.

## Merged per branch (order, merge commit, branch tip, conflicts)

| # | branch | merge | tip | conflicts and how resolved |
|---|--------|-------|-----|----------------------------|
| 1 | `q1-p3-grow-path` | `d1aaf1a24d` | `8a439a1ce8` | FIX-FIRST-era verdict; merged under the disclosed manager override (inert / feature-OFF content). Agent files kept out; `REVIEW-RESULT.md` auto-merged to the branch's record (our side untouched since the base) - the provenance of the tree's copy, below. |
| 2 | `q1-p3-force` | `4c1f9d2f27` | `12adde58af` | UPDATE 1 era (over-allocation reporting only, D-041; `force_config` withdrawn - one warning and ignored). Agent files kept out; `REVIEW-RESULT.md` kept HEAD's side. The branch's `server.py` half (+39/-9: `saguaro_overallocated`, `saguaro_overallocation_shortfall_bytes{where}`, `saguaro_pin_failed` on /metrics and the /health facts D-041's gate refusal reads) merged clean and is covered by the full serve suite. |
| 3 | `q1-p3-memory-modes` | `cbf6af4a92` | `4ea72a4ce1` | FIX-FIRST verdict (a documentation-consistency gap: the code had moved ahead of the committed SPEC/DECISIONS); merged under the disclosed override because D-041 was ratified 12-17 in `dda06010ee`. `generate.cpp` conflict kept both intents. Agent files kept out. |
| 4 | `q1-p3-vision-loan-engine` | `126b527898` | `ad7bffa0b9` | MERGE-WITH-NITS at the tip. Agent files kept out; `REVIEW-RESULT.md` kept HEAD's side. |
| 5 | `q1-p3-foreign-pressure` | `459e8381e7` | `a1c4f6aec3` | MERGE-WITH-NITS at the tip. **5 files**, details below. |
| 6 | `q1-p3-step-overhead` | `61b5004afb` | `da89287527` | MERGE-WITH-NITS at the tip. `REVIEW-RESULT.md` only (kept HEAD's side); `REPORT-p3-step-overhead.md` kept out. |

**Foreign-pressure's 5 conflicts, all keeping both sides' intent:**

- `settings_file.hpp`: force_config stays withdrawn (warn once, ignore - D-041) and `oom_priority` is
  added; `kSettingsKeys` is the 7 keys (`memory_mode, oom_priority, ram_cap_mib, vram_cap_mib,
  full_context_conversations, ignore_machine_profile, turbo`), the struct gains the field ("five").
- `layer.hpp`: **both** declarations kept - grow-path's `host_arena_set_dedicated` and memory-modes'
  `qsa_set_host_unpin`/`qsa_host_unpin`; `layer.cpp` defines all three.
- `generate.cpp`, 4 hunks: (a) the old PLAN-bl31 `rp_on` monitor block removed - foreign-pressure's
  replacement supersedes it; (b) the qe4 `gw_on` gate replaced by foreign-pressure's one-path block with
  **`fp_shared = !dedicated_run`** (outcome-based, per force's comment at `generate.cpp:8488-8493` and
  memory-modes' UPDATE step 3) instead of the branch's settings-string test - a dedicated load whose pin
  failed continues shared and keeps its give-back; (c) the `slot_grow_or_end` shortfall **composed** -
  foreign-pressure's `if (fp_active || fp_host_active) return 2;` first, then grow-path's
  `BWAIT %d memory` fall-through (once per wait) into the common wait report; (d) `ram_pressure_tick`
  removed, `foreign_host_tick` taken (its call site auto-merged).
- `settings_file_test.cpp`: the 7 known keys asserted (`force_config` asserted NOT known), the
  `oom_priority == "neutral"` default checked, the stale `!s.force_config` dropped.
- `serve/test_settings_load.py`: the seeded-keys test seeds all 7 keys.

**`REVIEW-RESULT.md` provenance:** the tree's copy is the **p3-grow-path re-review record** (VERDICT:
FIX-FIRST). The base carried the int-p3b review record (MERGE-WITH-NITS); the grow-path branch - cut from
the base - replaced it with its own, and that replacement entered through the grow-path merge's clean
auto-merge. Every later merge kept it unchanged (`--ours` where it conflicted), including the two round-3
re-merges. Every branch's other agent working files (`REPORT-p3-*.md`, `FIX-REPORT.md`, queue
`PLAN-p3-*.md`) were kept out of the tree (`git rm --cached`; the shared `info/exclude` covers them; the
files stay on disk untracked). The tracked task-file set at HEAD is **identical to the base's** (verified
by diff over the tidy pattern) - no merge introduced a new tracked task file.

## The branches that moved: the two round-3 re-merges, and grow-path's unmerged delta

The wave-C branches kept working during the integration: force gained `e90317cd8a` (its FIX-REPORT) +
`bc7aaa6cbb` (round-3 review, MERGE-WITH-NITS); memory-modes gained `ceba819978` (the F3 include-comment
fix) + `020e935ad3` (its round-2 fix report) + `4a0f1ec953` (round-3 review, MERGE-WITH-NITS - the
documentation gap closed, D-041 ratified, code and spec agree); grow-path gained the steps 2-4 driver +
nits + `d146f994d3` (round-3 review, **FIX-FIRST**).

The two passed tips were re-merged `--no-ff` at snapshot time (22:1x PST), house pattern for conflicts
(`REVIEW-RESULT.md` kept HEAD's side; `FIX-REPORT.md` delete/modify kept the index deletion, the branch
version left on disk untracked). Verification of the re-merges: `git diff e3001bddfc..7937b2eaa3` is
**exactly the one comment line**; zero python delta (`serve/ tools/ config/ *.toml`: 0 lines), so the
serve/tools suite results carry over unchanged; the main build reports "no work to do" (`generate.cpp` is
not an input to it); the engine tree rebuilt clean and all 15 engine tests were re-run green with counts
matching to the digit.

Grow-path's round-3 tip is **not merged**: the gate is not passed, and its delta is real code (the
claim-book admission/growth driver). The manager's options are the branch fixing the round-3 findings and
a later integration re-merging, or a direct instruction; either way the tree today carries only the
inert, `grow_path_test`-pinned state from `d1aaf1a24d`.

## The integration fixes (2 commits, both test-file-only)

1. **`cc1c8297d2` - `serve/test_settings_load.py` `test_wrong_type_stops` follows the server schema's own
   message.** The pin asserted "expected an integer"; the server schema emits "expected an int, got str"
   (`tools/settings_schema.py:234`). The asserted line is unchanged from the base and from all six
   branches, and matches the file's own pattern (`expected a bool/number/string/table/array`); the
   engine's separate wording (`settings_file.hpp:154`, "expected an integer of at least 0") is untouched -
   the two layers have always had their own messages. The force branch shipped this test unrun
   (`2da64ba750`: the serve/tools runs "stay owed to the manager (not plan-named)"). After: the module
   re-run one at a time, 14 tests OK.
2. **`e3001bddfc` - `tools/test_settings_schema.py` catches up with `oom_priority`.** Foreign-pressure
   added the key to `config/settings.toml` (default `neutral`, choices `engine_first/neutral/engine_last`,
   MEM-9) but never touched the test - its diff against the base for the file is empty. `EXPECTED_DEFAULTS`
   and `SEED_KEYS` gained `"oom_priority"`/`"neutral"`. After: the module re-run, 37 tests OK.

Neither fix touches a source file, a schema or the engine; both are the branches' own gaps of the
int-p3a/p3b fix shape (a branch ran only its own modules, not the full suites).

## Test results (final tree, `7937b2eaa3` + the report commit)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (absolute - the
int-p3a trap), `CUDA_VISIBLE_DEVICES=` for the test runs.

- **cmake configure:** rc 0 - `scratch/build`, `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
  -DMAYA_NATIVE_EXPERTS=OFF` (the int-p3a/p3b flags).
- **Full CPU ninja build:** rc 0 - **206 targets** (196 at int-p3b; +10 from the wave's seats), zero
  warnings, zero errors. The 11 `EXCLUDE_FROM_ALL` non-GPU targets built by name (the house way):
  `ds4_engram_reader_test ds4_multi_attn_plan_test ds4_prompt_mem_test ds4_cpu_prepare_rows_test
  ds4_cpu_prepare_stub_test hipblaslt_table_list_test env_report_test env_switch_test idle_gate_test
  glm_live_pf_test granule_arena_test`.
- **ctest:** **97/97 pass, 100%** - up from 93 at int-p3b: `+lock_test`, `+grow_path_test` (registered in
  the top-level `CMakeLists.txt`, CPU-only), `+step_overhead`, `+pressure_test`. Re-run against the final
  HEAD after the round-3 re-merges: 97/97 in 6.77 s, nothing "Not Run".
- **Engine CPU tests** (`engines/qfn` configured standalone, GPU-off - rc 0 - `scratch/build-qfn`,
  `-DSAGUARO_BUILD_TESTS=ON -DSAGUARO_BUILD_CONVERSATION_TESTS=ON`; ggml 0.24.0 arrives via FetchContent,
  CPU-only; the engine's inference binary is not built or run here). Built and run **one at a time**, all
  rc 0, every int-p3b count matching to the digit: `load_plan_test` 34, `evict_conversations_test` 96,
  `park_policy_test` 76, `park_release_test` 25, `evict_ple_cache_test` 60, `ple_auto_test` 61,
  `conv_chunks_test` 88, `overrides_test` 31, `slot_binding_test` 38, `vmm_grow_test` 59,
  `vmm_grow_ownership_test` 11, `kv_host_growth_test` 25, `settings_file_test` ok - plus the wave's two
  new seats: **`memory_modes_test` 47 checks OK** and **`vlen_loan_test` ok**. All 15 re-run green after
  the round-3 comment line (rebuild clean, 381 steps).
- **serve suite:** `2138 tests` (2133 at int-p3b + the wave's additions), **1 failure + 2 errors + 24
  skipped** on the first full run:
  - the failure was `test_settings_load`'s wrong-type pin - **fixed here** (`cc1c8297d2`; module re-run:
    14 OK). Final state: 0 failures.
  - the 2 errors are `test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` and
    `test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`, both
    the documented post-SIGINT shutdown-wait flakes - **both green in isolation on the final tree** (rc 0,
    1.4 s / 1.9 s). Load flakes, listed not fixed (int-p3b's open question 4 stands).
- **tools suite:** `3188 tests` (3186 at int-p3b + 2), **8 failures + 2 errors + 33 skipped**. Breakdown:
  - **The pre-existing set:** `test_glm_oracle` + `test_shards` (ERRORs - `ref/` is absent from this
    worktree, the documented importers), `test_rename_upstream` x2 (the stale-name check - no wave-C-added
    file is flagged), `test_api_doc` (`POST /slots/`, documented pre-existing), and `test_repo_tidy`
    (flags the five tracked integration records - `REPORT-int-14b.md`, `REPORT-int-p3a.md`,
    `REPORT-int-p3b.md`, `REVIEW-RESULT.md`, `docs/REVIEW-LINT.md` - a set **verified identical to the
    base's**; the two names beyond int-p3b's earlier list, `REPORT-int-p3b.md` and `REVIEW-RESULT.md`, are
    int-p3b's own committed report and the reviewer's record commit at the base, which int-p3b's earlier
    run had not yet reached; int-p3a's open question 1).
  - **Documented flakes, green in isolation:** `test_setup_ling.test_model_step_checks_the_sha256` - the
    ZFS-mtime flaky pair (failed twice in isolation here, **green on the third run**; the test and the
    code under it carry zero diff from this integration - int-p3b's open question 5's cache key is the
    fix's place); `test_p40_sweep_disk.test_ctrl_c_trap_removes_every_session_folder` (isolated re-run:
    13 OK) and `test_setup_tui` x2 (isolated re-run: 25 OK) - subprocess timing under full-suite load.
  - **Fixed here:** `test_settings_schema` (`e3001bddfc`; 37 OK) - absent from the failure list.
  - The `FAIL: the on arm's mean KL ...` line in the log is the CPU-only fake-data card-test parsing's own
    verdict output, as int-p3a's and int-p3b's reviews recorded - not a test record.
- **Checks:** `tools/lint/raw_alloc.py` rc 0; `tools/check_env_ban.py` rc 0 (3116 reads, all in the
  allowlist, 2263 pairs); `tools/gen_tuning_table.py --check` rc 0; `tools/gen_env_switch_table.py
  --check` rc 0; `tools.test_repeatable_switches` 5 OK. All three generators re-run in write mode: zero
  working-tree diff - wave C added no new env read, switch or tuning key, and the allowlist is in sync
  (the two pairs belonging to foreign-pressure's removed opt-outs are gone with the reads).
- **`serve/qfn_engine.py` byte-identical to the base** (`git diff` empty - never hand-edited; the
  generator route absent by design). `serve/server.py` carries only the force branch's reviewed +39/-9
  (UPDATE 1's over-allocation facts), covered by the full serve suite run above.
- **mem-plan CLI:** not re-run - not plan-named for int-p3c (int-p3b ran 0/0/0/1 over the four fixtures;
  the force branch re-ran them at `12adde58af`: mac rc 1 with the OVER-ALLOCATED foot line,
  mangonel/mortar/paul rc 0 byte-shape unchanged).

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

The merged tree's full CUDA + HIP gfx906 and Mac Metal engine builds are owed, with the wave's wiring.
Per branch, from their reviews and reports:

- **p3-grow-path:** nothing mergeable - the branch's own list stands behind its round-3 FIX-FIRST
  findings; the steps 2-4 driver is unmerged here (see above), so its CB1 smoke and wiring gates come with
  whatever merge lands it later.
- **p3-force:** the gate refusal on /health's `overallocated`/`pin_failed` on a real card (the
  `tools/gate/run.py` read the server half now feeds), the OVER-ALLOCATED load line and the shortfall
  gauges against a real over-allocated plan, and a real dedicated-pin run including the failure path
  (`pin_failed` continues shared, D-041).
- **p3-memory-modes:** the engine CUDA/HIP/Metal/Windows builds, the real-mlock load, and the CB2 steps
  reworked for D-041 (carried from its round-2 review).
- **p3-vision-loan-engine:** the engine builds with the loan wiring and the loan path on a real card, per
  its branch report and review.
- **p3-foreign-pressure:** the CUDA/HIP/Metal/Windows builds with the rewiring, the mortar CB2 steps 1-7
  (step 2's new INFO keys, M1's behavioural take-back), a multi-card box's per-card accounting (N4/L1),
  the serve-side pins the branch could not verify (`test_park_budget.py`'s gauge - N7), and the real
  dedicated run (carried from its round-3 review).
- **p3-step-overhead:** the overhead constants against measured loads on real hardware - the branch's
  CPU-only work cannot measure them.
- The integration run's full serve suite on a card box, per int-p3a's list.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine inference build, no `nvidia-smi`; CPU-only
  builds and tests, the engine's 15 test seats included.
- **Worktree containment:** every read and write stayed inside this worktree. No `/tmp`, no `/opt/llm`
  (except the venv python), no other `/data/llm` folder. `ref/` and `plans/` are absent here and were not
  sought (the gate-substitution disclosure above is the record of that absence).
- **Relative paths only**; temp files, build output and every log under `scratch/`.
- **Committed after each step;** `git add` named paths only - never `git add -A` (the report itself goes
  in with `git add -f`, the house way for the excluded integration reports). No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand** - byte-identical to the base.
- **No test weakened** to pass: the two fixes follow the server schema's own emitted message and the
  config's own new key; the flaky tests were re-run, not edited; nothing was skipped to reach a green.
- **No sub-agents, no questions asked** (unattended). **No `git stash`, no `pkill -f` / `pgrep -f`,
  no `cd ..`.**
- **House merge conventions:** one `--no-ff` merge per branch in the plan's order; agent working files
  kept out of the tree; conflicts resolved keeping both sides' intent; every merge tree verified against a
  fresh `git merge-tree`; the round-3 re-merges followed the same conventions.

## Open questions for the manager

1. **The plan says "MERGE-STATUS.md untracked"; it says nothing about the report.** This run follows the
   int-p3b precedent (its open question 1) and the run brief and commits the report; committing it adds
   `REPORT-int-p3c.md` to `test_repo_tidy`'s list (a sixth name, the same pre-existing category). Say the
   word if it should come out.
2. **Grow-path's unmerged delta.** The round-3 tip `d146f994d3` (FIX-FIRST) carries the steps 2-4
   claim-book driver; the tree today holds only the inert `8a439a1ce8` state under its disclosed override.
   The manager's call: the branch fixes the round-3 findings and a later integration re-merges, or a
   direct instruction lands the delta now.
3. **The gate sources are absent** (`plans/q1/CARD-BATCHES.md`, `sup/events.log` - in the tree and in
   history). The branch-tip `REVIEW-RESULT.md` verdicts substituted; if a canonical gate record exists
   elsewhere, the verdicts here should be reconciled against it.
4. **The branches are live.** Three moved during the run; tips are snapshotted at 22:1x PST in
   `MERGE-STATUS.md`. If they advance again, whether a round-4 re-merge is worth it is the manager's -
   the observed delta pattern for the passed branches was documentation and one comment line.
5. **`REVIEW-RESULT.md` in the tree is the grow-path re-review record** (provenance above); it replaced
   the base's int-p3b review record through the grow-path merge's auto-merge and was kept since. If the
   integration record should live apart from the branch review files, that is a manager decision
   (`test_repo_tidy` flags it by name either way - int-p3a's open question 1).
6. **The flakes** - the serve shutdown-timeout errors, the tools load flakes, and the setup_ling
   ZFS-mtime flake (green on the third run here; int-p3b saw the second) - are listed, not fixed; the
   waits' timeouts and the `(size, mtime_ns)` cache key are the knobs, outside this plan (int-p3b's
   open questions 4 and 5 stand).
7. **The step-overhead merge message** (`61b5004afb`) called `broker.hpp`/`ledger.hpp` "comment +
   test-hook plumbing"; `broker.hpp` in fact gains a real `queued_` counter and `has_queued()` (exercised
   by `step_overhead` and `lock_test`, both green). Recorded here for accuracy; the history was not
   amended.
8. **`MERGE-STATUS.md` and `.merge-rc` are left untracked** in the worktree (scripted-merge artifacts,
   not product - int-p3b's open question 6's treatment).
9. **The two branch-unrun tests** (`serve/test_settings_load.py`, `tools/test_settings_schema.py`) are
   fixed and run here; the pattern (branches run only their own modules, the integrator runs the full
   suites) is now three integrations old - if it should stop, the branches' run lists are the place.