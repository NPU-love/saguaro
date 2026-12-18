# REPORT-int-14d.md - int-14d: one 1.4 trunk, the six passed phase lines merged into int-p3d

Base: `16db01c3af` (saguaro/q1-int-p3d, its review MERGE-WITH-NITS). The plan's six merges, each a
separate merge commit, in the plan's order, each followed by build + ctest; then the plan's final
serve + tools suites. Two integration fixes followed the suites (the house pattern - p5b's three
integration fixes, int-14b's CHANGELOG resolution): the serve and tools runs each turned up the same
kind of cross-lineage gap the plan could not have anticipated, both fixed as separate commits, both
disclosed below. The run took over the interrupted predecessor's record (MERGE-STATUS.md/.merge-rc:
the merge-1 attempt had recorded 9 conflicts and stopped; this run re-ran the merge from scratch and
resolved it - the int-p3d precedent; the two artifacts are removed from the worktree, PLAN-int-14d.md
left on disk untracked/excluded, the manager's input).

The one design choice the plan's tiebreaker did not settle is force_config (section 3.1) - read it
first; everything else kept both sides or took the later phase's side exactly as the plan says.

## 1. The merges (first-parent chain off the base)

| # | branch | merge | conflicts (file: hunks) |
|---|--------|-------|-------------------------|
| 1 | saguaro/q1-int-p5b | `bba831f55a` | 10 files: CMakeLists.txt (2), REVIEW-RESULT.md, config/settings.toml (2), engines/qfn/CMakeLists.txt (1), serve/qfn_engine.py (2), serve/responses.py (2), serve/server.py (12), tools/settings_schema.py (1), tools/test_gen_tuning_table.py (1), tools/test_settings_schema.py (2) |
| 2 | saguaro/q1-int-p6b | `48b03c711c` | 2: REVIEW-RESULT.md, engines/qfn/metal/CMakeLists.txt (1) |
| 3 | saguaro/q1-int-p9a | `523f4d71b2` | 2: CMakeLists.txt (1), REVIEW-RESULT.md |
| 4 | saguaro/q1-int-p11a | `505e446c25` | 2: REVIEW-RESULT.md, serve/server.py (1) |
| 5 | saguaro/q1-p4-unit-4 | `659b823289` | 3: REVIEW-RESULT.md, engines/qfn/CMakeLists.txt (1), engines/qfn/src/program/generate.cpp (5) |
| 6 | saguaro/q1-ninja-tq-cuh-dup | `27eaab4b99` | 1: REVIEW-RESULT.md |

Then the two integration fixes: `e9e97cd4cb` (the engine's known settings set - section 4.1) and
`18c0355005` (the P6 ledgers - section 4.2). Final tree `18c0355005` + this report's commit.

The p5b line carries the whole int-14c lineage (p25, int-p6a, p11-toolchain-check, p11-os-prep,
p8-img1 under it - its tip `0befbe9e0d` predates the base's own force_config withdrawal by four
hours), so merge 1 lands more than P5 alone; the plan's order still holds (each branch's content is
built on the earlier ones, and int-p6a's content arrives with p5b and merges clean again with p6b).

## 2. Per-merge conflicts and resolutions (the plan's "keeping both sides")

**Merge 1 (p5b)** - the big one; the interrupted predecessor's 9-file list plus REVIEW-RESULT.md:

- `CMakeLists.txt` (2 hunks): both sides' test targets kept - HEAD's p3 seats (giveway_order_test,
  broker_test, grow_path_test, pause_path_test; evict_experts_test, host_arena_test, pressure_test,
  mem_worker_test) beside p5b's mem_binding_test + gpu_fake_binding_selftest_test (the p3-binding-probe
  seats from the int-14c line; every source file verified present).
- `config/settings.toml` (2): p5b's P6-complete header kept (replaces/free/union-types/CFG-1 notes),
  with the force_config block NOT restored (3.1) and the two stale force_config comment mentions
  corrected (the env-ban note back to HEAD's CFG-2; the ARCH-4 crosswalk list drops force_config -
  comment-only, disclosed). oom_priority (HEAD) auto-merged in.
- `tools/settings_schema.py` (1): the docstring example - HEAD's memory_mode example kept (force_config
  is withdrawn, a stale example) + p5b's deprecation_note example (the function exists in the merged
  file). The auto-merge had already kept both sides' prose and code: HEAD's REMOVED_KEYS/
  removed_keys_found/validate-skip beside p5b's P6-complete machinery; resolve() drops withdrawn keys
  by iterating the schema (verified: validate ignores force_config, resolve drops it,
  removed_keys_found names it, the 48-key schema loads).
