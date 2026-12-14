# REVIEW-RESULT - int-138c (the third 1.3.8 merge, code-only, host q4)

**Verdict: MERGE-WITH-NITS.**

No correctness bug and nothing blocking. The 138c integration is sound: the seven port merges land faithfully, the two
no-code branches are correctly skipped, the v1.3.7 rebase-check merge is in, and the version/CHANGELOG ride to
1.3.9-beta.1. Every off-card test the report names re-runs green here, one module at a time, and every count
reproduces. The findings below are all NIT/info level: three judgement calls the coder disclosed and I confirm are
reasonable (JC1, DECISION-1, JC3) and one false commit-message claim the report already retracted (JC2). None owes a
code change; the verdict is "merge, with these disclosed items on the manager's plate", not "fix first".

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` read-only against PLAN-int-138c.md and
REPORT-int-138c.md. No code edited, nothing committed but this file; no GPU of any kind touched; no sub-agents; no
questions asked; relative paths only; no `cd ..`, no `git stash`, no `git add -A`; scratch under `scratch/`.

## 0. Scope - what the brief's range carries, and what this review is about

The brief's range `cde67168..HEAD` spans two integrations, and the review is scoped to the second:

- `cde67168..93ab48d277` (77 files, +5428/-592) is **int-138b's** work, which reached this branch by the fast-forward
  the report discloses (section 0): the worktree branch was created from `saguaro/q1-rel-137` (= cde67168cb) and FF'd
  onto `saguaro/q1-int-138b` (93ab48d277) before any merge. I verified `cde67168` IS an ancestor of `93ab48d277`, so
  the FF is real and lost nothing. 138b was reviewed in its own run; its record is the tree's `REVIEW-RESULT.md`
  (committed at 93ab48d277, "int-138b: REVIEW-RESULT - MERGE"), which this file replaces - its content stays in
  history. The report's standing note holds: the two unreviewed 138b branches and the other standing findings of
  138a/138b "stand as those reports left them" (REPORT-int-138c.md:215-217). I re-checked 138b's portion is present
  and unaltered at HEAD (the base merge 80bd64e2d4 sits on top of it cleanly); nothing in it was re-touched by 138c.
- `93ab48d277..HEAD` (13 commits, 35 files, +3788/-144 - the report's 34/+3515/-144 plus its own REPORT commit
  +273) is **int-138c's** work, the subject of PLAN-int-138c.md and REPORT-int-138c.md. This is what I reviewed line
  by line below.

The 13 first-parent commits: the v1.3.7 base merge `80bd64e2d4`, the seven `--no-ff` port merges (`cb78816da4`,
`3ed4e6369b`, `e3918332f0`, `06582a898b`, `34c890974d`, `297519a09b`, `321f16a5d8`), the merge-1 nit commit
`bd08fda717`, the merge-2 row commit `1d9c0dc251`, the merge-2 docs follow-up `745214ef95`, the VERSION/CHANGELOG
bump `2c5580694e`, and the REPORT `59264b081d`. The report says "12 commits on top of the base" - that is the 12 work
commits before its own REPORT commit; the range carries 13 including the REPORT. Consistent, not a discrepancy.

## 1. The plan's structure, verified

- **Base / rebase-check.** `git merge-base --is-ancestor v1.3.7 HEAD` is TRUE (v1.3.7 = 60d7fdb7b8, the merge-base is
  itself). The plan's clause "v1.3.7 (tag) must be an ancestor" holds. The base merge `80bd64e2d4` (5 files:
  CHANGELOG, VERSION, `engines/qfn/metal/src/engine/window.cpp`, `engines/qfn/src/prefill/prefill.cpp`,
  `engines/qfn/src/program/generate.cpp`) is the rc10 lineage (the Metal prompt-beside-decode fix, the batch-read
  double count, the `--batch` window chunking) the report's section 0 says 138b lacked. Verified present.
- **The nine branches, in the plan's order.** Seven merged, two skipped. I re-verified the two skips carry no code:
  `git diff --stat <merge-base> saguaro/q1-audit-hip-rdna3` and `... saguaro/q1-topk-reg-minblocks` each touch only
  their own `REPORT-*.md` and `REVIEW-RESULT.md` (2 and 2 files, no source). The plan qualifies both "only if it
  changed code" / "only if code" (PLAN-int-138c.md:4-5); the skips are correct. `SAGUARO_TOPK_REG_MIN_BLOCKS`
  (branch 8's subject) is a pre-existing switch, carried in the report's combined table (REPORT-int-138c.md:250), not
  a new code change - the skip is right.
- **The sm_61 row in its OWN commit.** The plan (PLAN-int-138c.md:3) says "keep its sm_61 default row in its OWN
  commit - the manager card-tests it before release". The row landed as its own commit `1d9c0dc251`
  (`engines/qfn/src/core/nv_defaults.cpp:79-84`), revertable in one `git revert`, with the manager's P40 A/B named in
  the row's own comment as its go. See JC1 below.
- **Nits fixed in the same pass.** Only merge 1 carried fix-owed code nits; fixed in `bd08fda717` (NIT-3's type gate
  `native_mmvq.cu:3754`, NIT-2's trailing newline). The rest were fixed by the branches before the merge or are
  disclosed with no code fix owed (section 4). Confirmed against each branch's review record (read from git, the
  plan's review worktrees being off-limits - the report's section 0 disclosure, section 5).
- **VERSION / CHANGELOG.** VERSION is `1.3.9-beta.1`; the CHANGELOG opens `### Saguaro 1.3.9 (beta.1, unreleased)`
  (CHANGELOG.md:22) listing every merged change, measured claims marked, "not yet measured" where so (the toolcall
  field check, the MTP throughput, the turn3 card effect). `serve.test_update`'s VERSION/CHANGELOG agreement test
  passes at 1.3.9 (31 OK, re-run). See JC3.
