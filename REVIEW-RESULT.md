VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - int-p3a (P3 integration a): the wave A branches onto int-14b

Read-only review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (10 first-parent commits:
the 8 `--no-ff` merges in MERGE-STATUS.md's order, the integration fix `3f74dfa9fb`, the report
`75783068f4`) against PLAN-int-p3a.md and REPORT-int-p3a.md. No blocking finding: every plan item is
done, every conflict resolution verified present and coherent against a fresh auto-merge, the feature-OFF
paths are gated and unchanged, locks clean, `serve/qfn_engine.py` byte-identical to the branch that
sources it, no test weakened, no paths outside the repo, no secrets. Nits below, all disclosed or
cosmetic. The final tree re-verified CPU-only in this review: ctest 91/91, serve 2128 OK (skipped=24),
tools 3143 with only the pre-existing set, mem-plan 0/0/0/1, tuning `--check` / check_env_ban /
raw_alloc rc 0, `tools.test_settings_doc` 5 OK, the standalone `settings_file_test` ok.

## Findings

### Blocking (FIX-FIRST triggers) - none

- No required plan item is skipped or postponed (Plan conformance below, all done).
- No test was changed from "answered" to "refused/fails" and no assertion weakened: the only test-file
  change in the diff is the tuning-table inertness pin's give-way (tools/test_gen_tuning_table.py:217-251),
  which P3-BREAKDOWN Q19 itself schedules ("the first job that includes it (p3-claims-lib) updates the
  pin's allowlist to runtime/{mem,conv,sched} in a commit that says so") and which the branch committed
  saying so (`8afa581778`, mutation-checked both ways): the scan widens to `runtime/`, the allow is
  exactly `runtime/{mem,conv,sched}` as an exact-dir-or-below path check, the assertion stays
  `assertEqual(offenders, set())` for everything else, and the module's other pins stand (17 OK in the
  run). `runtime/mem/tests/ledger_test.cpp` is purely additive (no `-` lines; the new P3 owners' checks
  at :113-138). The two agent files the base tracks (REVIEW-RESULT.md, REPORT-int-14b.md) are untouched
  by the diff (0-line diff on REVIEW-RESULT.md).
- Merge structure verified: the 8 merges are the 8 branches MERGE-STATUS.md lists as not merged, in its
  order, one `--no-ff` each (parents and tips match REPORT-int-p3a.md's table: `d784daa349`<-`1fdd4d426c`,
  `fc3250ad10`<-`f94b63ba99`, `3f2115dfae`<-`2992be74be`, `e4f4d4c3f8`<-`d7f7635910`, `62b27b2f55`<-`eac946972d`,
  `9d4629a595`<-`ab62411924`, `1c3a552b72`<-`9babb46ebf`, `9a85b44845`<-`1600f3be45`); nothing skipped,
  and MERGE-STATUS.md's one CONFLICT (claims-lib's CMakeLists.txt) is resolved (below).
