# REPORT-int-p5b — P5 merge: engine client, ranks, legacy driver, wire-3 paused/resumed onto int-14c

Branch `saguaro/q1-int-p5b`, base `refs/heads/saguaro/q1-int-14c` = `3e8b7b5176`. Every step of
`PLAN-int-p5b.md` is carried out; the working tree is clean (only the plan's two untracked files,
`MERGE-STATUS.md` and the interrupted first attempt's `.merge-rc`, remain). CPU-only throughout —
no GPU, no engine build, no `nvidia-smi`. This file is force-added past the shared `info/exclude`
that names `REPORT-*.md` (line 1729), the house way.

## Summary

- **All four branches merged** (one `--no-ff` merge each), in the plan's order. **Skipped: none.**
  The first three merges (`94e4008f28` engine-client, `cee47cd4a3` ranks, `9c635b9933`
  legacy-driver) were committed by an interrupted earlier attempt of this run (recorded in
  `MERGE-STATUS.md`, conflicts listed there for that attempt); this session re-ran the fourth
  merge, resolved its conflicts, ran the full CPU verification on the merged tree, and made the
  three integration fixes the verification turned up.
- **Final tree `488d6b03a4`:** ctest **89/89**, serve suite **2286 tests, OK** (skipped=24,
  clean — the plan's two known flaky serve tests passed, so no rerun was owed), tools suite
  **3361 tests** with only the documented pre-existing set + the documented ZFS flake. All five
  generated-file checks rc 0. **No test was weakened**; every expectation update pins a deliberate
  new shape (listed below).
- All four branch tips and the base are ancestors of the tip (`git merge-base --is-ancestor`, all
  OK); no history rewrite.

## The merge record

| # | branch | merge | review at tip | conflicts → resolution |
|---|--------|-------|---------------|------------------------|
| 1 | `q1-p5-engine-client` | `94e4008f28` | (branch tip carries its report; the FIX-FIRST round `718bbbdb75` was answered by the branch's later commits) | none this session — committed by the interrupted first attempt |
| 2 | `q1-p5-ranks` | `cee47cd4a3` | MERGE-WITH-NITS (`c839a832e6`) | none this session — committed by the interrupted first attempt |
| 3 | `q1-p5-legacy-driver` | `9c635b9933` | MERGE-WITH-NITS (`1aa11ef4a2`) | none this session — committed by the interrupted first attempt |
| 4 | `q1-p5-drop-line-protocol` | `7879d9559b` | MERGE-WITH-NITS (`899e8bca18`) | `docs/WIRE.md`, `runtime/wire/wire_gen.hpp`, `serve/wire/wire_gen.py` (content) → **regenerated with `tools/wire/gen.py`** from the auto-merged `wire/schema.toml`, never hand-merged (gen.py --check green: 49 messages, sha256:bbd006df…); `wire_gen.cpp` auto-merged and verified by the same --check; `REVIEW-RESULT.md` modify/delete → kept deleted per house state (the review record rides in the branch commit `899e8bca18`), as in int-14c's p25-merge/toolchain-check merges |

The first attempt had aborted merge 4 on those conflicts and left `.merge-rc` (exit 3); this
session re-ran it and carried it through.

## The three integration fixes (the plan's generated-files rule and the int-14c precedent)

None touches a test's assertions to make a wrong answer pass; each names a deliberate, reviewed
change one branch made that its own verification did not cover.

1. **`a33c72d3dd` — `config/env_reads_allow.txt` regenerated** with `tools/check_env_ban.py
   --write` (generated file, never hand-merged). q1-p5-ranks added `serve/ranks.py`'s
   `idle_grace_s()` and its test reading the pre-existing `SAGUARO_PRIORITY_IDLE_S`, leaving
   `check_env_ban` rc 1 on the two new (file, env) pairs — the branch tip failed the same way.
   Exactly the two pairs added (2263 → 2265 pairs, 3117 → 3119 read sites), nothing removed;
   rc 0 after. The int-14c `0e35d12cdf` precedent.
2. **`27d7949794` — the serve suite's three cross-branch gaps:**
   - `wire/fixtures/replay-exchange.frames` **re-recorded** with `tools/wire/record_replay.py`
     (the recorder's documented fix — "a schema change moves the fixture … the fix is a re-
     record"): the hello frames carry the codec's PROTO/SCHEMA_HASH and the merged schema moved
     the hash 2c352d63… → bbd006df… (46 → 49 messages), so `serve.test_wire_replay`'s five
     tests failed on the stale golden. The drop-line-protocol review's O1 ("no stale reference
     remains") missed the binary fixture. --check green after (527 bytes, 4 frames).
   - `serve/test_server.py` KeyPriority's two expected-entry dicts gain `"max_rank": None`:
     q1-p5-ranks made `key_entries` return `{key, priority, max_priority, max_rank, name}`
     (P5 item 4's principal ceiling, D-035) and pinned the new behaviour in
     `serve/test_rank_server.py`, but left this test's pre-P5 expectations behind — the branch
     tip failed them too.
   - `serve/test_legacy_driver.py` `test_paused_and_resumed_are_absent`: its
     `assertNotIn(paused/resumed, wire.BY_NAME)` premise died with q1-p5-drop-line-protocol
     (P5 item 10 added kinds 71-73). The pin is kept and strengthened: BPAUSE/BRESUME still map
     to nothing, BWAIT joins, and the driver's emitted event vocabulary over every legacy line
     it can map is asserted clear of `paused`/`resumed`/`bwait` — the legacy engines still have
     no lifecycle, which is the test's actual point.
3. **`488d6b03a4` — the tools suite's two rank-branch gaps + one stale C++ initializer:**
   - `config/settings.toml` gains `[settings.rank_ceiling]` (int 0-9, default 5, env false,
     rule "SCHED-4, D-035") and `tools/test_cfg7_completeness.py`'s KEY_PINS pins the
     `rank_ceiling` read at `serve/server.py:1404` keyed to it — the CFG-7 completeness scan
     exists to force exactly this, and the branch grew the run-config read without the pin or
     the schema entry (the branch tip failed both cfg7 tests). `tools/test_settings_schema.py`'s
     COMPLETE_KEYS and EXPECTED_DEFAULTS gain `rank_ceiling` to track the deliberate schema
     extension; `docs/SETTINGS.md` regenerated with `tools/gen_settings_doc.py` (80 keys).
   - `runtime/wire/tests/wire_gen_test.cpp:173`'s aggregate `Bgen{...}` gains the sampling slot:
     the schema's bgen gained the optional `rank` field (P5 item 4), so the regenerated five-
     field struct broke the pre-P5 four-field initializer's compile (the field-assignment sites
     were already fine). Same round-trip bytes' shape, nothing removed.

`serve/qfn_engine.py` was **not edited by hand** at any point — the engine-client and ranks
merges brought their branch-committed diffs (+285/-202 over base) through the merges themselves;
the generator route (`engines/qfn/serve` + `tools/saguaro/extract_qfn_engine.py`) stays
inapplicable in this tree (deleted at ancestor `3b064de7d9`; the file declares itself the source),
as every branch's own review recorded.

## Generated-file checks (final tree, all rc 0)

- `tools/wire/gen.py --check` — green, 49 messages, sha256:bbd006df…
- `tools/gen_env_switch_table.py --check` (`serve/env_switches.py`) — rc 0
- `tools/check_env_ban.py` — rc 0 after fix 1 (3119 reads, 2265 pairs)
- `tools/gen_settings_doc.py --check` (`docs/SETTINGS.md`) — rc 0 after fix 3 (80 keys)
- `tools/gen_tuning_table.py --check` (`tuning_table_generated.hpp`) — rc 0
- `tools/wire/record_replay.py --check` — in sync after fix 2

## Test results (final tree `488d6b03a4`)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch`,
`CUDA_VISIBLE_DEVICES=` (empty) on every run, `scratch/build` configured `-G Ninja
-DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the stock CPU
flags, the int-14c method), the default target + the 11 `EXCLUDE_FROM_ALL` ctest targets built
by name. Logs: `scratch/verify-*.log`, `scratch/serve-suite*.log`, `scratch/tools-suite*.log`.

- **ctest**: 89/89 PASS (`scratch/verify-a33c72d3dd.log` and, after the fixes, re-confirmed
  `scratch/verify-final.log`). `ik2_convs_test` (int-14c's ~10% ZFS flake) passed both times.
- **serve suite** (`unittest discover -s serve -p test_*.py -t .`): first run 2286 tests with
  the 8 cross-branch gaps above (all three fixed in `27d7949794`); **final run: Ran 2286, OK,
  skipped=24** — clean. The plan's two known flaky tests
  (`test_load_crash…crash_page`, `test_starting…last_config`) passed in the final run, so the
  plan's once-rerun was not owed. Up from int-14c's 2158: the legacy driver's 34, engine
  client's 32, the ranks modules, etc.
- **tools suite** (`unittest discover -s tools -p test_*.py`): first run 3361 with the gaps
  above plus the documented set; **final run: Ran 3361, failures=5, errors=2, skipped=33** —
  exactly the documented pre-existing set, triaged:
  1. `test_glm_oracle` (ERROR) — `No module named 'glm'`, `ref/` gitignored/absent. Environmental.
  2. `test_shards` (ERROR) — same cause.
  3. `test_api_doc.test_no_unmapped_route_families` — documented pre-existing (`6b701805b0`).
  4. `test_rename_upstream` (2) — the rename residue; the exception-list fix is a design call
     left for the manager (int-14c item 4).
  5. `test_repo_tidy.test_no_task_files_tracked` — `docs/REVIEW-LINT.md` vs the regex; design
     call left for the manager (int-14c item 5).
  6. `test_setup_ling.test_model_step_checks_the_sha256` — the documented ZFS-mtime flake
     (`sha256_checked`'s `(size, mtime_ns)` book). It failed in-suite and again on an alone
     rerun this run (int-14c's full run passed it); `tools/test_setup_ling.py` and `saguaro.py`
     are **0-line diff vs base int-14c**, so it is environmental, not a merge regression.
- Modules re-run alone after each fix (one at a time, CPU-only): serve.test_wire_replay 6 OK,
  serve.test_legacy_driver 34 OK, serve.test_server 248 OK, tools.test_wire_cpp_replay 1 OK,
  tools.test_cfg7_completeness 15 OK, tools.test_settings_schema 43 OK, tools.test_wire_cpp_codec
  1 OK, tools.test_gen_settings_doc OK, tools.test_setup_ling 38 (the one flake above).

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

- **The merged tree's full CUDA build and HIP gfx906 build** — owed since int-14b/int-14c, and
  this run's merges add engine-side C++ that has only had `-fsyntax-only`/unit-level verification
  on its branches: q1-p5-ranks' `engines/qfn/src/program/generate.cpp` (the rank=N transport,
  step 3), `engines/qfn/src/spec/controller.cpp` (split_by_rank) and `window_plan.hpp` (SCHED-6/8),
  the ranks branch's own review having verified only the two testable units.
- **q1-p5-engine-client / q1-p5-drop-line-protocol:** the QFN engine's wire-3 paused/
  resumed/bwait emission (kinds 71-73) with its CUDA+HIP builds, and the frame mode's live
  end-to-end — no engine speaks wire 3 in this tree yet; both listed by the branch reviews.
- **q1-p5-ranks:** the rank key's landing on card, the card-side rank behaviour under real load
  (share under contention, the mid-decode pause's interaction with takeover/BIELD), the
  card-side `/metrics` end-to-end (optional), and the migration's P5 exit items.
- **q1-p5-legacy-driver:** none owed by its plan (CPU-only); the optional card-side check
  (LegacyDriver over a real engine beside StrataEngine) listed by its report.

## Open questions for the manager

- **The ZFS-mtime flake is biting harder** (`test_setup_ling` now failing on rerun too; the
  int-14c run passed it): the `(size, mtime_ns)` trust in `sha256_checked` remains a product
  design call, unchanged.
- **q1-p5-ranks O1:** SCHED-6's prompt-read-slices clause is not wired (the branch read it as
  outside its item's scope) — the manager's scope call, carried by the branch review.
- **q1-p5-drop-line-protocol O2:** the field spellings (`resumed.paused_ms` vs ARCH's
  `resumed{ms}`, `bwait` vs `queued{pos,reason}`) are a disclosed design choice on a fresh
  stable band — a rename now is cheap, kinds are stable.
- **q1-p5-drop-line-protocol N1:** the C++ round-trip test does not exercise kinds 71-73 (the
  Python half does); cheap to close with the engine-side wire 3.
- **The legacy driver is not yet wired into `server.py`** (its review's N2): the engines keep
  running on their current protocol; the seam is the step after EngineClient's wiring lands, and
  it should reconcile the two `EngineGone` definitions and `sampling_keys`'s core-subset shape
  (N3).
- **The fate of `saguaro/q1-p3-line-protocol`**: its driver half should land as a frame-mode
  consumer of kinds 71-73 if it ever merges.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only
  builds and tests; `CUDA_VISIBLE_DEVICES=` empty on every test run.
- **Worktree containment:** every read/write stayed inside the worktree (the build and all logs
  under `scratch/`, gitignored); the one path outside is `/opt/llm/saguaro/.venv/bin/python`.
- **Relative paths** only; no `cd`, no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Committed after each step;** `git add` named paths only — never `git add -A`. No
  `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **Generated files regenerated with their tools, never hand-merged:** the wire codecs +
  `docs/WIRE.md` via `tools/wire/gen.py`, `config/env_reads_allow.txt` via
  `check_env_ban.py --write`, `docs/SETTINGS.md` via `gen_settings_doc.py`, the replay fixture
  via `record_replay.py`.
- **`serve/qfn_engine.py` never edited by hand.**
- **Only the test modules the plan names, one at a time:** ctest, the serve suite, the tools
  suite, in sequence; the affected modules alone after each fix; the named flaky reruns owed
  only on failure (none this run).
- **No test weakened** to pass; the design-call items (rename exception list, repo-tidy regex,
  ZFS-mtime trust, the ik2 flake's hardening) left and written here.
- **No sub-agents, no questions asked** (unattended).

## Notes for the manager

- The first three merges are the interrupted attempt's commits, verified here as they stand
  (the full verification ran on the merged tree, per this plan's wording); merge 4 and the three
  fix commits are this session's. No rewrite.
- `MERGE-STATUS.md` (updated: all four merged) and `.merge-rc` are left untracked, per the plan.
- The pre-existing tools failures (5 deterministic + the ZFS flake) are unchanged from the base
  and listed above with their evidence; they are not regressions of this integration.