- `tools/test_gen_tuning_table.py` (1): the union - HEAD's is_p3_runtime_lib + p3_engine_headers
  allowlist beside p5b's calibrate_driver/profile.py allowance (both sides' needle carriers verified
  present in the tree). 17 tests OK.
- `tools/test_settings_schema.py` (2): the surgical one - p5b's complete-file suite kept (COMPLETE_KEYS,
  the replaces/free/union/optional-default tests, deprecation_note) aligned to the withdrawal:
  SEED_KEYS = HEAD's (oom_priority in, force_config out), COMPLETE_KEYS 48 (force_config out,
  oom_priority in), EXPECTED_DEFAULTS 48 (the force_config row out, oom_priority neutral in), the
  docstring carrying both sides' prose. HEAD's withdrawal tests (validate-ignores, resolve-drops) had
  auto-merged in and pin the merged behaviour. 45 tests OK.
- `serve/responses.py` (2): both sides' keys kept - HEAD's max_wait_s (SCHED-11) + p5b's rank
  (P5 item 4) in the allowed set and the normalized tuple.
- `serve/qfn_engine.py` (2): p5b's EngineClient pump structure kept (the reader loop is EngineClient's
  read_lines; the dispatch is _pump_dispatch with _pump_eof/_pump_fatal hooks), with HEAD's pause-engine
  dispatch ported into it: the PAUSE_LINES branch (_pause_line), the BT and BDONE/BRE pause-state pops,
  BRA's pause_waiting pop, SLOT_LINES already carrying the three pause lines (HEAD's :714, auto-merged).
  The wait loop's beat: p5b's `self._client().heartbeat_due(beat)` (HEARTBEAT_S = 10.0 - behaviour-
  identical to HEAD's `time.monotonic() - beat >= 10.0`) keeping HEAD's comment (the heartbeat carries
  the engine's last pause/wait reason, self.last_pause, ARCH 1.2 / SCHED-11). The generator rule
  (3.5). py_compile + import clean.
- `serve/server.py` (12): the import union (p5b's errors/expert_counters/ranks + HEAD's vision_scale);
  HEAD's ConfigInvalid kept beside p5b's errors.py block (_memory_refusal, _job_error_kind) with
  error_body dropped and its six call sites moved to the one conversion (errors.from_exception /
  errors.envelope - a WaitExpired's wait_expired code rides through .code via _BY_CODE, so HEAD's
  ERR-10 survives the migration; one auto-merged HEAD straggler at the anthropic stream fixed the same
  way); check_request carries both max_wait_s and rank parsing; both header methods (_max_wait_header,
  _rank_header) and all three call sites kept; /metrics carries both sides' rows (HEAD's over-allocated/
  pin_failed/pause views + p5b's per-rank expert counters). Compiles + imports.
- `REVIEW-RESULT.md`: the later phase's side (3.4).

**Merge 2 (p6b)**: `engines/qfn/metal/CMakeLists.txt` - exactly the adjacency the p4-unit-3 report
predicted: HEAD's p3-binding-probe binding_selftest.cpp in the strata_metal_host archive + p6b's
`${SAGUARO_ROOT}/../../include` for arch_rows_generated.hpp - both kept. REVIEW-RESULT.md: the later
phase's side. generate.cpp auto-merged clean.

**Merge 3 (p9a)**: `CMakeLists.txt` - HEAD's saguaro_platform_lock + saguaro_conv_claims libraries
beside p9a's maya_exec_choose + maya_exec_comm + the comm_bench bench (both kept; comm_bench +
comm_bench_fake_test build CPU-only). REVIEW-RESULT.md: the later phase's side.

**Merge 4 (p11a)**: `serve/server.py` - the import line only: p11a's admin/auth + the gpu_map nvml_pids
import beside HEAD's vision_scale (serve/admin.py, serve/auth.py, gpu_map.nvml_pids verified present).
REVIEW-RESULT.md: the later phase's side. Python-only merge: build no-work-to-do.

**Merge 5 (p4-unit-4)**: `engines/qfn/CMakeLists.txt` - HEAD's strata include crossings (../../src,
../../include) kept + the link list's union (the branch's strata_turbo strata_sched added; both
targets verified defined at :2164/:2170). `generate.cpp` (5 hunks) - all the p5-ranks-adjacent pattern
the p4-unit-4 report's N1 carry predicted: HEAD's rank lines kept beside p4's strata::turbo::
qualifications (BSlot/AdmReq's `Turbo turbo`, adm_parse's and the GEN/GENI key loop's rank parses +
turbo_key, the slot admission's sl.rank + slot_turbo). No unqualified turbo/sched name left (grep: one
prose hit in a stderr string); the p4 moves all landed (includes :33-34, GroupsAutoState :7550, both
resolve_groups_auto call sites qualified). REVIEW-RESULT.md: the later phase's side.

