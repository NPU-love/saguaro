# REVIEW-RESULT - int-14d (one 1.4 trunk: the six passed phase lines merged into int-p3d)

MERGE-WITH-NITS

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (201 files, +42353/-4055:
the six plan merges as separate merge commits off base `16db01c3af` (int-p3d), the two integration
fixes `e9e97cd4cb` + `18c0355005`, and the report `9c3dbe3a49`) against PLAN-int-14d.md and
REPORT-int-14d.md. Load-bearing claims re-verified in this worktree, not taken on the report's word:
the merge chain and branch tips, the force_config withdrawal end to end, the engine known-set, both
generated files against their tools, the server.py errors migration, the qfn_engine.py pump port,
generate.cpp's qualifications, the overlay's feature-OFF gate, the run logs, and a CPU-only test
pass (commands and scratch/ below). No GPU, no engine, no `nvidia-smi`; the GPU list is the report's
section 6, owed to the manager.

## What the diff is

Six phase lines merged onto int-p3d in the plan's order, each a merge commit, then two integration
fixes the final serve + tools suites turned up (the house pattern). The plan's one design choice -
force_config - is settled the other way from its tiebreaker and listed (finding 1). The base's own
behaviour is otherwise kept: the merges keep both sides where two lines edited one file, and the two
fixes realign pins and regenerate two generated files (never hand-edit).

## Plan conformance

Every numbered item the PLAN requires, each done (commit) or not. The six merges are the plan's
numbered items; the binding clauses after them are listed too.

| # | Plan item | Status | Where |
|---|-----------|--------|-------|
| 1 | Merge saguaro/q1-int-p5b (engine client, ranks, legacy driver, line protocol dropped) | done - `bba831f55a` | second parent `0befbe9e0d` = the branch tip; 10 conflicts kept both sides |
| 2 | Merge saguaro/q1-int-p6b (kernel registry, exact verify) | done - `48b03c711c` | second parent `2197634ac4` = tip; metal/CMakeLists adjacency + REVIEW-RESULT |
| 3 | Merge saguaro/q1-int-p9a (exec::choose, exec::Comm, comm_bench) | done - `523f4d71b2` | second parent `7846862b1a` = tip; CMakeLists both library sets |
| 4 | Merge saguaro/q1-int-p11a (server split A + B) | done - `505e446c25` | second parent `8355faf279` = tip; server.py import union |
| 5 | Merge saguaro/q1-p4-unit-4 (units 1-4 out of QFN main()) | done - `659b823289` | second parent `e21c0c1adb` = tip; generate.cpp 5 hunks + CMakeLists link union |
| 6 | Merge saguaro/q1-ninja-tq-cuh-dup (build fix) | done - `27eaab4b99` | second parent `f918ad4fae` = tip; the overlay fix auto-merged, verified at the file |
| - | Each a separate merge commit, in the plan's order | done | first-parent chain off `16db01c3af`; six two-parent merge commits, order verified |
| - | Conflicts kept both sides; a design choice takes the later phase's side and is listed | done, with the one listed deviation (finding 1) | force_config kept the base's withdrawal, not p5b's side; listed at report 3.1 + open question 1 |
| - | After each merge: build + ctest | done | scratch/ctest-m1..m6.log: 101/101, 101/101, 105/105, 105/105, 105/105, 105/105 |
| - | After the last: serve + tools suites | done | serve run2 2367 OK/24 skip; tools run2 3449, 5F+2E = the documented set (below) |
| - | The two Real* serve tests re-run alone if they are the only failures | done - clause unexercised as a failure; run alone on the final tree 2 OK (3.28 s), re-verified here | serve.test_load_crash.RealCrash + serve.test_starting.RealStart |
| - | REPORT-int-14d.md untracked | done per the run brief (committed), disclosed | report open question 6; the run brief's "commit it" over the plan's note, int-p3d precedent |

