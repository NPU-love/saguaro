# REVIEW-RESULT.md - p6-exact-verify review (read-only; this file the only write)

VERDICT: MERGE-WITH-NITS

Read `git diff 3a4977c09b385f100e6e3a71b7340fd1a3312718..HEAD` (3 commits: step 1 `46f3768de5`, step 2 `191b5cd13a`,
the report `825c30a08c`; 17 files, +644/-61) against PLAN-p6-exact-verify.md and REPORT-p6-exact-verify.md. No GPU,
no engine, no `nvidia-smi`; CPU-only re-runs of the plan's test modules under `scratch/review/`; no path outside the
worktree read, listed or written; relative paths only.

## What was verified (beyond reading the diff)

- The table's activation set equals the replaced gate's at its default, checked by hand as well as by the test:
  old gate `!sampler_greedy_request(p) && p.temperature >= 0` (sampler.hpp:49-51: `p.greedy || !(temperature >
  kSampleTempFloor)`, floor = FLT_MIN > 0) reduces to `!p.greedy && temperature > kSampleTempFloor`; new
  `verify_method_for_request` (verify_method.hpp:63-66) is the same predicate, NaN and subnormal landing greedy on
  both sides. Equal.
- Generated tables really are generator output: `tools/gen_env_switch_table.py --check` rc 0 (serve/env_switches.py
  reproducible, 1896 switches), `tools/check_env_ban.py` rc 0 (3113 reads, 2260 pairs) - the two removed switches
  (`SAGUARO_SPEC_PROB`, `SAGUARO_SPEC_MIN_TEMP`) leave no live read (grep: only comments name them) and no stale
  doc/test reference remains.
- The plan's test modules rebuilt and run one at a time, CPU only, `-std=c++20 -O2 -Wall -Wextra` clean:
  `verify_method_test` 23 cases 0 failed (rc 0), `spec_prob_test` 86 cases 0 failed (rc 0) - the two-sample numbers
  match the report's to the digit (chi2 9.7..22.4 vs bounds 28.1..37.8; controls 891276.9 and 4000000.0 vs 24.5 and
  31.4). Logs under `scratch/review/`.
- The report's "72 pre-existing cases byte-identical" claim: `diff` of the coder's own baseline log
  (`scratch/p6ev/spec_base.log`) against the step-2 log, lines 1-88, identical - the new section is appended after
  them, so the fixed seed's RNG stream ahead is unchanged. No test weakened, none turned from answered to refused.
- Feature-OFF byte-identity: with the coupled machinery not set up, `coupled_ok_` false -> `coupled_active_` false
  (mtp.cpp:848) -> `prob()` false -> `set_spec_q` never called -> verify.cpp:4043's `spec_q_ == nullptr` -> exact
  match, the same path as the base. The diff adds no locks, no threads, no stdout lines (the one changed engine print
  is the setup load line, stderr, same place as before).
- Commit hygiene: each commit names its files (no `git add -A` shape in the stats), no Co-Authored-By /
  Claude-Session / Assisted-by lines (`git log --grep` empty), no out-of-repo paths, no secrets in the diff.
  `serve/qfn_engine.py` is 0-line vs the base (see N1 - it exists; it is simply untouched).

## Plan conformance

| plan item | status | evidence |
|---|---|---|
| 1. exact-distribution verify: greedy match at 0, rejection at > 0, ONE temperature table, no per-engine switch, today's paths routed through it | done (`46f3768de5`) | `engines/qfn/include/strata/core/verify_method.hpp` (the table, reads the sampler's one floor test); `mtp.cpp:845-849` `set_draft_sampling` reads `verify_method_for_request`; `verify.cpp` / `generate.cpp` paths routed (comment-only there, gating `mtp.prob()` at generate.cpp:28655 and :30954 unchanged); `spec_prob_env` / `spec_min_temp` deleted; generated tables regenerated and re-verified (above). `verify_method_test` re-run here: 23/0 |
| 2. statistical test (CPU, fixed seeds, small synthetic vocab): on-vs-off histograms within a chi-square bound at several temperatures and draft qualities; a biased verify fails it | done (`191b5cd13a`) | `spec_prob_test.cpp` appended section: `chi_two` + `run_two_sample`, 12 on-vs-off cases (temps 0.3/1.0/1.5 x q=p / perturbed / point-mass / disjoint, 2M trials per arm) + 2 always-accept controls that fail decisively. Re-run here: 86/0, numbers match the report |
| 3. greedy: drafting on/off token-identical on a fixture | done (`46f3768de5`, committed with item 1 - the plan does not require a separate commit; disclosed) | `verify_method_test.cpp:189-226`: generate.cpp's accept-prefix and emit loops mirrored over a deterministic fixture, 4 drafters x windows 2..8 x every start x 200 tokens, all identical to plain greedy; oracle fully accepted. Re-run here: passes |
| report (PLAN last line: "REPORT-p6-exact-verify.md untracked") | done with a disclosed deviation - committed at `825c30a08c` (force-added past the shared info/exclude), disclosed in the report's own header | the house way, accepted by this run's base: the int-p6a review (`3a4977c09b`, its conformance row 10) took the same deviation the same way, citing REPORT-int-14b (`edc1808e66`) and int-p3a (`75783068f4`) - both verified ancestors of HEAD with the same force-add pattern. The report exists, is complete, and states which verify paths existed and which changed (sections 1-2). The report's content is delivered, only its tracking deviates |

