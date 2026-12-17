# REPORT-int-p3b - P3 integration b: the reviewed wave B branches onto int-p3a

## Summary

- **Merged: 7 branches** (the ones PLAN-int-p3b lists), one `--no-ff` merge each, in the plan's order. **Skipped: none.**
  Base `refs/heads/saguaro/q1-int-p3a` = `bcd95ddcbc`. Two merges (plan-at-load, evict-experts) were already
  committed when this run took over; the other five were merged here.
- **3 conflicts** across 5 merges, every one resolved by **keeping both sides' intent**; no test weakened (the
  three source pins updated in an integration fix follow the branches' own deliberate rewirings - below).
- **4 integration-fix commits**: the env-read allowlist, the env-switch table and the repeatable-switch
  classification regenerated/updated for the wave's three new reads, and three engine-source pins following the
  two branches that moved the regions they guard. All four are branch gaps of the int-p3a fix's own shape (a
  branch ran only its own modules, not the full suites).
- **Agent working files never merged** (the house clause): every branch's `REPORT-*.md`, `REVIEW-RESULT.md`,
  `FIX-REPORT.md` and `PLAN-p3-conv-owned-kv.md` kept out of the tree (`git rm` before each merge commit).
  `test_repo_tidy` names `PLAN-*` too, so the queue plan went out with the rest; the ratification record lives in
  the branch's history (`834ae6ce5c`) and its review.
- **Final tree, CPU-only:** cmake configure rc 0, full CPU build rc 0 (196 targets, no warnings), **ctest 93/93**,
  the 13 engine CPU tests **all green** (counts matching every branch report), mem-plan 0/0/0/1,
  `raw_alloc.py` rc 0, `check_env_ban.py` rc 0, tuning `--check` rc 0, env-switch `--check` rc 0,
  **serve 2133 tests: 0 failures, 2 errors (both the documented shutdown-timeout flakes, green in isolation),
  skipped=24**, **tools 3186 tests: 9 failures + 2 errors + 33 skipped - 6 of the 9 failures the pre-existing
  set or its documented flake, 1 fixed here (the repeatable-switch classification), 3 load flakes green in
  isolation; the 2 errors the pre-existing `ref/`-absent importers**.
- **No GPU anywhere:** no CUDA/HIP test binary, no engine build, no `nvidia-smi`. The engine's GPU work is
  listed for the manager below.

## Merged per branch (order, merge commit, branch tip, conflicts)

| # | branch | merge | tip | conflicts and how resolved |
|---|--------|-------|-----|----------------------------|
| 1 | `q1-p3-plan-at-load` | `c95cb61fd7` | `5e9f75b839` | (committed before this run) `REVIEW-RESULT.md` add/add kept HEAD's side; FIX-REPORT + REPORT kept out |
| 2 | `q1-p3-evict-experts` | `d51afe01be` | `fa117e37a4` | (committed before this run) REPORT + REVIEW-RESULT kept out |
| 3 | `q1-p3-evict-conversations` | `47f4f0bdd7` | `49eee60cd6` | `engines/qfn/CMakeLists.txt` (2 hunks): the `strata` source list - HEAD's `evict_experts.cpp` vs the branch's `evict_conversations.cpp` at the same anchor → **both**, and the two include-crossing comment blocks → **both** (the `../../include` line itself is common). `engines/qfn/metal/CMakeLists.txt` (1 hunk): plan-at-load's `src/engine` include vs the branch's `../../include` crossing → **both** include lines + comments. `REVIEW-RESULT.md` modify/delete → kept HEAD's deletion. REPORT kept out |
| 4 | `q1-p3-evict-ple-pagecache` | `d095696df0` | `594aad00ad` | **none** - every file auto-merged (the new `evict_ple_cache.{hpp,cpp}` + its test seat are disjoint). REPORT kept out |
| 5 | `q1-p3-host-arena` | `b1065a54d9` | `b8950f701a` | `CMakeLists.txt` (1 hunk): HEAD's `evict_experts_test` vs the branch's `host_arena_test` at the same anchor → **kept both**, evict_experts first. `REVIEW-RESULT.md` modify/delete → kept HEAD's deletion. FIX-REPORT + REPORT kept out |
| 6 | `q1-p3-setup-validity` | `70a4d2b17a` | `c8ec35fb38` | **none** - `saguaro.py` + the new `tools/test_setup_plan.py` auto-merged. FIX-REPORT + REPORT kept out |
| 7 | `q1-p3-conv-owned-kv` | `12d7c4893b` | `c834faa200` | `engines/qfn/src/program/generate.cpp` (2 hunks): (a) the includes - plan-at-load's `load_plan.hpp`/`numa_place.hpp`/Metal block vs the branch's `overrides.hpp`/`slot_binding.hpp` → **both**; (b) the start block - HEAD's `--plan` block vs the branch's `SAGUARO_OVERRIDE` start block, same anchor after the settings-file load → **kept both**, `--plan` first (its pinned early-return behaviour byte-identical to plan-at-load's; the override block still runs after the settings read and before the fd-1 swap, the branch's own requirement, and a `--plan` run is not a load, so it never reaches the start lines). `REVIEW-RESULT.md` modify/delete → kept HEAD's deletion. FIX-REPORT + REPORT + `PLAN-p3-conv-owned-kv.md` kept out |

