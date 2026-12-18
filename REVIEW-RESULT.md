VERDICT: MERGE-WITH-NITS

int-p6b review: read-only review of `git diff 3a4977c09b..HEAD` (the P6 wave-B integration on int-p6a: the two
merges + the completion merge, the three nit folds, the two integration fixes, the task-file removal, the report)
against PLAN-int-p6b.md and REPORT-int-p6b.md. No blocking finding. The merge is faithful and complete: HEAD
carries both branch tips whole - the kernel-registry tip-vs-HEAD diff is exactly the exact-verify content + the
nit folds + the two fixes + the task-file removals, and the exact-verify tip-vs-HEAD diff is exactly the
kernel-registry/arch-rows content + the folds/fixes - every differing file accounted for, nothing stray. The
scripted merge's partial first merge (7db95f2464 took the branch's arch-rows merge 3ff273dbb8 instead of the
reviewed tip cbe2a44b0c) is repaired by the completion merge 862753b4b1 and disclosed (report O1); the tree is
correct now (verified per file). Generated files clean: serve/qfn_engine.py 0-line vs the base (4679 lines,
never edited; the generator route engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py absent by
the 3b064de7d9 record, confirmed); kernel_registry_generated.hpp, arch_rows_generated.hpp, env_switches.py and
env_reads_allow.txt all re-verified as generator output (gen_kernel_registry --check, gen_tuning_table --check,
gen_env_switch_table --check all rc 0; check_env_ban rc 0, 2260 pairs). Feature-OFF byte-identical: the registry
is inert (the only includer of kernel_registry_generated.hpp is its own test, engines/qfn/src/kernels/
kernel_registry_test.cpp:15); the temperature table's activation set equals the replaced gate's at the default
by hand and by pin - the old gate was !sampler_greedy_request(sp) && temperature >= spec_min_temp() with the
base's default 0.0f (base spec_prob.hpp:67-73), the new one reads the same floor the sampler's greedy test uses
(engines/qfn/include/strata/kernels/sampler.hpp:40,49-50: temp > FLT_MIN implies temp >= 0; NaN/subnormal greedy
both sides), pinned over a flag x temperature grid by verify_method_test.cpp:171-186. Locks clean: the one new
lock is log_fallback_once's (kernel_registry_generated.hpp:568-577) - one function-static mutex, a single
lock_guard, no nested acquire, the key built before the lock, the stderr line serialized under it. Stdout clean:
stdout_lint ok (278 allowlisted files / 1871 writes - the report's numbers exactly); the two exact-verify test
files enter via the lint's own --update (tools/lint/stdout_allowlist.txt:68 spec_prob_test 11->14, :72
verify_method_test +5) beside the branch's kernel_registry_test entry (:124); the one changed engine print is a
single stderr fprintf (mtp.cpp:839). Tests exercise the change: tools.test_kernel_registry (24) pins pick/class/
fallback/once-logger with a second implementation, kernel_registry_test pins the compiled pick against the
engine's own lookups, verify_method_test pins the table + the fixture's greedy token-identity, and the merge
repair's row pins (values, off_switch, class against the runtime rows; the ds4 slice pins kept) re-run 28 OK.
No test weakened by the integration: the repair's line-range relaxation is the branch's own, adjudicated by the
branch review cbe2a44b0c (N3, flagged for the manager - see O-c below); the allowlist change is the lint's
regeneration, no entry dropped. No out-of-repo paths, no secrets, no attribution trailers (diff scanned; the
only outside paths are the report's toolchain prose - nvcc, the venv python); named-path commits throughout.

Re-run here, CPU-only, one at a time, logs under scratch/: the lints and module pins (stdout_lint ok,
layering rc 0 - 7 edge classes / 106 sites, identical to the report's baseline; no_include_source ok - 1590
sources; check_hip_compat rc 0; check_pre75 ok - 174 CUDA sources; gen_env_switch_table --check rc 0;
tools.test_kernel_registry 24 OK; tools.test_tuning_tomls 28 OK - the four scripted merge-FAILs gone;
tools.test_gen_tuning_table 27 OK; check_env_ban rc 0). The plan's build: the CUDA build dir
(scratch/int-p6b/qfn-cuda, nvcc 13.1 V13.1.115, arch 120, SAGUARO_ENABLE_CUDA=ON) - incremental make -j8 at
HEAD 100% rc 0 (nothing to rebuild since the coder's build; no POST_BUILD steps - grep; no device queries at
configure; compilation only, no GPU touched). The plan's ctests: the engine's CPU-only ctest with the 168
GPU-block tests excluded by name - 128/131 passed, the SAME three failures (pool_tasks_test timeout,
pool_cores_test, ggml_tq_overlay) and the SAME four host skips (expert_multi_test, native_hadamard_test,
tq_cpu_parity, tq_cpu_parity_avx2) as the coder's log, one for one; the exclusion verified independently
(gpu_tests.py re-run reproduces the 168 names exactly; every GPU-block test registered in this configure is
covered by the exclusion regex - the HIP-only names are not registered here; the native_expert_parity foreach
families covered); all seven merged-code modules pass (kernel_registry_test, verify_method_test, spec_prob_test
13.1s, coupled_draft_test, arch_defaults_test, nv_defaults_test, arch_kernel_map_test); the three failures run
0-line-identical-to-base code (src/platform, src/kernels/cpu, the overlay's cmake - verified; the only cmake/
diff is the inert kernel_targets_generated.cmake). The top-level (SAGUARO_QFN=OFF): build "no work to do" rc 0;
ctest 83/94 + the same 11 "Not Run" as the coder's. The plan's suites: serve 2065 tests OK (skipped=24) - the
documented load-flake pair PASSED this run, confirming the environmental diagnosis (the coder's errors=2 pair is
the manager's own MERGE-STATUS note; the pair's code 0-line vs base); tools 3312 tests, ran twice: 6F+2E then
5F+2E+33sk - the documented pre-existing set (the two ref/ ERRORs, api_doc's POST /slots/, the two rename
residues, repo_tidy flagging ['REPORT-int-p6b.md', 'docs/REVIEW-LINT.md'] - exactly the house pattern the report
predicts) plus the int-p6a §5.6 ZFS-mtime flake pair firing on this host (see O-a); the "mean KL" line is the
ds4_w4a8_kl parse's own simulated verdict, as documented. The report's claims were re-checked one by one and
every one I could re-run holds.

## Findings (no blocking; one nit, then observations for the manager)

- **N1 (nit) - the folded N2's boundary behaviour is not pinned by a committed test.** The N2 fix
  (4c2f9f6201: metal_token_whole at kernel_registry_generated.hpp:502, the classify_metal guard at :522, the
  Python mirror the same rule) changes behaviour only for inputs that do not exist today; the committed pin
  (tools/test_kernel_registry.py:217-222, test_metal) covers M1/M2/M4 Pro only - the M10/XM1/M1x -> unknown
  path was verified by the scratch TU + mirror script the commit message and report §2 disclose, not by a test
  in the tree. Suggest adding ("Apple M10", "") to test_metal when the wiring lands (the manager's on-card list
  already carries the pick-table check). Non-blocking: today's behaviour is pinned and green (24 OK re-run),
  the changed path is unreachable for every current part, and the branch review asked for exactly this guard.
- **O-a (observation) - the ZFS-mtime flake pair is live on this host.** This review's tools runs failed
  test_setup_ling.Steps.test_model_step_checks_the_sha256 (tools/test_setup_ling.py:302 - both full runs AND
  alone) and test_setup_hy4.Steps.test_files_in_place_are_checked_not_downloaded (tools/test_setup_hy4.py:382 -
  run 1; run 2 and alone pass). The worktree is on ZFS (df), the mechanism is the one int-p6a §5.6 documents
  (sha256_checked's (size, mtime_ns) book; two same-size writes in one mtime tick), and both files plus the
  code under test are 0-line vs the base - an environment artifact, not a regression. The report's flake
  enumeration (p40_sweep_disk x1, setup_tui x2) is one run's sample; the flake set varies run to run (this
  review saw 6F then 5F against the coder's 7F), and the report's "exactly the documented pre-existing set"
  holds because the int-p6a §5 list it names carries the pair as item 6. Left for the manager as int-p6a left
  it; a tmpfs TMPDIR or an fs-aware fix belongs to the setup tools' owner.
- **O-b (observation) - the report's O2 is stale at review time.** int-p6c's tip (4031d716ad) now contains the
  completion merge 862753b4b1 (merge-base --is-ancestor verified) - the "int-p6c sits on the partial state"
  concern (true when written: b4159118e3's first parent is e5d68e603c) has since been resolved by the p6c
  work. Recorded so the manager does not chase it.
- **O-c (observation) - the merge repair's citation relaxation stands, as the branch review adjudicated.** The
  repair (59c810f912, arrived with the completion merge) replaced the line-range citation assertion with a
  path-only check (tools/test_tuning_tomls.py, test_citation_names_the_lookup_source) because the cited ranges
  name the lines the values were moved FROM - unsatisfiable since the arch-rows merge. The branch review
  cbe2a44b0c examined the repair and passed it with this as its N3 manager-flag (remediation suggested: pin the
  runtime rows' ranges); the integration did not touch the repair, and every value assertion is kept or
  strengthened (the row values/off_switch/class now equal the runtime rows one by one; the ds4 slice pins kept;
  the scan needle's lookbehind scoped, re-run old-vs-new by the branch review). Recorded for the manager
  (report O5); not a finding against this integration.
- **O-d (observation) - check_hip_compat prints a SyntaxWarning from <string>:1** (rc 0; the tool is 0-line vs
  the base) - pre-existing noise, noted only so the next run does not mistake it for new.

## Plan conformance

PLAN-int-p6b.md is prose; every clause it carries, in its order. No PLAN-UPDATE or RCA is named by it.

| # | Plan clause | Status |
|---|-------------|--------|
| 1 | Base: int-p6a | done - 7db95f2464's first parent is 3a4977c09b, the base's tip |
| 2 | Merge saguaro/q1-p6-kernel-registry (the reviewed tip cbe2a44b0c) | done - the scripted 7db95f2464 took the branch's arch-rows merge 3ff273dbb8 instead (partial, disclosed report O1); the completion merge 862753b4b1 merged the tip clean; HEAD carries the branch tip whole (verified: the tip-vs-HEAD diff is the exact-verify content + the folds/fixes/removals only) |
| 3 | Merge saguaro/q1-p6-exact-verify (9432360618) | done - e5d68e603c's second parent is 9432360618 |
| 4 | Merge in order: kernel-registry, then exact-verify | done - 7db95f2464 then e5d68e603c; the completion re-merge 862753b4b1 is the disclosed repair of the partial first merge, not a reorder |
| 5 | Read both branches' REVIEW-RESULT.md, fold the nits in as separate commits | done - bc261e1d05 (kreg N1, the fallback line's op guard - generator both sides + header regenerated, --check OK), 4c2f9f6201 (kreg N2, the Metal token boundary), 56f00ca504 (ev N2, the EOF newline); ev N1 recorded not folded (the branch's report left the tree with the scripted merge's agent-file handling; the correction lives in report §2/O7); kreg N3 flagged for the manager per the branch review's own classification (the remediation is a design call - O-c above); kreg N4/N5 + ev N3-N5 disclosures recorded (§2) |
| 6 | Resolve conflicts keeping both; the registry is the newer structure, exact-verify's selection goes through it | done - no conflict arose (the two branches' CMakeLists hunks disjoint, both sides verified in the merged file; test_tuning_tomls took the branch side cleanly - HEAD's copy is byte-identical to the branch tip's); the two selection mechanisms are disjoint (the registry inert until the wiring lands, the table routed through sampler.hpp's one greedy test), so the guidance needed no exercise - report §1, re-verified |
| 7 | Build (CUDA build dir, -j as the host allows) | done - the coder's build (nvcc 13.1, arch 120, make -j12) reached 100% after d6fc61ad75 (the mtp.cpp:13 include the first full engine compile exposed - the branch's single-TU test targets and the scripted SAGUARO_QFN=OFF build had hidden it); this review's re-run at HEAD: incremental build rc 0, no POST_BUILD, no device queries |
| 8 | ctest | done - the engine's CPU-only ctest 128/131 with the 168 GPU-block tests excluded by name (exclusion completeness independently verified - every registered GPU-block test covered); the three failures + four skips identical to the coder's log, all environmental and 0-line vs base; the top-level 83/94 + the same 11 Not-Run |
| 9 | The serve suite | done - this review's re-run 2065 tests OK (skipped=24); the coder's errors=2 are the documented load-flake pair (the manager's MERGE-STATUS note; 0-line vs base; both pass in this review's run) |
| 10 | The tools suite | done - this review's two re-runs 3312 tests: the documented pre-existing set + the ZFS-mtime flake pair on this host (O-a); the four test_tuning_tomls merge-FAILs gone with the completion merge (28 OK re-run); the count 3312 matches (the scripted 3287 + the completion merge's new modules) |
| 11 | Remove task files (REPORT-/REVIEW-/PLAN-*.md) from the tree | done - 811f6efc1a git-rm'd the four tracked files (named paths, never add -A); docs/REVIEW-LINT.md stays (the regex false positive - int-14b item 5's doc-vs-regex design call, disclosed); the untracked working files (PLAN-int-p6b.md, MERGE-STATUS.md, .merge-rc) stay per the O3 precedent; REPORT-int-p6b.md is committed against the plan's "untracked" note - disclosed report O4, the house way (the int-14b/int-p6a/int-p3a precedents the int-p6a review accepted), and this run's brief requires the report committed |
| 12 | REPORT-int-p6b.md: merges, conflicts and how resolved, nits applied, test runs | done - 5a6e7091ad; its claims re-verified here one by one (the commit map, the counts, the test results, the file claims - every one holds) |

Rules checked: DRAFT-1, CFG-5 (ids as cited in-tree - engines/qfn/include/strata/core/verify_method.hpp:12,
include/saguaro/config/kernel_registry_generated.hpp:2; plans/arch-next/SPEC-saguaro.md absent from this
worktree, as both branch reviews noted) + the brief's own checks: the generated-file rule (serve/qfn_engine.py
0-line), locks/threads/stdout, feature-OFF byte-identity, tests exercising the change, no out-of-repo paths,
no secrets, plan conformance.

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude line 42, the
house way); no code edited; no GPU, no engine, no nvidia-smi (the CUDA build compiles only; the ctest excluded
the 168 GPU-block tests by name, verified; the suites ran with CUDA_VISIBLE_DEVICES=); no path outside the
worktree (git check-ignore answers from inside it, the disclosed git-side read); relative paths only; scratch/
for every temp and log; no cd, no git stash; the plan-named suites and triage modules one at a time; no
sub-agents; no questions asked; no attribution lines; review_lint OK.