No required item missing or deferred; nothing weakened. The report's open questions (the removed `SAGUARO_SPEC_MIN_TEMP`
speed floor, the machinery's setup switch staying user-facing, the fixture being host-side) are disclosed decisions
consistent with DRAFT-1 and the plan, not skipped items.

## Findings by severity

Blocking: none.

N1 (nit, report accuracy). REPORT-p6-exact-verify.md section 5 says "`serve/qfn_engine.py` is absent from this tree
(the int-p6a record)". It is not absent: the file is tracked and present (4679 lines, last touched `3c6b36891c`).
What is true is that this diff leaves it 0-line and that `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py` are absent from this tree, so the never-hand-edit rule is satisfied vacuously
here - but the sentence as written is wrong and should read "unchanged / untouched by this run" in any fix-up.

N2 (nit, style). `engines/qfn/include/strata/core/verify_method.hpp` ends without a newline at EOF (the diff's
`\ No newline at end of file`); every other touched file ends with one.

N3 (note, behaviour change inside the feature, mandated and disclosed). With `SAGUARO_SPEC_COUPLED` /
`--coupled-draft` ON, sampled requests now verify by rejection instead of exact match at the defaults (mtp.cpp:812-816
maps the q buffer unconditionally with the machinery; mtp.cpp:1552 then draws drafts via `spec_draft_sample`), and
setup gains a new failure mode there - the q-buffer mapping failing now fails `setup_coupled` (mtp.cpp:814-817) where
it previously succeeded with `SAGUARO_SPEC_PROB` off. The emitted distribution is unchanged (exact either way; the
statistical test pins it), realized tokens may differ, and this is exactly what plan item 1 asks for (one table, no
per-engine switch); the speed A/B is owed to the manager (below). Recorded, not a defect.

N4 (note, test shape). Item 3's fixture mirrors generate.cpp's accept-prefix and emit loops rather than executing
them (verify_method_test.cpp:89-106), so a future edit to generate.cpp's loop will not fail this test - the mirror
and the card-side G1 gate (manager's list) are the drift guard. The plan says "on a fixture", so this conforms; the
mirroring is disclosed in the test's own header.

N5 (observation, SPEC wording vs plan). DRAFT-1 (ref/SPEC-saguaro.md:142) says the engine picks the method by
temperature "from the per-arch tuning tables"; the binding plan for this item says "one temperature table (no
per-engine switch)", and the implementation is one global two-row table (verify_method.hpp:47-50). The plan governs
this run and is satisfied; if per-arch tuning tables ever materialise, the table is the single place to extend.

## GPU tests left to the manager (none run here; no GPU, no engine, no nvidia-smi)

- `spec_verify_parity` (engines/qfn/src/kernels/spec_verify_parity.cpp, CMake-registered): the GPU verifier of the
  rejection band (`sample_tokens_spec`) against the host reference `spec_verify_row` - the table's rejection band on
  cards. The .cu-side diff in this run is comments only (sampler.cu:884-885), so the parity target's code is
  untouched; a CUDA (and HIP) build of the tree is still owed to ride the CMakeLists test-target addition.
- The G1 greedy-identical gate (tools/gate/g1.py) on the fixed prompt set - the card-side counterpart of item 3's
  fixture.
- The speed A/B of the coupled machinery on/off (the reason the removed `SAGUARO_SPEC_MIN_TEMP` existed).
- A real-model draft on/off check (the fixture is synthetic).
- `coupled_draft_test` was not re-run here (not a module the plan names); the coder's baseline-vs-step-1 logs
  (`scratch/p6ev/coupled_base.log`, `coupled_step1.log`) show PASS 907257 checks, 0 failed, unchanged.

Rules checked: DRAFT-1 (ref/SPEC-saguaro.md:142 - exact distribution, the method by temperature, no user switch,
point-mass drafts never q = 0; the spec path the brief names, plans/arch-next/SPEC-saguaro.md, is absent from this
worktree, ids as cited in-tree, as the base review did).

REVIEW-RESULT.md the only file written; committed per the house way (force-added past the shared info/exclude that
names it, as the base review and the run brief's "until its report is committed" require). No code edited, nothing
else committed.