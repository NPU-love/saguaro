# REVIEW-RESULT - int-138a (the first 1.3.8 integration branch, code-only, host mangonel)

**Verdict: MERGE-WITH-NITS.**

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (16 files, +2017/-22; the 15 files +1718/-22 the
report names once this run's own REPORT-int-138a.md, +299, is set aside - the counts reproduce) read-only against
PLAN-int-138a.md and REPORT-int-138a.md. **No correctness bug.** The four reviewed 1.3.8 branches are merged --no-ff,
one at a time, in the plan's order, each merge's second parent exactly the plan's tip sha (verified: 258c57a88e ->
e428f00756, aa75b7bd58 -> 7bca92d27e, c2b4768259 -> f6a044d729, e6c84c7642 -> 8705136f5f; all four ancestors of HEAD;
merge 4's tree diff against its first parent is empty - the audit's report-and-stop merge). No conflict marker survives
anywhere (grep of the full diff: 0). No REPORT-*/REVIEW-RESULT*/PLAN-* file is in the tree from any merge (the base's
own REVIEW-RESULT.md and REPORT-slot-picture-saves.md are the base's, kept); the nine dropped files are preserved under
scratch/ as the report lists. Every new switch ships off (the plan's rule - no branch ran a card): the one live switch
SAGUARO_LOOP_GUARD_HESITATION is flipped off by cbc579ffbe and pinned end to end, mtp_q4/spec_min_p are config keys
whose defaults are unchanged, SAGUARO_MTP_DRAFT_PASSES is read nowhere (verified: no getenv/saguaro_env of the name, no
MtpPassRunner reference and no runner-method call site outside mtp.hpp/mtp_pass.hpp/mtp_pass.cpp - the machinery is
unwired, so the engine's off behaviour is byte-identical), and SAGUARO_DF2_RING_ONE does not exist. Two stale-wording
nits (NIT-1, NIT-2 below), both docstring text the default flip left behind; nothing else at nit level or above. The
plan's named off-card tests re-ran green here, one at a time, CPU-only (section 6); the nvcc/hipcc clause could not be
re-run on this host (section 7's disclosure); no GPU was touched by this review.

## 1. What was checked, with file:line

**Merge structure and the plan's order.** The four merges' second parents are exactly the plan's tips (above). The
follow-up commits are the report's: 7305e292cd (merge 1 nits: mtp_pass.hpp's stale reference + MtpPassRunner::setup's
kAttnRowsMax refusal), 3ed54cb0cf (merge 2 nits: the SERVER_ENV line + its pin + the disclosure comment), 2e5a5088d0
(merge 3 nits: the mtp_q4 replace-in-place pin), cbc579ffbe (the default flip), 111f945f91 (SWITCH-TABLE.md), 561d0b52d2
(the report). Each non-merge commit touches exactly its named files (git show --stat per commit). No attribution
trailers in any of the ten commits (grep of the whole range's messages: 0). PLAN-int-138a.md stays untracked as the
report states; the working tree was clean at review time.

**The switches (the plan's default-off rule).** `hesitation_on()` (serve/loop_guard.py:344-352) returns False unless
the name says 1/on/true - unset, blank and the off-values all off; the flip commit's message records the branch's
on-by-default shape and why the plan's rule wins. The name is in SERVER_ENV (serve/server.py:11068) so the config's
"env" block route reaches it - pinned by test_the_hesitation_off_switch_reaches_through_the_config_env
(serve/test_loop_guard.py, green here). The docs row (docs/SETTINGS.md:275), the section bullet (:667) and the Off line
(:725) all say off-by-default/"=1 turns it on"; SWITCH-TABLE.md matches. The loop guard's master switch is untouched:
the server builds the Hesitation only when `guard_on` and the score is on (serve/server.py:8071-8075), so with the
guard off no Hesitation exists whatever the new switch says. mtp_q4/spec_min_p (serve/models.py:885-891): an absent
key writes no flag (`_dec` returns None at serve/models.py:606-617; the mtp_q4 branch needs a truthy value or an
existing flag), so the engine's own defaults stand - upstream's hardcoded 0.5 is not imported. SAGUARO_MTP_DRAFT_PASSES:
the name appears in the tree only in comments/identifiers; no read exists (section 4's claim verified by grep across
engines/, serve/ and tools/). The four existing engine switches the new pass code reads at its sites
(SAGUARO_FUSE_HEAD_GR engines/qfn/src/core/mtp.cpp:1390, SAGUARO_HEAD_MIX_MULTI :1395/:1398, SAGUARO_MTP_SHARED_BRANCH
:1408, SAGUARO_NO_MULTI_GR :1463) are all already in serve/env_switches.py (:519, :902, :1479, :1497) - verified by
grep, standing in for the report's gen_env_switch_table.py --check run (not a plan-named module; section 7).

**Feature OFF = byte-identical behaviour.** Merge 1 is unwired (above), so the engine's decode path is untouched:
the only changed existing code is additive - `record_front`'s new `append` param defaults true and the two pre-existing
call sites keep it (engines/qfn/src/core/mtp.cpp:1189, :1646; the new pass sites pass it explicitly at :1813 true and
:1902 false), load()'s `if (!no_kv_)` block runs exactly as before with the member's default false
(engines/qfn/src/core/mtp.cpp:521-522, :569), and the destructor/drop_host_graphs additions are nullptr-guarded
(roundf_exec_[9] default-initialised, mtp.hpp:300). Merge 2: with the switch off the server passes `hesitation=None`,
ToolSafeGuard.push's hesitation branch is skipped (serve/loop_guard.py:405's `self.hesitation is not None`), the
`_follow` refactor calls `piece(t)` exactly once per push with the same buffer as before, and the new `Action.hesitation`
field defaults False - every existing Action construction, `describe()` and the `resume()` penalty path
(`if act.kind != STOP and not act.hesitation`, serve/loop_guard.py:233) behave as they did. Merge 3: a config without
the keys gets no argument change and no round-trip movement (pinned by test_qfn_mtp_q4_and_spec_min_p's `bare` block,
green); `settings_of` carries the two new keys - the port's intended surface, and test_new_engines_ui's 47 green here
cover the UI's consumer. Merge 4: empty merge, nothing to check.

**Locks, threads, stdout interleaving.** No new lock, no new thread anywhere in the diff. The serve-side Hesitation is
lock-free and lives on the request's own serve thread; the 1.3.7 _Memo lock (serve/loop_guard.py:486) and its
`import threading` are untouched and used (the merge's import conflict resolved with both sides present and used -
verified). The engine-side HostGate is the existing atomic reader/writer gate whose header documents nested reader
holds on the SAME gate (engines/qfn/include/strata/core/host_gate.hpp:44-47, detail::ReaderHolds); the new
MtpPassRunner::launch_pass_at is the tree's first site to hold MORE THAN ONE gate at once - one reader gate per
participant, in index order (engines/qfn/src/core/mtp_pass.cpp:263-264) - but no cycle exists today: every other
guard site holds exactly one (layer.cpp:3113/:3724/:3928, conversation_snapshot.cpp:411, mtp.cpp:1837/:2158/:2417/
:2550/:2744, prefill.cpp:2332/:3493/:4017), a second round_begin is refused while one runs, and the machinery has no
callers (INFO-1 below carries it to the wiring step). No new production print/printf/stdout line: the only added
fprintf is the unit test's failure stderr (engines/qfn/tests/core/mtp_pass_rows_test.cpp:16); the new `describe()`
string ("hesitation - short lines written again ...") flows through the existing loop-guard event logger, one line per
event on the same path the exact loops use - no interleaving change.

**The generated-file rule.** serve/qfn_engine.py is not in the diff (0 files); the generator pair
(engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py) is absent from this tree (verified - deleted by
ancestor 3b064de7d9, the file's own header says "This file is the source: edit it directly", serve/qfn_engine.py:3).
The rule is moot and honoured.

**Paths and secrets.** Scan of every added line of the full diff: no reference to /opt, /tmp, /data or /home anywhere
(the report's prose included); no api-key/secret/token/password/bearer-shaped string. The NOTICE credits are public
repository URLs - not secrets. The tests' own /tmp tempfile use (test_models' output) is the module's pre-existing
behaviour, not a path this review or the integration reads outside the worktree.

**Tests that really exercise the change.** mtp_pass_rows_test pins the host rules the passes run (the chain bound, the
uniform-count rule incl. the cap-levels-differing-bounds case, the cell/step/pos records against coupled_draft_cell and
stage_round's put(), the round gates) - re-run green here. serve.test_loop_guard's 11 new hesitation tests pin both
sides of the score (the stub loops past the threshold, the normal/code/JSON/list/varied set at 0), the cadence and
reset, the off-switch values, the server-level close (the model's own end-of-thinking token, the second call's sampling
carrying exactly {"_conv_id": 1, "_turn_hist": 2} - the 1.3.7 conv-reuse drift migration), the explicit-off and
default-off end-to-end pins, the config-env route, and the answer-never-closes shape. serve.test_models'
test_qfn_mtp_q4_and_spec_min_p pins both keys' reads, writes, the three mtp_q4 values, the refusals, the empty-drops-
the-flag and the nit-3 replace-in-place. The engine-side pass machinery is NOT exercised off-card (no callers, GPU
required) - disclosed, and the card gate is wired into the manager's list (section 8, arm 3, only after the wiring
step).

## 2. Findings

**NIT-1 - serve/loop_guard.py:27, the module docstring's hesitation table row is stale since the default flip.** It
still reads "SAGUARO_LOOP_GUARD_HESITATION=0 turns the score off (the exact loops keep their guard)" - the
on-by-default wording. The flip (cbc579ffbe) updated the same docstring's Off: paragraph (:46-47) and the HES_* block
comment (:83-84) to off-by-default/"=1 turns it on" but missed this row, so the docstring now contradicts itself.
Consequence for the report: REPORT-int-138a.md:144-145 claims "the module docstring, the HES_* block, the server
wiring comment, the docs/SETTINGS.md row and bullet and the Off line all say so" - the table row does not. Doc-only,
no behaviour effect; one line to reword ("off by default; =1 turns it on" or the Off-paragraph's phrasing).

**NIT-2 - serve/test_loop_guard.py:260, the Hesitation test class docstring is stale since the flip.** "the default is
on only while this class says they never fire" - the shipped default is now off (pinned end to end by
test_the_hesitation_default_off_lets_it_run); the class pins the false-fire set, not an on default. Doc-only.

**Disclosed, the manager's (not a new finding):** CHANGELOG.md:116's last sentence "`SAGUARO_LOOP_GUARD_HESITATION=0`
turns it off" is stale since the flip - REPORT-int-138a.md section 7.1(b) already assigns it to the manager's
CHANGELOG move (with the VERSION-bump consequence for test_update.py's gate, which this plan did not sanction). The
docs row/bullet/Off line are already correct; only the CHANGELOG bullet and the two docstring lines above carry the old
wording. Concur with the report's framing: fix together in the same move.

**INFO-1 - engines/qfn/src/core/mtp_pass.cpp:263-264: the pass runner holds one reader gate per participant at once.**
The tree's first multi-gate hold (all other HostGateGuard sites hold exactly one - the list in section 1). Not a
deadlock today (no cycle: index order, one round at a time, no other multi-holder, and the code is unwired), but the
wiring step should confirm the give-back side's gate acquisition order across pools before the passes ever launch -
carried, not a blocker for this integration.

## 3. The report's claims, checked

All of the report's verifiable claims reproduce: the merge table (section 1), the diff counts, the zero conflict
markers, the drop list and the scratch/ preservations, the unwired claim (section 1's greps), the flip's content
(commit cbc579ffbe's diff matches its message file by file), SERVER_ENV's line, the docs' three places, the
branch-tip models.py content equal to the merged one (git show f6a044d729:serve/models.py - the QFN_KEYS/_apply hunks
are identical), VERSION still 1.3.7-rc1, the four engine switches already classified, the test counts (92/5/70/47 -
all re-run here, section 6), the check_non_linux result (30 of 31, mtp.cpp's pre-existing skip - reproduced), and the
nvcc compile evidence (the objects in scratch/ exist, Dec 12 22:45, ELF relocatable; the toolchain is gone from this
host - section 7). The one imprecision found is NIT-1's: the report's "the module docstring ... all say so" is true
of the Off: paragraph but not of the table row at serve/loop_guard.py:27. The test_new_engines_ui "two pre-existing
ResourceWarnings" are four lines at two sites (test_new_engines_ui.py:652/:661, the module's own unclosed-file shape)
here - substance unchanged, not a finding.

## 4. The merge's conflict resolutions, spot-checked

The two files 1.3.7 changed in the same areas: serve/loop_guard.py's imports (both `import threading` - used by the
_Memo lock at :486 - and `deque` - used by Hesitation's window at :281 - present and used) and serve/server.py's
wiring area (the hesitation wiring at :8068-8075 sits in the merged Service.run; the 92-test suite exercises
Service.run end to end and is green). mtp.hpp/mtp.cpp's auto-merge: both sides present - 1.3.7's live_tok_/live_prob_
(mtp.hpp:350-351) and draft_launch/draft_poll (:122-125) beside the branch's MtpPassRunner/roundf_exec_/pass_scratch
(:300-301, :513ff); CMakeLists.txt's two hunks (the test target at :585-588, mtp_pass.cpp in strata_engine at :892)
are the branch's and do not touch 1.3.7's lines.

## 5. The solo path (the plan's "say which")

Confirmed: generate.cpp is not in the cumulative diff (0 files), and nothing in the four branches targets the solo
loop - merge 1's machinery has no call sites, merges 2-3 are serve-side, merge 4 is an audit. The report's section 2
statement (nothing moved, nothing dropped for this reason; the wiring step must re-count the idle sites against 1.3.7's
one shared decode step) stands.

## 6. Tests run by this review (off-card, CPU only, one at a time - no GPU)

The plan's named subset - the CPU test modules each branch report names, plus tools/check_non_linux.py:

- **mtp_pass_rows_test** (merge 1): built and run directly with g++ -Wall -Wextra under -std=c++17 and -std=c++20 -
  zero warnings, "mtp_pass_rows_test: ok" rc 0 both (scratch/review-mtp_pass_rows_test17/20).
- **serve.test_loop_guard** (merge 2): Ran 92 - OK, rc 0 (18.4 s; the hesitation close visible in the run's own log
  lines).
- **tools.test_settings_doc** (merge 2): Ran 5 - OK, rc 0.
- **serve.test_models** (merge 3): Ran 70 - OK, rc 0 (4.3 s).
- **serve.test_new_engines_ui** (merge 3): Ran 47 - OK, rc 0 (3.9 s; the pre-existing ResourceWarnings at
  test_new_engines_ui.py:652/:661, the module's own node-subprocess shape).
- **tools/check_non_linux.py**: rc 0 - 30 of 31 checked, 1 skipped (mtp.cpp's ggml.h include, no llama.cpp checkout -
  the pre-existing condition the report discloses).

Not run, by the plan's scope: the full serve suite, serve/test_update.py, tools/test_repeatable_switches.py,
tools/gen_env_switch_table.py --check and tools/check_hip_compat.py (none is a plan-named module; the env_switches
claim was verified by grep instead - section 1).

## 7. The nvcc/hipcc clause - not re-runnable on this host (disclosure)

This review ran after an interruption and host move: neither nvcc nor hipcc is on this host's PATH (both `command -v`
empty), so the plan's "nvcc/hipcc -fsyntax-only on touched files" clause could not be re-run here. The coder's
compile-only evidence stands in scratch/ (mtp_final.o 857032 B and mtp_pass_final.o 548984 B, both Dec 12 22:45 -
after the last code commit cbc579ffbe at 22:41 - ELF x86-64 relocatables; the report §6's "nvcc 13.1 has no
-fsyntax-only, the offline equivalent is nvcc -c" framing). The touched TUs compile claim therefore rests on the
report's disclosed run plus this review's source read; the real engine build and link remain the manager's (section 8).

## 8. The manager's GPU list (nothing GPU-related run by this review)

No CUDA/HIP test binary, no engine build or run, no nvidia-smi was touched here. Left to the manager, as the report
wrote them plus the one addition below:

1. **The one build:** the full engine from this tree on the card host (CUDA, sm_75/T4; HIP on the AMD box) - the new
   mtp_pass.cpp TU and the changed mtp.cpp in a real configure/build/link (off-card saw compile-only objects; this
   host has no toolkit - section 7).
2. **The on-card smoke** of the merged tree (REPORT §8 "Also the manager's").
3. **Card A/B arm 1 - SAGUARO_LOOP_GUARD_HESITATION** (REPORT §8.1: the off default runs the stub loop to the cap;
   =1 closes it with the model's own token and identical sampling, no hesitation line on a real model's normal
   thinking, decode tok/s ON vs OFF).
4. **Card A/B arm 2 - mtp_q4 / spec_min_p** (REPORT §8.2: config-level arms, q4-off vs q4-head first then minp-05;
   T4 mangonel + P40 paul; any answer diff reported, not failed).
5. **Card A/B arm 3 - SAGUARO_MTP_DRAFT_PASSES:** no arm yet - unwired (verified, section 1). After the wiring step
   lands: REPORT §8.3's parity/throughput/combination gate, plus INFO-1's gate-order confirmation.
6. **Arm 4 - SAGUARO_DF2_RING_ONE:** nothing - the switch does not exist (merge 4's empty merge).
7. Optionally the full serve suite and the release gate before the 1.3.8 rc (not run here, by the plan's scope).

## 9. Process notes

Reviewed read-only against the plan and report; REVIEW-RESULT.md is the only file written and committed (the base's
slot-picture-saves review it replaces stays in history; added by named path - the file is tracked and not ignored);
nothing else edited or committed; no sub-agents; no questions asked; relative paths only, no cd, no git stash, no
pkill/pgrep -f; no paths outside the worktree read, listed or written (the house interpreter /opt/llm/saguaro/.venv/
bin/python for the test runs is the sanctioned exception); no GPU touched; scratch files under scratch/ (review-full.
diff, the two test binaries and their build logs, the five module logs, the mtp_pass build/run logs).