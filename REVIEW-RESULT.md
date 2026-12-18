# REVIEW-RESULT.md - int-p6c review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff 5a6e7091ad04617a6c23d3808df575ab83a81753..HEAD` (46 files, +3916/-501 - the P6 wave C
integration: the three plan merges b4159118e3 / 7d20bcb6c2 / 1ca69ea48e, the Turbo-keys commit 3a93577293, the two
migrate nit folds 8ab04f7681 / d99a92840b, the two integration fixes e90f2b235f / 747468af14, the task-file removals
1f82e21857 / 4031d716ad, and the manager-note merge of int-p6b's final head 2aebac1fc2) against PLAN-int-p6c.md and
REPORT-int-p6c.md. Working tree clean at review start (MERGE-STATUS.md / .merge-rc / REPORT-int-p6c.md untracked as
the report records). Every load-bearing claim re-verified independently; my runs all CPU-only, inside the worktree,
one at a time, `CUDA_VISIBLE_DEVICES=` empty and `TMPDIR=scratch`, logs under `scratch/` (review-serve-suite.log,
review-tools-suite.log, review-tools-verbose.log, review-skips-*.txt).

## Verdict

**MERGE-WITH-NITS.** Every plan clause is carried (table below; nothing left over, nothing parked). The merge
structure is faithful - all four branch tips (turbo cc29acaaf1, migrate 1da7693487, clang-cl 6770327598, int-p6b
5a6e7091ad) are ancestors of HEAD, the three merges ran in the plan's order, and the note's merge is clean. The
engine side is byte-identical to int-p6b's validated tip (`git diff 5a6e7091ad..HEAD` is empty over `engines/`,
`src/`, `include/`, `serve/qfn_engine.py`, `cmake/`; no commit in the range touches a generated file - verified).
The generated-file rule holds: `serve/qfn_engine.py` is 0-line and `engines/qfn/serve/server.py` untouched, so the
extract route was not owed; the one regenerated fixture line (mortar-glm-turbo.report.txt) came from the module's
own `render_report` and is exactly the one line 3a93577293 discloses (verified at the commit; the fixture's
`.migrated.json` is byte-identical to its input - verified). Feature-OFF behaviour is unchanged (checked line by
line below and pinned by the suites). No lock, thread or stdout hazard (no new locks; the mode tag is read and
written inside the existing `status_lock` - serve/server.py:6074/:6087, the caller holds it at :8097; no new
server prints - stdout_lint rc 0 at
the int-p6b numbers, 278 files / 1871 writes; check_env_ban rc 0, 3113 reads / 2260 pairs). No test weakened (the
two integration fixes add a fixture declaration and a mock only - every assertion stands, verified in the diffs;
the pin growths in test_release_gate / test_conversations / test_dashboard / test_turbo_live add tests or extend
pins, none relaxed). No out-of-repo path or secret (the fixtures' `/opt/llm/...` strings are the configs' own text,
disclosed in their README, never executed; the secret scan of the whole diff is clean). No attribution lines on
any commit in the range (verified: 0 matches). One style nit (N1) and eight observations for the manager (O1-O8,
the sequence question O1 included - the report itself asks for that confirmation, O5 there).

Re-run by me at HEAD, CPU-only, one at a time, with the report's exact numbers: top-level ctest **94/94**
(`scratch/cache-after`, the clang-cl configure dir); incremental top-level build rc 0 (no work to do); serve suite
**2079 OK (skipped=24), rc 0** (`python -m unittest discover -s serve -p "test_*.py" -t .`, 1199 s); tools suite
**3402 tests - 5 failures + 6 errors + 33 skipped** (`tools/run_tests.py`, 712 s); the named modules:
tools.test_turbo_registry 30 OK, tools.test_migrate_live_config 21 OK + the 4 documented `ref/`-absent errors,
tools.test_check_production_configs 10 OK, tools.test_update_cli 57 OK, tools.test_setup_clangcl 48 OK,
tools.test_release_gate 156 OK, tools.test_tuning_tomls 28 OK, tools.test_kernel_registry 24 OK,
serve.test_turbo_live 26 OK, serve.test_models 70 OK, serve.test_conversations 40 OK;
tools/gen_kernel_registry.py --check rc 0; the windows.yml YAML parses and all 12 `bash` run: blocks pass
`bash -n`. The tools suite's 5F+6E are the documented pre-existing set **by name** (api_doc's route-family pin,
repo_tidy naming docs/REVIEW-LINT.md only, rename_upstream x2, setup_ling's ZFS-sha256 flake; the two ref/-import
loader errors + the migrate branch's four ref/-absent errors - report O7); the failure set matches
scratch/tools-suite3.log one for one. The Linux CMakeCache identity after the clang-cl merge re-verified from the
report's own pair (scratch/cache-diff-cmakercache.txt): the 7 build-dir path lines and nothing else. The engine
ctest was NOT re-run by me (the dispatch's no-engine rule; the engine side is byte-identical to int-p6b's
validated tip, whose own review ran its CPU-only subset - O8).