No item is un-done. The two notes above (the force_config side, the report's tracking) are disclosed
deviations with house precedent, not skipped work; neither is a test turned from answered to
refused, and no assertion is weakened (the pin changes in the two fixes are extensions or the
stronger form - verified below).

## Findings

### Blocking

None. Every merge landed with both sides kept where the plan says, the one design choice is the
disclosed force_config item (finding 1), no test was weakened, the generated files match their tools,
and the CPU-only tests pass (the runs I did and the run logs I checked).

### 1. force_config - the plan's tiebreaker settled the other way, disclosed (the manager confirms)

The plan's tiebreaker: "if a conflict needs a design choice, take the later phase's side and list
it." For force_config the coder took the BASE's side (withdrawal) instead of p5b's (live key), and
listed it (report 3.1, open question 1). This is the one place the resolution departs from the
tiebreaker's letter. I judge it correct, not a skip:

- The plan's PRIMARY rule in the same clause is "Do not change behaviour while resolving." p5b's
  side would restore a key the base withdrew (D-041, Ken 12-17 18:16 - four hours AFTER p5b's tip
  `0befbe9e0d` at 14:18), actively undoing the base's current behaviour. The tiebreaker exists for
  phase-vs-phase evolution, not to discard a human decision newer than every phase.
- p5b carries zero functional dependency on the key: serve/server.py and engines/qfn's
  settings_file.hpp have no force_config read on either side; only the schema/test layer named it.
- The withdrawal is consistent end to end in the merged tree - I verified each leg:
  tools/settings_schema.py:70 `REMOVED_KEYS = {"force_config"}`; the schema loads 48 top-level
  entries with force_config out (load_schema); validate ignores it, resolve drops it,
  removed_keys_found names it (tools/test_settings_schema.py:335-342, 413-416); the engine warns once
  and ignores it (engines/qfn/include/strata/core/settings_file.hpp:128); kSettingsKeys excludes it
  (settings_file.hpp:58-71, set-checked against the schema below); docs/SETTINGS.md renders no row;
  cfg7's MECHANISM_SEEDS excludes it (tools/test_cfg7_completeness.py:431). The 45 test_settings_schema
  tests and the 14 test_settings_load tests (including the withdrawal pin) pass here.

Not FIX-FIRST: this is a resolved, listed design choice, not a required item left undone or a test
turned refused. But it IS the one thing the manager should confirm - report open question 1 asks
exactly this, and "say the word and the key comes back with p5b's side" is the coder's own offer.
Verdict stands at MERGE-WITH-NITS on the reasoning above; if the manager prefers the tiebreaker's
letter over the primary rule, this is the single item to revisit.

### 2. Nits / observations (non-blocking)

- N1 (report wording, substance correct): the docs/SETTINGS.md regeneration is described as "the
  force_config row out, the one diff" (report 4.2, commit `18c0355005`), but the diff also ADDS the
  `oom_priority` row (docs/SETTINGS.md). That addition is correct - oom_priority is a live key in the
  merged schema (p3-foreign-pressure) that the p6-lineage-generated doc never carried - and the
  regenerated file matches the schema (`gen_settings_doc.py --check` rc 0, verified here). The
  description is just incomplete about the second row.
- N2 (report figure, point-in-time accurate): report section 2 records "17 tests OK" for
  tools/test_gen_tuning_table.py at merge 1. Verified: the file carries 17 test defs at `16db01c3af`,
  `0befbe9e0d` and `bba831f55a`; it grows to 27 at merge 2 (`48b03c711c`) via p6-arch-rows' own
  auto-merged content (commit `3cf2f925a5`, "gains 10 tests ... 27/27 pass"). The "17" was correct
  when written; 27 tests pass here.
- N3 (spec.lock, the merged branch's own mapping): the diff moves spec.lock's PLAT-3 from `pending:
  P2` to the three p9a test files (choose_test.cpp, comm_test.cpp, fake_test.cpp). That is the p9a
  branch's own rule-to-test mapping, merged clean and passed on its own line - not a change the merge
  resolution made. Noted so the manager is not surprised by it; no action.
- N4 (test_repo_tidy's 14 tracked records): the tools run-2 failure set includes
  test_repo_tidy.test_no_task_files_tracked, which flags the 14 tracked task records the merged
  branches carry (report open question 2). The house pattern has been to leave branch records tracked
  for review; the manager's call. Not this merge's defect.

## Verification I ran (CPU-only; logs under scratch/)

- Merge chain: `git log --first-parent 16db01c3af..HEAD` shows the six merge commits in the plan's
  order; each merge's second parent equals the named branch tip (`git rev-parse` for all six match:
  p5b `0befbe9e0d`, p6b `2197634ac4`, p9a `7846862b1a`, p11a `8355faf279`, p4-unit-4 `e21c0c1adb`,
  ninja-tq-cuh-dup `f918ad4fae`).
- Engine known-set (fix 4.1): kSettingsKeys (settings_file.hpp:58-71) is set-equal to the schema's
  48 top-level entries AND in settings.toml's `[settings.*]` file order (scripted check, exact). The
  drift pin serve/test_settings_load.py:140 passes (14 tests OK here). settings_file.hpp compiles
  clean under `g++ -std=c++20 -Wall -Wextra -fsyntax-only` (zero warnings).
- generate.cpp (merge 5): `g++ -std=c++20 -fsyntax-only` over the metal_compat stub gate
  (CUDART_VERSION 12060, STRATA_VERSION set) is rc 0, zero output - the strata::turbo / strata::sched
  qualifications and the kept rank lines resolve (generate.cpp:17278, :7550-7551, :17499, :22389).
- Generated files: `tools/gen_settings_doc.py --check` rc 0 (docs/SETTINGS.md matches the schema);
  `tools/check_env_ban.py` rc 0 ("3118 reads, all in the allowlist (2266 pairs)"); the p4 moves' four
  env reads are listed under their new paths (config/env_reads_allow.txt:884-887) and match the
  getenv sites (group_policy.cpp:24-26, registry.cpp:24-25); the three stale generate.cpp entries are
  dropped.
- server.py errors migration (3.2): error_body is gone (one comment at :981); WaitExpired's
  `code = "wait_expired"` (server.py:956) rides errors.from_exception's `.code` through `_BY_CODE` to
  WAIT_EXPIRED / ERR-10 / 503 (errors.py:68, :125-135); the three WaitExpired handlers
  (server.py:10352, :10888, :10989) keep ERR-10, the anthropic SSE keeps its own wire shape.
  check_request carries both max_wait_s (:4613-4630) and rank (:4632-4647); both header methods
  (:10536, :10544) and both /metrics row families present. Import union at :86-87 (admin, auth,
  errors, expert_counters, ranks, vision_scale, gpu_map.nvml_pids) resolves - the serve suite imports
  server.py clean.
- qfn_engine.py pump port (3.3): _pause_line is BYTE-IDENTICAL to the base's (diffed); the pause
  dispatch is ported into _pump_dispatch (:1454, PAUSE_LINES branch :1538, BT/BDONE-BRE/BRE pops,
  BRA's pause_waiting pop); SLOT_LINES carries all eight lines (:714). heartbeat_due
  (engine_client.py:333-338, HEARTBEAT_S 10.0) is behaviour-identical to the base's inline
  `time.monotonic() - beat >= 10.0` (base :2140). The pump is the single reader thread's dispatch
  (read_lines, engine_client.py:188); the pause dicts are single-writer with a defensive
  retry-on-RuntimeError read (pause_view) - no new lock, no nested acquire.
- Feature-OFF gate: the tq overlay runs only under `SAGUARO_MMQ_TQ_OVERLAY AND (CUDA OR HIP)`
  (engines/qfn/CMakeLists.txt:2738); the CPU-only tree never enters it, so the feature-OFF path is
  byte-unchanged. The fix itself is the one `_tq` collapse (strata_ggml_tq_overlay.cmake:29).
- Secrets / paths: scanned every added line - no key/secret patterns (the api_key/bearer hits are the
  config field, its docs and the auth code; "sag-key" is a test fixture). The only absolute paths are
  the documented venv python, the repo's own /tmp/gpu-status card-box CLAIM convention
  (release_gate.py:218), and the manager's MANAGER-COMPILE-CHECK.md note. No stray path.
- Tests I ran here (one at a time, CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch): serve.test_settings_load
  14 OK; the two Real* serve tests 2 OK (3.28 s); tools.test_settings_schema 45 OK;
  tools.test_cfg7_completeness 15 OK; tools.test_gen_settings_doc 17 OK; tools.test_check_env_ban
  11 OK; tools.test_gen_tuning_table 27 OK.
- Run logs I checked against the report: baseline ctest 99/99 (the 11 "Not Run" in the first base run
  are the EXCLUDE_FROM_ALL targets before the by-name build - disclosed); per-merge ctest 101/101,
  101/101, 105/105, 105/105, 105/105, 105/105; final 105/105. Serve run1 2367/1F (the 4.1 gap,
  test_engine_known_keys_pin_the_schema) / run2 2367 OK/24 skip. Tools run1 3449/13F+2E / run2
  3449/5F+2E = 3409 ok, the documented set one for one (glm_oracle+shards ref/ importers, api_doc,
  rename_upstream x2, repo_tidy's 14 records, the setup_ling ZFS-mtime flake - 0-line diff vs base).
  The "FAIL: the on arm's mean KL" line in the tools log is a ds4_w4a8_kl stdout diagnostic, not a
  unittest failure header (the run-2 count is 5F+2E).

## Rules checked

Rules checked: none touched. This is an integration/merge review; no SPEC rule's behaviour changed.
(plans/arch-next/SPEC-saguaro.md is not in this worktree; the only rule-shaped change in the diff is
spec.lock's PLAT-3 line, the p9a branch's own rule-to-test mapping - finding N3.)

## GPU work owed to the manager (none run here)

Carried from report section 6, unchanged by this review: the merged tree's CUDA + HIP gfx906 builds
(the engine TUs - generate.cpp, the p5-ranks transport, the p4 moves, binding_selftest.cpp, fix 4.1's
header - are host-compiler/unit-verified only here, generate.cpp not being in the CPU-only build);
the top-level Ninja + `ninja -n saguaro-qfn` over the real tree (third_party/llama.cpp absent); the
engine's CPU-only test seats on an engine build (settings_file_test, group_policy/registry/
draft_glue/batch_groups, window_plan); and the card-side items the branch reports carry (rank
behaviour under load, wire-3 pause frames end to end, the p3-pause-engine CB2 items).