# REVIEW-RESULT.md - review of `git diff aaf9e58..HEAD` (port-spec-pipe, issue #17) against PLAN/REPORT - second pass, after the fix pass

**Verdict: MERGE** - the prior review (77ecc57419, verdict FIX-FIRST) had two FIX-FIRST findings and seven
nits; the fix pass (9f511b5a46, 76de076471, f1e873717e, 58b8272ed8, 724c976be3, 55cd1a1597, FIX-REPORT.md
3c977419f9) fixed both FIX-FIRST items and four nits and gave reasons for carrying two, and every one of
those dispositions verifies correct at HEAD - each fix read at its site below. I found no new defect in the
fix pass and no new finding anywhere in the range. The feature-off path is byte-identical (the brief's
criterion, now met: every line the diff adds to stderr/stdout is gated, verified exhaustively - §3 below).
What remains is unchanged from both prior reports and is not a code matter: the engine has never been
compiled (no nvcc in this worktree) and the card checks are owed to the manager (§7).

Reviewed: the full range aaf9e5805a..3c977419f9 - the four plan commits (7429299ad6 port, 0315897e5d
exactness checks, a4f5765152 N-card design, 6c1f964937 step 4 + REPORT-port-spec-pipe.md), the prior review
(77ecc57419), the six fix commits, and FIX-REPORT.md. 15 files, +2033/-17. Plan PLAN-port-spec-pipe.md,
coder's report REPORT-port-spec-pipe.md, fix pass FIX-REPORT.md, the author's patch ref/issue-17.patch.

## 1. The prior review's findings, verified fixed at HEAD

### 1 (FIX-FIRST) - `cardrun.max_context_of` did not exist - FIXED, verified

tools/card_tests/spec_pipe_exact.py:147 now reads `mc = max_context_of(tc.get("args") or [])` - the
`cardrun.` prefix is gone, the call site uses the tool's own `max_context_of` (defined at :81, the only
context helper cardrun.py ever had being `context_guard`). The blind spot the prior review named (the CPU
test only py_compiles and regex-pins; `run_arm` never executes) is closed by a new pin,
tools/test_spec_pipe_rollback.py:464 `test_the_tool_calls_its_own_max_context_of`: the tool's source must
not contain `cardrun.max_context_of`, must contain `mc = max_context_of(`, and the imported tool module's
`max_context_of` must be callable. A re-introduction of the prefix fails off-card. The card check can now
run; whether it PASSes on mangonel's two-card arm is a GPU item (§7.3).

### 2 (FIX-FIRST) - the feature-off path was not byte-identical - FIXED, verified

The three stage-timing diagnostics are gated on the same `spec_pipe` const bool the surrounding spec
branches read (declared generate.cpp:7236; read identically at :18722, :18927, :19471 - in scope at all
three gated sites, which sit in the same pump lambda):

- generate.cpp:19331 - the stage-loop accumulator block: `if (spec_pipe && k < 2)`;
- generate.cpp:19665 - the `st_t0[k]` stamp at launch: `if (spec_pipe && k < 2)`;
- generate.cpp:19699 - the batch-idle summary's print-and-reset loop: `if (spec_pipe) for (...)`.

Conditions only - no braces added or removed, #if/#endif balance untouched (I re-counted at HEAD:
generate.cpp 154/154, verify.cpp 58/58, verify.hpp 1/1, mtp.hpp 0/0). The accumulators, the stamp and the
reset are gated together, so when off nothing is stamped, accumulated or printed and the arrays stay at
their `= {}` initialization - no stale state either way. The SPEC_PIPE summary line (:19696) was already
gated and is untouched. The off path is now byte-identical: see §3 for the exhaustive check.

### 3 - the decoding counter could go negative - FIXED, verified

generate.cpp:18950 - the verdict's rollback else-branch is now `else if (N.inflight)`. I re-traced the
counter's balance at HEAD, because the fix turns an unconditional subtract into a conditional one and an
incorrect gate would skew the prefetch's solo gate the other way:

- the fetch_add (generate.cpp:19667-19668) runs only on a SUCCESSFUL stage-0 launch (`k == 0` after
  `batch_launch_rows` returned true); the vram_short failure path sets `G.inflight = false` before its
  `continue` and deliberately skips its own fetch_sub at k==0 ("stage 0 failing added nothing yet",
  :19657-19662);
