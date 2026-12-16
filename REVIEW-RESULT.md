# REVIEW-RESULT - paul-kv-giveway-164k (diff aaf9e5805a..HEAD, 4 commits)

MERGE-WITH-NITS - the regression is fixed, tested and the report is accurate; two MEDIUM items are disclosed
deviations from the binding UPDATE-2 (RCA items A and C) that need the manager's ruling, not a code change by
this reviewer's hand. Verified: 13/13 tests re-run OK (2.3 s), py_compile clean, the build evidence checks out
(scratch/build-paul.log + build-engine.log: 199 warning lines, 0 in generate.cpp, the 114 MB binary linked).

Scope reviewed: engines/qfn/src/program/generate.cpp (+114/-47), saguaro.py (+95), tools/qwen4_fit.py (+6),
serve/test_paul_kv_giveway.py (new, 367 lines), REPORT. serve/qfn_engine.py is NOT in the diff - correct: the
brief's "change engines/qfn/serve/server.py + run tools/saguaro/extract_qfn_engine.py" names deleted paths
(commit 3b064de7d, 12-05: "This file is the source: edit it directly", serve/qfn_engine.py:1-3; the extractor
and engines/qfn/serve are gone - verified in tools/saguaro/ and git show 3b064de7d).

## MEDIUM

1. **RCA item C (UPDATE-2: "implement its A, B, C and E exactly"; C names the test change explicitly) is not
   done.** The driver's honest EngineOutOfVram last resort is kept (serve/qfn_engine.py:2622-2630, `_leave_slot`
   with nothing running fails the request) and serve/test_batch_admit_fallback.py:178
   `test_a_refusal_with_nothing_running_fails_the_request_honestly` still pins the refusal - UPDATE-2 asked for
   that assertion to be replaced by "the request is answered". Disclosed with a reason (REPORT, Open questions 2:
   deleting it "would mean waiting forever on a card that can never answer"). The reason is sound, but the plan
   assigned C to this task and the deviation is the manager's to accept, not the coder's to take. Ruling needed.

2. **The load-time plan and the start-up guarantee line price a restored conversation's K/V once; the engine still
   charges it twice against the same budget + give room, so the "guaranteed" number is optimistic by up to the
   solo copy.** The solo session's VRAM window grows to the whole conversation (solo_vram_fit called with
   `min(o.max_context, n + max_new + 64)`, generate.cpp:25205; the fit at generate.cpp:17582-17598 now gives to
   floor 0 too) and is "Never trimmed" (generate.cpp:7541-7542), while admission asks the budget for the slot's
   full backing again (slot_admit_fit, generate.cpp:18168-18182). The setup check prices par x ctx x kv
   (saguaro.py:11614) and the guarantee line computes (budget + givable) / per_cell (generate.cpp:16946-16952) -
   both 1x. On a box where a conversation's K/V fits between 1x and 2x of budget + give room, the mid-conversation
   refusal step 5 promises to end ("never discovered mid-conversation") can still occur; the report's
   "no longer refusal-binding on any box the load-time plan passes" (REPORT, Open questions 1) overclaims for such
   boxes. It is moot on Paul's rig (~18 GiB of give room against ~1.66 GiB of K/V), and RCA item A (the adoption -
   the plan's step 2 "adopts the solo session's K/V") is deferred and disclosed (REPORT, Open questions 1: the
   ring-residency constraint needs a core change + GPU runs). The structural fix remains the right next step; the
   guarantee line's wording ("the guaranteed context") should not be read as covering the double charge.

## NITS

3. **The guarantee line prints before the SAGUARO_ELASTIC_IDLE top-up** (generate.cpp:16931-16964 vs the top-up at
   generate.cpp:16990-17008): in `eslots_on && !give_on` + ELASTIC_IDLE mode the line reports the pre-top-up
   budget and can print a WARNING the top-up immediately negates. Cosmetic; that mode prints its own WARNING
   anyway.

4. **The two setup callers price the give-way room asymmetrically.** write_config_qfn subtracts the slot budget
   from the room (saguaro.py:11443-11446: total = budget + give = vram - must-stay), but qwen4_fit.fit's
   expert_room_gib does not subtract the budget (tools/qwen4_fit.py:347-348, `room = sum(c - need)` with `need`
   excluding it), so the qwen4 path double-counts the budget (~1 GiB at the default) and can pass a config ~1 GiB
   short. Also a dense qwen4 model is priced at expert_room_gib 0 (the dense early return,
   tools/qwen4_fit.py:349-351, skips the assignment; the init at :319-321 documents it), so a one-card dense
   config whose ctx x K/V outgrows the 1 GiB budget is now refused at setup although the engine grows the budget
   at runtime from free driver VRAM (fresh_room, generate.cpp:17266+) - stricter than before, plausibly over-strict
   for dense. Both are conservative-direction or 1 GiB-scale; the manager's re-run of tools/test_setup_qwen4.py /
   tools/test_setup_qfn.py (REPORT, Open questions 5) will show which cases flip.

