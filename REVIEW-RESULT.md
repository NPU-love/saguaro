# REVIEW-RESULT.md - build-stamp-1310: minimal build stamp + clean rebuild on mismatch

VERDICT: FIX-FIRST

Not a correctness FAIL: the mechanism itself is sound (no correctness bug found in the stamp, the verdicts, the
clean rebuild, the bench guard or /health), every CPU test passes (re-run here: `tools.test_build_stamp` 22 OK,
`tools.test_update_cli` 53 OK), and the report is accurate in every claim spot-checked. FIX-FIRST is driven by the
binding plan-conformance rule: four required items of PLAN-build-stamp-1310.md / its binding UPDATE 1 are missing
or deferred by the coder (findings 1-4 below), and the brief makes a deferred required item FIX-FIRST whatever the
reason given. Two of the four are small (one docs line, one follow-up list); findings 1-2 are item 2's own
deferrals and are the manager's to accept or send back.

Reviewed `git diff aaf9e5805a68cb598fca0620db7a5a79ad56b708..HEAD` read-only against PLAN-build-stamp-1310.md
(including the binding UPDATE 1) and REPORT-build-stamp-1310.md. Six commits on the base: `d43dc771ec` (item 3),
`805ee9eed5` (item 1), `5c0dea0af6` (item 2), `c3b950544f` (item 5), `74e041354d` (item 4), `927d4cc70c` (the
REPORT); 16 files, +1144/-20.

## Plan conformance (binding - every numbered item, done (commit) or missing)

