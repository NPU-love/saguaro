# REPORT-int-14c — the next 1.4 line merge: P2.5 / P5 / P6 / P8 / P11 branches onto int-14b

Branch `saguaro/q1-int-14c`, base `8136ddd990` (the int-14b tip). Every step of `PLAN-int-14c.md` is
carried out and committed; the working tree is clean. CPU-only throughout — no GPU, no engine build,
no `nvidia-smi`. This file is force-added past the shared `info/exclude` that names `REPORT-*.md`,
the house way.

## Summary

- **Merged: 7 branches** (one `--no-ff` merge each), in the plan's order. **Skipped: none** — the
  plan's two exclusions (p6-delete-names, int-p3b) were left out as it says.
- The run took over from an interrupted first attempt that had committed the first five merges
  (all five in a 12-second burst, 12:48:44–56, with none of the plan's per-merge configure + build
  + ctest done or recorded). This run verified each of those five merge commits by checking it out
  and running the plan's build + ctest (all PASS), found and repaired two gaps the first run left,
  then merged the remaining two branches the same way.
- **Two integration fixes** (`3dee4c30e8`'s completion re-merge is a merge, not a fix; the fixes
  proper are `0e35d12cdf` and the CHANGELOG resolution inside `b6e3fb10c7`); **no test was weakened.**
- **Final tree `d35aee3a7c`:** ctest **89/89**, serve suite **2158 tests** with only the plan's two
  known flaky errors (both OK on the once-rerun), tools suite **3361 tests** with only the
  documented pre-existing set + 3 documented load flakes (all OK on alone reruns). All five
  generated-file checks rc 0.
- **MERGE-STATUS.md** (untracked, per the plan) carries the per-merge PASS/FAIL, the conflicts and
  how each was resolved.

## The per-merge record

Verification method for every merge below: `scratch/verify_merge.sh` — checkout the merge commit,
configure (first time only) `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
-DMAYA_NATIVE_EXPERTS=OFF` (the stock CPU flags, the same the int-14b run used), `ninja` the
default target, build the 11 `EXCLUDE_FROM_ALL` ctest targets by name, then
`CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest -j 8 --output-on-failure`. Logs:
`scratch/verify-<commit>.log`.

| # | branch | merge | review at tip | result | conflicts → resolution |
|---|--------|-------|---------------|--------|------------------------|
| 1 | `q1-int-p5a` | `0a36ebe2d7` | MERGE-WITH-NITS (`ad5fbaaaa5`) | PASS 87/87 | none. `ik2_convs_test` flaked once — pre-existing (below) |
| 2 | `q1-p5-fuzz-replay` | `037e709b33` | MERGE-WITH-NITS (`64862a991d`) | PASS 87/87 | none |
| 3 | `q1-p25-merge` | `202264d37e` | MERGE-WITH-NITS (`0db05d5ecf`) | PASS 89/89 (+2 binding tests) | `REVIEW-RESULT.md` modify/delete → deleted (house agent-file rule) |
| 4 | `q1-int-p6a` | `ef98d9e5d9` | — (stale merge, see below) | PASS 89/89, content incomplete | the run merged `f35f2fe5b5` (08:29), not the reviewed tip `3a4977c09b` (11:51): the branch's four integration fixes + report + review were missing. Completed by the re-merge below |
| 5 | `q1-p11-toolchain-check` | `760aea90da` | MERGE-WITH-NITS (`e839118786`) | PASS 89/89 | `REVIEW-RESULT.md` modify/delete → deleted (house agent-file rule) |
| 6 | `q1-int-p6a` (re-merge at the reviewed tip) | `3dee4c30e8` | MERGE-WITH-NITS (`3a4977c09b`) | PASS 89/89 | clean; `serve/test_starting.py` auto-merged (HEAD's errors-envelope hunks vs the branch's RealStart `SAGUARO_SERVER_LOG=0` hunk — different regions, both intents verified present); the other four files byte-identical to the branch tip; `REPORT-int-p6a.md` + `REVIEW-RESULT.md` dropped (house rule) |
| — | int-14c integration fix | `0e35d12cdf` | — | check_env_ban rc 0 | the env ban's one remaining new site, regenerated with `--write` (below) |
| 7 | `q1-p11-os-prep` | `b6e3fb10c7` | MERGE-WITH-NITS (`d25ec902ec`) | PASS 89/89 | `CHANGELOG.md` (the conflict the first run stopped on) + `REVIEW-RESULT.md` modify/delete → deleted; `FIX-REPORT.md` + `REPORT-p11-os-prep.md` dropped (house rule) |
| 8 | `q1-p8-img1` | `d35aee3a7c` | (no review commit on the branch; the tip carries its own report) | PASS 89/89 | clean; `REVIEW-RESULT.md` stays out (branch carried the base's copy unmodified, this line's deletion wins); `REPORT-p8-img1.md` dropped (house rule) |