**Merge 6 (ninja-tq-cuh-dup)**: REVIEW-RESULT.md only; the fix itself (strata_ggml_tq_overlay.cmake's
_tq collapsed once, `get_filename_component ... ABSOLUTE`) auto-merged - verified at the file. The
overlay runs only under SAGUARO_MMQ_TQ_OVERLAY + CUDA/HIP, so the CPU-only tree is untouched by it;
the top-level Ninja + `ninja -n saguaro-qfn` check over the real tree is the manager's (third_party/
llama.cpp is not in this worktree).

## 3. The design choices, listed (the plan's clause)

### 3.1 force_config: HEAD's withdrawal kept, not the later phase's side (THE deviation)

The plan's tiebreaker ("if a conflict needs a design choice, take the later phase's side and list it")
points at p5b here, where p5b carries force_config as a live key (CTX-7) and the base has withdrawn it
(p3-force UPDATE 1, `2da64ba750`, Ken 12-17, D-041: over-allocation is reported, never forced). I took
HEAD's side. Why:

- The withdrawal is the NEWER decision in every sense that matters: committed 2026-12-17 18:16 -0800,
  four hours after the p5b line's tip (14:18 -0800), and a recorded human decision (D-041) that no
  phase branch could carry - p5b's line simply predates it.
- "Do not change behaviour while resolving" is the plan's primary rule; restoring the key would
  actively undo the base's current behaviour. The tiebreaker exists so the resolver does not stall on
  phase-vs-phase evolution, not to discard a decision newer than every phase.
- p5b carries ZERO functional dependency on the key: its serve/server.py has 0 force_config references,
  engines/qfn's settings_file.hpp 0 on both sides; only the schema/test layer referenced it.
- The engine side was already withdrawal-aligned (settings_file.hpp's REMOVED_KEYS warning path,
  generate.cpp's docstring).

What was kept of p5b's side: the whole P6-complete schema machinery around it (replaces, free tables,
union types, deprecation_note, COMPLETE_KEYS, docs generation). The merged behaviour: validate() does
not report force_config, resolve() drops it, removed_keys_found() names it for the one warning, the
engine's reader warns once at load and ignores it (UPDATE 1 item 5) - verified directly (48-key schema
loads; the three calls behave as pinned) and by test_settings_schema's 45 tests.

### 3.2 serve/server.py's error bodies: p5b's errors.py migration kept, HEAD's ERR-10 preserved through it

