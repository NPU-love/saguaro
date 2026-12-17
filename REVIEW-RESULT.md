# REVIEW-RESULT.md - review of the int-1311a integration at HEAD 3aac293404

**Verdict: MERGE-WITH-NITS.** No blocking finding. The nine `--no-ff` merges, every conflict resolution, the two
integration fixes and the whole post-review fix pass (`3ddc50c7d0`, `22136fa676`, `1af1c7bba2`, `3aac293404`) were
re-verified against PLAN-int-1311a.md and REPORT-int-1311a.md; the plan's CPU suites were re-run here (serve 2060 OK,
tools the disclosed seven); the three manager-owned items below (drop the tracked task files at the merge, rule on the
226k-core CHANGELOG gap, the owed GPU/real-box builds and card tests) are disclosed in the report and stand.

This is a re-review after the previous FIX-FIRST review (`f56c6a3a13`). Its one blocking finding (the missing
mac-slotgive CHANGELOG bullet) is fixed (`3ddc50c7d0`, the section now carries eight distinct bullets - counted here);
findings 2/3 and nits 4-7 were answered in the addendum / FIX-REPORT as described below.

## Diff scope (disclosed, as the previous review did)

The brief's `git diff 84a81a62e8..HEAD` is the 1.3.9 line's diff (318 files, -72345: the 1.3.9 -> 1.3.10 release
content, reviewed elsewhere; `84a81a62e8` is merge 1's second parent). The integration's own diff is
`d252157ace..HEAD` (base v1.3.10 per the plan; 45 files, +3140/-68) - that is what was reviewed, file by file.

## Plan conformance (PLAN-int-1311a.md, every item)

1. **Base = release/1.3.x = v1.3.10** - done. Merge 1's first parent is `d252157ace`; the first-parent chain
   `d252157ace -> 05ed1d581e -> ... -> 4f84ea4a1e` verified (`git rev-list --parents`); VERSION `1.3.10` (item 5).
2. **Check ../../sup/STATUS.md before each merge; skip any not yet reviewed and list it** - done to the extent the
   worktree allows. STATUS.md sits outside the worktree and is unreadable from it (verified; the coder and I are both
   bounded). The disclosed proxy - a tip-level `REVIEW-RESULT.md` of the branch's own - was applied; every merged
   branch has one (verdicts re-read), and the skips are listed in the report (item 3).
3. **Merge the enumerated branches, one --no-ff each** - done: nine merges, all true two-parent commits, second
   parents matching the report's table exactly (`84a81a62e8`, `5db2616294`, `adb00a77a9`, `c6eeb5493b`, `9551bd9a97`,
   `5e727bf276`, `7fe089b259`, `a2dc14908f`, `848c16b4b4`). Skipped and listed, per the gate: `q1-bench-gen-batch`,
   `q1-gate-tmp-cleanup`, `q1-stop-save-backlog` (no tip-level review) and the **grow half** of
   `q1-hip-batch-fault-grow` (its tip `87360d57d4` carries only an inherited review; only the reviewed 226k core was
   merged - a disclosed partial merge of a listed branch, conservative). Contributor PRs #19-#23 not merged, as the
   plan says. Every merge commit carries none of the task files (verified: zero REPORT/REVIEW/FIX/PLAN paths in all
   nine - the house practice the merge into release/1.3.x must repeat, finding M1).
4. **After each merge: the CPU test suites (serve + tools) + the CUDA QFN build; fix merge breakage in
   "int-1311a integration fix:" commits** - the CPU suites: done, at every point (the report's table; the final pass
   reproduced here - see Tests). The **CUDA QFN build: deferred, and impossible on this host** - `nvcc` is absent
   (verified: `nvcc: command not found`), so neither the coder nor any reviewer can run it in this worktree; the CPU
   QFN build (CUDA/HIP off) was run instead (report: rc=0, 70 targets; reproduced here: `cmake` configure rc=0, the
   `grow_wait_test` and `vram_park_pick_test` targets - merge 7's CMakeLists conflict kept both - built and passing
   via ctest 2/2). The real CUDA/HIP/Metal compiles are on the manager's owed lists. I do not count this as a
   coder-skipped item: nothing executable was declined, the substitute is the maximum the host allows, and the
   deferral is disclosed in the report and FIX-REPORT; the manager should rule the substitute acceptable or run the
   CUDA build on a toolkit box (finding M3).
