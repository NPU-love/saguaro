# REVIEW-RESULT.md - build-stamp-1310: minimal build stamp + clean rebuild on mismatch (re-review after the fix round)

VERDICT: MERGE-WITH-NITS

This re-reviews `git diff aaf9e5805a68cb598fca0620db7a5a79ad56b708..HEAD` (12 commits, 20 files, +1733/-35) after
the previous round's FIX-FIRST (this file's prior content, commit `1cd84c1bab`) and the coder's fix commits
(`1291d90ce6`, `283d105638`, `f8dc981d2f`, `90575b58ae`, FIX-REPORT.md `3d4692ad37`). Every required plan item is
now DONE and verified; the four FIX-FIRST findings are fixed as claimed and the mechanism itself is sound. No
correctness bug found. The remaining items are nits (below) and one disclosed behaviour change + one design
question for the manager. Tests re-run here, one at a time, CPU only: `python3 -m unittest tools.test_build_stamp`
-> Ran 26, OK; `python3 -m unittest tools.test_update_cli` -> Ran 54, OK - both matching FIX-REPORT's counts.
Nothing was edited; REVIEW-RESULT.md is the only file written.

## Plan conformance (binding - every numbered item, done (commit) or missing)

| Item | State | Commit | Evidence |
|---|---|---|---|
| 1 - stamp: hash every input of each engine target (sources incl. headers and included .cu, CMake files, compile options/defines, toolkit version), compile into the binary, print on the first load line, show in /health, write build/<engine>.stamp | DONE | `805ee9eed5` | `tools/build_stamp.py` (the one hash, SHA-256/32 hex over format+target+tree+options, re-read this round); the five build paths compute + pass `-DSAGUARO_BUILD_STAMP` + write the record; the three CMakeLists take the cache var, empty -> "unknown" (CMakeLists.txt:24-36, engines/qfn/CMakeLists.txt:34-43, engines/qfn/metal/CMakeLists.txt:22-32); the ExternalProject passthrough CUDA + HIP (CMakeLists.txt:2832, 2866-2867); the seven mains print it as the first load line right after `install_fatal_trace()` - all seven verified this round to carry the line and already include <cstdio> (src/ds4/ds4_main.cpp:5295-5301, src/hy4, src/ik2, src/ling, src/mm3, src/program, engines/qfn/src/program/generate.cpp:3335-3342); /health's additive `engine_stamp` in both paths (serve/server.py:10247-10263, 11544-11547). QFN's driver-side line carries no stamp: `serve/qfn_engine.py` must not be hand-edited and the plan-named regeneration paths (`engines/qfn/serve/`, `tools/saguaro/extract_qfn_engine.py`) no longer exist at this base (deleted by `3b064de7d9`, verified an ancestor of the base) - disclosed in REPORT §5.4, covered by the engine's own C++ line + /health. Residual options-record gaps noted, not required: NIT 2 below. |
| 2 - --update: recompute the expected stamp; if the built engine's stamp differs (or is missing), rebuild from a CLEAN build dir (move aside, delete after success); matching stamp costs seconds; print which | DONE - all backends, and the missing case | `5c0dea0af6` + `1291d90ce6` | `engine_stamp_verdict` (saguaro.py:4086-4113) delegates the decision to `tools/build_stamp.verdict` (build_stamp.py:148-162) - the one function the bench guard also reads, so --update and the guard cannot disagree (previous NIT 1 resolved by the delegation, verified); `stamp_clean_rebuild` (saguaro.py:4116-4181): qfn's own build folder (build/qfn on CUDA, build-metal/qfn on Metal - `out = BUILD / "qfn"`, saguaro.py:3856, BUILD rebound per backend by select_build_backend:1439-1451, called in do_update at 4509 before the verdict) moved aside whole, built fresh, deleted on success, put back on failure; the shared-folder engines (top project, maya-metal, intel) rebuild with `--clean-first` - the `clean` parameter now exists on ALL five compile paths (compile_engine:3381, compile_engine_hip:3752, compile_engine_intel:2048, compile_engine_metal:3889); the Metal/Intel toolchain checks mirror refresh_engine's. do_update's branch (saguaro.py:4564-4571): current -> "up to date (build stamp ...)", no compile; rebuild -> stamp_clean_rebuild; unknown -> refresh_engine exactly as before. The M1 edge (a stamped program name at a file this version did not build) returns "unknown" via the shared `version_engine_targets()` map (saguaro.py:3979-3987, used by both the verdict at 4109 and refresh_engine at 4003) - the Mac's own-stamp ik2 engine keeps its `ik2_metal_build_step` path (its exe, BUILD/"ik2-metal"/..., is a different file from IK2_EXE, saguaro.py:14244-14245, verified). The no-MAYA-BUILD.json edge keeps the L2 "engine not checked" path: stamp_clean_rebuild returns refresh_engine's answer (saguaro.py:4127-4131), wired through do_update's `unchecked` (4569, consumed at 4649-4650). |
| 3 - keep 7aeacdff52's OBJECT_DEPENDS fix (cherry-pick if absent) | DONE | `d43dc771ec` | re-verified this round: the hunk at engines/qfn/CMakeLists.txt:3129-3138 is byte-identical to `7aeacdff52`'s (diffed); the base lacked it, so the cherry-pick was owed and landed. |
| 4 - CPU tests: touching any included .cu / header / CMake file changes the stamp; an unchanged tree keeps it; --update with a mismatching stamp chooses the clean rebuild (fake build dir); UPDATE 1 adds: changed tree after an incremental build -> --update chooses the clean rebuild | DONE | `74e041354d` + `1291d90ce6` | `tools/test_build_stamp.py`, 26 tests, all temp trees under scratch/; re-run here: 26 OK. Covers the included-.cu chain (the 7aeacdff52 class), header, CMake file, per-target isolation, the options record, missing parts skipped, the verdicts incl. the missing-record rebuild and the built-elsewhere unknown, the qfn aside-move/delete/restore on CUDA AND Metal, `--clean-first` for the top project, maya-metal and Intel, the no-build-info fallback, UPDATE 1's current->changed-tree->rebuild case (test_saguaro_verdict_current_and_rebuild), and the bench guard. The do_update wiring (previous NIT 4) is now pinned end to end: `test_a_mismatching_stamp_record_rebuilds_through_do_update` (test_update_cli.py) drives do_update with a differing and a matching record. |
| 5 - bench/card harness refuses arms if the engine stamp != the tree's expected stamp | DONE | `c3b950544f` | `stamp_guard(cfg)` (bench/card-1310/run_batch.py:209-237), called in main() at 1170 right after `SAGUARO_TEST_EXE` is set from `--exe` and before the claim; a differing OR MISSING stamp raises SystemExit naming engine, both stamps and the fix; an unstamped engine or no engine named returns; a matching stamp prints "engine stamp OK". `--dry-run` returns at 1155, before the guard (re-verified), so test_card1310's dry-run tests are unaffected. The guard reads the same `build_stamp.verdict` as --update. |
| UPDATE 1 (binding) - item 2 restated: mismatch ALWAYS rebuilds from a clean build dir, never incrementally; same stamp -> no build | DONE | `5c0dea0af6` + `1291d90ce6` | as item 2: no backend falls back to the incremental `refresh_engine` on a rebuild verdict any more (previous FIX-FIRST finding 1); `clean` reaches every compile path; the Metal/Intel clean paths are pinned by the three new CleanRebuildTest cases. |
| UPDATE 1 - the stamp's role is "which tree built this binary" (load line, /health, harness check) - say so in the docs; do not claim it proves every object is fresh | DONE | `283d105638` | one CHANGELOG.md bullet under "Saguaro 1.3.10 (unreleased)" (CHANGELOG.md:24-31) in UPDATE 1's own words: the role, the explicit "does NOT prove every object in the binary is fresh", the clean-rebuild rule, the harness refusal. No over-claim anywhere else (checked: build_stamp.py:1-28, the CMakeLists comments, the mains' comments, engine_build_stamp's docstring all say "which tree built this"). |
| UPDATE 1 - optional per-object check, only if small; OTHERWISE list it as the P1 follow-up | DONE | `f8dc981d2f` | REPORT-build-stamp-1310.md section 8 lists the per-object freshness check as the P1 follow-up with why it is not small and why the tree stamp cannot do its job (UPDATE 1's own B1), plus the options-record gaps (previous NIT 3) as a follow-up note. |
| "No GPU. REPORT maps items 1-5 to commits + tests" | DONE | `927d4cc70c` + `3d4692ad37` | REPORT section 2's table maps all five; FIX-REPORT maps the fix round; section 6's GPU list updated for the new behaviour (pre-stamp engine takes the clean rebuild; the no-MAYA-BUILD.json install keeps "engine not checked"). |

No required item is missing or deferred. No test was weakened: the only test-file changes in the range are
test_update_cli.py's five fixtures that now carry a current stamp record where the test MEANS "current" (required
by the plan's "(or is missing)" rule the previous review itself estimated - "one line in engine_stamp_verdict
plus the eight fake-install tests' fixtures"), `fake_compile_hip`'s new `clean` parameter, the qwen4-rename test
moving from patching `refresh_engine` to patching `compile_engine` with its assertion unchanged in strength (the
renamed engine has no record, so the clean rebuild IS the check now - the plan-mandated behaviour change, not a
weakening), and the one new do_update wiring test. `tools.test_build_stamp`'s nostamp-verdict test was replaced by
a rebuild-verdict test per the plan's rule - a test flipped to pin new REQUIRED behaviour, which the brief's
rule covers as the plan's own demand, not a weakening. Both modules pass (54 + 26).

## The previous round's findings - all addressed, verified

1. Metal/Intel incremental fallback (FIX-FIRST 1): FIXED - `stamp_clean_rebuild`'s Metal/Intel branches
   (saguaro.py:4146-4163) do a clean rebuild (qfn-metal: the folder move; maya-metal / intel: `--clean-first` via
   the new `clean` parameters), with refresh_engine-mirrored toolchain checks; pinned by three new tests.
2. The missing-record clause (FIX-FIRST 2): FIXED - a missing record is `("rebuild", None)` through the shared
   `build_stamp.verdict`; the M1 and no-build-info edges keep their prior answers via `version_engine_targets()`
   and the meta fallback; pinned by the new tests and the updated fixtures.
3. The docs (FIX-FIRST 3): FIXED - the CHANGELOG bullet (above).
4. The P1 follow-up list (FIX-FIRST 4): FIXED - REPORT section 8.
5. NITs: 1 resolved by the delegation (verified: both --update and the guard call `build_stamp.verdict`);
   2 FIXED (serve/server.py:1783-1785's `isinstance(cfg, dict)` check - a non-object config reads as no engine,
   the every-poll /health handler cannot die on file content); 3 noted in REPORT §8 (the direction is a missing
   rebuild trigger, narrow, follow-up is the cheaper half - accepted); 4 FIXED (the do_update wiring test);
   5 documented for the manager (NIT 1 below).

## NITs (non-blocking)

1. **The toolkit-replay question (REPORT §5.6, FIX-REPORT NIT 5) - for the manager, decided and documented, not
   left open.** The expected stamp is recomputed with the RECORDED options, so a same-path toolkit version bump
   alone does not move the verdict (a moved toolkit is caught by refresh_engine's meta nvcc check; the bench guard
   refuses any stamp that is not the tree's). Re-probing the toolkit at verdict time is a semantic change beyond
   the plan's "hash the toolkit version" at build time; the manager answers it. No action for this branch.
2. **The options record does not name every compile option - follow-up noted (REPORT §8), plus one more of the
   same class found this round:** Intel's stamp record carries `archs: []` on the refresh and clean-rebuild paths
   (`stamp_clean_rebuild` and `refresh_engine` both pass a `pc` without "archs" to `compile_engine_intel`, which
   hashes `pc.get("archs") or []` - saguaro.py:2084), while the setup path (saguaro.py:3956) passes the full pc.
   Self-consistent for the verdict (it always replays the record's own options) and Intel's SYCL build does not
   compile-time-pin archs, so no missed rebuild trigger - but the same tree can record different stamps depending
   on which path wrote it. Same options-subset class as REPORT §8's note; widen the record later.
3. **A failed clean rebuild can lose the aside folder when the fresh build partially created it.**
   `stamp_clean_rebuild`'s restore (saguaro.py:4176-4179) puts `build/qfn.stamp-prev` back only when
   `build/qfn` does not exist; a build that failed after creating the fresh folder leaves the old folder deleted.
   The engine and MAYA-BUILD.json are still restored by do_update's rollback, the record was not rewritten (the
   next --update still says "rebuild"), and the plan is silent on the failure case - acceptable, noted only.
4. **`engine_build_stamp` re-reads the config and stamp files on every /health poll** (serve/server.py:1775-1790,
   called at 10247 and 11545): cheap, and the previous round judged the page's poll rate acceptable; a cached read
   would need invalidation the poll rate does not justify. Left as the previous round left it.

## Behaviour change stated plainly for the manager (the plan's own rule, disclosed by the coder)

A pre-stamp install (engine built before this version, MAYA-BUILD.json present) now takes a CLEAN rebuild on the
first `--update` after upgrading, where it used to take the incremental source refresh. That is the plan's
"(or is missing)" and UPDATE 1's reason (an incremental build of a changed tree embeds the NEW stamp over a stale
object); FIX-REPORT §2 states it; the rebuild writes the record, so the next `--update` costs seconds. The
feature-OFF-unchanged checks still hold elsewhere: `clean=False` leaves every build argv element-for-element as
before, `unknown`/M1/no-engine paths run `refresh_engine` exactly as before, the no-MAYA-BUILD.json install keeps
the L2 "engine not checked" path, the bench guard skips unstamped engines and `--dry-run` returns before it, and
/health's field is additive (no serve test asserts a whole body - re-confirmed by the diff touching no serve test).

## INFO - verified this review (CPU only, nothing GPU, nothing edited)

- Tests re-run one at a time on the final state: 26 OK (test_build_stamp), 54 OK (test_update_cli). The stamp CLI
  spot-checked directly: `python3 tools/build_stamp.py saguaro-qfn --root .` prints a 32-hex stamp; an unknown
  target errors with the stamped list. The eight targets are enumerated (ENGINE_STAMP_INPUTS,
  tools/build_stamp.py:49-61); the root agent .md files are outside every target's tree, so the stamp is stable
  against them.
- `select_build_backend` (saguaro.py:1439-1451) rebinds BUILD/EXE/STAMP per backend and do_update calls it at 4509
  before the verdict, so the record lookups (`BUILD / f"{target}.stamp"`) and the aside-move (`BUILD / "qfn"`)
  land in the config's own backend folder on every backend.
- `version_engine_targets()` (saguaro.py:3979-3987) is the one map, shared by the verdict's M1 check (4109) and
  refresh_engine's (4003) - they cannot disagree; the Mac's own-stamp ik2 engine (a different file, 14244-14245)
  stays on its build-step path.
- `fail()` raises SystemExit (setup's, imported at saguaro.py:96), which do_update catches (4577) and rolls back;
  `stamp_clean_rebuild`'s `except BaseException` restores the aside folder and re-raises, so a gone toolchain
  fails with the hint and the engine from before comes back.
- Item 3's hunk byte-identical to `7aeacdff52` (diffed this round); `3b064de7d9` (which deleted the QFN server
  regeneration paths) is an ancestor of the base (verified), so REPORT §5.4's disclosure stands.
- `serve/qfn_engine.py` untouched in the range (the standing instruction); the fix round's NIT 2 change is in
  serve/server.py, the directly-edited source at this base.
- No new locks, no threads; the C++ stamp line is one `fprintf(stderr, ...)` per main (no new stdout interleaving);
  the Python prints are single-threaded main-flow. `git diff --check` clean; no secrets; no out-of-repo paths in
  the new code beyond the existing conventions (`/opt/rocm` default mirrors refresh_engine:4024; the `/opt/intel`
  string in the tests is a fixture value).
- The report's claims spot-checked and all held: the 26/54 counts, the commit order, the aside-move/restore logic,
  the dry-run ordering, the CHANGELOG wording, REPORT §8's contents, FIX-REPORT's per-finding mapping.
- Per-commit test re-runs at every intermediate fix commit were not re-done here (the previous round verified the
  original five; FIX-REPORT states the fix commit's tree passes both modules, and the final state passes - the
  fix commits are sequential edits of the same two modules).

## GPU owed to the manager (nothing GPU was run here - no card, no engine, no nvidia-smi; REPORT §6 + FIX-REPORT's list confirmed accurate, nothing added)

- Build each stamped target on its host and confirm the first load line prints the stamp and `build/<target>.stamp`
  matches a recomputation: saguaro-qfn (CUDA, the ExternalProject passthrough), maya / maya-ds4 / maya-mm3 /
  maya-hy4 / maya-ik2 / maya-ling (top project), the HIP variant, maya-metal + saguaro-qfn on Apple Silicon (the
  Metal clean paths run for the first time), the Intel/SYCL path (the Intel clean path).
- `--update` end to end on a real install: matching stamp -> "up to date (build stamp ...)", nothing compiled
  (seconds); touched file -> `rebuild` + clean rebuild (qfn: aside-move, deleted after success; top targets and
  maya-metal / intel: `--clean-first`); pre-stamp engine (no record) -> the "(or is missing)" CLEAN rebuild, and
  the next `--update` costs seconds; an install with no MAYA-BUILD.json -> "engine not checked", rc 0; no rebuild
  flap across two consecutive runs.
- `/health` on a live server: `engine_stamp` in both states, `None` for an unstamped engine, no 500 on a
  malformed (non-object) config.
- `bench/card-1310/run_batch.py` on the cards (mangonel / p40 / mortar): mismatching stamp refuses before the
  claim, matching prints "engine stamp OK", `--dry-run` unaffected.

Rules checked: none touched

REVIEW-RESULT.md the only file written; no code edited; no GPU, no engine, no nvidia-smi; scratch/ (the diff
copies) stays out; relative paths only, no cd, no git stash, no git add -A; no sub-agents; no questions asked.