- **No REPORT/PLAN/REVIEW of the branches committed.** The tree tracks only the three integration reports
  (`REPORT-int-138a/b/c.md`, the house way) and this `REVIEW-RESULT.md`; the merged branches' REPORT/PLAN/FIX-REPORT
  files are dropped (copies under `scratch/inputs/`). `git ls-files` confirms no branch report file is tracked. The
  plan's "Do NOT commit REPORT/PLAN/REVIEW files" (PLAN-int-138c.md:6) is about the branches' files; this run's own
  REPORT and this REVIEW-RESULT are the house deliverables (138a/138b committed theirs the same way). Consistent.

## 2. Findings, by severity

### NIT-1 (JC2) - merge 3's commit message claims a fix that was not made; the report retracts it. No code action.

The message of `e3918332f0` (merge 3, toolcall-repair) says, at its lines 28-29: "NIT-1 (duplicate JSON keys in the
stream when a borrowed slip is written AFTER the declared name) is fixed in the next commit." **It was not fixed in
any commit of this run.** I confirmed the claim is false (no later commit touches the duplicate-key path) and that the
report retracts it accurately (REPORT-int-138c.md:189-202, JC2). The underlying NIT-1 is **inert**, for the reasons
the branch's own review gives: when a borrowed slip (`command`) is written before the declared name (`commands`), the
stream carries `{"commands":[<borrowed>],"commands":[<declared>]}`; a last-wins `json.loads` (every JSON client's
behaviour) yields the declared value - the final call - so the duplicate changes nothing. The code already drops the
borrowed write when the declared name came FIRST (`serve/frontend.py:2065-2069`, the `declared in self.sset` guard),
and the declared-first order is pinned (`serve/test_tools.py:566-570`). A correct dedup would have to defer the
borrowed emission until the stream closes, restructuring the scanner's hot path for a pathological case; the review
rates NIT-1 "pathological" and files it as the report's open question 2 - the manager's call. The commit is a made
merge commit and history is not rewritten, so the claim stands retracted in the report rather than amended. **No code
change is owed; this is a history-accuracy note the manager should be aware of when reading `e3918332f0`'s message.**