## Findings

No blocking finding. No correctness bug found in the merged code: the do_update wiring runs the Turbo migration
before the live-config migration and writes once (saguaro.py:4595-4612, the `.bak` copy at :4607 precedes the
single `p.write_text`, idempotence pinned by test_update_cli's two new tests); the availability gate sits behind
`turbo_on` so an exact request never reads the config (serve/server.py:4397-4402, `turbo_available`/`turbo_level`
:4541-4560); the request normalizer runs before the gate (check_request_sampling at :4364, the gate at :4397) and
the row's mode tag reads `stat.turbo` after it is set (serve/server.py:8089 before :8098, under the lock);
`migrate()` is keep-only unless a key drops or moves (tools/migrate_live_config.py:284-292), so a feature-OFF
config is never rewritten.

### Nit

- **N1** - `tools/check_production_configs.py:120` ends without a newline at EOF (the file's last line
  `raise SystemExit(main())` carries no trailing `\n` - verified by hexdump). The house style is a trailing
  newline on every file (int-p6b's exact-verify N2 fold, 56f00ca504, fixed precisely this on verify_method.hpp).
  Style only; no behaviour. Fold at the next touch or leave.

### Observations for the manager

- **O1 (the sequence question - the report's O5; confirm or reverse)** - the plan's MANAGER NOTE: "start only once
  int-p6b has passed review ...; if int-p6b is not passed yet when this starts, stop and say so in the report."
  Verified timeline: the scripted merge started 01:43 (turbo b4159118e3) before int-p6b passed - the queue's error
  ("the queue line's after= was fixed later", the manager's own words in MERGE-STATUS.md's note, 04:3x); the coder
  said so in the report (section 0) as the clause requires; the manager note's remedy - "When int-p6b passes,
  rebase/merge its final head in here first, then re-run the suites" - was then carried: int-p6b's final head
  5a6e7091ad merged first (2aebac1fc2, 05:30), every suite re-run after it (05:3x-06:29), the report written 06:43.
  One precision the report's top line blurs: int-p6b's formal review commit (2197634ac4, MERGE-WITH-NITS) is
  timestamped 06:38 - AFTER the merge (05:30) and the suite re-runs, though before the report was written and on
  the int-p6b branch (not merged into this tree; REVIEW-RESULT.md is an agent file the house keeps out). The coder
  merged on int-p6b's completion merge + wave record (5a6e7091ad, 05:01) being in, in anticipation of the formal
  pass. The end state is exactly the remedy the note prescribed, int-p6b did pass with no finding requiring a
  change in this tree (its N1 is a pin suggestion for when the registry's wiring lands; its O-a..O-d need nothing
  here), and the report discloses the whole sequence for the manager to confirm or reverse. The stop clause's
  "stop" was superseded by the manager's own later note; nothing in the tree depends on the ordering.
- **O2 (the clang-cl branch carries no review of its own - the report's O2, verified)** - the branch tip
  6770327598's REVIEW-RESULT.md is the inherited int-p6a review (it reviews 8136ddd990..HEAD, the wave-A
  integration - verified at the commit), and no commit in history reviews the clang-cl steps
  (33dd5f157b/537785850b/69d0135eb5/4cc5dd01d2). The plan's "read each REVIEW-RESULT.md and fold the nits"
  clause is therefore vacuous for this branch - there were no nits of its own to fold - and the coder disclosed
  the gap rather than inventing one. The breakage the gap allowed (D-021's all-targets rule failing the five
  UpdateWithAnEngineInUse tests) was found by the first full tools run and fixed without weakening anything
  (747468af14, verified: the fix adds a `find_clang_cl` stand-in mock and a variadic `say` collector; every
  assertion stands). A review of the branch tip on its own merits is owed if the manager wants one before the
  wave closes.
- **O3 (the report's own tracking claim is stale)** - REPORT-int-p6c.md section 5 lists "and this report" among
  the commits and O1 says it is "committed against the plan's 'REPORT-int-p6c.md untracked' note ... force-added
  past the shared info/exclude". Neither happened: no commit contains REPORT-int-p6c.md (verified:
  `git log --all -- REPORT-int-p6c.md` is empty) and at HEAD the file is untracked - which satisfies the plan's
  own clause ("REPORT-int-p6c.md untracked") but contradicts the report's claim about itself. The manager's call:
  commit it per the house pattern for integration reports (the dispatch's commit instruction, as 1f82e21857's
  message reads), or correct O1. I did not commit it - my instruction is REVIEW-RESULT.md only.
- **O4 (the report's engine-delta enumeration is one file short)** - section 5 says the engine-side delta vs the
  base is "exactly int-p6b's four files (+832/-1)" listing kernel_registry_generated.hpp / kernel_registry_test.cpp
  / mtp.cpp / verify_method.hpp. The actual delta under `engines/`, `src/`, `include/`, `serve/qfn_engine.py` vs
  e5d68e603c is **five files, +847/-1**: the enumeration leaves out `engines/qfn/CMakeLists.txt` (+15 - the
  registry's include seam at :56 and the `kernel_registry_test` target at :2251, which section 4 of the report
  does mention). The load-bearing claim is verified true regardless: post-merge those paths are byte-identical to
  int-p6b's tip (the diff over them vs 5a6e7091ad is empty), and the total-vs-base figure (59 files, +5922/-681)
  is exact.
- **O5 (the migrate review's M1 - verified as described, manager-routed, carried as the report's O3)** - the
  settings-move mechanism rebuilds the block from the original config per move
  (tools/migrate_live_config.py:250 `block = copy.deepcopy(cfg.get("settings"))` inside the loop, :259
  `new["settings"] = block`), so two or more moved keys in one config would lose all but the last value, and
  `_verify` (:314-331) never checks the settings block (the outside-comparison at :327-330 excludes it). Unreachable
  today: `SETTINGS_HOME` is empty (:89), so no key can move - verified by reading the code. The branch review
  routed it ("must be fixed before PLAN-p6-names-classify seeds the table"); the coder did not fix it here and
  disclosed it. Agreed handling - it is latent code with no trigger in this tree - but the gate on seeding stands.
- **O6 (the turbo review's M1 - verified as described, manager-routed, carried as the report's O4)** - the
  `turbo: true` API opt-in is refused before the registry's `True` support can see it: `normalize_turbo` raises on
  any non-dict (serve/turbo_live.py:31-32, called from check_request_sampling at serve/server.py:1451) while
  `opt_in`'s `True -> {}` path (tools/turbo_registry.py:183-184) is HTTP-unreachable; the same shape at
  `set_turbo_default` (serve/server.py:4514). Fail-closed (a 400 naming the dict form), the web button and dict
  asks work - the branch review's own reading, confirmed.
- **O7 (the tools suite's skip wobble - corroborates the report's O6 as environmental)** - the report's final run
  counted 32 skipped; my re-run counts 33. The per-test skip SETS are identical between my run and the report's
  verbose run (verified: the sorted lists are equal, 29 test-level skips + the 4 multi-line ones), and every one
  is the documented environment/platform class (no installed model, gguf-py/torch absent, ref-configs/ absent,
  sandboxed chromium, Windows-only, Apple Silicon, SAGUARO_WIN_SYNTAX unset, ref/ absent, third_party mtmd
  absent) - nothing registry- or merge-related. The report's pre-merge 33 -> final 32 was the anomaly, not the
  other way round; the count moves with host state (the report's O6 "not nameable from the captured logs" stands,
  and this run shows the same wobble in the opposite direction).
- **O8 (the engine ctest not re-run by me)** - per the dispatch's no-engine rule I ran no engine test binary. The
  engine side is byte-identical to int-p6b's validated tip (verified above), whose own review ran the CPU-only
  subset with the 168 GPU-block tests excluded by name. The coder's run this wave (scratch/qfn-ctest2.log): 130
  tests, the two documented environmental failures (pool_cores_test's topology assertion, pool_tasks_test's
  timeout - both 0-line vs base) and 4 skips; `kernel_registry_test` passed (#76).

## Plan conformance

PLAN-int-p6c.md's clauses, each against its commit(s). No PLAN-UPDATE or RCA is named binding by the plan (the
branch reviews it names are the binding nit records; both were read at their commits, cc29acaaf1 and 1da7693487).

| # | Plan clause | Status |
|---|-------------|--------|
| 1 | Base: int-p6b | done - the run's base was int-p6b's partial state e5d68e603c; int-p6b's final head 5a6e7091ad merged in mid-run per the manager note (2aebac1fc2, clean); the sequence is disclosed and flagged for the manager (Observation O1) |
| 2 | Merge in order: saguaro/q1-p6-turbo, saguaro/q1-p6-live-config-migrate, saguaro/q1-p4-windows-clang-cl | done - b4159118e3 (turbo, tip cc29acaaf1), 7d20bcb6c2 (migrate, tip 1da7693487, the 3 saguaro.py conflicts resolved keeping both migrations - verified in do_update, saguaro.py:4592-4630), 1ca69ea48e (clang-cl, tip 6770327598, clean); all three tips are ancestors of HEAD; the agent-file house rule held at every merge (verified: no merged branch's REPORT-*/REVIEW-RESULT.md is tracked at any of the three merge commits) |
| 3 | All three passed review with nits; read each REVIEW-RESULT.md and fold the nits in as separate commits | done - turbo (cc29acaaf1, MERGE-WITH-NITS): N1/N2/N3 are disclosure-only on the review's own wording ("pinned as intended" / "in scope as built ... observation not a violation" / "for the record", verified at the commit) - nothing to fold; its M1 is manager-routed (O6 above). Migrate (1da7693487, MERGE-WITH-NITS): N1 folded d99a92840b (the do_update live branch's in-tree test - re-run green), N2 folded 8ab04f7681 (the comment, verified at both call sites); its M1 is manager-routed (O5 above). Clang-cl: the branch carries no review of its own - its REVIEW-RESULT.md is the inherited int-p6a review (verified) - so there were no nits of its own to fold; the gap is disclosed and a review is owed if the manager wants one (O2) |
| 4 | Conflict clause: Turbo's registry goes through the kernel registry (int-p6b) | done - the premise was false at the run's start (the partial merge 7db95f2464 had left the registry's eight commits out; disclosed with evidence, section 2.2) and the manager note's merge made it true: 2aebac1fc2 brought int-p6b's completion merge 862753b4b1 - the registry end to end is in the tree, `tools.test_kernel_registry` 24 OK and `tools.test_tuning_tomls` 28 OK re-run by me (the four inherited merge-FAILs gone), `kernel_registry_test` passed in the coder's ctest run, `gen_kernel_registry.py --check` rc 0 re-run by me |
| 5 | Conflict clause: the config migration must know Turbo's config keys (turbo: {available, level}) - add them to its migration table and test if p6-turbo introduced them after migrate was written | done - the condition held (p6-turbo's settings.turbo landed on its own branch after the migrate module was written; the module then said item 8's registry was "not in this tree"): 3a93577293 adds KNOWN_SETTINGS (tools/migrate_live_config.py:100-102, the migration's record; the migration never writes or rewrites a known declaration - verified: migrate() touches only env keys and the empty SETTINGS_HOME's moves), the test test_a_migrated_turbo_declaration_passes_through_untouched (tools/test_migrate_live_config.py:199, re-run green), the fixture's report line regenerated from the module's own render_report (the one changed line, verified at the commit; the fixture still changes nothing - `.migrated.json` byte-identical to the input, verified) and the README's stale clause updated |
| 6 | Build, ctest, serve suite, tools suite | done - the coder's logs (scratch/build3*.log, ctest4.log, serve-suite3.log, tools-suite3.log) and my independent re-runs at HEAD: incremental build rc 0, top-level ctest 94/94, serve 2079 OK skipped=24 rc 0, tools 3402 with the failure set exactly the documented pre-existing set by name (O7 for the skip wobble); the engine ctest is left to the manager (O8 - the engine side is byte-identical to int-p6b's validated tip) |
| 7 | The Linux configure must stay identical after the clang-cl change (diff CMakeCache before/after as p4-windows-clang-cl did) | done - scratch/cache-diff-cmakercache.txt re-verified from the report's own configure pair: the 7 build-dir path lines and nothing else; `_maya_clang_cl` is a normal variable, never a cache entry (CMakeLists.txt:29), and every new branch is gated on it or on WIN32+Clang+clang-cl-named (:27-37), so Linux reduces to the base lines |
| 8 | Remove task files from the tree | done - 1f82e21857 (REPORT-int-14b.md, REPORT-int-p6a.md) and 4031d716ad (REPORT-int-p6b.md, which entered with the note's merge); verified: no REPORT-*/REVIEW-*/PLAN-*/MERGE-STATUS file is tracked at HEAD; docs/REVIEW-LINT.md stays by design (the lint's documentation page, referenced at tools/review_lint.py:23 - int-p6b's O6 call stands, disclosed; tools.test_repo_tidy names it alone, verified in my run's failure output) |
| 9 | REPORT-int-p6c.md untracked | done - the file is untracked at HEAD (verified: not in git ls-files, past the shared info/exclude line 1769), which is what the clause says; the report's own O1/section-5 claim that it is committed is stale - no commit contains it (O3) |
| 10 | MANAGER NOTE: start only once int-p6b has passed review; if not passed when this starts, stop and say so in the report | done-with-disclosure - the run started before int-p6b passed (the queue's error); the coder said so in the report (section 0) as the clause requires; the "stop" was superseded by the manager's own later note (MERGE-STATUS.md, 04:3x) prescribing the remedy, which was carried and verified: int-p6b's final head merged first (2aebac1fc2), every suite re-run after it; int-p6b passed MERGE-WITH-NITS (2197634ac4) with no finding requiring a change here. The exact timeline - the merge precedes the formal review commit by 68 minutes - is Observation O1 for the manager to confirm or reverse (the report's O5 asks the same) |

## GPU tests owed to the manager (none run here; none runable on this box)

The report's section 7 list rides unchanged and verified as complete for this diff: the 168 GPU-block engine tests
(spec_verify_parity, the G1 gate, the coupled speed A/B, the real-model draft check); the registry's launch-path
wiring + the on-card pick-table check (sm_61 Paul, sm_75 mangonel, gfx1201 mortar, gfx1036 not-run, the Mac); the
CUDA 12.x + pre-sm_75 builds (this box: nvcc 13.1, arch 120 only), HIP gfx906, Mac Metal, the SAGUARO_QFN=ON
parent, the fat-list's build consumption, int-14b's items; **the Windows clang-cl build (D-021)** - the clang-cl
branch's own target, never built anywhere in this line (VS Build Tools + the 'C++ Clang tools for Windows'
component or standalone LLVM; every family's compile_engine line naming clang-cl for C and C++ while nvcc's host
code stays cl - saguaro.py:3532-3543, CMakeLists.txt:27-37/:103-118, .github/workflows/windows.yml); the merged
top-level tree on a card host (the CPU builds and suites here; the engine code it wraps is byte-identical to
int-p6b's validated tip); the serve/tools GPU-locked skips re-measured on a card host; and the DS4 W4A8 KL card
test (tools/card_tests/ds4_w4a8_kl.sh - its parse tests are green CPU-only). Added by this review: the engine
ctest at HEAD (O8 - not run here per the no-engine rule; the engine side is byte-identical to int-p6b's tip, so
int-p6b's CPU-subset validation rides, and the GPU-block set is unchanged).

Rules checked: DET-6, D-034, D-021, D-015 (superseded, verified the wording followed), CFG-1, CFG-4, CFG-5, CTX-7,
LIFE-I5, ERR-2, VER-6/R24, P6 items 2/3/10 (ids as cited in-tree by the diff's own commits; plans/arch-next/
SPEC-saguaro.md and ref/SPEC-saguaro.md are both absent from this worktree, as the branch reviews noted) + the
brief's checks: generated file only via source+generator (serve/qfn_engine.py 0-line, the extract route not owed,
the fixture line from the module's own renderer), locks (no new lock; the mode tag under the existing status_lock,
serve/server.py:6074/:6087, held by the caller at :8097), threads (none added), stdout line interleaving (no new server prints; stdout_lint rc
0), feature-OFF byte-identical (the gate/label behind turbo_on/label being None - serve/server.py:4397-4402,
serve/responses.py:300-302, serve/turbo_live.py:79-82; the migration keep-only - tools/migrate_live_config.py:284-292;
clang-cl gated off on Linux - CMakeLists.txt:29), tests really exercising the change (every new behaviour pinned -
the registry 30, the do_update wiring 57, the gate 26, the mode tag 3, the clang-cl detection 48, the prod-configs
step 3, all re-run green), no test weakened (the two fixes verified assertion-for-assertion), no paths outside the
repo, no secrets, plan conformance above.

REVIEW-RESULT.md the only file written and committed (named-path force-add past the shared info/exclude that names
it, line 42, the house pattern every prior review followed); no code edited; no GPU, no engine run, no
nvidia-smi (CPU configure/build/ctest and the Python suites only; CUDA_VISIBLE_DEVICES empty on every run); no path
outside the worktree read, listed or written (the one absolute path used: /opt/llm/saguaro/.venv/bin/python, the
documented venv python); scratch/ for every temp and log (review-serve-suite.log, review-tools-suite.log,
review-tools-verbose.log, review-skips-*.txt); relative paths only; no cd, no cd .., no git stash, no pkill -f /
pgrep -f; the plan's suites and triage modules one at a time; no sub-agents; no questions asked; no git add -A
(named-path commit only); no Co-Authored-By / Claude-Session / Assisted-by lines.