# REPORT-int-p6b.md - the P6 wave B integration's record (PLAN-int-p6b.md)

Base: `saguaro/q1-int-p6a` = `3a4977c09b`. The scripted merge ran first (its logs and verdicts in
`MERGE-STATUS.md`, untracked, left as the script made it - the O3 precedent); the agent's part was
what its record left: **the kernel-registry merge was incomplete** (section 1), the two branches'
review nits folded in as separate commits (section 2), the two FAIL suites triaged failure by
failure (sections 3-5), the task files removed (section 6). Final tree, CPU-only: **serve 2065 ran
with the documented load-flake pair (errors=2, skipped=24), both modules OK alone** and **tools
3312 with exactly the documented pre-existing set** (7 failures + 2 errors + 33 skipped - the four
`test_tuning_tomls` merge-FAILs gone, the ZFS-sha256 flake passing this run). No GPU, no engine,
no `nvidia-smi` anywhere; the CUDA build dir compiles (nvcc 13.1), the engine's ctest ran
CPU-only with the 168 GPU-block tests excluded by name (section 5); the GPU list is section 8.

## 1. The merges (the plan's two, in the plan's order - and the completion the record needed)

| # | branch | tip | merge commit |
|---|--------|-----|--------------|
| 1 | `saguaro/q1-p6-kernel-registry` | `cbe2a44b0c` | `7db95f2464` (scripted) + **`862753b4b1` (completion)** |
| 2 | `saguaro/q1-p6-exact-verify` | `9432360618` | `e5d68e603c` (scripted) |