5. **The engine-side change (floor 0) is proven only by source-text pins** (serve/test_paul_kv_giveway.py,
   EngineSpeaksTheGiveway, :239-270): no executable test runs the compiled give path - inherent to the CPU-only
   constraint and disclosed, but the assertIn pins break on a harmless refactor and prove wording, not behaviour.
   The Handover tests drive the real driver (serve/qfn_engine.py, unchanged) against a fake engine and do exercise
   the hand-over, the wait-and-retry and the two-conversations paths end to end. The manager's GPU repro (REPORT,
   "GPU tests left to the manager": sm_61/production build, Paul's 165K-then-200K, 2x150K at once, the hand-over
   under load, the 16 GB load-time refusal, the adjacent CPU modules) is the real proof and is listed there.

6. **RCA item E asked for the DS4/GLM audit "with the same test"; only the list shipped** (REPORT, step 4: DS4's
   seq_reserve refusal bounded by the load-sized take room, the no-VMM whole-KV path; GLM's pool_give floor and
   seq_activate not asking the pool). The plan's own step 4 asked for the list only, and the report says so -
   noted as the residual gap UPDATE-2's wording implies.

## Verified, no finding

- **Feature OFF unchanged**: the guarantee line is gated on eslots_on (generate.cpp:16932) and skips lean slots
  (slot_cells < 0, :16935); with slots off/lean the admission returns early (efit_on, generate.cpp:18170) and the
  floor-0 fits are unreachable; the setup check returns on SAGUARO_ELASTIC_SLOTS lean/0 (saguaro.py:11596-11598)
  and the AMD/Metal callers skip (saguaro.py:11430, 12248). The legacy scope without a priced room is byte-equal
  to the old check (saguaro.py:11603-11612) and pinned by the new module's
  test_the_legacy_scope_is_unchanged_without_a_priced_room; test_batch_admit_fallback.py's keyword call still
  binds (the new parameter defaults to None, serve/test_batch_admit_fallback.py:342).
- **The give-way's loan protection survives floor 0**: the give band is [lo, top) and the prompt loan sits above
  `top` (generate.cpp:17185, the cold list is bounded by lend_lo at :17196) - a floor-0 give can never reach a
  live loan's buffers.
- **The refusal's classification is intact**: give_tail appends after the prefix (generate.cpp:18242); the
  engine's own classifier uses err.find on the prefix (generate.cpp:28900) and the server classifies on the BADM
  marker field, not the message text (serve/qfn_engine.py:2622) - both verified against the new suffix.
- **Routine gives keep the 128 floor** as claimed: generate.cpp:16867 (the constant), the takeover's parallel give
  (:17363), free_to_driver (:17617), the pre-back step (:18096), the post-admission settle (:18246). The K/V growth
  paths pass 0 exactly as listed: admission (:18182, :18207, :18219), the decoding grow (:18312, :18317), the
  slot-join fits (:21480, :21485, :22316), the solo window (:17594), the YaRN rows (:18493). The report's line
  references check out.
- **No new locks, threads or stdout protocol lines**: the guarantee/warning lines go to stderr at load
  (single-threaded); give_tail only reads state already read by the pre-existing refusal paths; give_parallel's
  thread join is unchanged.
- **Tests**: re-run - 13 OK. The fake engine is a CPU python subprocess; no GPU touched. tempfile use matches the
  existing repo pattern (serve/test_batch_admit_fallback.py:27).
- **Repo hygiene**: only the named files in the commits; no attribution lines (checked all four commit bodies);
  scratch/ and build-engine.log are git-ignored; the worktree is clean but for the manager's untracked
  RCA-paul-164k-20261215.md; no secrets and no paths outside the repo in the diff.
- **The report's own claims spot-checked and accurate**: the budget sizing (min(SAGUARO_ELASTIC_SLOTS_MIB,
  reserved)), the --batch 1 default (serve/qfn_engine.py:4188-4215), the "Never trimmed" note, the qwen4_fit
  figures (expert_room_gib 20.3 for the P40 reproduced by the test), the DS4/GLM citations (ds4_model.cu:12151-12175,
  glm_multi.cu:539, :848-851 read as quoted).

## GPU tests left to the manager (none run in this review either)

As listed in REPORT "GPU tests left to the manager" (1-6), plus the two CPU follow-ups the report itself defers:
tools/test_setup_qwen4.py and tools/test_setup_qfn.py (the give-room pricing may flip one-card cases - the
intended inversion), and serve/test_batch_admit_fallback.py re-run for the same reason.