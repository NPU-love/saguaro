# REVIEW-RESULT - int-p5b (P5 merge: engine client, ranks, legacy driver, wire-3 paused/resumed onto int-14c)

MERGE

Read-only review of `git diff 3e8b7b5176960ff6710d7672a40cd6d36ea4d447..HEAD` (base int-14c, tip
`b70a4af776`; 35 files, +4601/-271) against PLAN-int-p5b.md and REPORT-int-p5b.md. Every claim below
I re-verified myself in this worktree (commands, logs under `scratch/`, gitignored); nothing taken on
the report's word alone.

## What the diff is

Four `--no-ff` merge commits carrying the four P5 branches (verified: each is a real merge with the
expected parents - `94e4008f28` engine-client, `cee47cd4a3` ranks, `9c635b9933` legacy-driver,
`7879d9559b` drop-line-protocol; all four branch tips and the base are ancestors of HEAD,
`git merge-base --is-ancestor` all OK; no history rewrite), plus three integration fixes
(`a33c72d3dd`, `27d7949794`, `488d6b03a4`) and the report (`b70a4af776`). The branch content itself
was reviewed on each branch and those reviews ride in the history (engine-client re-review
`a8b29c9a0f` MERGE; ranks round 2 `c839a832e6` MERGE-WITH-NITS; legacy-driver `1aa11ef4a2`
MERGE-WITH-NITS; drop-line `899e8bca18` MERGE-WITH-NITS). The new content this branch adds is the
merge resolutions and the three fixes - reviewed line by line below.

## Findings

### Blocking

None. No correctness bug found in the merge resolutions or the three fixes; no plan item missing;
no test weakened (the three test-shape updates each track a deliberate, already-reviewed change and
two of them strengthen - see "Tests" below).

### Nits / observations (non-blocking)

- O1 (disclosed, verified): the first three merges are the interrupted first attempt's commits.
  They are real merge commits with correct parents and the full verification ran on the merged tree
  per the plan's wording; the report discloses this and MERGE-STATUS.md records the attempt's
  conflicts. No rewrite, no re-do owed.
- O2 (disclosed, verified): merge 4's `REVIEW-RESULT.md` modify/delete conflict kept deleted per
  house state (the base `3e8b7b5` has no REVIEW-RESULT.md - `git cat-file -e` rc 1; the int-14c
  merges set that state). The review records are not lost: `899e8bca18` and the other branch
  reviews are ancestors of HEAD and reachable. Matches the precedent the report names.
- O3 (environmental, re-confirmed): the tools suite's `test_setup_ling.test_model_step_checks_the_sha256`
  ZFS-mtime flake failed again in my run; `tools/test_setup_ling.py` and `tools/saguaro.py` are a
  0-line diff vs base (verified), so it is not a merge regression. The design call stays the
  manager's, as the report lists it.