**The scripted merge's kernel-registry commit is partial.** `7db95f2464`'s second parent is
`3ff273dbb8` - the branch's own arch-rows merge - not the reviewed branch tip `cbe2a44b0c` (which
existed since 00:52:56, before the 01:09:07 merge). The registry half's eight commits were not in
the tree: the merge repair `59c810f912`, the registry `fe2ce124df`, the fat targets `e913ad7d1e`,
the fallback `b723873409`, the allowlist `4c14deeccc`, the scan allow `8f2a93a772`, the report
`31c9338e0b`, the review `cbe2a44b0c`. The tree's proof was in the scripted record itself: the four
`tools.test_tuning_tomls` FAILs in MERGE-STATUS.md are exactly what the missing repair re-derives
(the branch's own review: "the repair re-derives them (module 28 OK re-run here)"), and
`kernel_registry_generated.hpp` / `gen_kernel_registry.py` / `test_kernel_registry.py` /
`kernel_registry_test.cpp` / `cmake/kernel_targets_generated.cmake` were absent. The int-p6a
precedent merges the branch tips (all five second-parents the tips its report names).

**The completion merge `862753b4b1` merged the tip `cbe2a44b0c`.** Clean - no conflicts: the two
branches' `engines/qfn/CMakeLists.txt` hunks are disjoint (kernel-registry at :47 and :2240,
exact-verify at :1747 and :2191; both sides verified in the merged file), and `test_tuning_tomls.py`
took the branch side cleanly (the base side was untouched since the merge base). The plan's
conflict guidance - "keeping both; the kernel registry is the newer structure, exact-verify's
selection code goes through it" - needed no exercise: the registry (kernel-variant selection by
capability class) and exact-verify's selection code (the temperature table's verify-method
decision, `verify_method_for_request` read at `mtp.cpp:850`) are disjoint mechanisms - the registry
is inert until the launch paths are wired (the branch review's N4), and the table routes through
`sampler.hpp`'s one greedy test, not through the registry. Both are intact at HEAD.

The scripted merge's agent-file handling dropped the branches' agent files (`REPORT-p6-exact-verify.md`
and `REVIEW-RESULT.md` never entered the tree; the base's `REVIEW-RESULT.md` left with it - the
int-p6a O1 shape). The completion merge brought the kernel-registry branch's equivalents in
faithfully; the task-file step (section 6) removed them with the rest.

## 2. The nits, folded in as separate commits (the plan's "read their REVIEW-RESULT.md and fold the nits in")

Both reviews were read in full from the branch tips (`scratch/merge/review-*.md`); the reviews'
files themselves left the tree with the merges, the records survive in history (`cbe2a44b0c`,
`9432360618`).

- **`bc261e1d05` - kernel-registry N1** (the review's "fix before the wiring lands"):
  `fallback_line` concatenated an unguarded `op` (null UB; `class_id` was guarded, and
  `log_fallback_once`'s key guards a null op but passed it raw). The generator guards both sides -
  the emitted C++ reads a null or empty op as "unknown", the Python mirror (which rendered `None`
  as "None") the same - header regenerated, `gen_kernel_registry.py --check` OK. Verified:
  `tools.test_kernel_registry` 24 OK alone; a scratch TU over the header (`-Wall -Wextra` clean)
  confirms the null-guard line and the unchanged non-null ones.
- **`4c2f9f6201` - kernel-registry N2** (the review's future-chip nit): `classify_metal` matched
  the chip generation as a substring, so a hypothetical "M10" part would hit "M1" via apple7. The
  generator's emitted C++ gains `metal_token_whole` (a letter or digit on either side is no match)
  plus the empty-token guard the Python mirror always had; the mirror the same rule; header
  regenerated, `--check` OK. Verified: `tools.test_kernel_registry` 24 OK alone; a scratch TU +
  mirror script confirm `Apple M1/M2/M3/M4 Pro/M1 Ultra` classify as today while
  `Apple M10/M10/XM1/M1x/Intel UHD` classify unknown - the M10 part now falls back (portable +
  one line) instead of hitting apple7.
- **`56f00ca504` - exact-verify N2** (style): `verify_method.hpp` ends without a newline at EOF
  (the diff's `\ No newline at end of file`). The one byte; `verify_method_test`'s TU
  `-Wall -Wextra` clean over it, and the engine build compiles the header for real.
- **exact-verify N1** (report accuracy): the review corrects REPORT-p6-exact-verify.md's section 5
  - `serve/qfn_engine.py` is **not** absent: it is tracked and present (4679 lines, last touched
  `3c6b36891c`), merely untouched by the diff. Nothing to fold in this tree: the scripted merge's
  agent-file handling dropped that report with the branch's other agent files, so the correction
  lives here. Re-verified for this record: `serve/qfn_engine.py` 0-line vs the base (never edited;
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` are absent from this
  tree - the generator route `3b064de7d9` removed, the int-p6a record).
- **kernel-registry N3** (the merge repair dropped the line-range citation assertion - the values
  moved to `runtime/tuning/`, the pin moved with the data): **flagged for the manager** - the
  review's suggested remediation (pinning the runtime rows' line ranges instead) is a design call,
  not folded here; every satisfiable assertion was kept or strengthened on the branch.
- **kernel-registry N4/N5, exact-verify N3/N4/N5**: disclosures with nothing to fold - the registry
  inert until wired (the wiring is card work, section 8); the report/deviation house precedents;
  the coupled machinery's mandated-and-disclosed behaviour change (exact-verify plan item 1);
  item 3's fixture mirroring generate.cpp's loops by design (the plan says "on a fixture"; the
  card-side G1 gate is the drift guard); DRAFT-1's "per-arch tuning tables" wording vs the plan's
  binding "one temperature table" (the plan governs; the table is the single place to extend).

## 3. The integration fixes (two commits; each verified before committing)

### 3.1 `06d8d6fc5d` - the stdout lint's two exact-verify test files

`stdout_lint` failed the tree two ways (MERGE-STATUS.md's FAIL): `spec_prob_test.cpp` at 14 direct
stdout writes against the allowlist's 11 (the two-sample section added three), and the new
`verify_method_test.cpp` at 5 unlisted writes. The exact-verify branch left the lint unrun (its
review re-ran the test modules, not the lint). The fix is the lint's own documented route -
`stdout_lint.py --update` (keeps each entry's expiry, takes the tree's counts, adds new files with
the 180-day expiry): the diff is exactly the two entries (`spec_prob_test.cpp` 14,
`verify_method_test.cpp` 5 `expires:2027-06-16`; 278 allowlisted files, 1871 writes), `stdout_lint`
ok. The house pattern for a test binary is the allowlist - `kernel_registry_test.cpp` prints its
pick table the same way (`4c14deeccc`, "the house pattern"); the served engines' mains stay off the
list and go through the protocol writer.

### 3.2 `d6fc61ad75` - mtp.cpp includes the temperature table's header

The plan's CUDA build dir found it: `'verify_method_for_request' is not a member of
'strata::core'` at `mtp.cpp:849` - the branch's `set_draft_sampling` reads the table's API
(`verify_method_for_request`, `VerifyMethod::kRejection`) but only `verify_method_test.cpp` ever
included `verify_method.hpp`; every other mention in `mtp.cpp` was a comment. Latent until this
run: the branch's three test targets are single-TU (`spec_prob_test`, `verify_method_test`,
`coupled_draft_test` each compile their own file, never `mtp.cpp`), the branch ran no full engine
build, and the scripted merge's build was `SAGUARO_QFN=OFF` - `strata_engine`'s `mtp.cpp` TU had
never been compiled in this line. The fix is the include-what-you-use line beside `spec_prob.hpp`
(the table and the rejection sampler are the two halves of one sampling path); no code changed.
After it: the build goes 100% and all seven merged-code test modules pass (section 5).

## 4. The scripted merge's other FAILs, triaged (no code changed)

- **serve-tests' two errors** - the documented load-flake pair (int-140b2's pair, int-p6a section
  4): `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` and
  `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`
  - the real-start subprocess timeouts (`wait(15)` after SIGINT). This run's full serve suite hit
  them twice (the run and the clean re-run); alone: `serve.test_load_crash` 18 OK,
  `serve.test_starting` 24 OK - the int-p6a numbers. The pair's code is 0-line vs the base
  (`test_starting.py`, `test_load_crash.py`, `server.py`, `telemetry.py` all 0-line; the only
  serve/ diff vs the base is the generated `env_switches.py`, 2 lines - the two removed switches).
  The host ran at load 18-28 through both runs (the cards serve other work); the timing race is
  environmental. Listed, not fixed - the int-p6a section 4 shape.
- **tools-tests' pre-existing set** (section 5's run): the int-p6a section 5 list minus the
  ZFS-sha256 flake (which passed this run): `test_glm_oracle` + `test_shards` (ERROR - `ref/`
  absent, gitignored, environmental), `test_api_doc.test_no_unmapped_route_families` (POST /slots/
  unmapped), `test_rename_upstream` x2 (the rename tools' file residue - the exception-list design
  call REPORT-int-14b item 4 left for the manager), `test_repo_tidy` (section 6). The log's
  `FAIL: the on arm's mean KL ...` line is the `ds4_w4a8_kl` card-test parsing's own
  simulated-verdict output, not a test failure (int-p6a section 2, int-p3a's same line).
- **The three engine-ctest failures** (section 5): all host/toolchain environmental, all running
  0-line-identical-to-base code (`src/platform/`, `src/kernels/cpu/`, `cmake/` 0-line vs the base):
  `pool_tasks_test` (deterministic 180s timeout - the scenario loop cannot seat 2+ pool threads on
  this 2-NUMA host's current CPU configuration; a direct run times out at 60s too), `pool_cores_test`
  (the NUMA topology assertion "the workers sit on the topology's cores, in its order" fails on
  this host's topology), `ggml_tq_overlay` (CMake 3.31 rejects `CONFIGURE_DEPENDS` in script mode -
  latent in the tree, registered only in CUDA/HIP builds, which this worktree never ran until this
  one; the fix belongs to the overlay's owner, not an integration). Listed, not fixed.

## 5. The test runs (CPU-only, one suite at a time, logs in `scratch/int-p6b/`)

Modules and lints, one at a time, before the suites:

- `tools.test_tuning_tomls` OK (the scripted run's four merge-FAILs gone - the branch's repair
  `59c810f912` arrived with the completion merge); `tools.test_kernel_registry` 24 OK (after the
  merge and after each nit fold); `gen_kernel_registry.py --check` OK (after each regeneration).
- `stdout_lint` ok (278 files / 1871 writes, after `06d8d6fc5d`); `no_include_source` ok (1590
  sources); `layering` rc 0 (7 edge classes, 106 sites - identical to the merge baseline);
  `check_hip_compat` ok; `check_pre75` ok (174 CUDA sources); `gen_env_switch_table --check` rc 0.

Builds:

- **The CUDA build dir** (`scratch/int-p6b/qfn-cuda`): `cmake -S engines/qfn -DCMAKE_BUILD_TYPE=Release
  -DSAGUARO_ENABLE_CUDA=ON -DSAGUARO_BUILD_TESTS=ON`, nvcc 13.1 (V13.1.115, `/usr/local/cuda/bin` -
  not on PATH; the build exports it), the engine's default `CMAKE_CUDA_ARCHITECTURES=120` (CUDA 13
  dropped sm_60/70; the pre-sm_75 tier is a CUDA 12.x host's job - section 8). `make -j12` (the
  host at load 22-28, 40 cores - "-j as the host allows"). First pass failed at `mtp.cpp` (the
  include bug, 3.2); after the fix: **100%, 0 compile errors**. No GPU touched: compilation only,
  no device queries at configure, no POST_BUILD steps (verified).
- **Top-level** (`scratch/merge/build`, `SAGUARO_QFN=OFF` as the script configured): reconfigure
  rc 0; build "ninja: no work to do" (no top-level-compiled file changed since the scripted build -
  verified by the diff's paths).

ctests:

- **Engine, CPU-only** (`ctest --test-dir scratch/int-p6b/qfn-cuda -E <the GPU-block exclusion>`):
  **128/131 passed**. The exclusion is the 168 tests CMake registers inside the
  `SAGUARO_ENABLE_CUDA/HIP` blocks (extracted by nesting-tracked parse of `engines/qfn/CMakeLists.txt`,
  `scratch/int-p6b/gpu_tests.py`; the `native_expert_parity_${_name}` foreach expansions covered by
  the family pattern) - no GPU binary ran. The 3 failures are section 4's environmental trio.
  **All seven merged-code modules pass**: `kernel_registry_test`, `verify_method_test`,
  `spec_prob_test` (14.59s, the two-sample section), `coupled_draft_test`, `arch_defaults_test`,
  `nv_defaults_test`, `arch_kernel_map_test`.
- **Top-level** (`scratch/merge/build`): 83/94 passed + the **same 11 "Not Run"** as the scripted
  run, one for one (the GPU tests a CPU-only configure does not build - the house's PASS shape,
  MERGE-STATUS's own note).

The two suites (`CUDA_VISIBLE_DEVICES=` `TMPDIR=scratch/int-p6b`, mock engines only):

- **serve** (`python -m unittest discover -s serve -t .`): `Ran 2065 tests ... FAILED (errors=2,
  skipped=24)` - the documented flake pair (section 4), twice (the run and the clean re-run,
  `serve-tests.log` / `serve-tests-rerun.log`); alone: 18 OK + 24 OK. The count and skip number are
  the int-p6a base's own (2065, skipped=24).
- **tools** (`tools/run_tests.py`): `Ran 3312 tests ... FAILED (failures=7, errors=2, skipped=33)`
  (`tools-tests.log`) - exactly the documented set: the two `ref/` import ERRORs, api_doc's
  POST /slots/, the two rename residues, repo_tidy (section 6), plus the three flakes
  (`p40_sweep_disk` x1, `setup_tui` x2 - alone: 13 OK + 25 OK, the int-p6a numbers). Against the
  scripted run's 12 failures: the four `test_tuning_tomls` gone (the repair) and the ZFS-sha256
  flake passing this run. 3312 vs the scripted 3287: the completion merge's new test modules
  (`test_kernel_registry` 24 + the repair's row pins).
- `tools.test_repo_tidy` alone after the task-file removal: flags `docs/REVIEW-LINT.md` only
  (section 6); with this report committed, it grows by this report - the house pattern (int-p3a's
  N1: "this run's own REPORT-int-p3a.md, the house pattern, count stale on HEAD").

## 6. The task files leave the tree (`811f6efc1a`)

`git rm` of the four tracked task files: `REPORT-int-14b.md`, `REPORT-int-p6a.md` (the base's
integration records, tracked since before this wave) and `REVIEW-RESULT.md`,
`REPORT-p6-kernel-registry.md` (the kernel-registry branch's agent files, which the completion merge
brought in faithfully; the scripted merge had dropped the exact-verify branch's equivalents - the
tree keeps the house shape: integration records live in history, the product tree carries none).
`docs/REVIEW-LINT.md` stays: a legitimate doc the task-file regex false-positives on - the
doc-vs-regex design call REPORT-int-14b item 5 left for the manager (rename the doc or exempt
`docs/`). The untracked working files stay per the O3 precedent: `PLAN-int-p6b.md` (this run's
plan, itself past the shared info/exclude), `MERGE-STATUS.md` and `.merge-rc` (the scripted merge's).
The removed files' names survive in this tree only as comment citations of review findings (the
house's habit); nothing reads them at runtime (checked).

## 7. Files changed (the commits above; this report is the last)

- `862753b4b1` (merge): `include/saguaro/config/kernel_registry_generated.hpp`,
  `cmake/kernel_targets_generated.cmake`, `tools/gen_kernel_registry.py`,
  `tools/test_kernel_registry.py`, `engines/qfn/src/kernels/kernel_registry_test.cpp`,
  `engines/qfn/CMakeLists.txt`, `tools/test_tuning_tomls.py`, `tools/tuning_schema.py`,
  `tuning/ds4.toml`, `tools/lint/stdout_allowlist.txt` (+ the branch's agent files, removed in
  `811f6efc1a`).
- `bc261e1d05` + `4c2f9f6201`: `tools/gen_kernel_registry.py`,
  `include/saguaro/config/kernel_registry_generated.hpp` (the nits; the header is generated - the
  generator is the source of truth).
- `56f00ca504`: `engines/qfn/include/strata/core/verify_method.hpp` (the EOF newline).
- `06d8d6fc5d`: `tools/lint/stdout_allowlist.txt` (the lint's own `--update`).
- `d6fc61ad75`: `engines/qfn/src/core/mtp.cpp` (the one include line).
- `811f6efc1a`: the four task files removed.
- `REPORT-int-p6b.md` - this report.

No shipped behaviour changed beyond the branches' own (the fixes are a generated allowlist, an
include line, the nits' guards on an inert header, and removals). `serve/qfn_engine.py` 0-line vs
the base (never edited; the generator route is absent by design - `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py` not in this tree). No test weakened: the lint fix is the
lint's own regeneration, the task-file removal the plan's own step, every suite result reported as
run - flake pairs included.

## 8. GPU / build work owed to the manager (none run here)

- **The engine's GPU tests** - the 168 GPU-block ctest tests excluded by name from this run's
  ctest, the two reviews' lists inside them: `spec_verify_parity` (the GPU verifier of the
  rejection band - exact-verify's review notes the `.cu` diff is comments only), the G1
  greedy-identical gate (`tools/gate/g1.py`) on the fixed prompt set, the coupled-machinery speed
  A/B on/off (the reason the removed `SAGUARO_SPEC_MIN_TEMP` existed), a real-model draft on/off
  check (the fixture is synthetic).
- **The kernel-registry's card work**: the launch-path wiring (the review's N1 - the op guard - is
  fixed by `bc261e1d05`, wiring first in its list) + the plan's "one combined card load per
  architecture we own": sm_61 (Paul/P40), sm_75 (mangonel/T4), gfx1201 (mortar/R9700), gfx1036
  (the not-run card - portable + one line), the Mac (Metal).
- **The full builds**: CUDA 12.x (the P40 box - CUDA 13 dropped sm_60/70, so the pre-sm_75 tier
  cannot be built here; this run's build was nvcc 13.1 at the default arch 120 only), CUDA 13.x
  beyond the default arch, the HIP gfx906 build, the Mac Metal build, the `SAGUARO_QFN=ON` parent
  build, the fat-list's build consumption (a per-host build change - Ken's/manager's call).
- **int-14b's owed items ride unchanged** (REPORT-int-14b's list, via REPORT-int-p6a section 8:
  the on-card Ledger table, the reconcile run's exact sources, the route-allocs CPU test binaries
  under `TAB`/`--wrap`, the engine's `settings_file_test` under its ctest seat).

## 9. Open questions / observations for the manager

1. **O1 - the scripted merge's kernel-registry second parent**: `7db95f2464` merged `3ff273dbb8`
   (the branch's arch-rows merge), not the tip `cbe2a44b0c` that existed 16 minutes before the
   merge - the int-p6a merges all took their branches' tips. The tree is correct now (the
   completion merge `862753b4b1`), but the merge script's choice is worth a look: whatever made it
   take the intermediate commit will do it again on the next wave.
2. **O2 - `saguaro/q1-int-p6c` is built on the partial state**: `b4159118e3`'s first parent is
   `e5d68e603c` - this branch's pre-completion HEAD. Whoever composes the waves should know
   int-p6c does not carry the registry half (nor this run's fixes); if int-p6c is meant to sit on
   the completed int-p6b, it needs a merge of `811f6efc1a` (this branch's tip at report time).
3. **O3 - the three environmental engine-ctest failures** (section 4): `pool_tasks_test`'s
   deterministic timeout on this 2-NUMA host, `pool_cores_test`'s topology assertion, and
   `ggml_tq_overlay`'s CMake-script-mode incompatibility. The first two are host configuration;
   the third is latent in the tree for any CUDA build on a CMake that rejects `CONFIGURE_DEPENDS`
   in script mode - the overlay's owner may want it (out of an integration's scope).
4. **O4 - the report is committed against the plan's "REPORT-int-p6b.md untracked" note.** The run
   brief says commit it; the house way is a force-add past the shared info/exclude (which names
   `REPORT-int-p6b.md`, line 1771), as REPORT-int-p6a/int-14b and int-p3a's are (the p11-os-prep
   run deviated the same way, disclosed and accepted). Disclosed here per that precedent.
5. **O5 - kernel-registry N3's remediation is the manager's call**: the line-range citation check
   no longer exists (the values moved to `runtime/tuning/` with the arch-rows merge); if it is
   wanted back, the review's suggested home is pinning the runtime rows' line ranges.
6. **O6 - `docs/REVIEW-LINT.md`'s regex false positive stands** (REPORT-int-14b item 5's design
   call: rename the doc or exempt `docs/`); `test_repo_tidy` flags it + this report (the house
   pattern), and nothing else.
7. **O7 - the exact-verify review's N1 correction is recorded in section 2** (the branch's report
   is not in the tree to fix): `serve/qfn_engine.py` is present, tracked, 4679 lines, 0-line vs
   the base - "absent" was wrong; what is absent are `engines/qfn/serve/server.py` and
   `tools/saguaro/extract_qfn_engine.py` (the generator route `3b064de7d9` removed).
8. **O8 - `MERGE-STATUS.md`, `.merge-rc` and `PLAN-int-p6b.md` left untracked** (the scripted
   merge's working files + this run's plan; the O3 precedent; the plan file is itself past the
   shared info/exclude, line 1770).

## 10. Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary run (the engine ctest excluded the 168 GPU-block
  tests by name; the serve/tools suites are mock-engine CPU-only with `CUDA_VISIBLE_DEVICES=`), no
  engine, no `nvidia-smi`; the CUDA build compiles only (nvcc 13.1, no device queries at configure,
  no POST_BUILD - verified).
- **Worktree containment:** every read/write inside the worktree; no path outside it (the system
  toolchain - `/usr/local/cuda/bin/nvcc` on PATH for the build, `/opt/llm/saguaro/.venv/bin/python`,
  cmake/ninja/make/ctest/g++ - is a tool, not content; the one git-side read was `git check-ignore`,
  which git answers from inside the worktree). No `cd`, no `cd ..` after the one stray (the shell's
  cwd reset; nothing outside the worktree touched). No `/tmp`, no `/opt/llm`, no other `/data/llm`.
- **Relative paths only** for the repo; temp files and logs under `scratch/` (`scratch/int-p6b/`
  for this run's, `scratch/merge/` the scripted record's), gitignored.
- **Committed after each step;** `git add`/`git rm` named paths only - never `git add -A`. No
  `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines. No `git stash`, no `pkill -f`/`pgrep -f`.
- **`serve/qfn_engine.py` never edited** (0-line diff; the generator route absent by design).
- **The plan's suites one at a time** (serve, then tools; the triage modules alone, one at a time);
  no sub-agents; no questions asked (unattended).
- **No test weakened** to pass; the pre-existing and environmental sets listed not fixed, per the
  plan and the house pattern.