| Item | State | Commit | Evidence |
|---|---|---|---|
| 1 - stamp: hash every input of each engine target (sources incl. headers and included .cu, CMake files, compile options/defines, toolkit version), compile into the binary, print on the first load line, show in /health, write build/<engine>.stamp | DONE | `805ee9eed5` | `tools/build_stamp.py` (the one hash, SHA-256/32 hex over format+target+tree+options); the five build paths compute + pass `-DSAGUARO_BUILD_STAMP` + write the record (saguaro.py:2081-2083, 3476-3478, 3780-3782, 3858-3860, 3902-3904 + the five `BS.write_stamp` calls); the three CMakeLists take the cache var, empty -> "unknown" (CMakeLists.txt:30-36, engines/qfn/CMakeLists.txt:37-43, engines/qfn/metal/CMakeLists.txt:23-33); the ExternalProject passthrough CUDA + HIP (CMakeLists.txt:2832, 2866); the seven mains print it as the first load line right after `install_fatal_trace()` (src/program/generate.cpp:5905-5911 and the six others, all with `<cstdio>` already included); /health's additive `engine_stamp` in both paths (serve/server.py:10248-10249 + 10259, 11543-11546). Tree coverage verified: the seven top targets hash the top tree (CMakeLists.txt, cmake, src, include, third_party/ggml), saguaro-qfn hashes the engines/qfn tree PLUS the top CMakeLists/cmake that wire it (tools/build_stamp.py:49-62) - the over-inclusion (metal/ in the qfn stamp) errs toward rebuilding, never toward stale. Toolkit version best-effort (`""` when unreadable). Two residual gaps noted as NIT 3 (oneMKL, saguaro.py's own conf). |
| 2 - --update: recompute the expected stamp; if the built engine's stamp differs (or is missing), rebuild from a CLEAN build dir (move aside, delete after success); matching stamp costs seconds; print which | DONE for CUDA/HIP with a record; TWO REQUIRED CASES DEFERRED (findings 1-2) | `5c0dea0af6` | `engine_stamp_verdict` (saguaro.py:4062-4086) + `stamp_clean_rebuild` (saguaro.py:4089-4137) + do_update's branch (saguaro.py:4524-4530): `current` -> "up to date (build stamp ...)", no compile started; `rebuild` -> clean rebuild: saguaro-qfn's `build/qfn` moved aside whole (`build/qfn.stamp-prev`), built fresh, deleted on success, put back on failure (saguaro.py:4110-4137); the top project's engines (shared `build/`) rebuild with `--clean-first` (the new `clean` parameter, saguaro.py:3470-3472, 3775-3776, 4123, 4130-4131). UPDATE 1's "ALWAYS ... never incrementally" holds for CUDA/HIP; deferred for Metal/Intel (finding 1) and for the missing-record case (finding 2). Verified beyond the report: `cmake --build --target exe --clean-first` empirically deletes AND rebuilds the LINKED static libraries' objects under both Ninja and Unix Makefiles (scratch/cf-test, this review) - so the shared-folder equivalent is genuinely clean for the target's objects (maya-ds4 links maya_kernels/maya_spec, saguaro-ik2 links ik2_kernels, etc., CMakeLists.txt:1066, 1097, 1596, 1816). |
| 3 - keep 7aeacdff52's OBJECT_DEPENDS fix (cherry-pick if absent) | DONE | `d43dc771ec` | the hunk is byte-identical to `7aeacdff52` (diffed both this review): `file(GLOB_RECURSE CONFIGURE_DEPENDS)` over `src/*_qwen4.cu` + `OBJECT_DEPENDS` on the base .cu (engines/qfn/CMakeLists.txt:3130-3139); it was absent from the base, so the cherry-pick was owed and landed. |
| 4 - CPU tests: touching any included .cu / header / CMake file changes the stamp; an unchanged tree keeps it; --update with a mismatching stamp chooses the clean rebuild (fake build dir); UPDATE 1 adds: changed tree after an incremental build -> --update chooses the clean rebuild | DONE | `74e041354d` | `tools/test_build_stamp.py`, 22 tests, all temp files under scratch/; re-run here: 22 OK. Covers the included-.cu chain (the 7aeacdff52 class), header, CMake file, per-target isolation, the options record, missing parts skipped, the four verdicts, the qfn aside-move/delete/restore, `--clean-first`, the fallbacks, and the bench guard. UPDATE 1's added case is covered (test_saguaro_verdict_current_and_rebuild: current -> tree edit -> rebuild verdict; CleanRebuildTest: the rebuild action). No existing test file was changed anywhere in the range (the diff touches no test but the new one) - nothing weakened, nothing flipped. Gap: the do_update wiring itself (saguaro.py:4524-4530) is not directly exercised - the tests call the verdict + rebuild functions separately (NIT 4). |
| 5 - bench/card harness refuses arms if the engine stamp != the tree's expected stamp | DONE | `c3b950544f` | `stamp_guard(cfg)` (bench/card-1310/run_batch.py:209-240), called in main() at run_batch.py:1171 right after `SAGUARO_TEST_EXE` is set from `--exe` and before the card is claimed; a differing OR MISSING stamp raises SystemExit naming engine, both stamps and the fix; an unstamped engine or no engine named returns (run_batch.py:216-223); a matching stamp prints "engine stamp OK". Verified: `--dry-run` returns at run_batch.py:1155, before the guard - test_card1310's dry-run tests are unaffected. The new `sys.path.insert(0, ROOT/tools)` (run_batch.py:109) shadows nothing: no name collision between tools/*.py and tools/card_tests/*.py (checked). |
| UPDATE 1 (binding) - item 2 restated: mismatch ALWAYS rebuilds from a clean build dir, never incrementally; same stamp -> no build | DONE for CUDA/HIP; see findings 1-2 | `5c0dea0af6` | as item 2. |
| UPDATE 1 - the stamp's role is "which tree built this binary" (load line, /health, harness check) - say so in the docs; do not claim it proves every object is fresh | HALF DONE - the "do not claim" half holds, the "say so in the docs" half is MISSING (finding 3) | - | no over-claim anywhere (checked every comment: build_stamp.py:1-28, the CMakeLists comments, the mains' comments, engine_build_stamp's docstring all say "which tree compiled this", none claims per-object freshness). But the diff changes no docs at all - no CHANGELOG.md entry, no docs/ line - although the stamp is user-visible (first load line, /health field, --update behaviour, the bench guard) and the house pattern adds a CHANGELOG bullet for user-visible changes (0b1f8df16f did). The role is said only in code comments/docstrings. |
| UPDATE 1 - optional per-object check, only if small; OTHERWISE list it as the P1 follow-up | MISSING (finding 4) | - | not implemented (fine - it was optional), and not listed as a P1 follow-up either: REPORT-build-stamp-1310.md has no follow-up list and never mentions a per-object check. The "otherwise" clause was not carried out. |
| "No GPU. REPORT maps items 1-5 to commits + tests" | DONE | `927d4cc70c` | REPORT section 2's table maps all five; section 6 lists the GPU owed. Spot-checked every factual claim in the report (see INFO below) - all held. |

## FIX-FIRST findings (required plan items missing or deferred by the coder)

1. **Item 2's clean rebuild is deferred for Metal and Intel - UPDATE 1 says "ALWAYS ... (never incrementally)".**
   `stamp_clean_rebuild` falls back to `refresh_engine` for any backend outside cuda/hip (saguaro.py:4103-4106),
   and `refresh_engine` rebuilds INCREMENTALLY (`compile_engine_metal` / `compile_engine_intel` with no clean -
   saguaro.py:4015-4038; the `clean` parameter was added only to `compile_engine`/`compile_engine_hip`). UPDATE 1
   (binding): "when the tree stamp differs from the installed engine's stamp, --update ALWAYS rebuilds that engine
   from a clean build dir (never incrementally)". A Metal/Intel install with a stamp record and a changed tree
   takes the rebuild verdict (saguaro.py:4085-4086) and then gets an incremental build - the exact case UPDATE 1
   exists for (the 12-15 failure: an incremental build of a changed tree embeds the NEW stamp over a stale object).
   The coder disclosed it (REPORT §5.3: "no clean-build-dir mechanism here yet"). Reachable, not hypothetical:
   compile_engine_metal_qfn writes the record (saguaro.py:3879 area) and compile_engine_intel does too
   (saguaro.py:2124 area). Fix: a clean path for these backends (qfn-metal builds into its own `build/qfn` -
   saguaro.py:3856 `out = BUILD / "qfn"` - so the aside-move works there as on CUDA; maya-metal shares `build/`
   and could take `--clean-first` like the CUDA top targets; Intel builds into build-sycl/ with its own folder),
   or Ken amends UPDATE 1's "always" to name the backends explicitly. Either way the deferral is not the
   reviewer's to pass.

2. **The plan's "(or is missing)" clause is deferred: a missing stamp record takes `nostamp` -> source refresh,
   not the clean rebuild the plan names.** Plan item 2: "if the built engine's stamp differs (or is missing),
   rebuild that engine from a clean build dir". As implemented, a missing/broken record returns `("nostamp", ...)`
   (saguaro.py:4083-4084) and do_update runs `refresh_engine` exactly as before (saguaro.py:4529-4530) - which
   may compile NOTHING when the source hash is unchanged, and compiles INCREMENTALLY when it changed. The coder
   deferred it because the strict reading broke 8 of the 53 fake-install tests (REPORT §5.1) - a reason the brief
   sets aside. Note UPDATE 1's restatement is silent on the missing case ("Item 2 becomes: when the tree stamp
   differs..."), so which text governs is Ken's to settle; but the deferral is the coder's, and the brief's rule
   applies. The fix the report itself estimates is small: `("rebuild", ...)` for a missing record in
   `engine_stamp_verdict` (one line at saguaro.py:4083-4084) plus the eight fake-install fixtures - OR the tests
   show why the strict reading is wrong and Ken amends the plan. (For the record: the strict reading also pulls
   against this review's own "behaviour with the feature OFF unchanged" check - a pre-stamp install is the
   feature's OFF case, and `nostamp` keeps its --update byte-identical to today; that tension is real and is
   exactly why the manager should decide, not the reviewer.)

3. **UPDATE 1's "say so in the docs" is missing: no documentation of the stamp's role anywhere in the diff.**
   The range touches no file under docs/ and no CHANGELOG.md. The stamp is user-visible on four surfaces (the
   engine's first load line, /health's `engine_stamp`, --update's output, the bench guard's refusal), and UPDATE 1
   (binding) requires its role - "which tree built this binary", NOT "every object is fresh" - to be said in the
   docs. The code comments say it well (build_stamp.py:1-4, the CMakeLists comments, serve/server.py:1776-1780)
   but they are not the docs. Fix: one CHANGELOG.md bullet (the house spot for user-visible changes - 0b1f8df16f
   added one for the reader default) stating the role and the clean-rebuild rule, in UPDATE 1's words.

4. **UPDATE 1's "otherwise list it as the P1 follow-up" is missing.** UPDATE 1: "Optional, only if small: a
   per-object check (each object's embedded hash of its preprocessed source); otherwise list it as the P1
   follow-up." The per-object check was not implemented (allowed - it was optional), and REPORT-build-stamp-1310.md
   never mentions it - no P1 follow-up list exists in the report, so the "otherwise" clause was not carried out.
   The stamp is explicitly tree-level, and UPDATE 1's own B1 finding was that tree-level equality cannot prove
   per-object freshness, so the follow-up entry matters. Fix: a follow-up line in the REPORT (or the plan's
   follow-up file) naming the per-object check.

## NITs (non-blocking)

1. **`tools/build_stamp.py:148-162` `verdict()`'s docstring overclaims sharing.** It says "The one stamp decision,
   shared by --update (saguaro.py) and the bench/card guard so they cannot drift" - but --update does NOT call it:
   saguaro.py:4062-4086 `engine_stamp_verdict` reimplements the decision with different missing-record behaviour
   (`nostamp` -> refresh, saguaro.py:4083-4084) while `verdict()` returns `("rebuild", None)` for a missing record
   (tools/build_stamp.py:159-160) and the bench guard refuses on it (bench/card-1310/run_batch.py:227-240). The
   drift the docstring promises to prevent is present: same engine, no record -> --update refreshes quietly, the
   bench guard refuses the batch. Either share the one function (and settle finding 2's question first) or correct
   the docstring to say the guard uses it and --update has its own wrapper.
2. **`serve/server.py:1775-1790` `engine_build_stamp`: uncaught AttributeError on a non-dict config, and per-poll
   file I/O.** `json.loads(...).get("exe")` (serve/server.py:1783) raises AttributeError when the config file holds
   a JSON array/string - verified with this review (a `[1,2]` config raises through the function) - and the except
   covers only (OSError, ValueError) (serve/server.py:1784-1785). The function runs on every /health poll
   (serve/server.py:10248, 11546), so a malformed config would turn /health into a 500; configs are objects in
   practice, hence a NIT, but the handler should not be able to die on file content. Also each poll re-reads the
   config plus up to two stamp files - cheap, and the page's poll rate makes it acceptable, but a cached read
   would do.
3. **The options record does not name every compile option.** (a) Intel: oneMKL on/off changes what the engine
   links, but both configures get the same stamp - "the same stamp for the oneMKL / no-oneMKL configure"
   (saguaro.py:2079-2083) - so toggling oneMKL does not move the stamp. (b) The top CMakeLists' `_qfn_extra`
   compiler flags (CMakeLists.txt:2779-2792) and saguaro.py's own conf construction are not hashed: a saguaro.py
   edit that adds a -D without touching the recorded options leaves the stamp unmoved. The plan names "the compile
   options/defines" - the record captures a named subset (backend, build type, archs, toolkit, host compiler, ISA
   floor, ggml commit); the gaps are narrow and the direction (a missing rebuild trigger) is the same class the
   plan exists for, so worth a follow-up note alongside finding 4 rather than a change now.
4. **do_update's verdict branch is not directly tested.** saguaro.py:4524-4530 (current -> say, rebuild ->
   stamp_clean_rebuild, else -> refresh_engine) is exercised only piecewise - the tests call `engine_stamp_verdict`
   and `stamp_clean_rebuild` directly (tools/test_build_stamp.py's UpdateVerdictTest/CleanRebuildTest), never the
   wiring in `do_update`. The wiring is six lines and reads correctly, but a fake-install test that drives
   `do_update` with a mismatching record would pin it.
5. **REPORT §5.6's open question is real and should be answered before merge, not after**: the expected stamp is
   recomputed with the RECORDED options (saguaro.py:4085), so a same-path toolkit version bump alone does not move
   the verdict - the recorded toolkit stays. The meta `nvcc` path check in `refresh_engine` (saguaro.py:4040-4046)
   catches a moved toolkit, not a same-path bump. Re-probing the toolkit at verdict time (as the report asks) is
   the honest fix if Ken wants the stamp to name the toolkit strictly.

## INFO - verified this review (CPU only, nothing GPU, nothing edited)

- Tests re-run one at a time on the final state: `python3 -m unittest tools.test_build_stamp` -> Ran 22, OK;
  `python3 -m unittest tools.test_update_cli` -> Ran 53, OK. No test file other than the new one is touched in
  the range (diff --stat): nothing flipped from answered to refused, no assertion weakened anywhere.
- Item 3's hunk byte-identical to `7aeacdff52` (diffed). The cherry-pick was owed: the base lacks it.
- `--clean-first` semantics checked empirically (scratch/cf-test: a STATIC lib + exe linking it): under BOTH
  Ninja (the generator the CUDA path picks, saguaro.py:3444-3448) and Unix Makefiles, `cmake --build --target exe
  --clean-first` deletes the linked library's object and rebuilds it - the shared-`build/` clean rebuild is
  genuinely clean for the target's objects and its libraries' objects (this is the guarantee deviation 2 leans on;
  it holds).
- `serve/qfn_engine.py` is untouched in the range (diff --name-only empty), per the standing instruction; the
  plan-named alternatives no longer exist - `3b064de7d9` ("QFN: serve/qfn_engine.py is the source; delete Strata's
  dead server") deleted `engines/qfn/serve/` and `tools/saguaro/extract_qfn_engine.py` (verified: the commit
  exists, the paths are gone). So the driver-side first load line cannot carry the stamp without a hand edit the
  standing instruction forbids; the engine's own C++ first load line (engines/qfn/src/program/generate.cpp:3335-3342)
  and /health cover item 1 for QFN. The report's disclosure (§5.4) is accurate.
- Feature-OFF paths byte-identical where the feature is off: `clean=False` (the default) leaves the build argv
  element-for-element as before (saguaro.py:3470-3472, 3775-3776); `nostamp`/`unknown` run `refresh_engine(cfg)`
  exactly as before (saguaro.py:4529-4530); the bench guard returns for unstamped engines and `--dry-run` returns
  before it (run_batch.py:1140-1155 vs 1171); /health's `engine_stamp` is additive (serve/server.py:10259, 11546)
  and no serve test asserts a whole body (grep-checked by the coder, consistent with the diff).
- No new locks anywhere (nothing acquired, no nesting); the stamp line is one `fprintf(stderr, ...)` per main,
  consistent with the engines' existing stderr logging (no new stdout interleaving); the Python prints are
  single-threaded main-flow.
- `read_json` returns `{}` on a missing/broken STAMP (saguaro.py:972-976), so `stamp_clean_rebuild`'s unguarded
  `meta.get(...)` (saguaro.py:4098-4108) cannot AttributeError; `S.nvcc_version`, `S.source_hash`,
  `S.ENGINE_SOURCES`, `S.LLAMA_CPP_COMMIT` all exist (setup.py:601, 990, 30); all seven C++ mains already include
  `<cstdio>` and use `fprintf(stderr, ...)`; the qfn CMake stamp var sits after the SYCL `return()` (SYCL builds
  neither the definition nor the *_qwen4.cu copies) - consistent.
- `git diff --check` clean; no secrets in the range; no paths outside the repo in the new code (the `/opt/rocm`
  default at saguaro.py:4117 is the existing convention - refresh_engine:4003 uses the same); the new
  `sys.path.insert(0, ROOT/tools)` in run_batch.py shadows no module (no name collision tools/*.py vs
  tools/card_tests/*.py - checked).
- The report's claims spot-checked and all held: the 22/53 test counts, the eight stamped targets (ENGINE_STAMP_INPUTS
  has 8, tools/build_stamp.py:49-62), the seven mains, the two /health paths, the aside-move/restore logic, the
  dry-run ordering, the commit order note (item 5 before item 4 so every commit's tree passes its own tests), and
  §7's agent-file handling (the REPORT is tracked via force-add past info/exclude, the plan is not - consistent
  with the int-1310d precedent in the base's own log).

## GPU owed to the manager (nothing GPU was run here; the report's §6 list is accurate - confirmed, nothing added)

- Build each stamped target on its host (the worktree has no nvcc and no third_party/llama.cpp, so the C++
  first-load-line edits and the CMake passthrough were verified here only by the CPU demo and the configure
  checks): saguaro-qfn CUDA + the ExternalProject passthrough, maya / maya-ds4 / maya-mm3 / maya-hy4 / maya-ik2 /
  maya-ling, the HIP variant, maya-metal + saguaro-qfn on Apple Silicon, the Intel/SYCL path - each: the first
  load line prints the stamp and `build/<target>.stamp` matches a recomputation.
- `--update` end to end on a real install: matching stamp -> "up to date", nothing compiled (seconds); touched
  file -> `rebuild` + clean rebuild (qfn aside-move, top targets `--clean-first`); pre-stamp engine -> `nostamp`
  -> refresh, and the next `--update` sees a record; no rebuild flap across two consecutive runs.
- `/health` on a live server: `engine_stamp` in both states, `None` for an unstamped engine.
- `bench/card-1310/run_batch.py` on the cards (mangonel / p40 / mortar): mismatching stamp refuses before the
  claim, matching prints "engine stamp OK", `--dry-run` unaffected.

REVIEW-RESULT.md the only file written; no code edited; no GPU, no engine, no nvidia-smi; scratch/ (the diff copy,
the --clean-first probe project) stays out; relative paths only, no cd, no git stash, no git add -A; no
sub-agents; no questions asked.