The branch order is the plan's: int-p5a, p5-fuzz-replay, p25-merge, int-p6a, p11-toolchain-check,
p11-os-prep, p8-img1. The int-p6a re-merge (6) sits after the toolchain-check merge in wall-clock
order because that is when the gap was found; it conflicts with nothing the later merges touch
(its six commits touch `serve/test_starting.py`, `config/env_reads_allow.txt`,
`tools/saguaro/rename_rules.py`, `tools/test_cfg7_completeness.py`, `tools/test_gen_tuning_table.py`
and the two agent files — none of them a file the os-prep or img1 merges touch).

### The stale int-p6a merge (the first run's gap, repaired)

The reflog shows `saguaro/q1-int-p6a` at its reviewed tip `3a4977c09b` since 11:51:49, yet the
first run's merge `ef98d9e5d9` (12:48:55) took `f35f2fe5b5` (08:29:08) as second parent — the
other four merges each took their branch's actual tip. Missing from int-14c as a result: the
branch's four integration fixes — `780e7cab31` (RealStart keeps the server's own start lines out
of the engine log it watches, `SAGUARO_SERVER_LOG=0`), `2de085eb9d` (the env ban's moved calibrate
read allowlisted via `--write`, the planted fixture read assembled apart), `a1d073cd2d` (the
tuning-table pin's named exception), `c26f1f8a60` (the rename gate's quoted STRATA_FLAGS exception)
— plus the report and review. Two were owed to this tree already: `check_env_ban` failed rc 1 at
`760aea90da` on exactly the two sites `2de085eb9d` fixes. The re-merge `3dee4c30e8` brings exactly
those six commits (merge base `f35f2fe5b5`, so nothing else moves); the old merge commit stays in
history unamended.

### The env-ban integration fix (`0e35d12cdf`)

After the re-merge, `check_env_ban` still failed on one site: `serve/test_wire_fuzz.py:35` reads
`SAGUARO_WIRE_FUZZ_SECONDS` (the bounded-fuzz override the p5-fuzz-replay branch's report
designed) and the branch introduced it without regenerating the allowlist — its own tip carried the
failure too (the lint's tool and the file are byte-identical to base, the allowlist carried no such
pair). `check_env_ban.py --write` adds exactly the one pair (2262 → 2263 pairs, 3115 → 3116 read
sites, nothing removed, no stale pair — the moved calibrate pair arrived with the re-merge); a
test-harness bound override is the allowlist's reviewed-exception shape, the `serve/test_*` knobs
beside it the precedent. rc 0 after.

### The CHANGELOG conflict (the first run's recorded conflict, resolved)