5. **VERSION stays 1.3.10** - done (`cat VERSION` = 1.3.10; `serve/test_update.py`'s version pin passes in the serve
   suite; the disclosed CHANGELOG placement - the 1.3.11 section below 1.3.10, CHANGELOG.md:150 vs :22 - follows from
   that pin).
6. **One CHANGELOG section "### Saguaro 1.3.11 (unreleased)" with each branch's bullet, deduplicated** - done: eight
   distinct bullets counted in the section (p40, setup, ctx-bar, overalloc, wait-forever, grow-or-wait,
   metal-ctx-check, mac-slotgive), no duplicates. The previous review's blocking finding (the mac-slotgive bullet) is
   fixed and the bullet is assembled from the branch's own commit messages, not invented. The one gap is the
   **226k core**: the merged core fix (`batch_row_bound`) has no bullet - see finding M2 (manager's ruling; the
   previous review already routed it there and I concur it is not a plan-required item: the plan lists
   `q1-hip-batch-fault-grow`, whose tip was skipped and listed, and the branch's bullet describes unmerged grow
   content; a core-only bullet would have to be authored).
7. **Never weaken a test** - done. The only two test edits in the diff were verified line by line:
   `serve/test_think_budget.py:13` (the bare `import models` -> `from serve import models`, the package-qualified
   form the other eleven sites use - an import fix, no assertion touched) and `serve/test_paul_kv_180k_2.py:416`
   (the `session_zero` source pin now searched past the trim: the merge-9 Metal branch carries its own earlier
   `session_zero` at generate.cpp:24812, so the first-occurrence `find` grabbed the wrong branch's; the fix pins the
   CUDA branch's zero and every ordering assertion stands - `assertLess(i_save, i_trim)`, `i_trim < i_zero`,
   `i_zero < i_bidle`, `i_bidle < i_refill`, and the "it resumes from there, nothing lost" pin, which only the CUDA
   branch's message contains). No test changed from answered to refused; no assertion weakened anywhere.
8. **REPORT-int-1311a.md: merged/skipped, conflicts, test results, the card tests still owed per branch, "Rules
   checked"** - done (all five present; the owed lists are complete per branch and were re-checked against each
   merged diff; the addendum corrects the stale final-pass claim).
9. **No GPU** - done (nothing GPU-shaped in the diff or the logs; I ran nothing GPU-shaped either).

No PLAN-UPDATE or RCA is named as binding beyond the plan itself. Nothing required by the plan is missing or
coder-deferred; the two deferrals that remain (M1, M3) are merge-time/manager items disclosed by the coder.

## Findings

### Blocking (FIX-FIRST)

None.

### Manager items (not coder-fixable here; all disclosed in the report / FIX-REPORT)