p5b consolidated every error body into serve/errors.py (the closed set, err_lint pins it); HEAD had
added WaitExpired/CardInUse handling on error_body. The merge drops error_body (p5b's side - err_lint
fails on bodies built outside errors.py) and routes HEAD's handlers through the one conversion:
errors.from_exception maps WaitExpired's `code = "wait_expired"` through _BY_CODE to the WAIT_EXPIRED
kind (ERR-10, 503) - HEAD's behaviour preserved, p5b's contract honoured. CardInUse's 503 becomes
errors.envelope(MODEL_LOADING, e) (the closed set's 503 server_error; HEAD had no saguaro_code - the
envelope adds it, the status and message shape unchanged). The anthropic SSE error events keep their
own wire shape (untouched, auto-merged).

### 3.3 qfn_engine.py's heartbeat: p5b's mechanism, HEAD's comment

`heartbeat_due(beat)` (HEARTBEAT_S = 10.0) is behaviour-identical to HEAD's inline 10 s check; the
later phase's structure (the keep-alive belongs to EngineClient) kept, HEAD's comment kept (the
heartbeat carries the pause reason - ARCH 1.2 / SCHED-11, which p5b's own heartbeat_due docstring says
too). The other five beat sites in the file were p5b's already (HEAD touched none).

### 3.4 REVIEW-RESULT.md: the later phase's side at every merge

The file is the per-phase review artifact, overwritten by each integration's review; no merge's
resolution could keep "both" (three parallel reviews of different trees). The plan's later-phase rule
applied cleanly: merge 1 took p5b's, merge 2 p6b's, merges 3-6 the next branch's each time. The final
state is the ninja-tq-cuh-dup branch's review; every branch review remains reachable as an ancestor.
(The p5b review's own O2 noted the same house state for its modify/delete.)

### 3.5 serve/qfn_engine.py and the generator rule

The brief's rule (edit engines/qfn/serve/server.py, run tools/saguaro/extract_qfn_engine.py) has no
object in this tree: engines/qfn/serve and tools/saguaro/extract_qfn_engine.py do not exist on any
side (verified at merge 1: the branch listings), and serve/qfn_engine.py:5 self-declares "This file is
the source: edit it directly" - the p5b review verified the same ("the generator route verified
inapplicable"). The conflict resolution therefore edits qfn_engine.py directly, as the only source; no
generator run is owed. (docs/SETTINGS.md and config/env_reads_allow.txt - the generated files this
tree does carry - were regenerated with their tools, never hand-edited: section 4.2.)

## 4. The integration fixes (the suites' findings, the house pattern)

### 4.1 `e9e97cd4cb` - the engine's known settings set is the COMPLETE schema's

The serve suite's one failure: test_engine_known_keys_pin_the_schema - HEAD's drift pin (the engine's
kSettingsKeys == the schema's top-level entries, exactly) broke because p6's settings-complete widened
the schema to 48 entries while HEAD's engine-side read (p3-engine-settings - absent from the p5b line
entirely) knew 7. Left as-is the merged tree carries a real inconsistency: the header's own rule says
"a config the schema accepts never stops here on a key the schema knows", but the server would accept
settings.host while the engine stopped the load on it (CFG-1). The fix keeps both sides' stated
contracts: kSettingsKeys is now the schema's 48 top-level entries in settings.toml's file order - the
five the struct maps + oom_priority read, ignore_machine_profile/turbo recognised and shape-checked,
the other 41 (the server's and the setup's knobs) recognised and left to their consumers, their shapes
the server's validation's before the spawn. force_config stays withdrawn; the unknown-key stop stands
for every key outside the set. settings_file_test.cpp's known-set pin extended (the seven +
host/port/sampling/vision/max_context; the negatives unchanged); test_settings_load.py untouched (its
pin passes as written). Behaviour nuance, disclosed: the engine now accepts 41 keys it did not before
- unchecked (no consumer exists; the server validates every one before the spawn, and a standalone run
is the backstop the header documents). Verified: the set equals the schema's exactly (48, unique,
set-equal, scripted), test_settings_load 14 OK, settings_file_test compiled -Wall -Wextra clean and
run by hand rc 0, generate.cpp -fsyntax-only rc 0 over the changed header.

### 4.2 `18c0355005` - the P6 ledgers aligned to the merged tree

