MERGE-WITH-NITS

# REVIEW-RESULT - p11-prebuilt-packages (P11 item 6, step 1: the packager + the install side)

Independent read-only review of `git diff 3e8b7b5176..HEAD` (base int-14c; HEAD fba60979fb) against
PLAN-p11-prebuilt-packages.md, ref/PLAN-migration.md:323 (P11 item 6 "Prebuilt packages (two CUDA, Windows)") and
REPORT-p11-prebuilt-packages.md. Five commits in range: step 1 085d469bb3 (the packager), step 2 96b9845b4b (the
install side + stamp-read hardening), step 3 5c74a0d45d (the plan's test), hygiene 55d960c9d0 (trailing newlines, no
content change), the report itself fba60979fb. Every claim below re-verified first-hand; the plan's test module
re-run here (13 tests, OK, CPU only).

## What the change is

Purely additive: 5 files, +1075/-0, 0 deletions anywhere. tools/package/build_package.py (new, 528 lines, stdlib
only) packs one finished stock build dir into one package per (backend, toolchain, arch set) - the engines a stock
build dir holds, the shared libraries beside each engine (saguaro.py's ENGINE_RUNTIMES naming, both generations -
the packager's tuple at tools/package/build_package.py:83-85 is byte-identical to saguaro.py:4592-4594),
strata-device where the engine's sibling carries it (the convention serve/qfn_engine.py:4524 probes), and a
manifest with the build stamp + options, the arch list, the toolchain and a sha256 + size per file, packed
.tar.zst (tar + the `zstd` program) / .zip by the output extension, written atomically. saguaro.py +115/-0, one new
section before --update (single hunk @@ -4278,6 +4278,121 @@): install_engine_package (saguaro.py:4310) unpacks to
a staging folder and checks EVERY file's SHA-256 + size against the manifest BEFORE anything is copied - a refusal
creates no engine dir (the mkdir is at saguaro.py:4335, after the proof) - then copies, applies modes, writes
<target>.stamp through BS.write_stamp and the MAYA-BUILD.json meta (key set matching the CUDA compile_engine meta at
saguaro.py:3558-3560, plus entrypoints/prebuilt/package), so engine_stamp_verdict (saguaro.py:4127, reads
BUILD/<target>.stamp) and stamp_clean_rebuild (saguaro.py:4191, reads MAYA-BUILD.json) read the same records a
local build leaves; find_installed_engine (saguaro.py:4371) + engine_exe_in (saguaro.py:4298) the lookup.
tools/test_engine_package.py (new, 228 lines, 13 tests) and tools/package/__init__.py (the folder is a package for
the suite's one `unittest discover -s tools` command - tools/run_tests.py:48 discovers test_*.py under tools/ with
tools/ as top level; the new module sits there and imports saguaro the way ~10 existing tool tests do).

## Plan conformance

| # | plan item | status |
|---|---|---|
| 1 | Read ref/PLAN-migration.md P11 item 6, ref/DECISIONS.md Q14/Q15/VER-3, saguaro.py's engine_component/package code | done - the report cites them (ref/PLAN-migration.md:323, ref/DECISIONS.md:28-29; citations verified present) and the implementation keys on the (backend, toolchain, arch set) triple per D-014/D-015 (tools/package/build_package.py:4-5, default_out_name :433-442 keeps the two CUDA toolchains and the arch sets from colliding) |
| 2 | tools/package/build_package.py: one package per (backend, toolchain, arch set) from a finished stock build dir - engines + libs + strata-device, a manifest (build stamp, arch list, toolchain, sha256 per file), .tar.zst (Linux) / .zip (Windows) | done (085d469bb3, stamp-read hardening 96b9845b4b) - all named pieces present and tested (tools/test_engine_package.py:92-141) |
| 3 | saguaro.py install side: verify the manifest + hashes, unpack into the engine dir, record it the way a local build is recorded (--update and the build-stamp check treat it the same) | done (96b9845b4b) - verify-before-copy (saguaro.py:4329-4334), record via BS.write_stamp + MAYA-BUILD.json (saguaro.py:4354-4363), record compatibility pinned by test_installed_is_recorded_the_way_a_local_build_is (tools/test_engine_package.py:168-183) |
| 4 | No CI upload, no download URL yet (step 2) | done - absent by design: no download/upload code, no CLI flag beyond the packager's own; the install side takes a path (saguaro.py:4283-4289) |
| 5 | Tests: CPU, a fake build dir -> package -> install -> the engine lookup finds it; a tampered hash refuses | done (5c74a0d45d) - 13 tests, re-run here `python -m unittest tools.test_engine_package -v`: 13 OK; the flow (tools/test_engine_package.py:145-166) and the refusals - same-length content tamper, size tamper, tampered strata-device, each with nothing installed (tools/test_engine_package.py:193-215) - all present |
| 6 | "REPORT-p11-prebuilt-packages.md untracked" | done with a disclosed deviation, flagged to the manager: the report is written AND committed (fba60979fb, `git add -f` past the shared info/exclude that names it - line 1719, verified via `git check-ignore --no-index`, the repo's own output), because the run brief instructs the commit; the house precedent is real and verified in git log (REPORT-int-14c.md 3e8b7b5176 and REPORT-int-14b.md edc1808e66, each force-added past the same exclude with the same disclosure), and this repo's own review history rules on exactly this deviation twice - df7ac3d323 (int-1311c) and 3f0bdc9dc1 (int-1311d): substance met, untracking belongs to the rc final commit, not a blocking finding. The plan's item is met in substance; the manager may overrule the tracking at the rc final commit |

No plan item is skipped or left for later; nothing the plan binds was deferred. The plan names no pre-existing test
module, so tools/test_engine_package.py is the only module run (per the run brief, one at a time).

## Checks the brief names

- **Correctness bugs.** None blocking. The archive paths are zip-slip guarded on both formats (tools/package/
  build_package.py:112-122 `_plain_relative` checked on every tar/zip member before extraction, :388, :402; tar
  extraction also uses `filter="data"`, :403). The manifest's required fields, per-file sha256 (64 hex) and size are
  checked on read (:283-316). Verify happens wholly before any write into the engine dir, so a tampered package
  installs nothing and creates nothing (saguaro.py:4329-4335) - pinned by three tests. The stamp the install writes
  is at engine_dir/<target>.stamp, the exact place engine_stamp_verdict (saguaro.py:4152) and stamp_clean_rebuild
  (saguaro.py:4208) read, and the local build writes it too (saguaro.py:2136, :3562, :3872, :3936). The meta's
  empty-string fields stay falsy for the readers that fall back (`meta.get("llama") or ROOT/...`, saguaro.py:4213).
  The remaining findings are nits N1-N5 below, all latent (no caller of the new API exists outside the test -
  grep-verified) or hardening for step 2.
- **Feature OFF = unchanged.** Verified: the diff is 0 deletions; saguaro.py's change is one new section of three
  functions + one exception class with no callers anywhere in the tree (serve/, tools/, root) except the new test;
  no existing line, flag or path is altered. Nothing runs at import (the `from package import build_package` is
  function-local, saguaro.py:4326, resolving through the tools/ path saguaro.py:94 carries; no other module named
  `package` exists in the tree - verified by find). `import saguaro` re-run here: clean.
- **Locks / threads / stdout.** None: no lock in the new code (nothing to nest), no thread, no stdout change to any
  existing path (the packager's CLI prints two lines on success only, tools/package/build_package.py:521-523).
- **Generated file.** serve/qfn_engine.py and engines/qfn/serve/server.py are not in the diff (`git diff
  --name-only`: 5 files, neither listed) - 0-line diff, the rule moot and honoured.
- **Tests really exercise the change.** Yes: the 13 tests drive the real packager (build_package -> write_archive
  -> unpack_package -> verify_payload, both formats), the real install side (install_engine_package,
  find_installed_engine, EnginePackageError) and the record compatibility through build_stamp.read_stamp and
  saguaro.read_json - not mocks. No pre-existing test touched, so nothing answered->refused and no assertion
  weakened (the diff is additive; `git diff --name-only` shows no test file besides the new one).
- **No paths outside the repo, no secrets.** The new code uses only repo-relative paths (ROOT/BUILD globals, the
  packager's HERE/ROOT). The only absolute-path strings in the diff are fake fixture data (tools/
  test_engine_package.py:57, a lib_dirs entry never opened) and the report's citation of the exclude line (git's
  own machinery, verified via `git check-ignore --no-index`, not a path read). No keys, tokens or credentials
  anywhere in the diff.
- **Report accuracy spot-checks.** Line counts verified (528 / 228 / +115-0); the ENGINE_RUNTIMES tuple matches
  saguaro.py:4592 exactly; the exclude claim verified; the precedent commits verified; the report's "4 files, 884
  insertions" was accurate at writing time (before the report's own commit). Two wording nits: N6, N7 below. The
  layering-lint claim (tools/lint/layering.py, warn-only) was not re-run - it is not a test module the plan names.

## Findings by severity

### Blocking

None.

### Nits (none blocks the merge; N1/N2/N5 are worth picking up in step 2)

- **N1 (logic wart, latent).** saguaro.py:4365: `primary = target if target in exe else (target or next(iter(exe),
  None))` - the `target in exe` guard is dead: when `target` is given but is NOT in the package, the else branch
  still returns `target` (truthy), so `primary` names a target that was not installed instead of falling back to the
  first entrypoint. No caller passes a foreign target yet (the test uses target=None); step 2's wiring should make
  the fallback real.
- **N2 (hardening, crafted-manifest edge).** tools/package/build_package.py:297-309 validates a file entry's path,
  sha256 and bytes but not the type of `mode`; saguaro.py:4344 then does `item["mode"] & 0o777`, and a non-int mode
  (a manifest repacked with the payload consistent) passes verification and crashes the install with TypeError after
  the copy - `except OSError` at saguaro.py:4345 does not catch it, leaving a half-installed engine dir with no
  stamp/meta (which find_installed_engine then reads as "not there", so no false positive). Note the trust boundary
  itself: the manifest travels inside the archive, so hash verification catches corruption and file tampering (the
  plan's scenario, tested) but not a fully repackaged package - a trust anchor (signing or an out-of-band digest)
  is step 2's download-URL concern. Validate `mode`'s type in _check_manifest when step 2 lands.
- **N3 (minor artifact).** tools/package/build_package.py:355-370: in the tar branch, if tarfile.open/addfile throws
  mid-write, the intermediate `<out>.tmp.tar` beside the output is left behind (the `finally` at :369-370 unlinks
  only the .tmp; the tar is unlinked at :365 only on the zstd path). No effect on a completed package.
- **N4 (operational note for step 2/CI).** tools/package/build_package.py:164-171 reads a build dir's stamps only
  at `build_dir/<target>.stamp`. A dev-style qfn folder (build/qfn/) carries its stamp one level up
  (build/saguaro-qfn.stamp - saguaro.py:3936 writes it there, and tools/build_stamp.py:131-133 documents the
  two-levels-up convention), so packing build/qfn/ directly would yield a package with no stamp and the install
  would write none (--update then rebuilds - the honest, tested path, tools/test_engine_package.py:217-224). The
  plan names a stock build dir (build/, where the stamp IS at the top), so this is a note for whoever cuts packages
  from dev folders, not a defect of the plan's scope.
- **N5 (latent mismatch, no caller yet).** saguaro.py:4298-4307 (engine_exe_in) maps target "maya" to
  saguaro-glm, but a metal local build's EXE is build/maya-metal (saguaro.py:1452), so find_installed_engine's
  local-build fallback (saguaro.py:4384) would return None for a metal local build asked for "maya". Prebuilt
  installs are unaffected (their entrypoints come from the manifest, and "maya-metal" is a known program->target at
  tools/package/build_package.py:74, so engine_exe_in's fallback maps it correctly). Revisit when step 2 wires the
  lookup into start/install checks.
- **N6 (report wording).** REPORT-p11-prebuilt-packages.md:179-180 claims "no /tmp" for the whole run, but the code
  under test uses the system default temp dir for staging (saguaro.py:4325-4328 and tools/package/build_package.py:391
  both `tempfile.TemporaryDirectory()` with no dir) - the house rule allows it ("the suite writes only under
  scratch/ and the temp dir", tools/test_engine_package.py:12-13, and saguaro.py:3749 sets the precedent), so this
  is not a violation; only the report's blanket wording overstates. The test module's own temp dirs ARE under
  scratch/ (tools/test_engine_package.py:68), and scratch/ was verified empty after the run.
- **N7 (report wording).** REPORT-p11-prebuilt-packages.md:6 says "Three commits, one per step"; the range carries
  five - the hygiene commit (55d960c9d0, trailing newlines, no content change) and the report's own commit
  (fba60979fb) came after the report's table was written. Both are meta and disclosed in their commit messages; the
  table is accurate about the work commits.

### Observations (not findings)

- A multi-engine package carries ONE build stamp (targets[0]'s - tools/package/build_package.py:256-263) and the
  install writes it for every target (saguaro.py:4353-4355). The plan's wording is singular ("a manifest (build
  stamp, ...)") and the report discloses this (open question 2, REPORT-p11-prebuilt-packages.md:159-163); a
  multi-engine package would want a per-target stamp map before it is cut. The single-engine case - the common one -
  is exact.
- Installing over an existing build/ overwrites the engines, libs, stamps and MAYA-BUILD.json in place with no
  staging of the old records aside (saguaro.py:4336-4339). Nothing calls it yet; step 2's --update integration
  should decide the backup policy (cf. stage_update_prev, saguaro.py:4603) before any CLI surfaces an install over a
  live build.
- The meta the install writes matches the CUDA compile_engine meta's key set (saguaro.py:3558-3560 vs 4356-4362);
  the intel/hip/metal metas carry an extra "backend" key the installed meta lacks, but the readers that branch on it
  (saguaro.py:3990-4007) also test `meta.get("src") == src`, which is "" for a package install, so they fall through
  to rebuild - the same shape a CUDA build has. Consistent; noted for completeness.

## GPU / real-machine work owed to the manager

None from this change itself (pure Python file operations - no GPU code, no engine binary, no card, nothing compiled;
the packager reads a folder and writes an archive, the installer hashes files and copies them). The report's list is
verified accurate and stands as the manager's:

1. Packing a REAL stock build dir (build/, build-hip/, a dev folder) end to end - in particular that strata-device
   lands beside the engine where the packager looks for it (CMake sets no RUNTIME_OUTPUT_DIRECTORY for it;
   serve/qfn_engine.py:4524 expects it as the engine's sibling, so a QFN build must put it in build/qfn/ - report
   open question 4, worth confirming before the first CI package is cut).
2. Cutting the two CUDA packages (D-014: a CUDA 12.x build for sm_60-70, a CUDA 13.x build for sm_75+) and the
   Windows package (D-015), and installing each on a real machine of its kind (the .zip format and the (backend,
   toolchain, arch set) keying are built for this but unexercised on Windows here).
3. The --update integration (step 2): the download URL, the CI upload, the "prefer the installed prebuilt over a
   rebuild" logic, the backup policy of an install over a live build (observation above), and the trust anchor for
   the manifest (N2).

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - no plans/ directory
exists here; the change is purely additive, touches no existing code path, and weakens or removes no DECIDED rule's
test - VER-3's lock is untouched, as the report states). tools/review_lint.py (present here) run on this file: OK.

## Run notes

REVIEW-RESULT.md the only file written (and, per the house pattern of df7ac3d323 / 90e6c05592 / 3f0bdc9dc1 and the
run brief, committed as the only file - named path, force-added past the shared info/exclude that names it at line
42, never `git add -A`); no code edited, nothing else committed. Tests run: the plan's one module, one at a time -
`/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_engine_package -v` (13 tests, OK, 0.278s) - plus
read-only checks (`import saguaro` clean; `git check-ignore --no-index` on the two exclude citations; greps and
file reads inside the worktree only). No GPU, no engine, no nvidia-smi, no network; no cd, no git stash, no
pkill -f/pgrep -f; no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines; the
session was already in the worktree and relative paths were used throughout (the one absolute path typed is the
venv python the brief excepts).