- `N.inflight` is set true only at the sp_pick launch (generate.cpp:19534), and the guess window is
  launched at stage 0 in the same launch-loop pass that set it (`pick = ni` at :19541; the round-robin
  pick loop's `&& pick < 0` guard, :19564, keeps it; `if (pick < 0) continue;`, :19572, falls through
  for sp_pick, and the `!sp_pick` window-planning wrap is skipped); so at any later pump pass
  `N.inflight == true` exactly when the stage-0 launch succeeded and the add happened, and `false` exactly
  when the launch failed vram_short (no add) or N already ended and subtracted itself;
- the four subtract sites are pairwise exclusive for a given window: the doomed path (:19336-19339, N at
  stage 0 at verdict), the vram path at k>0 (:19660-19662), the X2b last-stage subtract (:19361-19363,
  N completing its own last stage), and the verdict's else-if (N past stage 0, still counted). The
  stranding case the gate creates - N counted at stage 1 when W's verdict runs the else-if, subtract,
  `inflight = false` - is single-subtract (N is then never picked at stage 1, the launch loop requires
  `inflight && stage == k`, :19454-19457, and the group is re-pickable at stage 0 with `G.stage` reset at
  launch, :19616) and predates the fix identically;
- sp_ok accept: N keeps running, its own last stage subtracts - balanced against the launch's add.

Impact bound, unchanged from the prior review: the counter is the prefetch's solo gate only - no token
path reads it. The cosmetic neighbour (`++sp_launched` at :19539 counting a window whose launch later
fails vram_short) is left as-is, evidence-only, named for the follow-up in FIX-REPORT - I agree with that
disposition.

### 4 - the spec buffers were never freed; the half-allocated save - FIXED, verified

- verify.cpp:770-772 - `~Verifier` now frees `spec_gdn_` / `spec_tail_` / `spec_hist_` beside the dsave_
  frees, after the destructor's `cudaStreamSynchronize(cs_)` (:749) - the state copies on cs_ are done by
  then, so the frees are stream-safe. The three members are `= nullptr`-initialized (verify.hpp:593-595),
  so the guards are no-ops when the switch is off (they are cudaMalloc'd only inside spec_commit /
  spec_mark, reachable only when on). Teardown-only leak, gone.
- verify.cpp:5116-5123 - the guard is one malloc per pointer, each retried on its own. The half-allocated
  shape is gone from the reachable state: a failed spec_commit returns false and the pick path ends the
  engine on it (generate.cpp:19514, `printf ERR ... return false`), so spec_rollback only ever runs
  after a COMPLETE allocation - and the lone_slot path (:5172-5195) touches only tail_snap_b_ and
  spec_hist_ (the latter per-pointer guarded at :5153-5154, pre-existing), never spec_gdn_/spec_tail_.
  spec_rollback's full path additionally requires `it->second.save >= 0`, set only by a successful
  spec_commit (verify.cpp:5144).

### 6 - the card tool could PASS without evidence a window ran - FIXED, verified

spec_pipe_exact.py:221-225 - an ACTIVE on-run whose log has no window-ahead summary line now FAILS with a
message naming the case; the note-only path remains for a run that never logged ACTIVE (already a failure
via the start-line branch at :208-214, no double-count). The gate is sound: the summary line
(generate.cpp:19696-19698) prints on EVERY batch-idle summary while spec_pipe is on - it is not
conditioned on sp_launched > 0 - so its absence means the batch never went idle or the run ended before
the summary, exactly what the new message says. The docstring's PASS list and the counters paragraph were
updated to match (the line's presence gates; its numbers ride as evidence).

### 7 - the dead counter sp_no_draft - FIXED, verified

generate.cpp:18719 - the declaration is dropped; grep confirms zero references remain at HEAD, and the
summary's reset (:19706) names exactly the four counters that exist. Behaviour identical (a local never
read).

### 5 and 8 - NOT FIXED, deliberately - dispositions accepted

- Nit 5 (the latent stale `N.slot[0]`, generate.cpp:19526): the prior review itself scoped this to "worth
  a DCHECK if the N-card work ever builds this", the tree has no DCHECK convention, and the state is
  excluded by the port's own gates (`active_total() == 1` at :19471 plus the draft re-homing `DG = pg[grp_of[b]]`
  at :19090 under spec_pipe), with the invariant commented at :19525. Carried to the N-card design
  (DESIGN-spec-pipe-ncards.md §4) where the state could go stale for real. Accepted.
- Nit 8 (the lone-slot rollback riding the open mechanism note, verify.cpp:5172-5195): the prior review
  called it "not a defect found - an unverified assumption", settled only by a card run; changing the lone
  path to the full one now would be an unverified behavioural change to code that has never compiled. The
  copy prompt's arm of the card check carries it (REPORT §5). Accepted.