The tools suite's other eight failures, all the same cross-lineage gap on the P6 side's own pins:

- test_cfg7_completeness (5): serve/server.py's KEY_PINS gains the merged tree's two reads the p5b pin
  never carried - max_pixels (the vision reader's pixel budget, P3 item 10 / MEM-13: the config's
  explicit max_pixels else max_tokens on the tower's grid; the vision table does not name it - pinned
  X with the reason, open question 5) and settings (the settings block itself - qfn_settings_args's
  mechanism entry; the block's name is the schema's container, not an entry). MECHANISM_SEEDS becomes
  test_settings_schema's SEED_KEYS as merged (force_config out - withdrawn; oom_priority in -
  p3-foreign-pressure's key, read by the engine at load; the pin table scans the Python entry points
  only - KEY_FILES verified - so the engine's reads ride with the seeds, the comment says so).
- test_gen_settings_doc (2): the force_config row pin becomes its absence (the stronger, withdrawal-
  consistent pin).
- test_check_env_ban (1): the p4 moves' four env reads listed under their new paths
  (group_policy.cpp's SAGUARO_BATCH_MTP_SERIAL/SAGUARO_BATCH_GROUPS_NV_SERIAL, registry.cpp's
  SAGUARO_ROUTE_PRIOR/SAGUARO_ROUTE_RESIDENT), the three stale generate.cpp entries dropped -
  regenerated with the tool (`check_env_ban.py --write`, 2266 pairs from 3118 sites), never
  hand-edited; docs/SETTINGS.md likewise (`gen_settings_doc.py` - the force_config row out, the one
  diff). This is p5b's own integration-fix pattern (its a33c72d3dd regenerated the same file).

## 5. Test results (final tree `18c0355005` + the report commit)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (absolute -
the int-p3a trap), `CUDA_VISIBLE_DEVICES=` for every test run. No GPU, no engine, no `nvidia-smi`;
all logs under scratch/.

- **Baseline (the base tree):** configure rc 0 (`scratch/build`, `-G Ninja -DCMAKE_BUILD_TYPE=Release
  -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` - the int-p3a/b/c flags); full CPU ninja build
  rc 0 (210/210, matching int-p3d); the 11 EXCLUDE_FROM_ALL non-GPU targets built by name rc 0
  ([23/23], the house way); **ctest 99/99** - the base's figure one for one.
