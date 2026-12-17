# REPORT - update-ninja-migrate (1.4.0-beta.2 blocker)

`./saguaro.sh --update` must migrate a Makefiles-configured build dir to Ninja. Found by the v1.4.0-beta.1 gate on
mortar: `--update --ref v1.4.0-beta.1` on an install whose `build-hip/` was configured with the Unix Makefiles
generator stopped at `ninja_defs` ("build-hip was configured with the Unix Makefiles generator - every setup build is
made with Ninja now (BLD-1): delete build-hip and run --setup again"). Every 1.3.x user upgrading with a non-Ninja
build dir hits this; the stock update must handle it. No GPU was used: no CUDA/HIP test binary, no engine, no
nvidia-smi.

## What changed

**The update's clean-rebuild path migrates a folder configured with another generator** (`saguaro.py`).

- `stamp_clean_rebuild` (the `--update` clean rebuild) now checks the backend build folder's cached generator first
  (`build_folder_generator`): when the folder holds a cache that is not Ninja, the whole folder is migrated before
  anything else. `migrate_build_folder` moves it aside whole (`build-hip` -> `build-hip.stamp-prev`, the same pattern
  as `build/qfn` -> `qfn.stamp-prev`), configures it fresh with Ninja, rebuilds **every target that lived in it**
  (`lived_build_targets`: the stamp's `targets` record + the engine binaries actually in the folder + the target being
  rebuilt), and deletes the folder from before only after all of them built. On a failure the partial fresh folder is
  dropped and the folder from before is put back, so the update's rollback (the `UPDATE_PREV_DIR` engine/lib copies,
  the stamp) keeps working. A running server's engine binary keeps running: the folder moves, its engine is never
  overwritten in place (on Linux the open inode survives the move; the new build writes a new engine beside it).
- `--setup`'s rebuild (`build_step`) migrates through the same helper: each of its four compile branches now goes
  through `compile_with_migration`, which migrates the folder (rebuilding every target that lived in it, the one being
  built among them) when the folder is configured with another generator, else compiles as before.
- The per-backend compile dispatch that `stamp_clean_rebuild` carried inline (metal / intel / hip / cuda) is
  extracted into `rebuild_engine_target`, shared by the single-target clean rebuild (`qfn_aside=` as before) and the
  migration's rebuild-every-target loop (`fresh=True`: nothing stale to drop, no `--clean-first`). The `clean` values
  and the compiler/arch/llama.cpp sources are unchanged.