The merged tree of every one of the 7 merges was compared against a fresh `git merge-tree` of its two parents:
the only differences are the named conflict files and the dropped agent files - nothing else (the check the
int-p3a review ran, done here per merge). `serve/qfn_engine.py` is byte-identical to the base (the generator
route absent by design). No conflict marker survives anywhere in the tree.

`p3-conv-owned-kv` delivers **item 2's mechanism only**, per its PLAN's MANAGER RATIFICATION: the start block
registers the binding verdict and the override gates, but `bind`/`unbind` have zero callers - the arm stays
CLOSED by construction, and 2-wiring is its own plan (`p3-conv-owned-kv-wiring`) queued after the migration.
The merge takes the branch as reviewed; the ratification is the manager's, not this run's.

## The integration fixes (4 commits, all branch gaps of the int-p3a fix's shape)

1. **`ff6e30ab4d` - `config/env_reads_allow.txt` regenerated** (`tools/check_env_ban.py --write`). The wave B
   branches added three `SAGUARO_*` reads the pre-wave allowlist never carried, so the lint failed on the merged
   tree: `engines/qfn/src/core/layer.cpp` `SAGUARO_KV_HOST_ARENA` (host-arena's opt-in flag),
   `engines/qfn/src/program/generate.cpp` `SAGUARO_METAL_KEEP_FREE_GB` (plan-at-load's Metal keep-free read),
   `engines/qfn/src/program/overrides.cpp` `SAGUARO_OVERRIDE` (conv-owned-kv item 2's reviewed gate). The tool's
   `--write` added exactly the three pairs it found - 2262 → 2265 pairs, no pair removed, no stale pair (3118 read
   sites); the int-14b fix `fc4cd5e426` is the same shape. After: `check_env_ban.py` rc 0,
   `tools.test_check_env_ban` 11 OK. No source change, no engine change.
2. **`3d3a7b04c1` - `serve/env_switches.py` regenerated** (`tools/gen_env_switch_table.py`). The host-arena
   branch's `SAGUARO_KV_HOST_ARENA` read never reached the generated table (the branch did not touch the file;
   the conv-owned-kv branch's regeneration predated the host-arena merge), and `serve/test_legacy_env_warn.py`
   pins `SWITCHES == gen_env_switch_table.scan(ROOT)`. The generator adds exactly the one name; `--check` rc 0
   after. No source change, no engine change.
3. **`3fede9aaf0` - three engine-source pins follow the branches' deliberate rewirings.** The two branches that
   moved a guarded region ran only their own modules, so the pins' modules were never re-run on their trees (the
   same gap shape as int-p3a's docs-row fix):
   - `serve/test_paul_kv_rc3.py` + `serve/test_paul_kv_180k_2.py`: p3-evict-conversations moved `vram_reclaim`'s
     pick face from `vram_park_pick(pc, ...)` to `idle_vram_pick(cc, ...)` - the conversations' evictables'
     `ConvCand`, vram_park_pick's rules over them, the same pick (the branch's `evict_conversations_test` 96
     checks pin the parity; its review verified the delegation rule by rule). The pins now pin the new call and
     the `cc` busy/holds lines (the busy set only grew - paused, reading and stopping slots too); every other
     assertion unchanged.
   - `serve/test_paul_kv_giveway.py`: p3-evict-experts moved the expert give-way's loop out of `main()` into
     `ExpertVramEvictable::give` (`engines/qfn/src/program/evict_experts.cpp`, the band's lo/top moved in
     place), so the loop's pin reads `evict_experts.cpp` there (`*lo_ > floor`); the `setUpClass` gains the file.
   No test weakened: each pin now guards the mechanism where it lives, and the moved mechanism's own checks
   (`evict_experts_test` 34, `evict_conversations_test` 96, top-level ctest 93/93) cover the moved code. The
   three modules re-run one at a time: `test_paul_kv_rc3` 11 OK, `test_paul_kv_180k_2` 14 OK,
   `test_paul_kv_giveway` 16 OK.
4. **`07e6a49b67` - `tools/test_repeatable_switches.py` classifies the same three reads.** The test fails a
   switch the tree starts reading that is in neither REVIEW nor NEUTRAL "until its author classifies it" (its own
   message) - the three branches added the reads without it. All three go in **NEUTRAL** per the file's own sense
   ("--repeatable level 1 does not touch it": `apply_repeatable` neither sets nor pins any of them;
   `SAGUARO_KV_HOST_ARENA` sits beside its KV_HOST family, `SAGUARO_METAL_KEEP_FREE_GB` is a Metal-only probe
   read the CUDA mode's pins never reach, `SAGUARO_OVERRIDE` is the conv-owned-kv gate the mode does not touch);
   no REVIEW entry invented. After: `tools.test_repeatable_switches` 5 tests OK. No source change, no engine change.

## Test results (final tree, `07e6a49b67` + the report commit)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (absolute - the
int-p3a trap), `CUDA_VISIBLE_DEVICES=` for the test runs.

- **cmake configure:** rc 0 - `scratch/build`, `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
  -DMAYA_NATIVE_EXPERTS=OFF` (the int-p3a flags; no `third_party/llama.cpp`, no CUDA toolkit).
- **Full CPU ninja build:** rc 0 (196 targets, zero warnings).
- **ctest:** **93/93 pass, 100%** (`CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest --test-dir scratch/build -j 8`,
  after building the 11 `EXCLUDE_FROM_ALL` targets by name - the int-p3a house way; without that round they
  report "Not Run"). Up from 91 at int-p3a: `+evict_experts_test`, `+host_arena_test`.
- **Engine CPU tests** (the merged tree's `engines/qfn` configured standalone, GPU-off - rc 0 -
  `scratch/build-qfn`, `-DSAGUARO_BUILD_TESTS=ON -DSAGUARO_BUILD_CONVERSATION_TESTS=ON`; the engine itself is
  not built here, no ggml/no CUDA toolkit). Built and run **one at a time**, all rc 0, every count matching the
  branch reports to the digit: `load_plan_test` 34, `evict_conversations_test` 96, `park_policy_test` 76,
  `park_release_test` 25, `evict_ple_cache_test` 60, `ple_auto_test` 61, `conv_chunks_test` 88, `overrides_test`
  31, `slot_binding_test` 38, `vmm_grow_test` 59, `vmm_grow_ownership_test` 11, `kv_host_growth_test` 25,
  `settings_file_test` ok.
- **serve suite:** `2133 tests` (2128 at int-p3a + the wave's additions), **0 failures**, **2 errors**,
  `skipped=24` - the two errors are `test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page`
  and `test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`, both a
  `subprocess.TimeoutExpired` on the post-SIGINT `p.wait(15)` shutdown wait under full-suite load. **Both pass
  in isolation on the final tree** (re-run: rc 0), both test files are untouched by wave B, and the only
  server.py change wave B carries is plan-at-load's read-only `over_allocated` info propagation - the shutdown
  path is untouched. Load flakes, listed not fixed. The first full run (before the pin fix) showed the same two
  plus the three pin FAILs fix 3 closed.
- **tools suite:** `3186 tests` (3143 at int-p3a + 43, `tools.test_setup_plan`), **9 failures + 2 errors + 33
  skipped**, before fix 4's re-run. Breakdown:
  - **The pre-existing set (int-p3a's own 5 + 2):** `test_glm_oracle` + `test_shards` (ERRORs - `ref/` is absent
    from this worktree, the documented importers), `test_rename_upstream` x2 (the stale-name check - the tool and
    its exception list unchanged, **no wave B-added file is flagged**, and the one run-touched flagged file,
    `saguaro.py`, has all 9 of its flagged lines outside wave B's hunks), `test_api_doc` (`POST /slots/`,
    documented pre-existing), `test_repo_tidy` (flags `REPORT-int-14b.md`, `REPORT-int-p3a.md`,
    `docs/REVIEW-LINT.md` - all tracked at the base, int-p3a's open question 1), and
    `test_setup_ling.test_model_step_checks_the_sha256` - the **documented ZFS-mtime flaky pair** (re-verified
    flaky here: one isolated run failed, the next passed; `sha256_checked`/`ling_model_step` carry zero diff
    lines in this run).
  - **Fixed here:** `test_repeatable_switches.test_every_switch_read_is_classified` - fix 4 above; the module
    re-run after the fix: 5 tests OK. (A test-file-only change; no other module reads it.)
  - **Load flakes, green in isolation (not fixed, listed):** `test_p40_sweep_disk.test_ctrl_c_trap_removes_every_session_folder`
    (isolated re-run: 13 tests OK) and `test_setup_tui` x2 (isolated re-run: 25 tests OK) - subprocess/asyncio
    timing under full-suite load; neither test file nor its code under test carries a wave B diff line.
  - The `FAIL: the on arm's mean KL ...` line in the log is the CPU-only fake-data card-test parsing's own
    verdict output, as int-p3a's review recorded - not a test record.
- **mem-plan CLI:** exit codes **0/0/0/1** over the four fixtures (mangonel/mortar/paul valid, mac invalid),
  matching REPORT-int-p3a.
- **`tools/lint/raw_alloc.py`:** rc 0. **`tools/check_env_ban.py`:** rc 0 (after fix 1; 3118 reads, all in the
  allowlist). **`tools/gen_tuning_table.py --check`:** rc 0. **`tools/gen_env_switch_table.py --check`:** rc 0
  (after fix 2).

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

The engine (`engines/qfn`) is not compiled in this CPU configure (`SAGUARO_QFN` is OFF; `add_subdirectory(engines/qfn)`
sits under the CUDA/HIP branches), so **the merged tree's full CUDA + HIP gfx906 and Mac Metal engine builds are
owed**, with the wave's wiring: the `strata` target now compiles `evict_experts.cpp` + `evict_conversations.cpp`
(the conflict resolution), the Metal target compiles `evict_conversations.cpp` + `overrides.cpp`/`slot_binding.cpp`
(the branch's own seat + conv-owned-kv's Metal link fix), and the three include crossings stack
(`../../src`, `../../include`, plan-at-load's `src/engine`). Per branch, from their reports and reviews:

- **p3-plan-at-load:** CB1 on the four boxes, card step 3 RE-RUN on a native pack after F1, the over-allocated
  warn-and-flag, `--plan --json`'s figures, the TTM/Metal figures, the overhead constants against measured loads
  (F2's stopgap constant included), the vision loan, N1's decision (the hc upload under-pricing).
- **p3-evict-experts:** the engine LINK, CB1 G1 greedy-identical and the G3 speed rows, the engine's own ctest.
- **p3-evict-conversations:** the CUDA + HIP + Metal builds with the wiring, the G3 resume +
  lone-chat-after-a-neighbour arms with the `return_after_give_qfn` counter beside the resume TTFT (the job's CB1
  criterion; a TTFT regression beyond noise goes to Ken with the numbers), a `--batch` serve run to see the
  counter live.
- **p3-evict-ple-pagecache:** none by the branch (CPU-only library code); the CB1 smoke belongs to the wiring
  job (p3-grow-path), the Metal keep derivation to the Mac gate at that wiring.
- **p3-host-arena:** CB1 G3 A/B of the flag on mangonel 2+2 + mortar TTM (the cycle-refresh path on a
  prefix-mode card is the riskiest new code), `pin_budget_test` under the engine's ctest (unbuildable CPU-only),
  the ROCm `hipHostMalloc`-within-TTM path, the VMM redirect decision if preferred.
- **p3-setup-validity:** the `--plan` field names against the real engine's, the Qwen4 and Mac setups unwired,
  a real card run of a whole setup.
- **p3-conv-owned-kv:** `vmm_test` on a VMM-capable card, the full strata link + the start lines on a real load,
  the Metal build, CB1's A/B (standalone per N5 - serve always passes `--settings-file`), ARCH 20's per-backend
  verdicts - all behind the arm's closure (2-wiring), which is the manager's.
- The integration run's full serve suite on a card box, per int-p3a's list.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only builds and tests.
- **Worktree containment:** every read and write stayed inside this worktree. No `/tmp`, no `/opt/llm` (except
  the venv python), no other `/data/llm` folder. `ref/` and `plans/` are absent here and were not sought.
- **Relative paths only**; temp files, build output and every log under `scratch/`.
- **Committed after each step;** `git add` named paths only - never `git add -A`. No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand** - byte-identical to the base (`git diff` empty).
- **No test weakened** to pass: the three pin updates follow the branches' own deliberate, reviewed rewirings and
  each pin now guards the mechanism where it lives; the allowlist/table/classification updates are the generated
  files' and the test's own documented routes (`--write`, the generator, the file's classify-in-REVIEW-or-NEUTRAL
  message), exactly the entries the tools' own scans asked for.
- **No sub-agents, no questions asked** (unattended). **No `git stash`, no `pkill -f` / `pgrep -f`, no `cd ..`.**
- **House merge conventions:** one `--no-ff` merge per branch, in the plan's order; each branch's agent working
  files kept out of the tree; conflicts resolved keeping both sides' intent; every merge tree verified against a
  fresh `git merge-tree`.

## Open questions for the manager

1. **The plan says "REPORT-int-p3b.md untracked"; the run brief says commit it.** This run follows the brief and
   commits the report (int-p3a's report is tracked too). Say the word if the plan's reading wins and it should
   come out. Committing it makes `test_repo_tidy` list four files (its own kind of int-p3a nit N1).
2. **`REVIEW-RESULT.md` (the base's own int-p3a review record) was dropped from the tree by the earlier
   evict-experts merge (`d51afe01be`, committed before this run).** Kept as found; `test_repo_tidy` would have
   flagged it anyway (int-p3a's open question 1). The five later merges keep it out consistently.
3. **`PLAN-p3-conv-owned-kv.md` went out with the other agent files** (`test_repo_tidy` names `PLAN-*`). The
   MANAGER RATIFICATION it carries is the record the plan's clause points at - it lives in the branch's history
   (`834ae6ce5c` + the branch tip's review file). If the queue copy should be tracked somewhere, that is a
   manager decision.
4. **The serve shutdown-timeout errors** (test_load_crash, test_starting) and the **tools load flakes**
   (test_p40_sweep_disk, test_setup_tui x2): green in isolation, untouched code under test, load-correlated. If
   they reproduce on the manager's box under the full suites, the waits' timeouts are the knob - not touched here.
5. **`test_setup_ling.test_model_step_checks_the_sha256`** reproduced the documented ZFS-mtime flake (one
   isolated run failed, the next passed). The `(size, mtime_ns)` cache key in `sha256_checked` is the fix's place,
   outside this plan.
6. **`MERGE-STATUS.md` and `.merge-rc` are left untracked** in the worktree (scripted-merge artifacts, not
   product - int-p3a's open question 6's treatment).
7. **`tools/review_lint.py`** is the reviewer's tool (it lints `REVIEW-RESULT.md`, which is deliberately not in
   this tree); it is not an integration check and was not run as one.