### Judgement calls for the manager to ratify (disclosed by the coder; I confirm each is reasonable)

- **JC1 - the P40 sm_61 `SAGUARO_DENSE_F32` row was landed, in its own commit.** The branch shipped the row only as
  a prepared, verified patch, gated "ONLY behind the manager's card A/B" so a no-GPU run could not flip it. The coder
  landed it as a dedicated commit `1d9c0dc251` (`engines/qfn/src/core/nv_defaults.cpp:79-84`, the sm_61 table gains
  `{"SAGUARO_DENSE_F32","1"}`, plus the test and CHANGELOG bullet), revertable in one `git revert`. This honours the
  plan's "own commit, card-tests before release" clause (PLAN-int-138c.md:3): the row is isolated so the manager's
  P40 card A/B (UD-Q4_K_XL) is its go, and a failure drops it with a single revert. **This is a default-ON change on
  sm_61 hardware** (issue #14's feature), supported by the reporter's measurement (2x P40, Qwen4 UD-Q6_K: 8K reads
  1295 -> 1328, 32K 1433 -> 1511 tok/s, identical greedy). It is gated to sm_61, isolated, and disclosed
  (REPORT-int-138c.md:181-188). The feature-OFF path (`SAGUARO_DENSE_F32=0`, or `SAGUARO_SM61_DEFAULTS=0`) is
  unchanged - `nv_defaults.cpp:87`'s "the user's setting wins" and the table's `off()` guard both hold. Reasonable;
  the manager's card A/B decides it. Not a defect.
- **DECISION-1 - toolcall-repair shipped with no default-off switch.** The coder took the plan's "unless it is a pure
  fix" clause and shipped the repair unconditional. The justification holds on the evidence: the repair is additive (a
  call the schema already settles is untouched, pinned by the no-op test `serve/test_tools.py`), one `git revert`
  reverses it, and upstream ships it switch-free. The branch's review left whether a default-off switch is owed to the
  manager (REPORT-int-138c.md:205-208). **The manager's call to ratify; not a defect.** The field check (the
  recovered-call rate on our cards) is the manager's agent-shaped smoke run, marked "not yet measured" in the
  CHANGELOG.
- **JC3 - the version number is 1.3.9, not 1.3.8.** The plan's bump line says `1.3.9-beta.1` and that is what was
  done (VERSION, CHANGELOG.md:22). The coder's reasoning (REPORT-int-138c.md:203-204): the `v1.3.8-rc1` tag is a
  separate, non-ancestor lineage (I confirmed it is not an ancestor of HEAD), so the 1.3.8 number is already carried
  by that rc line and this integration line takes 1.3.9. The plan was followed literally. `serve.test_update` passes
  at 1.3.9. Compliant; disclosed.

### INFO - confirmations, nothing action-owed

- **INFO-1** The report's "12 commits" vs the range's 13 is the REPORT commit itself (section 0). Not a discrepancy.
- **INFO-2** The merge-6 (batch-mtp-wiring) HIGH-1 (the dpend index) and its two pre-range nits were fixed on the
  branch before the merge (`10fde1d9b8`, `d39b56e465`); I verified the fix is present at HEAD - `pm_verdict` carries
  the gathered members' window positions in a parallel `pt` (`engines/qfn/src/program/generate.cpp:18844`), and both
  new branches mark `G.dpend[pt[z]]` (the pass branch :18911, the -1 fallback :18930), not `G.dpend[pround.t[z]]`.
  The re-reviewed MERGE verdict stands.
- **INFO-3** `turn_save_test`'s flakiness (int-138b's finding 1) is untouched by any merge here (REPORT-int-138c.md:215).
  It was not in the plan's named modules, so I did not run it; it is the manager's CI decision, as 138b left it.

## 3. The brief's checklist, item by item (file:line)

