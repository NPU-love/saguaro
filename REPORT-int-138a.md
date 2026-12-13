# REPORT-int-138a - the first 1.3.8 integration branch (code-only, host mangonel)

Base `saguaro/q1-rel-137` (`cde67168cb`, the plan's "v1.3.7-rc4" label - note: the VERSION file on this line
reads 1.3.7-rc1 and the v1.3.7-rc2/rc3/rc4 tags sit on the sibling line `saguaro/q1-rel-137-rc4`, which is not
an ancestor of this base; `git describe` gives v1.3.7-rc1-4-gcde67168cb). The four reviewed 1.3.8 branches are
merged --no-ff, one at a time, in the plan's order, each merge's second parent exactly the plan's tip sha:

| # | branch | tip | merge commit | tree change |
|---|--------|-----|--------------|-------------|
| 1 | saguaro/q1-batch-mtp-passes | e428f00756 | 258c57a88e | the MTP draft-passes machinery (6 files) |
| 2 | saguaro/q1-loop-guard-hesitation | 7bca92d27e | aa75b7bd58 | the hesitation score's port (7 files) |
| 3 | saguaro/q1-port-mtp-runkeys | f6a044d729 | c2b4768259 | the two run-config keys (3 files) |
| 4 | saguaro/q1-df2-ring-commit | 8705136f5f | e6c84c7642 | NONE - the audit's report-and-stop branch (empty --no-ff merge, ancestry kept) |