- **Per merge (build + the 11 EXCLUDE targets + ctest, one at a time):**
  - m1 (p5b): build rc 0 (7 steps - the two new binding seats + the cmake regeneration); **ctest
    101/101** (+2: mem_binding_test, gpu_fake_binding_selftest_test; controller_test passes with the
    rank pins).
  - m2 (p6b): build rc 0 (ds4_arch_defaults relink for the arch-rows header); **ctest 101/101** (the
    list unchanged from m1).
  - m3 (p9a): build rc 0 (comm_bench + comm_bench_fake_test); **ctest 105/105** (+4: comm_bench_fake,
    expert_multi_test, pool_stress, pool_test).
  - m4 (p11a): build no-work-to-do (Python-only merge); **ctest 105/105**.
  - m5 (p4-unit-4): build no-work-to-do (the engine sub-build is GPU-gated - CUDA/HIP arms only);
    **ctest 105/105**; generate.cpp -fsyntax-only rc 0 zero output (the metal_compat stub gate,
    CUDART_VERSION 12060 - the tree's own compile gate for this TU on this host).
  - m6 (ninja-tq-cuh-dup): build no-work-to-do; **ctest 105/105**.
- **Engine-side checks (CPU only, by hand - the engine sub-build is GPU-gated, so its seats are not in
  this ctest):** settings_file_test compiled (`g++ -std=c++20 -Wall -Wextra`, zero warnings) and run
  rc 0 ("settings_file_test: ok"; the two force_config stderr lines are the acceptance arm's warning);
  generate.cpp -fsyntax-only re-run rc 0 after fix 4.1. Carry-overs verified 0-line against the branch
  tips, so the branches' own verifications carry: window_plan.hpp vs p5b (the rank_share/rank0_idle
  pins), group_policy.cpp/.hpp + registry.cpp/.hpp vs p4-unit-4, binding_selftest.cpp +
  binding_selftest_core.hpp vs p5b.
- **serve suite** (`python -m unittest discover -s serve -p "test_*.py" -t .`): run 1 at `27eaab4b99`:
  **2367 tests, 1 failure, 24 skipped**, rc 1 (1674.8 s) - the one failure the 4.1 gap. Run 2 at
  `e9e97cd4cb` (post-fix, working tree clean): **2367 tests, 0 failures, 0 errors, 24 skipped, rc 0**
  (1216.7 s). Carried to the final tree: fix 4.2 touches tools/, docs/ and config/env_reads_allow.txt
  only, and no serve module reads that file (grep-verified). The plan's two Real* tests
  (test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page,
  test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config): did
  NOT fail in either run - the plan's re-run-alone-if-they-are-the-only-failures clause was not
  exercised as a failure handler; run alone on the final tree they are **2 tests, OK (3.2 s)** - the
  serve-child-exit-hang concern did not reproduce on this host.
- **tools suite** (`tools/run_tests.py`): run 1 at `27eaab4b99`: **3449 tests, 3401 ok, 33 skipped,
  13F + 2E**, rc 1 (818.0 s) - the 8 new failures the 4.2 gaps (plus the 2 Real*-class flakes absent).
  Run 2 at `18c0355005`: **3449 tests, 3409 ok, 33 skipped, 5F + 2E**, rc 1 by design on the known
  set (740.6 s). The set, re-triaged one for one with the documented records:
  - **test_glm_oracle + test_shards (ERRORs):** `ref/` is absent from this worktree, the documented
    importers (every prior run).
  - **test_api_doc.test_no_unmapped_route_families:** documented pre-existing.
  - **test_rename_upstream x2:** the stale-name check, documented.
  - **test_repo_tidy.test_no_task_files_tracked:** the documented category (flags the tracked task
    records). Its 14 names, all carried in from the merged branch lines: REPORT-int-p11a.md,
    REPORT-int-p3a.md, REPORT-int-p3b.md, REPORT-int-p3c.md, REPORT-int-p3d.md, REPORT-int-p6b.md,
    REPORT-int-p9a.md, REPORT-ninja-tq-cuh-dup.md, REPORT-p4-unit-1.md, REPORT-p4-unit-2.md,
    REPORT-p4-unit-3.md, REPORT-p4-unit-4.md, REVIEW-RESULT.md, docs/REVIEW-LINT.md (open question 2).
  - **test_setup_ling.test_model_step_checks_the_sha256:** the documented ZFS-mtime flake ("SystemExit
    not raised", :310). It failed in the full run AND in two alone re-runs here - the same signature
    every time; the test file and the setup_ling code carry 0-line diffs from the base, so it is
    environmental exactly as the p5b review's O3 and int-p3d's record found it (int-p3d saw green on
    its third attempt; this host did not turn green in this run - disclosed, open question 3).
- **Final tree re-verification (`18c0355005`):** configure current; build rc 0 (no work to do - fix
  4.1's header is engine-side, the engine sub-build being GPU-gated); the 11 EXCLUDE_FROM_ALL targets
  rc 0; **ctest 105/105** (12.2 s).
- **Task files:** none of this run's own - MERGE-STATUS.md and .merge-rc (the interrupted predecessor's)
  removed from the worktree; PLAN-int-14d.md left on disk, untracked/excluded (the manager's input);
  the 14 repo_tidy names are the merged branches' own tracked records, listed above for the manager.

## 6. GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

- The merged tree's **CUDA + HIP gfx906 builds** - the engine-side C++ has only host-compiler/unit
  verification here (generate.cpp is not in the CPU-only build): the p5-ranks rank transport (+44
  lines), the p4 moves (strata_turbo/strata_sched, the qualified call sites), binding_selftest.cpp in
  strata_engine and the Metal host archive, and fix 4.1's header. G0 on the CUDA/HIP arms (G1 not
  owed - no behaviour path changed by the moves).
- The **top-level Ninja configure + `ninja -n saguaro-qfn`** over the real tree (the ninja-tq-cuh-dup
  fix's own verification - third_party/llama.cpp is absent from this worktree), plus from that branch's
  list: the CUDA builds (strata, saguaro_kq, saguaro_kq_tab), the on-card trellis MMQ parity checks,
  the ggml_tq_overlay ctest, the HIP gfx906 build.
- The engine's CPU-only test seats on an engine build (not in this ctest): settings_file_test (verified
  by hand here, carried), group_policy_test / registry_test / draft_glue_test / batch_groups_test (the
  p4 reports' verifications carried via the 0-line diffs), window_plan_test (the p5b review's hand
  build carried likewise), the host-env pair's card-side status (pool_tasks_test/pool_cores_test - not
  seats in this tree's ctest; pool_test/pool_stress pass here).
- Carried from the branch reports, unchanged by this merge: the card-side rank behaviour under real
  load + /metrics, the wire-3 paused/resumed/bwait frames' live end-to-end, the p3-pause-engine CB2
  items (G4 pause/resume on cards, the two-equal-rank-growers FORCED-TEST config, Q8/Q18), the
  p3-pregrow-wiring landing's toolkit build, the finisher's checklist, and the card-box serve suite
  (the two Real* tests are green on this host - the serve-child-exit-hang investigation's status here
  is recorded in section 5).

## 7. Open questions for the manager

1. **force_config (3.1)** - the plan's tiebreaker said "the later phase's side"; I kept the base's
   withdrawal (D-041, newer than every branch, zero functional dependency in p5b). Confirm, or say the
   word and the key comes back with p5b's side.
2. **repo_tidy's 14 tracked records** (section 5) - the test says "drop them at the merge"; the house
   pattern has been to leave the branch records tracked for the review. The manager's call.
3. **The setup_ling flake** did not turn green on this host (two alone re-runs, same signature; 0-line
   diff vs base). The environmental claim rests on the documented records; if the manager wants it
   hard green, the mtime-granularity assumption is the place to look.
4. **Fix 4.1's nuance** - the engine recognises 41 keys unchecked until their consumers land (the
   server validates every one before the spawn). Confirm the design, or prefer a per-key shape check.
5. **vision.max_pixels** - HEAD's reader reads the config's explicit max_pixels, but the schema's
   vision table does not name it (a pre-existing gap in the base's line, not the merge's): a config
   naming it is refused at validation before the read is reachable. The cfg7 pin lists the read as
   excluded-with-reason; a schema field or a removal is the manager's call.
6. **This report's tracking** - the plan says "REPORT-int-14d.md untracked"; the run brief says write
   and commit it. Committed with `git add -f` past the shared info/exclude that names it (line 1811) -
   the int-p3d N1 precedent (the brief wins; the int-p3a/b/c tracked records support it). The plan's
   line is kept as the manager's input, untracked.
7. **The two Real* serve tests** (serve-child-exit-hang) - green here, alone and in-suite; the
   investigation's card-box status is the manager's.

## 8. Rules checked

No GPU, no engine, no `nvidia-smi` (the GPU list is section 6). Worktree containment: relative paths
only, the one documented `/opt/llm/saguaro/.venv/bin/python`; temp files and logs under scratch/ (the
build dir scratch/build); no path outside the worktree read, listed or written. One merge at a time,
each a merge commit, committed after its build + ctest; the fixes after the suites, named-path adds
only (never `git add -A`); no `git stash`, no `pkill -f`/`pgrep -f`, no `cd`/`cd ..`. The plan's named
tests only, one at a time (build, ctest, the serve suite, the tools suite - plus the plan's own two
Real* tests run alone once, section 5); no test weakened (4.1/4.2's pin changes are the cross-lineage
alignments described, each the stronger or equal pin - the settings-doc row pin became its absence).
serve/qfn_engine.py: the generator route inapplicable in this tree (3.5), edited directly as the only
source; the two generated files this tree carries regenerated with their tools. No sub-agents; no
questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines on any commit.