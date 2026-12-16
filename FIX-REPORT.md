# FIX-REPORT.md - build-stamp-1310: the REVIEW-RESULT.md FIX-FIRST findings and the cheap nits, fixed

Every FIX-FIRST finding is fixed; of the five nits, four are fixed or resolved by the fixes and one (NIT 5) is a
design question the review itself leaves to the manager - decided and documented below, not left open.  No GPU was
used or needed: nothing here compiled an engine or touched a card.  Tests run one at a time on the final state,
CPU only: `python3 -m unittest tools.test_build_stamp` -> **Ran 26, OK**; `python3 -m unittest
tools.test_update_cli` -> **Ran 54, OK** (the review's counts were 22/53; this branch adds 4 stamp tests and 1
do_update wiring test, and replaces the nostamp-verdict test - nothing removed, nothing weakened, no existing
assertion flipped except where the plan's "(or is missing)" rule changed the behaviour being pinned, noted per
finding below).

Commits, in order:

| Commit | What it carries |
|---|---|
| `1291d90ce6` | FIX-FIRST findings 1 + 2 (one commit: both are item 2's own deferrals and are interleaved in `stamp_clean_rebuild`; the tree passes both test modules at that commit) + NIT 1 (resolved by the delegation) + NIT 4 |
| `283d105638` | FIX-FIRST finding 3 (the CHANGELOG bullet) |
| `f8dc981d2f` | FIX-FIRST finding 4 + NIT 3 (the REPORT's P1 follow-up section) |
| `90575b58ae` | NIT 2 (the /health handler's config read) |

## FIX-FIRST findings

### 1. Item 2's clean rebuild was deferred for Metal and Intel - FIXED (`1291d90ce6`)

UPDATE 1 (binding): a stamp mismatch ALWAYS rebuilds from a clean build dir, never incrementally.

- `compile_engine_metal` and `compile_engine_intel` gained the `clean` parameter `compile_engine`/`compile_engine_hip`
  already had: their build command takes `--clean-first` (the shared `build-metal/` and `build-sycl/` folders'
  equivalent of a moved-aside dir - the same mechanism the review verified empirically drops AND rebuilds the linked
  static libraries' objects under both Ninja and Makefiles).
- `stamp_clean_rebuild` no longer falls back to `refresh_engine` for backends outside cuda/hip.  Metal: saguaro-qfn
  builds into its own `build-metal/qfn` (`out = BUILD / "qfn"`), so the plan's literal move-aside/delete-after-success
  works there exactly as on CUDA; maya-metal shares the folder and rebuilds with `--clean-first`.  Intel:
  `compile_engine_intel` with `--clean-first`.  The toolchain checks mirror `refresh_engine`'s (llama.cpp's
  `ggml/CMakeLists.txt` on Metal; oneAPI's compiler + llama.cpp on Intel - a gone toolchain fails with the rebuild
  hint instead of compiling into nothing).
- Tests: `test_metal_qfn_moves_its_build_folder_aside`, `test_maya_metal_rebuilds_with_clean_first`,
  `test_intel_rebuilds_with_clean_first` (CleanRebuildTest) - each pins that the verdict's rebuild lands on a CLEAN
  build, never the incremental fallback.

### 2. The plan's "(or is missing)" clause was deferred - FIXED (`1291d90ce6`)

A missing stamp record now takes `("rebuild", ...)` - the plan's "if the built engine's stamp differs (or is
missing), rebuild that engine from a CLEAN build dir" - and the 8 fake-install fixtures the strict reading broke are
fixed, as the review's own estimate said ("one line in `engine_stamp_verdict` plus the eight fake-install tests'
fixtures"; it took a few more lines than one because of the two edges below, both of which keep an existing
review-verified behaviour instead of breaking it):

- `engine_stamp_verdict` now delegates the decision to `tools/build_stamp.verdict` - the function the bench guard
  already reads, whose missing-record answer is `("rebuild", None)`.  This also resolves NIT 1 (below).
- **The M1 edge**: the verdict alone does not know whether the config's engine file is one of this version's builds
  (a custom path elsewhere).  Under the old `nostamp` answer, `refresh_engine`'s M1 check ("not one of this
  version's builds") caught it; a straight missing-means-rebuild would have compiled the target into THIS tree's
  build folder for a config naming an engine elsewhere.  `engine_stamp_verdict` therefore checks the resolved exe
  against `version_engine_targets()` - the one map, now extracted and shared with `refresh_engine`'s own check, so
  the two cannot disagree - and returns `("unknown", ...)` (refresh_engine's M1 answer stands) for a stamped program
  name at a file this version did not build.  This also keeps the Mac's own-stamp ik2 engine on its
  `ik2_metal_build_step` path.  Pinned by `test_saguaro_verdict_unknown_for_an_engine_built_elsewhere` and the
  unchanged `test_a_config_whose_engine_is_not_one_of_this_versions_says_so`.
- **The no-build-info edge**: a clean rebuild needs the compiler, archs and llama.cpp path - all named by
  `MAYA-BUILD.json`.  An install with no record AND no `MAYA-BUILD.json` has nothing to rebuild with; the review's
  own INFO check ("feature-OFF paths byte-identical", the L2 fix) keeps that case on the old path:
  `stamp_clean_rebuild` returns `refresh_engine`'s "no build stamp, nothing to compare" answer (wired through
  `do_update`'s `unchecked`), so `test_no_build_stamp_says_not_checked` passes unchanged - "engine not checked",
  rc 0, engine untouched, exactly as before.
- The fixtures the strict reading broke, and what each now does (all in `tools/test_update_cli.py`): the fake
  installs that MEAN "current" now carry a current build stamp record (`test_only_the_stale_target_is_rebuilt`,
  `test_configs_a_supervisor_names_are_rebuilt_too`, `test_a_running_engine_that_is_up_to_date_moves_back`,
  `test_a_leftover_aside_is_cleared_when_nothing_holds_it`); `fake_compile_hip` takes the new `clean` parameter
  (both HIP tests); the qwen4-rename test now drives the clean rebuild's `compile_engine` (the renamed engine has no
  record, so the rebuild IS the check).  The remaining tests pass unchanged - the rebuild path through the real
  `compile_engine` with the faked `cmake_steps` writes the records the later runs read, which is what makes
  `test_a_second_update_builds_nothing` and `test_the_update_after_a_failed_reader_build_rebuilds_no_engine` still
  hold (second run: records present, stamps match, nothing compiled).
- Behaviour change this lands, stated plainly for the manager: a pre-stamp install (engine built before this
  version, `MAYA-BUILD.json` present) now takes a CLEAN rebuild on the first `--update` after upgrading, where it
  used to take the incremental source refresh.  That is the plan's rule ("or is missing") and UPDATE 1's reason
  (an incremental build of a changed tree embeds the NEW stamp over a stale object); the rebuild writes the record,
  so the next `--update` costs seconds.

### 3. UPDATE 1's "say so in the docs" was missing - FIXED (`283d105638`)

One `CHANGELOG.md` bullet under "Saguaro 1.3.10 (unreleased)" (the house spot for user-visible changes,
`0b1f8df16f`'s pattern, as the review named): the stamp is one hash of everything an engine target is built from,
compiled into the binary, on its first load line, in `/health` and in `build/<target>.stamp`; its role is "which
tree built this binary" and it does NOT prove every object is fresh; `--update` rebuilds a differing-or-missing
stamp from a clean build dir, never incrementally, and a matching stamp costs seconds; the card harness refuses a
stamp that is not the tree's.  In UPDATE 1's words, no over-claim.

### 4. UPDATE 1's "otherwise list it as the P1 follow-up" was missing - FIXED (`f8dc981d2f`)

`REPORT-build-stamp-1310.md` gained section 8, "P1 follow-ups": (1) the per-object freshness check (each object's
embedded hash of its preprocessed source) named as the follow-up, with why it is not small and why the tree stamp
cannot do its job (UPDATE 1's own B1); (2) NIT 3's options-record gaps as a follow-up note (the review: "worth a
follow-up note alongside finding 4 rather than a change now").  The same commit notes at section 5's head that
5.1 and 5.3 are fixed on this branch (pointing here), and updates section 6's `--update` GPU line to the new
behaviour (pre-stamp engine takes the clean rebuild; the no-`MAYA-BUILD.json` install keeps "engine not checked").

## NITs

1. **`verdict()`'s docstring overclaimed sharing - RESOLVED by the fix (`1291d90ce6`), no separate edit.** The
   drift the docstring promised to prevent is gone: `engine_stamp_verdict` now calls `tools/build_stamp.verdict`
   (the bench guard's own function), missing record included, so --update and the guard cannot disagree; the
   docstring's "shared ... so they cannot drift" is now true, and `engine_stamp_verdict`'s docstring says so.
2. **`engine_build_stamp`'s uncaught AttributeError on a non-dict config - FIXED (`90575b58ae`).** The config read
   now checks `isinstance(cfg, dict)`: a config holding a JSON array/string reads as no engine named (None) instead
   of raising through the every-poll `/health` handler (verified on CPU with the venv python: `[1,2]` config ->
   None, missing file -> None, object config -> None).  The per-poll re-read stays: the review itself judged it
   "cheap, and the page's poll rate makes it acceptable", and a cached read would need invalidation the poll rate
   does not justify - not the cheap half of the nit, left as the review left it.
3. **The options record does not name every compile option - NOTED, not changed (`f8dc981d2f`).** The review's own
   recommendation ("worth a follow-up note ... rather than a change now"): REPORT section 8's second bullet names
   both gaps (Intel's oneMKL on/off sharing one record; saguaro.py's own conf construction not hashed) and the
   direction (a missing rebuild trigger).  Changing the record now would move every engine's stamp once (a
   one-time clean rebuild per install) for a narrow class - a follow-up is the cheaper, safer half.
4. **do_update's verdict wiring was not directly tested - FIXED (`1291d90ce6`).** New
   `test_a_mismatching_stamp_record_rebuilds_through_do_update`: a fake install whose GLM record differs from the
   tree's and whose DeepSeek record is the tree's, driven through `do_update` end to end - only the differing
   record's engine is rebuilt, the matching one is left alone.  (The fake-install suite now also drives the
   missing-record rebuild through `do_update` everywhere, which pins the other half of the wiring.)
5. **REPORT §5.6's toolkit-replay open question - NOT FIXED; decided for the manager, documented here.** The
   review frames it as Ken's ("Re-probing the toolkit at verdict time ... is the honest fix IF KEN WANTS the stamp
   to name the toolkit strictly") and it is not a cheap change: it moves the rebuild trigger (a same-path toolkit
   version bump would force a clean rebuild at the next `--update` - arguably right, but a semantic change beyond
   the plan's "hash the toolkit version" at build time), and it needs the verdict to reach the meta's `nvcc`/rocm
   path to re-probe.  The backstop the review names stays: a toolkit that MOVED (path change) is caught by
   `refresh_engine`'s meta nvcc check, and the bench guard refuses any stamp that is not the tree's.  Left as the
   open question it is, in REPORT §5.6; the manager answers it, not this run.

## Tests run (CPU only, one at a time, final state)

- `python3 -m unittest tools.test_build_stamp` -> **Ran 26 tests, OK** (was 22: +`test_metal_qfn_moves_its_build_folder_aside`,
  +`test_maya_metal_rebuilds_with_clean_first`, +`test_intel_rebuilds_with_clean_first`,
  +`test_saguaro_verdict_unknown_for_an_engine_built_elsewhere`, +`test_no_build_info_at_all_falls_back_to_the_source_refresh`;
  `test_saguaro_verdict_nostamp_when_no_record` replaced by `test_saguaro_verdict_rebuild_when_no_record` per the
  plan's "(or is missing)").
- `python3 -m unittest tools.test_update_cli` -> **Ran 54 tests, OK** (was 53: +`test_a_mismatching_stamp_record_rebuilds_through_do_update`;
  five fixtures updated per finding 2 above, no assertion weakened).
- `python3 -m py_compile` on every touched Python file; the `/health` handler checked by direct call with the venv
  python (NIT 2's cases above).  `serve/qfn_engine.py` untouched (standing instruction; the NIT 2 fix is in
  `serve/server.py`, which `3b064de7d9` made the directly-edited source).

## GPU owed to the manager (nothing GPU was run here - no card, no engine, no nvidia-smi)

The review's §"GPU owed" list stands, with the finding-1/2 changes folded in:

- Build each stamped target on its host and confirm the first load line prints the stamp and `build/<target>.stamp`
  matches a recomputation: saguaro-qfn (CUDA, the ExternalProject passthrough), maya / maya-ds4 / maya-mm3 /
  maya-hy4 / maya-ik2 / maya-ling (top project), the HIP variant, **maya-metal + saguaro-qfn on Apple Silicon
  (finding 1's Metal clean paths run for the first time)**, and the Intel/SYCL path (**finding 1's Intel clean
  path**).
- `--update` end to end on a real install: matching stamp -> "up to date (build stamp ...)", nothing compiled
  (seconds); touched file -> `rebuild` + clean rebuild (qfn: `build/qfn.stamp-prev` aside, deleted after success;
  top targets: `--clean-first`; Metal/Intel: the new clean paths); **pre-stamp engine (no record) -> the plan's
  "(or is missing)" CLEAN rebuild - a behaviour change from the reviewed state (was: incremental source refresh);
  confirm it lands and the next `--update` costs seconds**; an install with no `MAYA-BUILD.json` at all -> "engine
  not checked", rc 0; no rebuild flap across two consecutive runs.
- `/health` on a live server: `engine_stamp` in both states, `None` for an unstamped engine, and no 500 on a
  malformed (non-object) config (NIT 2 - checked on CPU, a live check is the manager's).
- `bench/card-1310/run_batch.py` on the cards (mangonel / p40 / mortar): mismatching stamp refuses before the
  claim, matching prints "engine stamp OK", `--dry-run` unaffected.

## Run rules

Stayed inside the worktree (relative paths only; the one allowed exception used: `/opt/llm/saguaro/.venv/bin/python`
for the `/health` check); temp files under `scratch/` only (the two probe configs, removed); no `cd`, no `git
stash`, no `git add -A` (every commit named its paths); no GPU, no engine, no `nvidia-smi`; no sub-agents; no
questions asked; no attribution lines on any commit.  `FIX-REPORT.md` is force-added past the shared
`info/exclude` that names it (line 43), the house way for the branch's agent files (`47e250a4d7`'s note, the
REVIEW-RESULT's own handling).