- `ninja_defs` keeps refusing a folder configured with another generator, but now only where **no rebuild of that
  folder is planned**: the two paths that do rebuild it (`--update`, `--setup`) migrate it first, so they never reach
  the refusal with a non-Ninja cache. Its message says why and names the migration ("run --update (or --setup) and it
  migrates ... - configured fresh with Ninja, its engines rebuilt - or delete ... and run --setup"). A start-time
  `refresh_engine` (not a rebuild-of-the-folder path) still reaches the refusal, by design - the plan scopes the
  migration to the update and setup rebuilds.

## Files

- `saguaro.py` - `build_folder_generator`, `lived_build_targets`, `rebuild_engine_target`, `migrate_build_folder`,
  `compile_with_migration` (new); `stamp_clean_rebuild` (migration branch + shared dispatch); `build_step` (the four
  compile branches through `compile_with_migration`); `ninja_defs` (docstring + refusal message).
- `tools/test_update_cli.py` - `UpdateMigratesAnotherGenerator` (5 tests); `FakeInstall.patches` grows a `gen_cache`
  knob (`"real"` leaves the real `cached_generator` reading the folder's `CMakeCache.txt`, so the migration sees the
  folder's true generator) and `run_update` forwards it.
- `CHANGELOG.md` - a "Fixed:" bullet in the 1.4.0-beta section (see Open questions for the section choice).

## Plan conformance

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Clean-rebuild path (stamp_clean_rebuild + any --setup rebuild) moves a folder configured with another generator aside whole, configures fresh with Ninja, rebuilds every target that lived in it, deletes the old folder only after all its targets built, puts it back on failure (rollback keeps working); a running server's engine keeps running (moved, not overwritten) | done (632eb5b2ae) |
| 2 | ninja_defs keeps refusing only where no rebuild of that folder is planned (say why) | done (632eb5b2ae) |
| 3 | Tests: fake build dir with `CMAKE_GENERATOR:INTERNAL=Unix Makefiles` through the update path -> migrated; failure path puts it back; Windows/VS generator the same | done (83fa896d89) |
| 4 | CHANGELOG bullet in the 1.4.0-beta section; REPORT with "Rules checked"; no GPU | done (this commit) |

## Tests run and results

Run one at a time, `TMPDIR=scratch`, CPU-only, with the sanctioned venv python
(`/opt/llm/saguaro/.venv/bin/python`):

- `python -m unittest tools.test_update_cli` - **59 OK** (3.9 s). The 54 pre-existing tests (unchanged behaviour: the
  refactor of `stamp_clean_rebuild`'s dispatch is behaviour-identical) plus the 5 new ones:
  - `test_a_makefiles_configured_folder_is_migrated_to_ninja` - a `build-hip/` cached with `Unix Makefiles` through
    `do_update`: moved aside, configured fresh with Ninja, its target rebuilt, `build-hip.stamp-prev` deleted, the
    engine and stamp new, no `update-prev-backup` left.
  - `test_a_failed_migration_puts_the_folder_back` - the same with the build failing: the partial fresh folder is
    dropped, the folder from before is back (engine `engine-glm-before`, stamp `src=old`, `Unix Makefiles` cache), the
    update's rollback keeps the engine from before, rc 1, no backup left.
  - `test_a_visual_studio_configured_folder_is_migrated_too` - a `Visual Studio 17 2022` folder migrates the same way.
  - `test_a_windows_install_with_a_visual_studio_folder_is_migrated` - the same on a Windows install (`.exe` engines,
    `WIN` pinned on, nothing in use).
  - `test_ninja_defs_refuses_a_folder_it_will_not_rebuild` - `ninja_defs` still refuses a `Unix Makefiles` folder
    (SystemExit) and takes a Ninja folder.
- `python -m py_compile saguaro.py tools/test_update_cli.py` - OK.

The new tests replace the HIP build (`compile_engine_hip`) - no GPU, no real compile; the folder's `CMakeCache.txt`
is the real one the migration reads (`gen_cache="real"`), so `cached_generator` / `build_folder_generator` and the
migration see the folder's true generator, and every file move/copy/rename is the real one.

## Rules checked

Rules checked: BLD-1 (every setup build is Ninja now - the migration is its handling for a folder configured with
another generator; `ninja_defs`'s refusal now stands only where no rebuild of the folder is planned), BLD-5 (the
clean rebuild's per-object freshness verdict - `engine_object_stamp_verdict` - is untouched; only the compile dispatch
below it was extracted, `clean` values unchanged), VER-3 (no pinned test weakened or removed - all 54 pre-existing
`tools/test_update_cli` tests pass unchanged; the `FakeInstall.patches` change is additive, its default preserves the
old behaviour). The rule texts live in `ref/SPEC-saguaro.md`, absent from this worktree; `spec.lock` and the `@rule`
tags are untouched (no rule's pending line or pin changed).

## GPU / manager items left to the manager

Nothing here compiles or runs an engine on a GPU. Left to the manager (GPU / real hardware):

- The scenario that found this bug, end to end on real hardware: `--update --ref v1.4.0-beta.2` on an install whose
  `build-hip/` (or `build/`, `build-metal/`, `build-sycl/`) is configured with the Unix Makefiles / Visual Studio
  generator - the migration moves it aside, configures fresh with Ninja, rebuilds every target that lived in it, and
  the engines run. (The mortar v1.4.0-beta.2 gate.)
- A real (non-faked) engine compile on each backend after the migration - CUDA / HIP / Metal / Intel - since the
  tests replace `compile_engine_hip`; the migration only orchestrates the move + the existing compile calls.
- The per-release engine build gates (GS/G1/G3/G4 on the real hosts) that exercise `build_step` / `compile_engine_*`
  on hardware.
- A Windows host run of the migration (the Windows test pins `WIN` on a Linux runner; a real Windows install also
  exercises `copy_hip_dlls` / vcvars inside the real `compile_engine_hip`, which the test replaces).

## Open questions

- **CHANGELOG section.** The plan says "CHANGELOG bullet in the 1.4.0-beta section". The only 1.4.0-beta section is
  `### Saguaro 1.4.0-beta.1 (prerelease)` (VERSION is `1.4.0-beta.1`, tagged `v1.4.0-beta.1`), so the bullet was added
  there (literal conformance, and it matches VERSION). This fix is a beta.2 blocker and is not in the released
  beta.1 notes; if the release prefers a separate `### Saguaro 1.4.0-beta.2 (prerelease)` section (and a VERSION bump
  - a release action, not taken here), the bullet moves with it.
- **Migration rebuilds every target that lived in the folder.** On a multi-engine install (`build-hip/` holding GLM +
  DeepSeek + QFN) the migration is a full rebuild of all of them, once, on the first config that needs it (later
  configs see the fresh stamps and skip). That is the plan's "every target that lived in it rebuilt" and keeps no
  engine lost when the old folder goes, but it is a long first build; a manager may want to know it is expected.
- **Engines whose names this version does not know.** `lived_build_targets` scans for this version's engine binaries
  (plus the stamp's record). An engine in the folder from a much older version whose name neither the stamp nor this
  version knows is not rebuilt - it goes with the old folder. Configs are migrated to this version's engines by
  `--update`, so such an engine is orphaned anyway; noted for completeness.
- **Windows folder move with another engine running.** The update moves the config's own engine aside before the
  build (`aside_if_in_use`), but a *different* engine running from the same build folder is not moved aside; on
  Windows a folder move with a held file inside can fail. The migration then fails cleanly and the rollback restores
  the folder (the update says so for that config). The Linux path (the mortar scenario) is unaffected.
- **Start-time `refresh_engine` still refuses.** A non-Ninja folder is migrated by `--update` / `--setup`, not by a
  start's source refresh; starting the server on such a folder (without an update/setup) still stops at `ninja_defs`
  with the new message pointing at `--update` / `--setup`. This matches the plan's scope (update + setup rebuilds).