Both this line (the toolchain-check merge's D-014 bullet) and the os-prep branch add a
`### Saguaro 1.4 beta (unreleased)` section between the Credits bullet and the 1.3.10 section.
Resolved keeping both sides' intent: the one section now carries all three bullets — the toolchain
check first (this line's earlier merge), then the branch's OS-preparation and Windows clang-cl
bullets, byte-for-byte as each branch wrote them. `saguaro.py` auto-merged: the toolchain hunks
(`CUDA_HOME` scan, `mixed_toolchain_note`) and the branch's os-prep hunks (the `os_prep as OP`
import, `setup_prev_for`, the `_set_up` and `--check` call sites) touch different regions — both
verified present in the merge result.

## House conventions applied

- One `--no-ff` merge per branch; the branch agent working files (`REPORT-<branch>.md`,
  `REVIEW-RESULT.md`, `FIX-REPORT.md`) kept out of the tree at merge time (`git rm -f`) — as in
  the p25-merge and toolchain-check merges of the first run, and as the int-p6a branch's own
  scripted merges did. Their records ride in the branch commits and in this report.
- Merge breakage fixed in separate `int-14c integration fix:` commits (one here; the CHANGELOG
  resolution lives inside its merge commit, the re-merge is a merge).
- Generated files regenerated with their tools, never hand-merged: `config/env_reads_allow.txt`
  via `check_env_ban.py --write` (the only one that needed it). Verified in sync at the final
  tree: `gen_env_switch_table.py --check` rc 0 (`serve/env_switches.py`), `check_env_ban.py` rc 0,
  `tools/wire/gen.py --check` rc 0 (46 messages, sha256:2c352d63… unchanged),
  `gen_settings_doc.py --check` rc 0 (`docs/SETTINGS.md`), `gen_tuning_table.py --check` rc 0
  (`tuning_table_generated.hpp`).
- `serve/qfn_engine.py` never edited by hand: 0-line diff over the whole run (no merge touched it,
  no fix touched it; the generator route stayed inapplicable — the file declares itself the source
  in this tree).

## Test results (final tree `d35aee3a7c`)

Build/test environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5),
`TMPDIR=$PWD/scratch` (ZFS), `scratch/build` configured `-G Ninja -DCMAKE_BUILD_TYPE=Release
-DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (no `third_party/llama.cpp`, no CUDA toolkit —
the stock CPU flags).

- **ctest, per merge** (the plan's after-each-merge step): 87/87, 87/87, 89/89, 89/89, 89/89 for
  merges 1–5; 89/89 for the re-merge, os-prep and img1 merges. The 11 `EXCLUDE_FROM_ALL` test
  targets built by name each round. Every run's log: `scratch/verify-<commit>.log`.
- **serve suite** (`unittest discover -s serve -p test_*.py -t .`): **Ran 2158 tests, errors=2,
  skipped=24** (1095 s). The two errors are the plan's known flaky pair —
  `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` and
  `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`,
  both real-start subprocess timeouts (the int-140b2 documented pair) — **each rerun once alone: OK**.
  Up from int-14b's 2065: the new serve modules (wire fuzz/replay, img1, preprocess, …).
- **tools suite** (`unittest discover -s tools -p test_*.py`): **Ran 3361 tests, failures=7,
  errors=2, skipped=33** (967 s). Triage: the 2 errors + 5 failures are the documented
  pre-existing set (next section); the other 3 — `test_p40_sweep_disk.test_ctrl_c_trap_removes_every_session_folder`,
  `test_setup_tui.test_ctrl_c_twice_stops_the_setup_and_the_running_command`,
  `test_setup_tui.test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it` —
  are the load flakes the int-p6a run documented (a loaded box's Ctrl+C/timing races), **each
  rerun alone: OK**. Up from int-14b's 3135: `test_toolchain_check` (11), `test_os_prep` (46),
  the wire C++ fuzz/replay tools modules, `test_vmm_remap_bench` (23), the p6 settings modules, …
- The ZFS-mtime flaky pair (`test_setup_ling.test_model_step_checks_the_sha256`,
  `test_setup_hy4.test_files_in_place_are_checked_not_downloaded`) passed in this full run.

## Pre-existing / environmental failures (unchanged from the base, verified not caused by any merge)

The set is the one REPORT-int-14b lists; each was verified against base `8136ddd990` there, and
none of the flagged files is touched by any commit of this run beyond the merges' own content:

1. **`test_glm_oracle` (ERROR)** — `No module named 'glm'`: `ref/` is gitignored and absent from
   this worktree. Environmental.
2. **`test_shards` (ERROR)** — `No module named 'load'`: same `ref/` cause. Environmental.
3. **`test_api_doc.test_no_unmapped_route_families`** — `POST /slots/` unmapped; documented
   pre-existing in `6b701805b0`'s own message.
4. **`test_rename_upstream` (2 tests)** — the rename residue (17 files at base + 4 from int-14a +
   the p6 era's additions); the fix is exception-list entries, a design call left for the manager.
   The int-p6a fix `c26f1f8a60` (merged here via the re-merge) took the calibrate driver test's
   quoted STRATA_FLAGS constant off the lists, as its review recorded.
5. **`test_repo_tidy.test_no_task_files_tracked`** — `docs/REVIEW-LINT.md` matches the test's
   `REVIEW-*.md` regex; a design call (rename the doc or exempt `docs/`), left for the manager.
6. **The ZFS-mtime flaky pair** (passed this run; `sha256_checked`'s `(size, mtime_ns)` book on
   ZFS) — unchanged, left for the manager as a product design call.

Plus this run's own finding, pre-existing and not fixed here:

7. **`ik2_convs_test` (ctest, ~10% flake)** — failed once during merge 1's verification
   (`Assertion !lines.has("not saved")`, the cap-real block) and passed on the rerun (87/87);
   ~1/10 alone over 10 runs. Not caused by any merge: the merge touches no ik2 file, and
   `src/ik2`, `include/maya/core` and `tests/ik2_convs_test.cpp` are byte-identical between base
   and merge 1. The test's own comments document its ZFS sensitivity ("on ZFS the blocks arrive
   late"). Left as is; a hardening pass is the manager's call.

No test was weakened to pass. The one fix commit (`0e35d12cdf`) is an allowlist regeneration that
restores the lint's reviewed-exception state; none touches a test's assertions.

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

- **The engine was not compiled.** The merged tree's full CUDA build and HIP gfx906 build are owed
  (they were owed at int-14b and ride unchanged; the P5/P6/P8/P11 content this run merged carries
  engine-side changes only through p25-merge's `runtime/mem` binding core and the bench's adopted
  selftest, whose card builds and CB0 runs REPORT-p25-merge.md lists).
- **p5a (wire schema/handshake/errors-envelope/rank-counters):** the handshake engine CUDA+HIP
  builds with P5 item 3; the rank-counters' card-side `/metrics` end-to-end (optional).
- **p5-fuzz-replay:** none from this plan (CPU-only by its framing); the clang libFuzzer entry's
  first real run (N5, tooling not GPU).
- **p25-merge:** the bench's card builds with the adopted commands (the first real nvcc/hipcc
  compile of `binding_selftest_core.hpp` + `vmm.cpp`), CB0's card runs incl. `--selftest` per
  backend, the on-card load-line smoke + multi-device pin/fail-fast, the post-CB0
  `kRemapVerdictTable` fill + fake-test pin update — REPORT-p25-merge.md's five items.
- **int-p6a:** none new (the P6 diff carries no GPU code, per its review); its owed items ride.
- **p11-toolchain-check:** the real mixed-box line + build, the Pascal-only-13 stop on a real
  scan, the HIP ok line on real ROCm 7, D-014's card tests.
- **p11-os-prep:** the OS-side readers owed to real machines (the Windows ctypes token walk +
  vswhere component id/path, the Mac sysctl reading, the Linux under-unit detection end-to-end on
  a service host); O1's confirmation of the three shared hosts' configs or memlock.
- **p8-img1:** none from this step (CPU-only); the card vision suites stay owed to each family's
  P7 port.
- **p6-delete-names (not merged, per the plan):** its GLM card check is owed — the plan's reason
  for leaving it out.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only builds
  and tests.
- **Worktree containment:** every read/write stayed inside the worktree; no path outside it was
  read, listed or written; no `cd`, no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`.