- Every merge tree compared against a fresh `git merge-tree --write-tree` of the same parents: the ONLY
  differences are the files the report names as conflict-resolved plus the agent-file drops
  (REPORT-p3-*.md, FIX-REPORT.md deleted; the four REVIEW-RESULT.md add/adds keep HEAD's side - the final
  REVIEW-RESULT.md is byte-identical to the base's). The agent files of the merged branches never entered
  the tree (they sit untracked on disk behind the shared info/exclude, as the report says); the tracked
  agent files at HEAD are the base's two plus this run's own REPORT-int-p3a.md (`75783068f4`), the house
  pattern.
- The scripted merge's conflict, claims-lib's CMakeLists.txt anchor, resolved keeping BOTH sides: the
  planner block then `saguaro_conv_claims` (CMakeLists.txt:281-301); the broker merge's second anchor
  keeps mem_overheads/mem_reconcile then giveway_order/broker (CMakeLists.txt:326-358). Both verified
  against the auto-merge diff.
- serve/server.py's two conflicts verified hunk by hunk:
  - /metrics prom_rows (serve/server.py:7188-7217): the shared `out = ...` join first, then the ledger
    block gated on `if mem_rows:` (:7194-7198), then the pause block gated on `if pv:` / `if causes:`
    (:7204-7216). An engine that reports nothing (no ledger, no pause_view) appends nothing to either -
    the feature-OFF output is byte-identical to before.
  - vision-scale-server's three: the import line carries both `mem_ledger` and `vision_scale`
    (serve/server.py:86); `start_qfn`'s merged signature `(cfg, tok, config_path, vmem_file=None)` with
    both docstring sentences and `settings_argv` still computed before the spawn
    (serve/server.py:12753-12764); the engine argv keeps both `settings_argv` and `loan_args`
    (serve/server.py:12795), `loan_args` empty when `vmem_file is None` (:12793). The one caller passes
    both (serve/server.py:13430-13431). The merged function carries every line of the branch's own
    version (compared against `9babb46ebf`'s blob) plus HEAD's.
- Locks / threads / stdout: no nested acquire of the non-reentrant `status_lock` - `prometheus()` copies
  the overrun counters under it (serve/server.py:7175-7176) and its only caller holds nothing
  (serve/server.py:10682); `_vision_overrun`'s increments (serve/server.py:5120-5123) run from prepare's
  encode region (serve/server.py:7495) with the lock free. The pause state's only writer is the pump
  (`_pause_line`, serve/qfn_engine.py) and `pause_view()` copies with the retry pattern; /metrics builds
  one string and writes it once. No new direct stdout writes outside the branch's own reviewed code.
- `serve/qfn_engine.py`: byte-identical to the line-protocol tip `eac946972d` (0-line diff) - it changed
  because that branch's own commits changed it, not by any hand edit in the merge. The brief's generator
  route (engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py) does not exist in this tree:
  `3b064de7d9` ("serve/qfn_engine.py is the source; delete Strata's dead server", an ancestor of the
  base) removed both, so there was nothing to regenerate - the report discloses exactly this, and the
  0-line diff against the branch confirms no hand edit.
- Behaviour with the features OFF: the ledger and pause /metrics blocks append nothing without data
  (above); `loan_args` is `[]` without `vmem_file`; the `--settings-file` flag is always present but the
  engine's reader defaults the block (the engine-settings branch's reviewed design,
  serve/server.py:12735-12750); the update-check's `plan_verdict` falls through to "the update goes on
  as before" when the engine cannot answer (saguaro.py:4895-4897), which is the state of every engine
  until p3-plan-at-load lands.
- New files are byte-identical to their branch tips (claims.hpp, broker.hpp, displace.hpp,
  vision_scale.py, the four new serve test modules, settings_file.hpp - each diffed against its
  introducing commit: 0 lines). The enum insertion in runtime/mem/include/saguaro/mem/types.hpp:40-41
  and the matching kNames in ledger.hpp:39 stay count-consistent (the static_assert at ledger.hpp:41
  would fail the build otherwise; the build and mem_ledger_test pass).
- No secrets and no outside-repo paths in the diff (scanned both). The integration fix `3f74dfa9fb` is
  the docs/SETTINGS.md row only (docs/SETTINGS.md:290, modelled on the SAGUARO_UPDATE_REEXEC row), the
  fix the failing test asks for - a row, not an exemption; `tools.test_settings_doc` 5 OK on re-run.
- Test results re-verified in this review (CPU-only, `CUDA_VISIBLE_DEVICES=` empty, TMPDIR=$PWD/scratch,
  the coder's configured build in scratch/build): ctest **91/91** (the four new tests are among them -
  displace_test #4, giveway_order_test #9, broker_test #10, claims_test #63); serve **2128 OK
  (skipped=24)** - the report's count (2065 + 13 settings_load + 9 line_pause + 31 vision_scale + 10
  unloaded_wait); tools **3143** with 4 failures + 2 errors + 33 skipped; mem-plan **0/0/0/1** over the
  four fixtures; tuning `--check` rc 0; check_env_ban rc 0 (3115 reads / 2262 pairs); raw_alloc rc 0;
  `scratch/settings_file_test` prints ok, rc 0.
- The tools set is the report's pre-existing set minus its documented flaky pair: the report's fifth
  failure is the ZFS-mtime pair (test_setup_ling's `test_model_step_checks_the_sha256`, which the report
  measured failing on the second full run and passing on the first); it passed in this run, hence 4
  instead of 5. The 2 errors are the module-import pair (glm / load - `ref/` absent from this worktree,
  environmental). The 4 failures: rename_upstream x2 (its 7 flagged files intersect
  `git diff --name-only 8136ddd990..HEAD` in exactly 0 files - re-verified), repo_tidy's task-file list
  (see N1), api_doc's `POST /slots/` (documented pre-existing). The `FAIL: the on arm's mean KL ...`
  line in the log is the ds4_w4a8_kl script's own verdict output inside
  tools/card_tests/test_ds4_w4a8_kl.py - a CPU-only test over fake logprobs ("no card and no GPU" per
  its docstring), pinning the verdict paths; it is not a unittest failure and used no card.

### Nits (non-blocking)

- **N1** - `test_repo_tidy` now lists FOUR task files, not the THREE the report records
  (REPORT-int-p3a.md §"Pre-existing" item 4): `REPORT-int-14b.md`, `REVIEW-RESULT.md`,
  `docs/REVIEW-LINT.md` plus `REPORT-int-p3a.md` - this run's own report, force-added past the exclude
  after the coder's tools run, per the house pattern (every integration's report matches the regex; the
  base's two are the report's open question 1). Pre-existing in kind, but the report's stated count is
  stale on HEAD. Left to the manager with open question 1.
- **N2** - CMakeLists.txt:613-616's claims_test comment is stale: "the P2 ledger library (runtime/mem)
  is not on this base yet" - it is (the base's `4e5f076ffc` moved it to runtime/mem). Disclosed as the
  report's open question 3; cosmetic, left as the branch wrote it.
- **N3** - the generated tuning header's "nothing reads it yet" banner is stale for
  runtime/{conv,mem,sched} (the report's open question 4); a generator one-liner, outside this plan's
  scope.
- **N4** - `start_qfn`'s merged parameter order `(cfg, tok, config_path, vmem_file=None)`
  (serve/server.py:12753) is the coder's choice where two branches each added a parameter (the report's
  open question 2). Both are used, the one caller passes both; correct, just noting the order is not
  dictated by either branch.

## GPU work owed to the manager (none run in this review - no GPU, no engine, no nvidia-smi)

Carried from REPORT-int-p3a.md and verified against the tree:

1. The merged tree's **CUDA + HIP gfx906 and Mac Metal engine builds**: p3-engine-settings is the one
   merged branch touching the engine's build - the crossing include path for `strata_fmt/sf_json.h` in
   engines/qfn/CMakeLists.txt:1280 (CUDA/HIP) and engines/qfn/metal/CMakeLists.txt:153 (Metal), plus
   `--settings-file` in engines/qfn/src/program/generate.cpp:3844-3854 and the new
   engines/qfn/include/strata/core/settings_file.hpp. `generate.cpp` cannot be syntax-checked without
   the toolkit (`mem_route.hpp` includes `<cuda_runtime.h>`).
2. **`settings_file_test` under the engine's own ctest** (its CMake seat, engines/qfn/CMakeLists.txt:535-541,
   needs the engine's `SAGUARO_BUILD_TESTS`, which only configures with a GPU toolkit). The standalone
   CPU build passes here.
3. **p3-unloaded-wait's card-side check** - needs a build whose engine answers `--plan --json`
   (p3-plan-at-load's engine half); the fake answers it and the 10 tests pass against the fake.
4. **p3-vision-scale-server on a real card** - the tower-scaling bound and the planned loan
   (`--vision-loan-mib`); the CPU side (31 tests) passes.

## Plan conformance

PLAN-int-p3a.md carries its requirements in prose (a scripted-merge plan; no PLAN-UPDATE or RCA names
further binding items - none exists in the tree). Every requirement, with the commit that satisfies it:

| # | Plan requirement | Status |
|---|------------------|--------|
| 1 | MERGE-STATUS.md exists: resolve the conflict and failing checks where the scripted merge stopped (its one CONFLICT: claims-lib's CMakeLists.txt), keeping BOTH sides' intent, never weakening a test | done (`d784daa349` - both anchors kept, CMakeLists.txt:281-301; verified against the auto-merge; no test weakened anywhere in the range) |
| 2 | Merge the branches MERGE-STATUS.md lists as not merged, in order, one `--no-ff` each; agent files (REPORT/PLAN/REVIEW/FIX-REPORT, scratch/, ref/) never merged | done (8 merges `d784daa349`, `fc3250ad10`, `3f2115dfae`, `e4f4d4c3f8`, `62b27b2f55`, `9d4629a595`, `1c3a552b72`, `9a85b44845` in the list's order, each `--no-ff` with the branch tip as second parent; every branch's agent files kept out of the tree - verified per merge against the auto-merge) |
| 3 | Run the CPU checks MERGE-STATUS.md lists, once at the end | done (MERGE-STATUS.md lists no checks; the report ran the standard CPU suite on the final tree `3f74dfa9fb` - this review re-ran ctest 91/91, serve 2128 OK (skipped=24), tools 3143 with only the pre-existing set, mem-plan 0/0/0/1, tuning `--check`, check_env_ban, raw_alloc, all rc 0, `tools.test_settings_doc` 5 OK, standalone settings_file_test ok) |
| 4 | Write REPORT-int-p3a.md: merged per branch, conflicts and how resolved, test results, "Rules checked" | done (`75783068f4` - all four sections present; the GPU-owed list and the six open questions included) |
| 5 | No GPU | done (the report ran CPU-only; this review re-ran CPU-only - no CUDA/HIP test binary, no engine build, no nvidia-smi) |

Rules checked: CFG-1, CTX-7, CTX-8, D-033, ERR-12 (engine-settings, update-check); MEM-6, CTX-1, CTX-2,
SCHED-3, D-001 (claims-lib); MEM-5, MEM-7, MEM-9, MEM-12, D-002, D-008, D-031 (broker-lib); SCHED-9,
SCHED-9a, D-030, D-032 (displace-policy); MEM-9, D-038, SCHED-11, ERR-10 (unloaded-wait); MEM-13,
D-026, D-031 (vision-scale-server); ARCH 1.2, MEM-9, OBS-1 (line-protocol); OBS-3 (metrics-owner, at
the base) - as cited by the merged branches' own commits; plans/arch-next/SPEC-saguaro.md is absent from
this worktree (no plans/ directory), so no SPEC rule ids could be read here. Plus the review's own
constraints: read-only (no code edited), no GPU/engine/nvidia-smi, worktree containment, relative paths
only, scratch/ for every temp and log, the plan's test modules one at a time, no sub-agents, no
questions asked, no cd .., no git stash, no pkill/pgrep -f, named-path commit of REVIEW-RESULT.md only.