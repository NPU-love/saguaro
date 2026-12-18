VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - layer-pause-reuse-zero (a BSTOP on a slot read keeps every token read; CB2 G4, mangonel 12-18)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (3 commits, 6 files,
+392/-20) against PLAN-layer-pause-reuse-zero.md and REPORT-layer-pause-reuse-zero.md. First-parent
chain verified, linear: base `16db01c3` (the int-p3d review) -> fix `a44957dcd5` -> card test
`14605633b4` -> report `4ba434fa4f`. Every commit the report cites exists: 870dc9960f (the G10 cancel
branch), a84985b2bc (slot-admit reads, first contained in v1.3.6, contained in v1.3.10/v1.3.11 -
verified with merge-base), 228ea5398f (the tq.cuh Ninja fix - exists but is NOT an ancestor of this
branch, see I2). No attribution trailers (Co-Authored-By / Claude-Session / Assisted-by) anywhere in
the range. Working tree clean at review time.

## Verdict

MERGE-WITH-NITS. The fix is correct as far as host verification can carry it, and the root-cause story
is exactly what the evidence says. The 12-18 card run's cut read went through the slot-admit path
(ref/engine-1.4.log:274 "saguaro batch: prompts are read into their slots", :379 "slot 0: its
admission was cancelled during the read (10017 ms)" with no "(keeps N)", :484 "slot 4 admitted ...
48061 prompt tokens (0 reused)"; ref/serve-1.4.log:25 paused at 28,672 of 48,061, :32 "continued: 0 of
48,061 tokens reused"). The cause is the pre-P3 wiring, not a P3/1.4 change: adm_read wired BSTOP to
Prefill::should_stop (base generate.cpp:23086, v1.3.11 :22693 - identical in v1.3.10/v1.3.11, verified
with git show), and should_stop ends a run "cancelled" without a position (prefill.cpp:3696, v1.3.11
:3729), so the G10 keep (870dc9960f; base :23264-23323, v1.3.11 :22902-22964) could only restore the
deepest checkpoint <= j.at (filter :23285 / :22924) - and j.at is the run's start (0) for a fresh
one-message read: no message checkpoint (the 8192 prefix floor, message_boundary.hpp:10,15), the turn
checkpoint past the cut, grid checkpoints off -> kept 0. Every one of those quoted lines was re-read at
base, HEAD and v1.3.11 and matches.

The fix (a44957dcd5) reroutes the stop through the give-way's own hook, whose contract I verified
against the real Prefill: stop_at_chunk is checked before every chunk but the first, first stage only
(prefill.cpp:3700-3703), stopped_at_ is reset per run (:3570), and Prefill::run drains the pipeline
after the body (:7093-7102) - so a stopped run leaves every stage with exactly the tokens before the
stop chunk, and keep_where_stopped's own pipe_drain + device_sync (generate.cpp:22890-22895) closes
what is left in flight. should_stop is null-guarded in run_impl (:3696 `if (stop_cb && stop_cb())`), so
sp.should_stop = nullptr (:23095) is safe. The walk's before_run gate (:23164-23167) starts no run once
a stop is in; the paused gates (:23190, :23216) end it; run_end maps stopped_at to the absolute
position (:23183); end_of's precedence failed > stopped > gave_way > finished (read_stop.hpp:36-40)
with one last adm_lines() after the reader joins (:23272-23275) catching a BSTOP that landed while the
last chunk ran - the read then keeps j.at (whole read but the last token) instead of being admitted to
decode for a request that has gone. The old failed-read-with-stop-pending branch survives for a run
that FAILED while a stop was pending (:23283-23286, comment added). The keep_stopped_read condition
rewrite (:22135 via read_stop.hpp:45-48) is clause-for-clause equivalent to the old inline condition
(kept <= 0 || kept > n-1 || r.img || sl.tainted), checked each way. The SAGUARO_SLOT_ADMIT_MULTI path
is byte-untouched (no hunk reaches it); its only shared code, keep_stopped_read, is the equivalent
condition. serve/ is a 0-line diff - the server already books BRA kept= (server.py:8115, :12882,
:12916) and no protocol line's shape changes (the new lines are stderr-only). The card test
(14605633b4) sizes the prompt with the server's own tokenizer (POST /api/tokens exists, server.py:7638-7657,
:11064-11066, and returns the shape count_tokens parses), draws cuts only inside the read with a
runtime last-chunk timing fail, and keeps REQUIRE_LAYER default 1. Tests re-run here: read_stop_test
built from HEAD, "37 checks, 0 bad", rc 0 - the report's figure to the digit; generate.cpp.o recompiled
rc 0, silent. The one substantive finding is M1, the test-harness deviation the plan's parenthetical
names; it is disclosed, follows the house precedent, and is not a FIX-FIRST driver under the brief's
rules (the reasoning is in the finding). No correctness bug found; nothing blocks.