Follow-up commits: 7305e292cd (merge 1 nits), 3ed54cb0cf (merge 2 nits), 2e5a5088d0 (merge 3 nits),
cbc579ffbe (the switch default flip), 111f945f91 (SWITCH-TABLE.md), this report. Cumulative diff against the
base: 15 files, +1718/-22. No conflict marker survives anywhere (grep of the whole diff: 0). No
REPORT-*/REVIEW-RESULT*/PLAN-* file is in the tree from any merge (the base's own REVIEW-RESULT.md and
REPORT-slot-picture-saves.md are the base's, kept).

## 1. Merge notes and conflicts

All four branches are based on 5e3df4a14f (Saguaro 1.3.6); the base is 185 commits newer (1.3.7-rc1 + the
slot-picture-saves series). The merges touched the two files 1.3.7 changed in the same areas
(serve/loop_guard.py, serve/server.py) and auto-merged the rest.

**Merge 1 - batch-mtp-passes (e428f00756, MERGE-WITH-NITS).** The branch adds the SAGUARO_MTP_DRAFT_PASSES
machinery: the row-packing rules (mtp_pass.hpp, header-only, the CPU test), the MtpDrafter pass half
(mtp.hpp/mtp.cpp: the no-KV pass drafter, record_front's append param, the pass block after capture_step) and
the MtpPassRunner (mtp_pass.cpp, new CMake library source + the mtp_pass_rows_test target). It is UNWIRED: no
getenv/saguaro_env of the name exists in the tree (verified; comments only), so no behaviour changes and the
engine binary carries none of its symbols until the wiring step. Conflicts: REVIEW-RESULT.md only (add/add vs
the base's slot-picture-saves review) - kept the base's; the branch's FIX-REPORT.md and
REPORT-batch-mtp-passes.md dropped per the plan. CMakeLists.txt/mtp.hpp/mtp.cpp auto-merged clean: the branch's
hunks do not touch 1.3.7's hunks in the same files (the Metal mtp_kv_register/mtp_prefill/mtp_draft signatures
with the explicit &st_, the Mac's synchronous draft_launch/draft_poll replacing the "do not draft" stub, the
live_tok_/live_prob_ members) - both sides verified present in the merged tree.

**Merge 2 - loop-guard-hesitation (7bca92d27e, MERGE-WITH-NITS).** The branch ports PolyStrata #674's
short-prose-line hesitation detector (serve/loop_guard.py: hesitation_score, Hesitation, the HES_* constants,
hesitation_on) and wires it into Service.run's attempts (serve/server.py): a stuck thinking closes through the
existing CLOSE_THINKING path - nothing dropped, no penalty, the request's own sampling back after the call.
11 new tests, the docs row and bullet, the CHANGELOG line, the NOTICE credit. Conflicts: (a)
serve/loop_guard.py's imports - 1.3.7 added `import threading` (the memo's _Memo lock) where the branch added
`deque` (the Hesitation window): kept both, both verified used in the merged file; (b) REVIEW-RESULT.md
(add/add): kept the base's. CHANGELOG.md/NOTICE.md/docs/SETTINGS.md/serve/server.py/serve/test_loop_guard.py
auto-merged clean (the server wiring verified in the merged tree at serve/server.py:8067-8075).
Integration drift fixed IN the merge (the plan's "resolve against 1.3.7"): the branch's
test_a_hesitating_thinking_is_closed asserted the close's second call carries the request's own sampling
exactly - true on 1.3.6, false on 1.3.7, whose conv-reuse adds the _turn_hist boundary field to every call
that goes on after one started (the same drift int-137a fixed in 8a35e3ad9f for the two pre-existing
assertions). The assertion now pins the full dict ({"_conv_id": 1, "_turn_hist": 2}); the test's point is
unchanged (no penalty key - the request's own sampling came back).

**Merge 3 - port-mtp-runkeys (f6a044d729, MERGE-WITH-NITS).** Strata #9404's two MTP-drafter run-config keys:
mtp_q4 (the engine's --mtp-q4 all|proj|head) and spec_min_p (the engine's --spec-min-p, 0..1) in
serve/models.py's QFN_KEYS, with fall-back validation and empty-drops-the-flag; defaults UNCHANGED (upstream's
hardcoded 0.5 NOT imported). The branch's files are unchanged between its merge-base and HEAD, so the merged
content is the branch's own (review-verified). Conflicts: REVIEW-RESULT.md only (add/add): kept the base's;
REPORT-port-mtp-runkeys.md dropped. NOTICE.md/models.py/test_models.py auto-merged clean. No engine code
changed - no engine build owed for the port; the generated-file rule is moot (serve/qfn_engine.py not in the
diff; the generator pair engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py is absent from this
tree, deleted by ancestor 3b064de7d9 - verified).

**Merge 4 - df2-ring-commit (8705136f5f, MERGE-WITH-NITS).** The audit's report-and-stop branch: Basalt #2361's
idea (the pos[] scatter segment layout for the drafter's KV ring) is ALREADY-HAVE - DFlash2's ring commit is
already one kv_ring_kernel launch per layer per batch commit (dflash2.cpp:504-512, dflash2.cu:840-844,
slot = pos[r] % slots), on both commit paths; DMTP carries the identical shape; the per-slot shape cannot exist
for DFlash2 (the load gate refuses --batch). No code, no switch (SAGUARO_DF2_RING_ONE exists nowhere), no test
owed. The merge is therefore an EMPTY --no-ff merge (ancestry kept): its two files are the plan's drop list -
REPORT-df2-ring-commit.md and REVIEW-RESULT.md (add/add resolved to the base's) - both copied to scratch/.

**Dropped files preserved** (the house way, int-137a's precedent): scratch/report-batch-mtp-passes.md,
scratch/fix-report-batch-mtp-passes.md, scratch/rr-batch-mtp-passes.md,
scratch/report-loop-guard-hesitation.md, scratch/rr-loop-guard-hesitation.md,
scratch/report-port-mtp-runkeys.md, scratch/rr-port-mtp-runkeys.md, scratch/report-df2-ring-commit.md,
scratch/rr-df2-ring-commit.md.

## 2. The solo path (the plan's "say which")

Nothing in any of the four branches targets the solo loop - 1.3.7's one shared decode step (int-137a merge 13's
solo-loop-removal) is untouched by this integration: generate.cpp is not in the cumulative diff (verified, 0
files), and the branches' content is serve-side Python (merges 2-3), new engine machinery with no call sites
(merge 1), or an audit (merge 4). So nothing was moved to the slot path and nothing was dropped for this
reason. The one solo-adjacent item: merge 1's branch REPORT section 5 wiring spec (now in scratch/) was written
against the 1.3.6 shape and counts the batch path's idle sites; the wiring step (a later 1.3.8 step, not this
plan) must re-count them against 1.3.7's single shared decode step. Stated here per the plan.

## 3. The review nits, disposition

**batch-mtp-passes (five remaining NITs):** NIT-1 FIXED (mtp_pass.hpp:3's stale mtp_pass_runner.hpp reference
now names mtp.hpp, the runner's declaration site). NIT-2 FIXED (MtpPassRunner::setup now refuses
max_rows > kAttnRowsMax - the review's one-line setup refusal - so round_drafts' bounds[kAttnRowsMax] can never
overflow; zero behaviour risk, the runner has no callers yet). NIT-3 DEFERRED as the review frames it
("debug-only, no correctness effect; a follow-up if the passes are ever profiled"): capture_pass never sets
g_mp.base, so the pass graphs are unprofiled under SAGUARO_MTP_PROFILE; kMpGraphs' 17 slots are all taken
(round 0, steps 1..16), so a real fix needs a slot decision at the wiring step - carried in section 7.
NIT-4 LEFT AS FRAMED ("no action owed"): the three new files' missing trailing newlines, consistent with
mtp_reserve_test.cpp under the repo's mixed convention (28 of 37 tests/core files carry one, 9 do not).
NIT-5 CARRIED, not fixable here: REPORT section 5.3/5.4 not naming refused() - the REPORT is dropped by the
plan; the note becomes a wiring-step requirement (log refused() once, as section 5.3 logs why for
round_drafts' -1), carried in section 7.

**loop-guard-hesitation (MEDIUM-1 + three NITs):** MEDIUM-1 FIXED (SAGUARO_LOOP_GUARD_HESITATION added to
SERVER_ENV beside its sibling SAGUARO_LOOP_GUARD, so the config's "env" block route reaches the score's own
read; pinned by the review's own suggested test - test_the_hesitation_off_switch_reaches_through_the_config_env
- verified failing with a KeyError without the SERVER_ENV line and green with it). NIT-1 FIXED (the review's
one-line comment beside the hesitation feed disclosing that in_think never re-arms, so a later thinking phase a
continuation re-opens goes unscored - the exact detector's inherited shape). NIT-2 NO ACTION as framed (the
whole-thinking rescan every HES_EVERY tokens - negligible at this tree's sizes; the card A/B's arm (c) measures
it). NIT-3 DISCLOSED, the manager's (the CHANGELOG line sits under the released 1.3.6 section; the review says
"fine as it stands"; moving it to a 1.3.8 section needs a VERSION bump to stay past serve/test_update.py's
test_version_file_is_the_changelog_s_release gate - the top heading is pinned to VERSION - which this plan does
not sanction; see section 7).

**port-mtp-runkeys (three NITs + one observation):** nit 3 FIXED (the mtp_q4 replace-in-place pin added to
test_qfn_mtp_q4_and_spec_min_p: apply all then head, pinning the value AND that the args carry exactly one
--mtp-q4). Nit 1 DEFERRED by the review's own framing ("harmless in effect ... if the manager ever wants
lossless config writes, align the format then"): the %g write's 6-significant-digit normalization vs the
runtime strata_tune path's full repr. Nit 2 DEFERRED ("noted for completeness"): an invalid hand-edited
--spec-min-p reads as None and the flag is silently dropped on round-trip, where the engine's atof of the same
invalid value yields the same 0.0 - the engine's effective behaviour is identical either way. The manager
observation (draft_layer.py strips --spec-min-p but not --mtp-q4 when mtp is false - both inert without the
drafter, generate.cpp:7156-7162) is disclosed; the card A/B arms already require --mtp on.

**df2-ring-commit (LOW-1 + three NITs):** all four are about the dropped REPORT's text - nothing in the tree to
fix. Carried to section 7: LOW-1 (the REPORT's MTP aside misattributes mtp.cpp:1686 as the verifier's QSA pool;
it is MtpDrafter::kv_restore, the MTP drafter's OWN per-slot QSA ring - the #2022 batch-MTP audit must not
inherit the "no MTP ring" premise), NIT-1 (the summary table's "1 per chunk" cell contradicts its prose: a
chunk commits L_ ring writes, one per layer), NIT-2 (df2_head_q4_test is also CPU-only), NIT-3 (the dmtp.cpp
record_context citation: the closing brace is at :623).

## 4. The switches (the plan's default-off rule)

The plan: "every new switch default-off unless its report proved exact + faster." No branch ran a card - their
reports proved off-card facts only - so every new switch ships off. SWITCH-TABLE.md (commit 111f945f91) carries
the table (switch, default, what the card A/B must show):

- **SAGUARO_MTP_DRAFT_PASSES** (merge 1): off, vacuously - read nowhere yet (verified). The wiring step must
  read it default-off, then regenerate serve/env_switches.py and classify it in tools/test_repeatable_switches.py
  (the int-137a 0ea044da02/b5ee4b42cf pattern).
- **SAGUARO_LOOP_GUARD_HESITATION** (merge 2): FLIPPED to off in this run (cbc579ffbe) - the branch made it
  on-by-default; its report proved the off-card false-fire set clean but no card exactness/speed fact, so the
  plan's rule wins. hesitation_on() is now off unless the name says 1/on/true; the module docstring, the HES_*
  block, the server wiring comment, the docs/SETTINGS.md row and bullet and the Off line all say so; the tests
  migrated (the off-switch test's default assertions flipped, the two score-active server tests carry =1
  explicitly, the new test_the_hesitation_default_off_lets_it_run pins the shipped default end to end). The
  loop guard's master switch is untouched: with the guard off, no Hesitation is built whatever this says.
- **mtp_q4 / spec_min_p** (merge 3): config keys, not env switches; defaults UNCHANGED (mtp_q4 unset = off,
  spec_min_p 0.0) - the port's own requirement, no action owed.
- **SAGUARO_DF2_RING_ONE** (merge 4): does not exist - no card work owed.

No engine-side env read was added by any merge, so serve/env_switches.py needs no regeneration for this
integration: the four existing switches the pass machinery reads at its new sites (SAGUARO_FUSE_HEAD_GR,
SAGUARO_HEAD_MIX_MULTI, SAGUARO_MTP_SHARED_BRANCH, SAGUARO_NO_MULTI_GR) are all already in the table, and
tools/gen_env_switch_table.py --check is green (rc 0) on the merged tree.

## 5. Files changed (cumulative, saguaro/q1-rel-137..HEAD)

CHANGELOG.md (the branch's bullet - see section 7's seat question), NOTICE.md (PolyStrata #674 + Strata #9404
credits), SWITCH-TABLE.md (new), docs/SETTINGS.md (the row/bullet/Off line, flipped default),
engines/qfn/CMakeLists.txt (mtp_pass.cpp in strata_engine; the mtp_pass_rows_test target),
engines/qfn/include/strata/core/mtp.hpp + mtp_pass.hpp (new), engines/qfn/src/core/mtp.cpp + mtp_pass.cpp
(new), engines/qfn/tests/core/mtp_pass_rows_test.cpp (new), serve/loop_guard.py, serve/server.py,
serve/models.py, serve/test_loop_guard.py, serve/test_models.py. serve/qfn_engine.py: untouched (the
generated-file rule moot - no engine serve file changed, the generator pair absent from this tree).

## 6. Tests run and their results (off-card only, CPU only, one at a time - no GPU)

The plan names the CPU test suite subset each branch's report names, the syntax checks on the touched files,
and tools/check_non_linux.py. Every run below is on the final merged tree, one module at a time:

- **mtp_pass_rows_test** (merge 1's named test): green three ways - via the CMake target in a CPU-only
  configure (cmake -S engines/qfn -B scratch/build-cpu -G Ninja -DSAGUARO_BUILD_TESTS=ON, CUDA/HIP off;
  ctest -R "^mtp_pass_rows_test$" - Test #33 Passed), and directly with g++ -Wall -Wextra under C++17 and
  C++20 ("mtp_pass_rows_test: ok", rc 0 both, no warnings).
- **serve.test_loop_guard** (merge 2's named test): Ran 92 - OK (the merge tree's 90 - the branch's 84 plus
  1.3.7's additions - plus the new default-off pin; the _turn_hist migration green). Mid-run detail: the first
  run after the merge failed exactly one test (test_a_hesitating_thinking_is_closed, the _turn_hist drift),
  fixed in the merge commit per section 1.
- **tools.test_settings_doc** (merge 2's named test): Ran 5 - OK (the docs row still names a read switch after
  the default flip).
- **serve.test_models** (merge 3's named test): Ran 70 - OK (the nit-3 pin rides the existing test, the count
  unchanged).
- **serve.test_new_engines_ui** (merge 3's named test): Ran 47 - OK (the two pre-existing ResourceWarnings from
  its node-subprocess tests, as the review disclosed).
- **py_compile**: serve/loop_guard.py, serve/server.py, serve/test_loop_guard.py, serve/models.py,
  serve/test_models.py - clean.
- **nvcc compile-only on the touched engine files**: nvcc 13.1 has no -fsyntax-only; the offline equivalent is
  `nvcc -c -std=c++20 -I engines/qfn/include` (compile only, no device code run, no GPU touched):
  engines/qfn/src/core/mtp.cpp rc 0 and engines/qfn/src/core/mtp_pass.cpp rc 0 (the touched headers - mtp.hpp,
  mtp_pass.hpp - ride in these TUs; mtp_pass_rows_test.cpp is host-only, built above; CMakeLists.txt is not a
  compile unit). The full engine binary was NOT built or run here (GPU work - the manager's).
- **hipcc**: absent on mangonel (an NVIDIA host). The source-level stand-in the house uses - the branch's own
  review ran it - tools/check_hip_compat.py: rc 0, green ("every CUDA name and header the HIP build compiles
  has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses"). The
  HIP card build remains the manager's.
- **tools/check_non_linux.py**: rc 0 - 30 of 31 sources checked, 1 skipped: mtp.cpp (includes ggml.h and no
  llama.cpp checkout was found - a pre-existing skip condition: the include is in both the base's and the
  branch's mtp.cpp, and third_party/ carries no recognized checkout here).
- **tools/gen_env_switch_table.py --check**: rc 0 (section 4).

Not run, by the plan's scope ("run ONLY the test modules the plan names"): the full serve suite,
serve/test_update.py, tools/test_repeatable_switches.py and every other module. GPU tests: none run - the list
for the manager is section 8.

## 7. Open questions and follow-ups (for the manager)

1. **The CHANGELOG's seat and wording.** The hesitation bullet sits under the released "### Saguaro 1.3.6
   (2026-12-11)" section (the branch cut it there when 1.3.6 was the top; the review's NIT-3 says the move to
   1.3.8 is the manager's, "fine as it stands"). Two consequences the manager's move must carry: (a) creating
   the "### Saguaro 1.3.8 (unreleased)" section requires VERSION to move to 1.3.8-dev to stay past
   serve/test_update.py's test_version_file_is_the_changelog_s_release gate (the top heading is pinned to
   VERSION) - the house pattern is the bad7c2a059 dev-bump commit; this plan did not sanction it, so VERSION
   still reads 1.3.7-rc1 on this line; (b) the bullet's last sentence reads "`SAGUARO_LOOP_GUARD_HESITATION=0`
   turns it off" - stale since the default flip (cbc579ffbe); it must become the off-by-default/"=1 turns it
   on" wording the docs now carry. Until the move, everything from the 1.3.6 heading down is NOT byte-identical
   to v1.3.6 (int-137a's check item) - inherent to the bullet's seat, resolved by the same move.
2. **The batch-mtp-passes wiring step** (the branch's REPORT section 5, in scratch/): the switch read (default
   off), the runner's setup, pm_verdict/pm_collect and the idle sites - re-counted against 1.3.7's one shared
   decode step (section 2); the env_switches.py regeneration + tools/test_repeatable_switches.py classification
   (section 4); log refused() once (merge 1's NIT-5); decide the pass graphs' g_mp profiling slot or drop the
   note (NIT-3, kMpGraphs' 17 slots are all taken); the card A/B gate (section 8).
3. **Pre-existing gaps disclosed, not introduced here:** SAGUARO_LOOP_GUARD_COLLAPSE_MAX and
   SAGUARO_LOOP_GUARD_MEMO are serve-side reads outside SERVER_ENV (the merge 2 review noted the former's gap;
   int-137a noted the latter's shape) - out of this plan's scope. The merge 3 nits 1-2 (%g normalization, the
   invalid --spec-min-p silent drop) are deferred by the review's framing (section 3). The draft_layer.py
   observation (--mtp-q4 not stripped when mtp is false - inert without the drafter) stands.
4. **The df2-ring audit's carried notes** (section 3): the #2022 batch-MTP audit's premise correction (LOW-1),
   the REPORT text's three nits, and the audit's own open questions - re-run the ring-launch count if DESIGN
   section 8's batch-slot phase is ever ported (the pos[] scatter is the ready-made mechanism there); mark
   Basalt #2361 ALREADY-HAVE (post-fix) in the next survey; the prompt path's per-chunk sync (dflash2.cpp:654)
   is a future speed observation only.
5. **The hesitation score's first-phase-only shape** (merge 2's NIT-1, now disclosed in a code comment): a stub
   loop in a later thinking phase of the same answer goes unscored (upstream re-tests parser.state per check).
   The exact detector has the same inherited shape; a follow-up if per-check re-arming is ever wanted.
6. **The merge 2 review's INFO** (carried, no action): the score's both branches always return past the
   threshold when reached (upstream's own shape, not a port defect); two NORMAL vectors pass in part via
   upstream's own non-prose regexes, the varied-prose property pinned by test_varied_short_lines_score_nothing.

## 8. The card A/B plan and the manager's GPU list

No GPU was touched by this run: no CUDA/HIP test binary, no engine build or run, no nvidia-smi (the nvcc work
above is compile-only). The plan's shape - ONE build, arms per switch, each run under five minutes - with the
card-137 box rules (mangonel's cards are shared with the live web UI: the house hold first, five-minute arms;
the clock lock opt-in `--lock-clocks`, without it the figures carry the +-47% clock caveat):

**The one build:** the engine from this tree on the card host (CUDA, the manager's sm_75/T4 shape; HIP on the
AMD box for the batch-mtp HIP arm). Off-card this run proved the touched engine TUs compile under nvcc 13.1 and
the source-level HIP compatibility holds; the linked binary and every on-card figure below are the manager's.

**Arms (one build, per switch):**

1. **SAGUARO_LOOP_GUARD_HESITATION** (serve-side; no engine rebuild per arm - env/config only):
   - arm OFF (the shipped default): a stub-loop chat on a small quant runs to the cap with nothing detected
     (the off-card pin's shape on a real engine).
   - arm ON (=1, via the process env or the config's "env" block - the MEDIUM-1 route now works): (a) the
     stub-loop repro closes - the thinking closes with the model's own end-of-thinking token, the answer
     follows, the second engine call's sampling identical (no repetition_penalty); (b) a real-model thinking
     smoke (any of GLM / Qwen4 / DeepSeek) shows NO hesitation line on normal thinking; (c) decode tok/s on a
     normal chat, ON vs OFF - the 128-token rescan must not measurably slow decode. If (a)-(c) pass, the
     manager flips the default (docs and code say "off by default ... until the card A/B proves it").
2. **mtp_q4 / spec_min_p** (config-level arms - one engine start per arm, the key in the config's args, not
   env; the config must run the MTP drafter --mtp with drafting on; T4 mangonel + P40 paul, sm_61 CUDA 12.x
   only where paul runs): q4-off vs q4-head first (the survey's pair; q4-all/q4-proj if the head moves), then
   minp-05 against the config's standing --spec-min-p (0.7 on a Flash-Next config as the setup writes it). The
   figures are the engine's own serve lines (decode tok/s, draft acceptance); the start proof is the serve
   line's spec_min_p= figure matching the arm's config; the answers' equality is checked per arm against the
   baseline and any diff is REPORTED, not failed (exact: false - the verify window decides every committed
   token, a near-tie can round differently on a T4). Upstream's sm_86 numbers (q4-head +5.5%; min-p 0.5
   confirmed, 0.3/0.7 cost -8%/-7%) are the reference, not the verdict - our Q8G path changes the Q8_0 mix on
   Turing, so the A/B decides (the setup's own Qwen4 migration 0.7 -> 0.5, +3.7% on the 9070 XT, is the
   precedent for a default moving).
3. **SAGUARO_MTP_DRAFT_PASSES**: NO arm yet - unwired (sections 1, 4). After the wiring step lands, the
   branch REPORT section 6 gate applies: parity - decode 2, 4 and 8 chats (--batch-mtp, greedy) with =0 vs =1,
   the accepted tokens identical arm for arm (any divergence is a bug in the passes); the deeper
   draft/probability parity where the harness exposes them; the fallback (a window whose slots' chain bounds
   differ, or a coupled/chain-rule/forcing slot, goes slot by slot with the switch on and still decodes
   identically - including the LOW-5 refusal shapes); throughput (draft-phase time and aggregate tok/s at
   2/4/8 slots off vs on - Basalt #2022 measured +1.32/+3.23/+6.66% at 2/4/8/16; ours should land in that
   neighbourhood on the T4); the switch-combination arms (SAGUARO_QSA_SPLIT_ATTN - the passes do not reproduce
   the split path, a divergence with it on is why - SAGUARO_MTP_HEAD2, lane-cell); HIP on the AMD box; the
   VRAM watch at the bounded pass-graph cache's bound (kMaxCached 8).
4. **SAGUARO_DF2_RING_ONE**: nothing - the switch does not exist; the audit owed no card work (merge 4).

**Also the manager's:** the full engine build and the on-card smoke of the merged tree (this run compiled the
touched TUs only); optionally the serve suite and the release gate before the 1.3.8 rc (not run here by the
plan's scope).

## 9. Process notes

Worktree-only throughout (relative paths only; no cd, no git stash, no pkill/pgrep -f, no sub-agents, no
questions asked); scratch/ holds every temp file and command output (the merge outputs m1-m5-*.out, the scratch
build scratch/build-cpu, the syntax-check objects, the preserved branch reports/reviews listed in section 1,
the full-version snapshots taken while splitting the merge/nit commits); named-path commits throughout, never
git add -A; no attribution trailers (no Co-Authored-By, Claude-Session or Assisted-by lines); PLAN-int-138a.md
stays uncommitted per the plan (the shared info/exclude names it); this report is force-added past the shared
info/exclude that names REPORT-*.md (and REPORT-int-138a.md by name), the house way the branches' own reports
and int-137a's were committed. No GPU touched; no paths outside the worktree read, listed or written.