## 2. New review of the fix pass itself - no new findings

The fix pass touches 5 files past the review (+216/-10): the C++ changes are conditions-only (fixes
2, 3, 7), two added free/guard sites in verify.cpp (fix 4), the Python tool/test changes (fixes 1, 6),
and FIX-REPORT.md itself.
Each was read at HEAD for the above; additionally:

- no lock is acquired anywhere in the pass; the `else if (N.inflight)` and the gates read pump-thread
  state only - the no-nested-acquire and thread-safety posture of the prior review stands unchanged;
- the new stderr gating removes lines from the off arm and adds none anywhere - no new stdout/stderr
  interleaving surface; the BT flush-after-pm_verdict order (generate.cpp:19343-19344) is untouched;
- the new test pin's `sys.path.insert` + `import spec_pipe_exact` executes the tool's module level (imports
  only; `main()` is behind `__main__`) - it passes in-suite (19 OK);
- FIX-REPORT.md maps every prior finding to its commit or its reason, one commit per finding, and its
  claims (brace counts, test results, site references) reproduce under my own checks.

## 3. The brief's checklist, item by item

- **Correctness bugs:** none found beyond the fixed items above. The port itself was read line-by-line in
  the prior review (port fidelity: the patch's added lines verbatim at HEAD - verify.cpp 146/146,
  verify.hpp 21/21, mtp.hpp 6/6, generate.cpp 187/198, the 11 absent exactly the disclosed env-read
  deviation 1; the save/restore traced end to end; draft_cancel safe via d.idle()'s sync) and the fix pass
  did not touch any ported line except the conditions named above. The C++ has still never been compiled
  (§7.1) - the standing caveat.
- **Feature OFF byte-identical - met.** Exhaustive check: every print the range ADDS to generate.cpp is
  gated - the ACTIVE / not-taken startup lines behind `env_int(std::getenv("SAGUARO_SPEC_PIPE"), 0) != 0`
  (:7250; env_int at :7235 is the call-site-value lambda, null/empty -> default, so unset or =0 prints
  nothing), the two ERR printfs inside sp_pick / the verdict (reachable only when on), the SPEC_PIPE
  summary (:19695-19698, `if (spec_pipe)`), the stage-by-rows lines (:19699, `if (spec_pipe) for`). The
  two spec cudaFree sites are `if (ptr)` guards over nullptr members when off. The env reads at
  :7236-7247 are pure computation. The nine switches' defaults reproduce the patch's semantics; with the
  switch unset every new branch reduces to the pre-port expression (the prior review's gate-by-gate list
  stands - its verify.cpp citations shifted +3..+7 with the fix pass's inserts; current: verify.cpp:4957 /
  :5064-5073 / :5252 behind `spec_pipe_`, generate.cpp's :18722 enable loop,
  :18927-18955 verdict block, :18971-18973 spec_acc, :19084-19094 draft launch, :19101/:19202
  learn_round, :19184-19191 draft_poll, :19219 regroup, :19471-19557 sp_pick, :19558-19573 sp_holds /
  `!sp_pick` braces). Deviation 4 of the REPORT is closed by the gate, not inherited.
- **Locks / threads / stdout:** no new locks; all spec state (PGroup.ahead/doomed, BSlot.spec_*, the
  Verifier's spec members, MtpDrafter's live_/live_n_) is pump-thread-only (sp_pick requires
  !conc_serving; the doorbell thread does not draft); the new diagnostics are stderr from the pump thread,
  the house pattern. Unchanged from the prior review's verification.
- **Generated file:** serve/qfn_engine.py is untouched by the range (diff: 0 lines) - and it is
  hand-written source, not generated (the brief's check vacuous here). serve/env_switches.py IS generated
  and was changed only via its generator: `python3 tools/gen_env_switch_table.py --check` rc 0 at HEAD -
  the file is exactly what the scan of the tree gives.
- **Tests really exercise the change:** tools/test_spec_pipe_rollback.py (19 tests) is a Python model of
  stage 0's bookkeeping with the pre-fix control diverging, plus source-shape pins on the exact shipped
  strings and the card tool's two regexes pinned against generate.cpp's line shapes - it does NOT execute
  the C++ (disclosed in the REPORT §3 and the prior review). The real exercise of the engine is the card
  check, which fix 1 makes runnable and fix 6 makes stricter; it is owed to the manager (§7.3). The plan's
  CPU/card split is honoured; the author's state-fingerprint check has no engine hook (disclosed, REPORT
  §7.5).
- **No paths outside the repo, no secrets:** scanned the full range's added lines - no absolute paths
  outside the worktree, no credentials/keys/tokens (the only hits are prose about the constraints and the
  cardrun "no api_key" note). scratch/ untracked (git ls-files: 0 entries); the three tracked agent files
  (REPORT-port-spec-pipe.md, REVIEW-RESULT.md, FIX-REPORT.md) are the house force-add-past-the-shared-
  exclude pattern by named path, as in the branch's prior commits.

## 4. Tests run here (CPU only, one at a time, the plan's modules - all reproduce the fix pass's results)

| module | result |
|---|---|
| python3 -m unittest tools.test_repeatable_switches | 5 OK |
| python3 tools/gen_env_switch_table.py --check | rc 0 |
| python3 tools/test_settings_doc.py | 5 OK |
| python3 tools/test_spec_pipe_rollback.py | 19 OK (18 + the fix-1 pin) |

Static re-checks at HEAD: #if/#endif balance 154/154 (generate.cpp), 58/58 (verify.cpp), 1/1 (verify.hpp),
0/0 (mtp.hpp); zero `sp_no_draft` references; the pin strings the CPU test asserts (sp_ok ? 1 : 0 gate,
ACTIVE / not taken / windows-started-ahead lines, the save/restore address expressions) all present in the
shipped source - the 19 OK confirms each.

## 5. Plan coverage (unchanged from the prior review, re-confirmed)

Step 1 - the port behind SAGUARO_SPEC_PIPE (off by default) + the eight tuning keys, the switches
registered (env_switches.py, test_repeatable_switches REVIEW, SETTINGS.md row, ENGINE_CHECKED), the
ACTIVE / not-taken load line, StrikeDeader (issue #17) credited in CHANGELOG.md:110-112 and the step-1
commit, the QFN reference check in REPORT §4 (reuse of the verify window / deferred commit / MTP pipeline /
draft machinery stated; SPLIT_OVERLAP / P2P_HANDOFF named as a different concern, untested together -
REPORT §7.4). Step 2 - the CPU/card split above. Step 3 - DESIGN-spec-pipe-ncards.md (3a save/restore on
every card but the last + the mechanism note, 3b the depth stack, 3c the chain cancel, §4 the gating/lane
changes and why it stays a design, §5 the 4x T4 gain estimate with caveats, §6 the qwen4-ep-build overlap).
Step 4 - REPORT §5's card plan (Paul: nothing on one card, stated per the plan's ask; mangonel: the
two-card measurement arm - 1 chat the pipe's case, 4 chats the no-change control, the four prompt kinds,
off/on - plus the four-card not-taken/no-regression arm; mortar: expect not taken, read the line).

## 6. Observations (non-blocking, no action owed)

- spec_pipe_exact.py:235 - `if (differ and not bad)` reports answer differences only when nothing else
  already failed; the verdict still fails either way, so this is message-completeness only. Pre-existing
  from the step-2 commit, cosmetic.
- The new CPU-test pin mutates `sys.path` for the suite's lifetime (tools/test_spec_pipe_rollback.py:471);
  harmless in this module's import set, worth remembering if card_tests ever gains a module that shadows a
  stdlib/other name.

## 7. The GPU owed to the manager (none run here; no GPU, engine or nvidia-smi touched)

1. **The build** - the ported engine code AND the fix pass's C++ edits (generate.cpp, verify.cpp, the
   headers) have never been compiled (no nvcc in this worktree). This is the first real test of the port;
   the static checks everywhere are not a compile.
2. **The start line on each box** - ACTIVE on mangonel's two-card arm; "not taken" with the right reason
   on Paul (one card), mangonel's four-card config (more than two groups) and mortar (one card).
3. **`tools/card_tests/spec_pipe_exact.py`** on mangonel's two-card arm - now able to pass (fix 1) and
   stricter (nit 6). Ideally the issue's own 14 long requests (REPORT §6.3).
4. **The tok/s A/B** - mangonel's two-card arm, 1 chat, the four prompt kinds, off/on; the 4-chat and
   four-card no-regression arms (REPORT §5).
5. **Watch items, updated for the fix pass:** the two "stage %d by rows" lines must NOT appear on the OFF
   arm any more (fix 2 gates them - their presence would mean the gate regressed); a BDONE vram line on a
   guess window is fix 3's old tell, now benign; the copy prompt's arm settles nit 8 (text exactness there
   is the settle-or-not); the kept-rate and rows/s lines are evidence for the §5 estimates.