- **Relative paths** only (except `/opt/llm/saguaro/.venv/bin/python`); temp files, logs and the
  build under `scratch/` (gitignored).
- **Committed after each step;** `git add` named paths only — never `git add -A`. No
  `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand** — 0-line diff over the whole run.
- **Only the test modules the plan names, one at a time:** ctest after each merge, the serve suite,
  the tools suite, in sequence; the named flaky reruns alone.
- **No test weakened** to pass; the design-call items (rename exception list, repo-tidy regex,
  ZFS-mtime trust, the ik2 flake's hardening) left and written here, per the plan.
- **No sub-agents, no questions asked** (unattended).

## Notes for the manager

- The first run's five merge commits are verified as they stand; the stale int-p6a merge
  (`ef98d9e5d9`) is left in history, completed by the re-merge `3dee4c30e8` — no rewrite. If the
  manager wants the history to read as one clean merge, that is a rewrite call, not made here.
- The CHANGELOG's 1.4 beta section is now one section with three bullets (toolchain, OS prep,
  Windows clang-cl); at release time the section's shape is a wording call.
- `MERGE-STATUS.md` and `.merge-rc` are left untracked, per the plan and the int-p6a precedent.
- The pre-existing tools failures (6 deterministic + the two flake classes) are unchanged from the
  base and are listed above with their evidence; they are not regressions of this integration.
- The `ik2_convs_test` ZFS flake is new to this run's record (it did not surface in int-14b's
  87/87); the evidence above shows it is environmental, not a merge regression.