## Findings by severity

**MEDIUM:**

- **M1 (the manager's call): the plan's item-2 test parenthetical "(gpu::fake / L1 scenario)" is not
  met - read_stop_test is a header-only MODEL test, and no test in this branch executes the changed
  lines of generate.cpp (compile-verified only).** read_stop_test.cpp includes only read_stop.hpp and
  models run_impl's two hooks and adm_read's piece walk (FakePrefill/Leg/leg, read_stop_test.cpp:22-109).
  I re-verified the model against the real contracts and it is faithful: the chunk loop matches
  prefill.cpp:3694-3703 (should_stop every chunk, stop_at_chunk before every chunk but the first,
  stopped_at = run-relative c0), the walk matches generate.cpp:23162-23241 (run -> paused gates ->
  msg/turn checkpoints -> read_end), and the keep logic matches keep_where_stopped/keep_stopped_read.
  But the real wiring - the nullptr should_stop, the stop_at_chunk lambda, the final adm_lines, the
  stopped check, the drain/sync ordering - is exercised by nothing but the compiler here. Why this is
  NOT a FIX-FIRST driver under the brief's rules: (a) the item is implemented, not skipped or set
  aside - the fix, the test, the script change and the report all landed; (b) the plan's own division
  of labour reserves the end-to-end verification for the manager ("Off-card first: ... the card
  re-check is mine", PLAN line 3), and the report's card re-check section is exactly that; (c) no
  gpu::fake/L1 harness for the slot-admit path exists or ever existed in this tree - verified: zero
  references to adm_read/BSTOP/BGEN/slot_admit anywhere under tests/ or runtime/, gpu::fake's own test
  (tests/gpu_fake_test.cpp) is the backend's unit test, and building one would be an engine-wide fake
  project the plan does not scope; (d) the delivered test is the established house pattern for exactly
  this class of logic - layer_pause_test.cpp (P125j, the sibling feature this plan's card script
  exercises) is the same header-only rules-test shape over layer_pause.hpp; (e) the deviation is
  disclosed in the report ("drives them through a model"), the CMake comment ("header-only, CPU") and
  the test's own header. The manager should either accept the model test plus the card re-check, or
  route a scenario harness as follow-up work. The test's assertions are strong where they reach: the
  12-18 card shape (48,061 tokens, stop at 28,672, resume reads 19,388 = 48,060 - 28,672), a stop at
  every chunk end, around a message checkpoint, after the last chunk (keeps 48,060), a read cut twice
  (every token read once), and the refusals (pictures, tainted, never the last token).

**LOW / NITS (none blocking, no fold demanded of this run):**

- **N1: layer_pause.sh:320's PASS line says "the cut read paused between layers" unconditionally.**
  With REQUIRE_LAYER=0 on the slot-read path - the expected production case, where no layer pause can
  fire - the PASS message then claims what was not checked. The header (layer_pause.sh:33-36), the
  slot-read echo (:255-258) and the REQUIRE_LAYER branch (:259-263) are all correct; only the final
  wording overstates. Cosmetic.
- **N2: the prompt-sizing loop (layer_pause.sh:167-173) gives up after 3 attempts without failing if
  the count is still >2 % off.** In practice it converges in 2 (the card prompt ran ~4.99 chars/token,
  one rescale lands within 2 %), and every downstream figure uses the measured NTOK, so the cut range
  and the leg filter stay correct either way; a hard fail after the 3rd attempt would be cleaner.

**INFO:**

- **I1: the report's "P125j has NEVER passed on record" is consistent with everything in this worktree
  but not fully re-verifiable here.** The plan asked to "find its last PASS in CARD-BATCHES.md / bench
  logs"; CARD-BATCHES.md is absent from this worktree (verified by find). The bench logs that are
  here are all FAIL: ref/mangonel-g4-layerpause2.out:7,9 (1.4, cut 2 at 45,056, "FAIL: no 'prompt read
  paused' line for cut 2"), ref/mangonel-g4-layerpause-v1311.out:4,6 (v1.3.11, cut 1 at 43,008, same
  FAIL), ref/g4-run1-layerpause.out:11 ("no cut paused the read between layers"); no PASS record in
  CHANGELOG.md or docs/ either. The "cannot pass on the production --batch config" half IS verified:
  sp.stop_between_layers is armed in exactly one place (the main loop's leg - HEAD generate.cpp:28070-28071,
  base :28042, v1.3.11 :27750) and adm_read never arms it; porting it there is a feature, as the report
  says.
- **I2: 228ea5398f (the tq.cuh duplicate-output Ninja fix) is not an ancestor of this branch**
  (verified). The report discloses hand-patching the bug in build-check/ (a git-ignored dir) for the
  compile check and routing the fix "separately"; the manager should confirm it lands via its own
  branch. build-check/ here configured and built clean, so the hand patch (or the fix) is in effect
  in that ignored tree.
- **I3: the report's "layer_pause_test: 60 checks, 0 bad" was not re-run here** - not a plan-named
  module (the plan names the item-2 host test and layer_pause.sh), and neither layer_pause_test.cpp
  nor layer_pause.hpp is in the diff. Taken at face value.
- **I4: the report's "generate.cpp.o compiles rc 0, 0 warnings (nvcc 13.1, sm_75)" was not
  reproduced** (that exact compiler/flag set is not in this tree's configurations). What was
  reproduced: generate.cpp.o recompiled from HEAD in build-check/ (the config's CXX TU for generate.cpp;
  the config's CUDA compiler is nvcc 13.1 at /usr/local/cuda-13.1/bin/nvcc) - rc 0, silent, no
  warnings. The changed lines add no CUDA-specific API (no new CUDA calls anywhere in the diff), so
  the C++ compile covers them.
- **I5: the generated-file rule is trivially satisfied, with a note on this tree's shape.** serve/ is
  a 0-line diff (serve/qfn_engine.py and serve/server.py untouched). Note that in THIS tree
  serve/qfn_engine.py:3 says "This file is the source: edit it directly", and neither
  engines/qfn/serve/server.py nor tools/saguaro/extract_qfn_engine.py (the run brief's generator
  path) exists here - so there was no generator run owed or possible. The fix changes no protocol
  line's shape (BRA kept= is pre-existing; the server books it unchanged), so no regeneration was
  owed in any case.

## Checks the brief demands

- **Correctness:** read line by line; no bug found. The load-bearing points: should_stop null-guard
  (prefill.cpp:3696); stop_at_chunk contract and per-run stopped_at_ reset (prefill.cpp:3570,
  3700-3703); the drain after a stopped run's body (prefill.cpp:7093-7102) plus keep_where_stopped's
  drain+sync (generate.cpp:22890-22895) - the "sessions sit exactly at j.at" precondition of
  keep_stopped_read (contract at :22120-22129) holds; the walk's stop gating (generate.cpp:23162-23241,
  gates :23190/:23216); end_of's precedence and the late-stop catch (read_stop.hpp:36-40,
  generate.cpp:23272-23275, :23376-23381); the failed-read branch now reached only by a genuinely
  failed read (:23283-23286); the keep_stopped_read condition equivalence (:22135 vs read_stop.hpp:45-48,
  clause-for-clause); the adm_cancel branch's behaviour unchanged apart from the log wording (now with
  "ms read" - no consumer parses it: grep-verified over serve/ and tools/, the only near-match is
  tools/ds4/slot_keep_test.py:423 which checks the DONE line's finish field, not stderr); the
  swap/undo still restores all three Prefill hooks after the read (:22950-22952, :23012-23020, called
  at :23277-23278); j.read_ms is meaningful in both keep_where_stopped call sites (accumulated per leg
  at :23280 before the stopped-path call; the previous leg's figure on the adm_cancel path).
- **Feature OFF unchanged (byte-identical paths):** yes, by reachability. Every changed hunk sits
  inside adm_read (reached only via adm_run <- adm_direct <- SAGUARO_SLOT_ADMIT, default on,
  :16707; with it off adm_take returns false for every line, :21796, and adm_read never runs) or is
  the equivalent keep_stopped_read condition, whose other callers are the failed-read branch (inside
  adm_read) and cy_drop_stopped (gated on cy_on = SAGUARO_READ_YIELD + SAGUARO_SLOT_ADMIT_MULTI,
  :21623-21626 - and equivalent regardless). The new include is header-only with inline functions;
  CMake adds test targets only under SAGUARO_BUILD_TESTS. The SAGUARO_SLOT_ADMIT_MULTI path is
  byte-untouched. Within the slot-admit path the behaviour change IS the fix (intended, per the plan).
- **Locks / threads / stdout:** no nested acquire - adm_lines expects in_mu held by the caller (the
  contract comment at generate.cpp:21818; every call site holds it: :23262-23267, :24398-24401,
  :24551-24552, :24572-24573, :24737-24738, :25631-25632, :25788-25789) and takes no lock itself;
  its callees adm_bstop (:21811-21817) and adm_decide (:21749+) take none - so the new
  lock_guard(in_mu) + adm_lines() block (:23272-23275) cannot re-enter the non-reentrant in_mu.
  keep_where_stopped's pipe_drain/device_sync run with no lock held, as before. Threads: the final
  adm_lines runs on the serve thread AFTER reader.join() - the only new work concurrent with the read
  is unchanged (the reader's BRP prints); protocol_printf is one write(2) per line
  (protocol_out.hpp:109-124), and every line the fix adds (the "read was stopped" stderr line, BRA,
  any BQ from the final adm_lines) is emitted on the serve thread - no new interleaving hazard. The
  BGEN-marking path is idempotent (adm_decide marks the line \x01/\x02 at :21791; adm_take reads the
  mark instead of re-deciding, :21797-21801), so a BGEN decided by the final adm_lines is not decided
  twice; a same-slot BGEN cannot go direct while adm_reading == b (:21753), so no same-slot BQ can
  precede this read's BRA. A BSTOP arriving after the final adm_lines lands on the pre-existing
  paths (bs[b].stop for a decoding slot, :21816; in_lines for the next step) - the window shrinks
  versus the old code, it does not grow.
- **Generated file:** serve/qfn_engine.py 0-line diff; no generator run owed (I5).
- **Tests really exercise the change:** partially - see M1. What ran here: read_stop_test (the
  plan-named host test for item 2) built from HEAD and run once, CPU only: "read_stop_test: 37
  checks, 0 bad", rc 0 - matching the report to the digit; generate.cpp.o recompiled rc 0 silent.
  No existing test was weakened, flipped or deleted: read_stop_test is new; layer_pause_test.cpp and
  layer_pause.hpp are not in the diff; layer_pause.sh's assertions are STRENGTHENED (the cut-range
  guard :177, the count check :179, the runtime last-chunk timing fail :224, the LEG_FIGS threshold
  corrected TOKENS -> NTOK :277 - the real prompt is NTOK); REQUIRE_LAYER=0 is an opt-in relaxation
  with the default strict (REQUIRE_LAYER=1, :61). The one test that asserts cancelled-read keep
  semantics, tools/ds4/slot_keep_test.py:423-426, is unaffected: it drives the GEN/STOP solo protocol
  (Engine.request, :174-199), which never reaches adm_read (adm_run is the BGEN path: :25877 under
  adm_direct, :25664; GEN lines go through the main loop's lane_take_stop) - verified by call-site
  trace.
- **No paths outside the repo, no secrets:** the diff's only absolute-path mention is layer_pause.sh's
  PYTHON default (/opt/llm/saguaro/.venv/bin/python, :53) - the documented venv python, pre-existing
  pattern; the script writes only under $OUT (default scratch/layer-pause, inside the repo) and reads
  the user-supplied CFG. No keys, tokens or credentials in any changed file (grep-verified).
- **House mechanics:** linear 3-commit chain, fix / test / report each their own commit; no
  attribution trailers (verified over the range); PLAN-layer-pause-reuse-zero.md and REPORT-*.md are
  tracked here per this branch's house pattern (the report is committed, 4ba434fa4f).

## Plan conformance

PLAN-layer-pause-reuse-zero.md names no PLAN-UPDATE / RCA as binding (none exists in the tree). Every
numbered item the plan requires, and the report it requires:

| # | PLAN requirement | Status |
|---|------------------|--------|
| 1 | Root cause of "0 reused" after a chunk-boundary pause: trace the pause and the resume; say which P3 change dropped the kept K/V (or the session reuse check) and why; compare with v1.3.11's path via git show; quote file:line for both | done - REPORT Cause section + a44957dcd5's message. The answer is evidenced, not asserted: no P3 change dropped it - the drop is the slot-admit should_stop wiring, present identically in v1.3.10/v1.3.11 (git show verified: v1.3.11 generate.cpp:22693, prefill.cpp:3729), and the G10 keep (870dc9960f; base :23264-23323, v1.3.11 :22902-22964) can only restore the deepest checkpoint <= j.at (filter :23285/:22924), j.at = 0 for a fresh one-message read (no message checkpoint - 8192 floor, message_boundary.hpp:10,15; turn checkpoint past the cut; grid off) -> kept 0. Every quoted line re-read at base/HEAD/v1.3.11 by this review and matches; the card evidence quoted from ref/ matches too (engine-1.4.log:274/:379/:484, serve-1.4.log:25/:32) |
| 2 | Fix it in the 1.4 design (no 1.3 patch); a host test (gpu::fake / L1 scenario) that pauses a read at a chunk end and asserts the resume reuses every read token | done - fix a44957dcd5 (1.4 design, no 1.3 patch; serve/ untouched; MULTI path untouched); host test read_stop_test (37 checks, re-run green here) pauses a read at a chunk end and asserts the resume reuses every read token (the card shape: keeps 28,672, resume reads 19,388, legs sum to the prompt exactly once). With the disclosed harness deviation, M1: the test is the header-only model pattern (the layer_pause_test precedent), not a gpu::fake/L1 scenario - no such harness exists for this path in this tree (verified), the plan reserves the card re-check for the manager (PLAN line 3), and the deviation is disclosed in three places. The manager's call; not a FIX-FIRST driver (M1's reasoning) |
| 3 | layer_pause.sh: size the prompt from the tokenizer (or the server's reported prompt tokens); draw cut positions only inside the read (stop before the last chunk); say whether the between-layers pause (P125j) still works on v1.3.11 or the test was already failing (find its last PASS in CARD-BATCHES.md / bench logs) | done - 14605633b4: POST /api/tokens sizing within 2 % (endpoint verified, server.py:7638-7657/:11064-11066; the parse matches the response shape); cuts drawn in [NTOK/4, min(3*NTOK/4, NTOK - 2*CHUNK)] ascending with a runtime fail if a cut lands in the last chunk (layer_pause.sh:175-179, :224); the P125j answer is given (REPORT "layer_pause.sh" section): never passed on record and cannot pass on the production --batch config - the "cannot" half verified first-hand (the only arming site is the main loop's leg, HEAD :28070-28071 / base :28042 / v1.3.11 :27750; adm_read never arms it), the "never passed" half consistent with every record in this worktree (all three ref/ runs FAIL; no PASS in CHANGELOG/docs) though CARD-BATCHES.md itself is absent here (I1) |
| 4 | REPORT-layer-pause-reuse-zero.md with the cause, the fix, tests run | done - 4ba434fa4f; all four sections present (Cause, Fix, Tests, layer_pause.sh, plus the card re-check list); its quotes and commit claims verified (I2/I3/I4 for the two claims not re-runnable in this worktree) |

No required item was left unkept by the coder and nothing was set aside for a reason this review
rejects. The one deviation (row 2's harness parenthetical) is disclosed, precedented and reasoned in
M1; the brief's FIX-FIRST triggers - a required item not done, or a test flipped/weakened - do not
fire on this range.

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md is absent from this worktree (verified),
so SPEC LIFE-5 (the change's own rule reference: read_stop.hpp:2-3, generate.cpp:22883/:23378, the
report) is taken at face value from the branch records, as the prior integration reviews did; the
brief's own checks - correctness, feature-OFF byte-identical, locks/threads/stdout, generated files,
tests exercising the change, no outside paths, no secrets - were all performed first-hand (above).

## Process notes for this review (disclosure)

- Run here, CPU only, one at a time: read_stop_test (ninja build from HEAD in build-check/, then one
  direct run: 37 checks, 0 bad, rc 0) and the generate.cpp.o recompile (rc 0, silent). The plan-named
  GPU module layer_pause.sh was NOT run (it starts a server and an engine on cards - the manager's).
  layer_pause_test was NOT run (not plan-named; unchanged in the diff - I3). No serve suite (no serve
  change). No full ctest (not plan-named).
- No GPU, no engine, no nvidia-smi; nothing with a CUDA context was started; the only builds are
  compile-only. build-check/ is the report's own in-tree ignored build dir (its state was used as-is;
  nothing in it is tracked).
- Relative paths only; no cd outside the worktree; no /tmp, no /opt/llm beyond reading the venv
  python's existence (not run); no git stash; no pkill -f / pgrep -f; no sub-agents; no questions
  asked; scratch/review.diff is the only temp file (scratch/ is git-ignored).
- REVIEW-RESULT.md is the only file written; it replaces the previous review's file at the same path
  (the house pattern) and is committed named-path (plain add - the file is not on any exclude here);
  no code edited; no Co-Authored-By / Claude-Session / Assisted-by lines.

## GPU work owed to the manager (none run here - listed)

1. The card re-check the plan reserves ("the card re-check is mine", PLAN line 3) and the report lists:
   REQUIRE_LAYER=0 CFG=<Qwen4 cfg> tools/card_tests/layer_pause.sh - each cut "continued: M of N" with
   M = that cut's chunk end, legs sum to the prompt, the answer matches phase C; plus the report's two
   unmeasured items (card state exactly at the stop position on a 4-card layer split; whether 1.4's
   engine-owned slot placement (D-003) changes the server's slot choice for the resume).
2. A REQUIRE_LAYER=1 layer_pause.sh run on a non-slot-read config, if a between-layers PASS is still
   wanted on record - P125j cannot fire on the production --batch config (verified; arming
   stop_between_layers in adm_read is a feature, per the report).
3. The report's nvcc 13.1 / sm_75 generate.cpp compile claim (I4 - the build-check C++ recompile
   passed here; the exact-flags compile stays with the manager's card build).
4. tools/ds4/slot_keep_test.py (the ds4 GPU test with the cancel-scenario keeps) - judged unaffected
   (the GEN/STOP solo protocol never reaches adm_read, verified by call-site trace); the manager may
   re-run it for comfort on the card.
5. Confirm 228ea5398f (the tq.cuh Ninja duplicate-output fix) lands via its own branch (I2 - it is not
   an ancestor of this branch).

tools/review_lint.py on this file: OK.