- **M1 - drop the tracked task files at the merge into release/1.3.x.** `REPORT-int-1311a.md`, `REVIEW-RESULT.md`
  and `FIX-REPORT.md` are tracked (force-added past the shared `info/exclude`, the house way), so at HEAD
  `tools/test_repo_tidy.RepoTidy.test_no_task_files_tracked` fails - reproduced: the tools suite's seventh issue
  (this review's own file joins the set when committed). The test's own message says "drop them at the merge", the
  report's addendum records the action, and all nine merge commits already strip the task files. If the final merge
  repeats that, the tools suite is green there.
- **M2 - rule on the 226k-core CHANGELOG gap** (see conformance item 6). The merged core's fix is real and tested
  (`engines/qfn/tests/core/batch_rows_test.cpp` carries the 226K-row cases; `verify.cpp:4762-4773` uses the new
  bound), but undocumented in the 1.3.11 section. Adding a core-only bullet would be authoring; adopting the grow
  branch's bullet would describe unmerged content. Left as the previous review recommended.
- **M3 - the real builds and card tests.** The plan's "CUDA QFN build" could not run here (no `nvcc`; verified).
  `generate.cpp`, `verify.cpp` and every Metal file were validated only by the pure-header CPU tests plus source
  pins. The report's per-branch owed lists (REPORT-int-1311a.md:140-178, repeated in FIX-REPORT.md:75-110) stand
  complete; I add nothing to them. Nits 5/6 below land in `generate.cpp` and are covered by the same owed
  CUDA/HIP build if the manager acts on them.

### Nits (non-blocking)

- **N1 - REPORT-int-1311a.md:222 is stale**: the "Final state" section still says the 1.3.11 section carries "seven
  distinct bullets"; the addendum (and the tree) say eight after `3ddc50c7d0`. Cosmetic; the addendum governs.
- **N2 - `serve/qfn_engine.py:2604` and `:2637`**: the two `_leave_slot` call sites' continuation lines are
  mis-indented by four spaces against the opening paren (the wait-forever branch's own code, merged verbatim).
  Cosmetic; left alone, as it should be.
- **N3 - `engines/qfn/src/program/generate.cpp` pacing nits 5/6 carried over from the grow-or-wait review** (the
  `slot_yarn` wait branch at :19058 returns before `device_fatal_if_sticky`, and `GrowWait::next/said` are not reset
  across slot reuse): not changed in the fix pass, with the disclosed reason (a behavioural engine-C++ edit no CPU-only
  pass can exercise). Accepted; they belong to M3's card tests.
- **N4 - the pre-existing flaky `serve.test_vision_elastic` idle-thread test** (report decision 9): untouched by the
  integration, passed in both full-suite runs here. No action.

## Verification performed (what I re-checked, with references)

- **Correctness spot-re-checks**: `_context_unbacked`'s arithmetic (server.py:6462-6495: `max(0, (need - held) -
  room)`, room = MemAvailable - 4 GiB headroom + KMEM givable; None-when-unreadable, so the tail/notice hide -
  serve/test_context_panel.py:499+ pins the figures); the `/health` flag (server.py:10321-10345,
  serve/test_dashboard.py's over_allocated test); the wait-forever bound (serve/qfn_engine.py:2803-2885: the
  `room_idle` count bumps only with nothing running, resets when a running request ends, ends past
  `ROOM_IDLE_REFUSALS_MAX` with the numbers; the fake-engine test serves/test_saguaro_fake.py exercises the real
  driver against it); the grow-wait wiring (generate.cpp:18717-18805 `slot_grow_or_end` with the five-argument
  `slot_fit(b, need, false, quiet, 0)` - merge 7's resolution kept 1.3.10's `floor` parameter - and the pure
  `decide()`; the serve-loop 5 ms poll at :24963); the `vram_reclaim` Metal/CUDA split (generate.cpp:24779-24850:
  every new site under `#if defined(SAGUARO_GPU_METAL)`, the `#else` CUDA lines verbatim); the Metal window
  additions (window.cpp's `kv_short/kv_give/kv_take/ctx_figures`, arena_budget.h's `kv_idle_give/kv_take_cap` -
  pure inline functions, tests additive); the p40 threshold change (gemm.cu:1089-1096, values only; the parity
  tool's shape set carries the same first-T values; docs/SETTINGS.md updated to match).
- **Feature OFF**: every Metal site is behind `SAGUARO_GPU_METAL` (Metal files are outside the CUDA build anyway);
  the Monitor's tail/notice hide when the engine reports no whole-context figure or the RAM is unreadable
  (server.py:6473-6477, monitor.js's `ubTok > 0` gate); `SAGUARO_DENSE_F32=0` / `SAGUARO_SM61_DEFAULTS=0` still take
  the route off; wait-forever still answers on a single refusal (item C's course) and grow-or-wait still ends
  `length` - the intentional behaviour changes are the hotfix release's purpose, and their off-paths are preserved.
- **Locks / threads / stdout**: no new locks or lock nesting (the `slot_cv` usage in `_leave_slot` keeps its existing
  shape; `room_idle` is the caller's request-local list; `grow_waits` is pump-thread-local, `bs`-sized and never
  resized); no new threads; every new stdout/stderr line is a single write (`metal_kv_note`'s one `fwrite`+`fflush`
  per line, generate.cpp:17359-17380; the wait lines are single `fprintf`s; qfn_engine.py's wait line is one
  `print(flush=True)`) - no interleaving risk added.
- **Generated file**: `serve/qfn_engine.py` at HEAD is byte-identical to the wait-forever branch tip `5e727bf276`
  (empty `git diff`) - the change rode in via merge 6, nothing hand-edited during integration. The hand-edit rule's
  machinery does not exist in this tree: `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` are
  both absent (verified), and the file's own header states it is the source (commit `3b064de7d9`) - the rule is moot
  here, as the branch reviews disclosed.
- **Tests really exercise the change**: `grow_wait_test` (the full decision table incl. the VRAM-always-waits and
  mid-answer cases), `batch_rows_test` (the 226K rows the ring alone let through), `tools/test_grow_or_wait.py`
  (source pins on generate.cpp's grow/yarn/end_regions), `tools/test_dense_f32_thresholds.py` (reads gemm.cu's table
  out of the source and cross-checks the parity tool's shape set), `serve/test_context_panel.py` +
  `serve/test_dashboard.py` (the unbacked arithmetic, `/health`, the bar markup), `serve/test_saguaro_fake.py` (the
  real driver against the fake engine), the `tools/test_setup_*` additions (the kept-reserve notice and its silence).
- **Tests re-run here, CPU-only, one at a time**: serve `discover -s serve -t .` -> **Ran 2060, OK (skipped=24)**,
  rc=0 (scratch/review-int-1311a/serve.log); tools `discover -s tools` -> **Ran 2966, failures=5 + errors=2** = the
  six pre-existing (the two `ref/`-absent ERRORs, `test_api_doc`, the three `test_rename_upstream.RealTree`) plus
  `test_no_task_files_tracked` (M1) - matching the FIX-REPORT exactly (scratch/review-int-1311a/tools.log);
  `grow_wait_test` and `batch_rows_test` built with `g++ -std=c++20 -Wall -Wextra` and passing; the CPU QFN
  configure + the two CMake test targets + ctest 2/2 (M3's substitute).
- **No paths outside the repo, no secrets**: the diff scanned - no URLs, no home paths, no credential-shaped
  strings; the only absolute path in the tree's task files is the sanctioned `/opt/llm/saguaro/.venv/bin/python`.
- **Merge hygiene**: all nine merges are `--no-ff` with the report's claimed second parents; the fix commits use the
  `int-1311a integration fix:` prefix; no `git add -A` evidence (each commit's file set matches its message); no
  Co-Authored-By / Claude-Session / Assisted-by lines in any of the sixteen new commits.

## GPU / real-box tests owed to the manager (none run here - no GPU, no nvcc, no Metal toolchain)

The report's per-branch owed lists stand unchanged (REPORT-int-1311a.md:140-178; FIX-REPORT.md:75-110 repeats them):
the p40 parity + sweep + the real pre-sm_75 CUDA 12.x build; the 226k step-4 repro + the real HIP/CUDA compiles + the
parity set; the setup box re-runs; the ctx-bar/overalloc boxes + browser layout; grow-or-wait's CUDA **and** HIP
build + the card repro set (and nits 5/6 if acted on); the Mac Metal build + the M2 Max load; the mac-slotgive Metal
runtime suite. Plus M3's headline: the real CUDA/HIP/Metal compiles `generate.cpp`, `verify.cpp` and the Metal files
need - none compiles on this host.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are both absent from this
worktree - verified - so no SPEC rule ids apply; the binding rules that do exist here are the plan's own, itemised
above).