- O4 (carried, manager's scope call, per the branch reviews): ranks O1 - SCHED-6's prompt-read-slices
  clause unwired; drop-line O2 - the field spellings (`resumed.paused_ms`, `bwait`) on a fresh
  stable band; drop-line N1 - the C++ round trip still does not exercise kinds 71-73 (the Python
  half does; `runtime/wire/tests/wire_gen_test.cpp` untouched in substance by this branch); the
  legacy driver not yet wired into `serve/server.py` (verified: `grep legacy_driver serve/server.py`
  empty - the driver is a standalone addition, existing behaviour untouched); the fate of
  `saguaro/q1-p3-line-protocol`.
- O5 (cosmetic): `.merge-rc` (the interrupted attempt's exit code) is left untracked beside
  MERGE-STATUS.md; the plan names only MERGE-STATUS.md. Harmless; the manager may delete it.

## Checks (the brief's list, each verified in this worktree)

- **Merge structure / generated files**: all six generator checks rc 0 on HEAD -
  `tools/wire/gen.py --check` (49 messages, sha256:bbd006df6d2c... - matches the report; the merged
  schema carries kinds 71/72/73 at `wire/schema.toml:1117-1152` and the `rank` field, 8 mentions),
  `tools/check_env_ban.py`, `tools/gen_settings_doc.py --check`, `tools/gen_env_switch_table.py --check`,
  `tools/wire/record_replay.py --check`, `tools/gen_tuning_table.py --check`. The merge-4 codec
  conflicts were regenerated, not hand-merged (the --check green proves the codecs match the
  auto-merged `wire/schema.toml`); `config/env_reads_allow.txt` was regenerated with
  `check_env_ban.py --write` (`a33c72d3dd`: exactly the two new (file, env) pairs at
  `config/env_reads_allow.txt:938` and the test_qfn_rank_sched pair, nothing removed);
  `docs/SETTINGS.md` regenerated (`488d6b03a4`, `--check` green); the replay fixture re-recorded
  with `tools/wire/record_replay.py` (`27d7949794`, `--check` green) - the documented fix for a
  schema-hash move, the hello frames carrying PROTO/SCHEMA_HASH. `serve/env_switches.py` unchanged
  and `--check` green.
- **serve/qfn_engine.py**: not touched by any integration commit (`git log 9c635b9933..HEAD --no-merges`
  over the fixes: empty); its diff vs base is exactly the branches' reviewed content. The generator
  route stays inapplicable in this tree: `tools/saguaro/extract_qfn_engine.py` and `engines/qfn/serve`
  absent (verified), the file self-declares the source at `serve/qfn_engine.py:4`.
- **Feature OFF unchanged**: the branch reviews established it and the merges add nothing on the
  live path - ranks' ordering gate off with all-default waiters and no rank key at 5/None/bool
  (pinned by the branch's tests, which pass); engine-client's move is behaviour-identical for the
  text path (re-review `a8b29c9a0f`); drop-line's schema is additive (kinds 71-73, no engine emits
  them; `FE_PAUSE` off by default); the legacy driver is not imported by `serve/server.py` (verified
  above), so today's engines run exactly as before. The one cross-branch behaviour change - the
  schema hash - only affects wire-3 hello frames, and no engine speaks wire 3 in this tree.
- **Locks / threads / stdout**: the three fixes add no lock, thread, print or I/O - they touch a
  generated allow-list, two test files, a binary fixture, a settings schema entry, two tools tests,
  a doc and one C++ test initializer. The branch-level lock safety (slot_cv a Condition over an
  RLock, `_client_lock` class-level with a lock-free fast path, the daemon reader) was verified by
  the branch reviews and their tests pass here.
- **Tests really exercise the change**: `controller_test` (with the rank weights and
  `split_by_rank` pins, `engines/qfn/src/spec/controller.cpp:57-65`) passes inside ctest (#74).
  `window_plan_test` is not registered in this build's ctest, so I built it myself with the host
  g++ (the branches' method: the test plus the four `strata_spec` sources) and ran it:
  `window_plan_test: all passed`, including `rank_share` and `rank0_idle`
  (`engines/qfn/tests/program/window_plan_test.cpp:233,256,309-310`). `wire_gen_test.cpp` is
  compiled and run by `tools/test_wire_cpp_codec.py` (host compiler, `-Werror`), which passed in my
  tools run - so the `Bgen{3, 64, std::nullopt, std::nullopt, {9, 8}}` initializer at
  `runtime/wire/tests/wire_gen_test.cpp:173` matches the regenerated struct's field order
  (`runtime/wire/wire_gen.hpp:132-137`: slot, max_new, rank, sampling, tokens) - a compile fix for
  the deliberate `rank` field, round-trip bytes' shape unchanged.
- **No test weakened** (the brief's FIX-FIRST trigger): the three test updates in `27d7949794` /
  `488d6b03a4` each track a deliberate change one branch made: `serve/test_server.py:2666-2682`'s
  expected entry dicts gain `"max_rank": None` (q1-p5-ranks made `key_entries` return it - the new
  behaviour is pinned as new in `serve/test_rank_server.py`; the dicts are still exact-equality);
  `serve/test_legacy_driver.py:138-150` replaces the `assertNotIn(paused/resumed, wire.BY_NAME)`
  premise (dead once drop-line added kinds 71-73) with a stronger pin - BPAUSE/BRESUME/BWAIT lines
  still map to nothing and the driver's whole emitted event vocabulary over every mappable legacy
  line is asserted clear of the lifecycle names; `tools/test_settings_schema.py` /
  `tools/test_cfg7_completeness.py:358` track the deliberate `rank_ceiling` schema addition
  (`config/settings.toml:584`). No assertion was loosened; two are stronger.
- **No secrets, no out-of-repo paths**: scanned every added line of the diff for key/secret
  patterns and home-directory paths - empty. The only absolute path in play is the run instruction's
  own `/opt/llm/saguaro/.venv/bin/python`. No SPEC/plan file is touched by the diff
  (`git diff --name-only -- ref plans` empty).
- **Tests re-run by me** (CPU only, one at a time, `TMPDIR=$PWD/scratch`, `CUDA_VISIBLE_DEVICES=`
  empty; logs `scratch/review-*.log`): incremental build rc 0 (`ninja: no work to do` - the build
  matches HEAD's C++ content); **ctest 89/89 passed**; **serve suite 2286 tests OK (skipped=24)** -
  the plan's two known flaky tests (`test_load_crash...crash_page`, `test_starting...last_config`)
  passed inside it, so the plan's once-rerun is not owed (it matched the coder's final run);
  **tools suite 3361 tests, failures=5, errors=2, skipped=33** - exactly the documented pre-existing
  set, re-triaged in my log: `test_glm_oracle` + `test_shards` (import errors, `ref/` absent),
  `test_api_doc.test_no_unmapped_route_families`, `test_rename_upstream` x2,
  `test_repo_tidy.test_no_task_files_tracked`, and the `test_setup_ling` ZFS-mtime flake (O3). None
  is a regression of this integration. Plus `window_plan_test` built and run by hand (above).

## Plan conformance

Every numbered item PLAN-int-p5b.md requires (the plan is one paragraph; its items are its clauses):

| # | Item (PLAN-int-p5b.md) | Status |
|---|------------------------|--------|
| 1 | Merge the four branches (engine-client, ranks, legacy-driver, drop-line-protocol) as real merge commits, none skipped | done (`94e4008f28`, `cee47cd4a3`, `9c635b9933`, `7879d9559b`; parents and ancestry verified, O1) |
| 2 | Generated files (wire codecs, serve/env_switches.py, config/env_reads_allow.txt) regenerated with their tools, never hand-merged | done (merge-4 conflicts regenerated via `tools/wire/gen.py`; `a33c72d3dd` env_reads_allow via `check_env_ban.py --write`; `27d7949794` replay fixture via `record_replay.py`; `488d6b03a4` docs/SETTINGS.md via `gen_settings_doc.py`; all six --check rc 0 re-verified on HEAD) |
| 3 | Full CPU verification: build + ctest + serve + tools suites on the merged tree | done and re-verified by me (build rc 0, ctest 89/89, serve 2286 OK, tools 3361 with only the documented set; `window_plan_test` built and run by hand) |
| 4 | Known flaky serve tests (test_load_crash...crash_page, test_starting...last_config) rerun once | done (conditional satisfied: both passed in the coder's final run and in my full re-run, so no rerun was owed) |
| 5 | MERGE-STATUS.md untracked | done (`git status`: `?? MERGE-STATUS.md`, not committed; `.merge-rc` also left untracked, O5) |

No required item is missing or deferred by the coder. The report's disclosures (the interrupted
attempt's first three merges, the force-added report past `info/exclude`, the REVIEW-RESULT.md
deletion) are all accurate against the tree and carry house precedent; none is a skipped plan item.

## GPU work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

As the report lists them, verified against the diff: the merged tree's full CUDA build and HIP
gfx906 build (this diff adds engine-side C++ - `generate.cpp`'s rank=N transport,
`controller.cpp`'s `split_by_rank`, `window_plan.hpp`'s SCHED-6/8 - that has only had host-compiler
and unit-level verification, mine included); the QFN engine's wire-3 paused/resumed/bwait emission
(kinds 71-73) with its builds and the frame mode's live end-to-end; the rank key's landing on card
and card-side rank behaviour under real load + `/metrics`; the migration's P5 exit items. The
legacy driver owes nothing (its plan is CPU-only).

Rules checked: none touched (the diff changes no SPEC file); the rules the merged content implements
are SCHED-4/5/6/7/8/10/11/12, DRAFT-2, OBS-3, ERR-12 (ref/SPEC-saguaro.md) and D-004/D-006/D-018/
D-032/D-035 (ref/DECISIONS.md); the brief's plans/arch-next/SPEC-saguaro.md path is absent from this
worktree; review_lint run on this file: OK.

REVIEW-RESULT.md the only file written and committed (named-path add); no code edited; no GPU, no
engine, no nvidia-smi; no path outside the worktree (temp binaries and logs under scratch/,
gitignored); no sub-agents; no questions asked; relative paths only; no cd .., no git stash, no
git add -A; no attribution lines.