- **Correctness bugs - none found.** Each merge's logic checked in place:
  - Merge 1 (q8il one-copy decline, issue #15): the pure rule `native_mmvq_il_declines_planes`
    (`engines/qfn/include/strata/kernels/native_mmvq.hpp:198`, `ggml_type == 8 && planes_key`) is consulted in
    `native_mmvq_il` AFTER the `supported()` fallback and BEFORE any launch
    (`engines/qfn/src/kernels/cuda/native_mmvq.cu:3754-3758`); the decline runs `native_mmvq`'s packed kernel and
    returns, so no path bypasses it. The NIT-3 type gate (`ggml_type == 8 &&` spelled out in front of the lookup,
    `native_mmvq.cu:3754`) means the non-Q8_0 IL types (23/12/13/14/11) never pay the registry hash lookup. The
    once-only stderr note (`q8il_decline_note`, `native_mmvq.cu:3724-3728`, an atomic fetch_add first-call gate) is
    the codebase's own idiom.
  - Merge 2 (dense F32, issue #14): the sm_61 row (`nv_defaults.cpp:79-84`) and the parity test's Qwen4 shape set
    under `geo::select(true)` (`engines/qfn/src/prefill/gemm_f32_parity.cu`, the vacuity trap - a wrong-geo set takes
    min_t 0 and both arms become the same FP16 call - documented and avoided).
  - Merge 3 (toolcall-repair): `repair_arguments` (`serve/frontend.py:974`) is additive - it returns `args` unchanged
    when the schema declares no params or `args` is empty, and every branch is guarded by "the schema settles the
    reading"; the streamed view's hold state machine is sequential (`_repaired_args`, `serve/frontend.py:2057`,
    `sheld_name` cleared at its top; the borrowed-keep rule :2065-2069 agrees with the parse path).
  - Merge 4 (slots-save-restore): `_slot_file` (`serve/server.py:10564`) validates the filename before touching the
    engine (`slot_filename_problem`, `serve/server.py:969-979`: 255 UTF-8 bytes with `surrogatepass`, no path/`..`/
    control char), waits the FIFO (`svc.fifo.acquire(timeout=SLOT_FILE_WAIT_S)`, :10615) and releases it in a `finally`
    (:10642), and guards `alive()` INSIDE the FIFO (:10620) - race-free because `Service.unload` closes the engine
    holding the FIFO. The `SessionRefused` mapping uses the driver's `.status`/`.published`
    (`serve/qfn_engine.py:393-407`, present and unchanged).
  - Merge 5 (turn3-reasoning-prefix): `slot_grid_settle_off` (`engines/qfn/include/strata/program/slot_grid.hpp:94`)
    keeps the single deepest OLD candidate beside the fresh ones; the settle lambda
    (`engines/qfn/src/program/generate.cpp:20678-2069`) routes to it only when BOTH grid knobs are off
    (`ckpt_spread <= 0 && slot_grid_buckets < 2`), leaving the spread and bucket branches untouched.
  - Merge 6 (batch-mtp-wiring): see INFO-2; the feature-OFF path is byte-for-byte the per-slot one (section 3, below).
  - Merge 9 (gate-soak-betas): `MODEL_STEPS` gains `soak` after `load` and keeps `long-answer`
    (`tools/release_gate.py:183`); the six conflict hunks (the base's `long-answer` vs the branch's `soak`) are both
    kept everywhere - the dry-run line, the `knobs()` defaults, the step-list pins and the paul-holds test all carry
    both. `docs/RELEASE-CHECKS.md:80`'s model-steps enumeration matches the merged code.

- **Behaviour with the feature OFF unchanged (byte-identical paths) - confirmed for every switch:**
  - `SAGUARO_MTP_DRAFT_PASSES` (default off): read once into a `static const bool mtp_passes_on`
    (`engines/qfn/src/program/generate.cpp:7229`); with it off the runner is never set up (the setup is behind
    `if (batch_mtp && mtp_passes_on)`, :12461), the gather branch is skipped (`mtp_passes_on && !live()`, :18874),
    `G.dpass` stays false so `pm_collect`'s else branch is the original per-slot loop verbatim, and `mtp_pass_idle`
    (`:7239`) returns true without touching the runner (`!mtp_passes_on || ...`), so every idle site short-circuits.
    The runner is constructed unconditionally in main (the report's INFO-1, disclosed) so the off binary carries its
    symbols - a graded "not a defect", the disclosure honest.
  - `SAGUARO_DENSE_F32`: `=0` (or `SAGUARO_SM61_DEFAULTS=0`) keeps the FP16 call - `nv_defaults.cpp:87`'s
    "the user's setting wins, whatever it is" and the table's `off()` guard. The sm_61 default-ON is the feature
    (JC1), gated to sm_61 and revertable.
  - q8il decline: fires only for a one-copy Q8_0 key the registry recognises; a two-copy GGUF key keeps the kernel,
    and no other IL type is ever registered as planes (pinned by `q8il_one_copy_select_test`).
  - slots-save-restore: off by default - `self.slot_save_path = None` (`serve/server.py:4162`), and the surface
    answers 501 without `--slot-save-path` (`serve/server.py:10588-10590`), nothing ever written.
  - toolcall-repair: additive - a call the schema already settles is untouched (the no-op pin,
    `serve/test_tools.py`); no schema -> no repair.
  - turn3-reasoning-prefix: an unconditional fix (no switch), so "feature OFF" does not apply - it changes the
    both-knobs-off settle, which is the point (the Mac's rc9 third-turn re-read). The fix is pinned by
    `slot_grid_test`'s new pins and `serve/test_turn3_reasoning_prefix.py`.

- **Locks (no nested acquire of a non-reentrant lock) - confirmed:**
  - `_say_repaired` (`serve/server.py:7153-7158`) takes `self.status_lock` (`threading.Lock`, non-reentrant,
    `serve/server.py:4219`) exactly ONCE, does the `totals` increment inside it, and the `print` OUTSIDE it; it is
    called only at the answer's end (`serve/server.py:8616`, beside `_say_malformed`) where no lock is held. No nested
    acquire.
  - `_slot_file` uses only `svc.fifo` (acquire :10615, release in `finally` :10642); it never takes `status_lock`.
  - The MTP wiring adds no lock; the pass runner stays serve-thread-only (the worker-thread idle sites touch only the
    immutable-after-setup stream + `cudaStreamSynchronize`), per the branch's re-reviewed verdict.

- **Threads and stdout line interleaving - confirmed:** no new thread is introduced anywhere in the 138c diff.
  `_say_repaired` emits one `flush=True` line per answer (the `_say_malformed` shape); the q8il decline note is
  stderr-only and once-only; the MTP wiring's lines are stderr (the setup/why/refused notes) or the existing stdout
  `ERR`/`printf` idiom. No interleaving risk introduced.

- **Generated file (serve/qfn_engine.py) changed only via source + generator - moot, confirmed:** `serve/qfn_engine.py`
  has an EMPTY diff over the range (unchanged). The generator's source (`engines/qfn/serve/server.py`) and the
  extractor (`tools/saguaro/extract_qfn_engine.py`) are also untouched, so no regeneration is owed. The slots-save-restore
  port rides the driver's ALREADY-PRESENT `session_file` (`serve/qfn_engine.py:3246`) - no driver change needed. The
  one generated file that IS touched is `serve/env_switches.py` (the switch registry), regenerated via
  `tools/gen_env_switch_table.py` for the wiring's one new engine read (`SAGUARO_MTP_DRAFT_PASSES`,
  `serve/env_switches.py:1472`); `--check` is rc 0 (re-run). The rule is satisfied.

- **Tests that really exercise the change - confirmed (section 4).** Each merge's named module re-runs green here and
  pins the change: `q8il_one_copy_select_test` (the decline rule's truth table), `nv_defaults_test` (the sm_61 row),
  `serve.test_tools` (the repair, parse + streamed + HTTP), `serve.test_slot_files` (the surface),
  `serve.test_turn3_reasoning_prefix` (the third-turn repro with assertions), `slot_grid_test` (the settle keep-set),
  `mtp_pass_rows_test` (the row-packing rules), `tools.test_release_gate` (the gate + soak), and the registry/doc
  gates. The GPU halves (`mmvq_il_parity`'s one-copy case, `gemm_f32_parity`'s Qwen4 shapes) are the manager's.

- **No paths outside the repo, no secrets - confirmed.** The diff introduces no read/write outside the repo by the
  reviewed code. `tools/release_gate.py`'s `/opt/llm/saguaro-beta`, `/tmp/gpu-status` and friends are the gate's
  PRE-EXISTING deployment targets (it drives test hosts over ssh by design), not new escapes; `BETA_DEFAULT`/
  `PRODUCTION` predate this range. `tools/qwen4/ckpt_reuse_bench.py` names `/opt/llm/saguaro/.venv/bin/python` only in
  its usage docstring. The install's API key is read from its config into a `0600` scratch file and sent as Bearer,
  never echoed and removed after (`tools/release_gate.py:973`, `:1536-1541`); no hardcoded token/key/secret anywhere
  in the diff.

- **v1.3.7 is an ancestor - confirmed** (section 1). **No conflict markers** - `git grep` over the tree is clean (the
  only `<<<<<<<` is an assertion string in `tools/card_tests/test_port_batch.py:194`, not a marker). **Commits one per
  step, named files, no attribution trailers** - the 13 commits each name their files; no `Co-Authored-By`,
  `Claude-Session`, `Assisted-by` or `Generated with` line in any of them (the one grep hit was "re**generated with**"
  in a body, a false positive).

## 4. Off-card tests re-run here (CPU-only, one module at a time) - every count reproduces the report

Interpreters: `/opt/llm/saguaro/.venv/bin/python` for the serve/tools suites; g++ 14.2.0 and nvcc 13.1
(`/usr/local/cuda/bin/nvcc`, off-PATH) for the C++ modules. Builds/outputs under `scratch/build/`. No ROCm on this
host (no `/opt/rocm*`, no hipcc) - the report's section 3 disclosure stands; the ROCm-7.1 clang half and the real HIP
compile are the manager's engine build.

**C++ CPU tests** (rebuilt through the project's own cmake, `scratch/build/cmake-cpu`,
`-DSAGUARO_BUILD_TESTS=ON -DSAGUARO_ENABLE_CUDA=OFF`, configure clean - which also proves the merged
`engines/qfn/CMakeLists.txt` is well-formed - then `ctest`, `CUDA_VISIBLE_DEVICES=`):

| module | result |
| --- | --- |
| `q8il_one_copy_select_test` (the #15 decline rule's truth table) | passed |
| `nv_defaults_test` (the sm_61 defaults table, incl. the landed DENSE_F32 row) | passed |
| `slot_grid_test` (merge 5's settle keep-set) | passed |
| `mtp_pass_rows_test` (merge 6's row-packing rules) | passed |
| `q8il_rows_test`, `dp4a_tab_test`, `q8_one_copy_rule_test`, `gdn_conv_fuse_test`, `batch_rows_test` | all passed |

ctest over the nine: **100% passed, 0 failed** (reproduces the report's section 3).

**nvcc / host-compiler compile-only checks on the touched files** (no GPU touched; nvcc has no `-fsyntax-only`, so
`-c` to an object is the equivalent):

| file | check | result |
| --- | --- | --- |
| `engines/qfn/src/kernels/cuda/native_mmvq.cu` | nvcc 13.1 `-c` | rc 0, 0 errors (only the pre-existing line-1260 unreachable-loop warnings) |
| `engines/qfn/src/prefill/gemm_f32_parity.cu` | nvcc 13.1 `-c` | rc 0, 0 errors |
| `engines/qfn/src/core/mtp.cpp` | g++ `-fsyntax-only` | rc 0 |
| `engines/qfn/src/program/generate.cpp` | g++ `-fsyntax-only -DSTRATA_VERSION` | rc 0 |
| `engines/qfn/src/prefill/prefill.cpp` | g++ `-fsyntax-only` | rc 0 |
| `engines/qfn/src/core/nv_defaults.cpp` | g++ `-fsyntax-only` | rc 0 |
| `engines/qfn/src/kernels/mmvq_il_parity.cpp` | g++ `-fsyntax-only` | rc 0 |

**Repo checks:** `tools/check_non_linux.py --ggml-dir scratch/llama-cpp` **31 of 31** rc 0; `tools/check_hip_compat.py`
rc 0 (the `<string>:1` SyntaxWarning is the tool's own pre-existing output); `tools/gen_env_switch_table.py --check`
rc 0. All reproduce.

**serve/ and tools/ Python tests** (venv python):

| module | result |
| --- | --- |
| `serve.test_tools` (merge 3's repair: ArgumentRepair + RepairOverHttp) | 38 OK |
| `serve.test_slot_files` (merge 4's surface) | 14 OK |
| `serve.test_turn3_reasoning_prefix` (merge 5's repro) | 1 OK |
| `serve.test_server` (the server suite, server.py touched by merge 4) | 248 OK |
| `serve.test_update` (VERSION/CHANGELOG agreement) | 31 OK |
| `tools.test_release_gate` (merge 9's gate, after the VERSION bump) | 135 OK |
| `tools.qwen4.test_ckpt_reuse_bench` (merge 9's bench) | 17 OK |
| `tools.test_repeatable_switches` (the env-switch registry, merge 6) | 5 OK |
| `tools.test_settings_doc` (the settings doc gate) | 5 OK |

Every count matches the report's section 3 exactly. The tests genuinely exercise the changes (section 3, above); the
turn3 repro is a real assertion-bearing reproduction (it pins that before the fix no checkpoint the slot holds is a
prefix of t3's prompt, and after the fix the deepest held prefix ends at t1's prompt), not a smoke.

## 5. What the manager owes (GPU / card work - none of it run here)

The report's section 7 list stands as written and complete; I add nothing to it and remove nothing. Restated for
convenience (REPORT-int-138c.md:252-268):

1. **The P40 (paul, sm_61) card batch:** the `SAGUARO_DENSE_F32` row's A/B (JC1 - parity gate first on the box's
   cuBLAS, then the read sweep; a failure drops row `1d9c0dc251`), and the `SAGUARO_SM61_Q8IL` default decision
   (issue #15's five-step P40 check). The on-card halves of `mmvq_il_parity` (the #15 decline's bitwise outputs +
   counter) and `gemm_f32_parity`'s Qwen4 shapes (issue #14's equality on the box's cuBLAS).
2. **The MTP draft passes' card A/B** (`SAGUARO_MTP_DRAFT_PASSES`): the review's section 6 gate - first start + the
   stderr line, the 2/4/8-chat parity (the 2-chat arm catches the HIGH-1 class), the draft/probability parity, the
   fallback incl. the refusal shapes, throughput at 2/4/8 slots vs Basalt's +1.32/+3.23/+6.66%, the
   switch-combination arms, HIP on the AMD box, the VRAM watch at `kMaxCached` 8.
3. **The toolcall-repair field check** (DECISION-1 ratification + the agent-shaped smoke, <=5 min an arm).
4. **The T4 (mangonel) + P40 arms** for `mtp_q4`/`spec_min_p` and the **9070 XT (mortar)** arms for
   `SAGUARO_ZERO_COPY_COMBINE` and `SAGUARO_TOPK_REG_MIN_BLOCKS`.
5. **The real HIP compile** of the touched engine files (ROCm is absent on this host) and the full engine build.
6. **The next rc's full gate** per host (mangonel first), now including the soak step (merge 9), and the win VM's
   PowerShell soak on a GPU-armed VM.

No GPU of any kind was run in this review (no CUDA/HIP test binary, no engine, no nvidia-smi/rocm-smi). No sub-agents.
No questions asked. Relative paths only (the one interpreter/toolchain outside the worktree is
`/opt/llm/saguaro/.venv/bin/python` and `/usr/local/cuda/bin/nvcc`, as the plan allows). No `cd ..`, no `git stash`,
no `git add -A`. This `REVIEW-RESULT.md` is the only file written; nothing else edited or committed.