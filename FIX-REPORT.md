# FIX-REPORT - p1-behaviour-tests-a

The fix pass over REVIEW-RESULT.md (verdict FIX-FIRST, review scope `03991d8aa7..66f52c9213`): every finding
mapped to what changed or why not, one commit per fix. The seven fix commits touch 7 test files and
REPORT-p1-behaviour-tests-a.md only - no product code (the feature-OFF path stays byte-identical by
construction; serve/qfn_engine.py untouched, so no extract_qfn_engine.py run is due). No GPU anywhere in the
pass: nothing built with CUDA/HIP, no engine run, no nvidia-smi - the host C++ compiler (CPU-only fixture TUs),
Node 20 (page renders) and the mock engine (the server tool's own fake) are all that ran. REVIEW-RESULT.md is
the reviewer's own file and was left untouched.

Commits, in order: `dd31760adc` (F1 row 28), `34a662fe23` (F1 row 50), `83aaa247b9` (F2), `6b8acf1188`
(F1 row 43), `4b059e93ad` (F3), `79b241bde9` (F4), `ba15868dc8` (F5).

## F1 (major, the FIX-FIRST driver) - required conversions deferred to -b: FIXED where convertible, decision points surfaced for the rest

The review's own fix list, item by item:

1. **Row 28 (tools/test_direct_read.py) - CONVERTED, `dd31760adc`.** test_ling_sys_direct_reader_contract_present
   was a pin over ling_sys.hpp's text (the class and method names); it is now
   test_ling_sys_direct_reader_reads_exact_spans: a fixture TU host-compiled against the real headers
   (src/ling + src/ds4 + include) and run - the real ling::sys::DirectGgufReader over a real 1 MiB file returns
   the exact spans with O_DIRECT wanted, and the same exact bytes when the unbuffered descriptor is refused at
   open (open_direct_refused_for_test, EINVAL) or mid-read (force_direct_read_refusal_for_test): the
   open_direct / direct_is_refused / pread_full contract the old names stood in for. The harness is the one this
   job built for saguaro_env.hpp (the review's "same pattern applies").
2. **Row 50 (tools/test_page_check.py) - CONVERTED, `34a662fe23`.** ViewMarker.test_pages_match_the_app no
   longer reads serve/web/*.js's and app.js's text: each PAGES entry's view component (ChatPage, ModelsPage,
   MonitorPage, SettingsDialog) renders under Node over the real preact and the rendered markup goes through the
   check tool's own PC.view_drawn (the page drew its view), and the real app.js is imported and its route()
   (the hashchange listener the app registers) driven over the PAGES addresses from a monitor view - #models /
   #monitor land S.view on the view, #settings opens the dialog, an empty hash pulls the view back to chat. The
   Node render harness is the one this job added to test_dashboard (the review's "same pattern applies"); the
   chromium RealPage test still covers it end to end where a browser exists (it ran).
3. **Row 43 (tools/test_update_cli.py) - CONVERTED, `6b8acf1188`.** test_server_py_prints_it_under_a_supervisor_and_says_it_in_health
   was a pin over serve/server.py's four wiring strings; it is now
   test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health: the real server starts (python -m
   serve.server --engine mock, the tool's own fake - no card) under a supervisor (SAGUARO_SUPERVISOR set) over a
   stale-stamp fixture (build/MAYA-BUILD.json with a stamp the folder is not at; build/ is gitignored, any
   pre-existing stamp saved and restored, the fixture removed with the test): the start log carries the loud
   "ENGINE STALE" line with the fixture's stamp and the loaded /health answers with the note (the stamp, the
   --update command). The started-server harness over a stale-stamp fixture is exactly what the review's open
   question 4 asked for.
4. **Rows 45-47 (the bench-orchestrator getsource pins) - NOT CONVERTED in this pass; the decision is the
   manager's.** What stands in the way: the guarantee lives inside saguaro.py's bench() / bench_compare()
   orchestrators (bench() alone is ~230 lines); running them with fakes needs the bench-pipeline harness the
   report says does not exist - quiet-check / locks / GPU enumeration (S.gpus(), MB.machine_quiet read the
   machine's card state, which this job must not touch) / the tokenizer / run_session / the summarize-record
   pipeline: ~15 module-level mocks over a 15k-line file, a harness that would pin the mocks more than the
   behaviour, and a real risk of a red module on a box whose card state differs. The pieces the pins stand in
   for ARE behaviour-tested beside them today: bench_start_command itself (row 44, converted in the original
   job - the real start_command over the real serve.server), MB.bench_session_conversations /
   throwaway_conversations (the KeptConversations and PlainBenchKeptConversations tests run the real functions,
   the throwaway-folder redirect included), and the one-command-per-side pair (test_both_sides_commands_equal_but_for_the_exe
   runs the real bench_start_command on both sides). The review's alternative path - "an explicit Ken PLAN-UPDATE
   moving them to -b" - needs a sign-off this unattended run cannot obtain, so it is surfaced here instead of
   decided: either green-light the bench-pipeline harness as its own job, or issue the PLAN-UPDATE (REPORT
   section 6 open question 3 already offers the re-listing).
5. **The engine-side pins (rows 1, 2, 6..17, 23..26, 33, 39..41, 48, 51, 52, and row 54) - NOT CONVERTED;
   blocked on P1 item 8, as the review itself classifies them ("genuinely blocked ... substantively defensible").**
   The review narrows the block: "the wire classifiers and the exit-save helper class can" go through a
   host-compile extraction harness. Examined per pin: those pins are MIXED - the header-local logic is
   host-compilable (the *_serve_wire.hpp classify_control_line parsers; exit_save.hpp's Exit/Timed/rate), but
   every one of those pins ALSO asserts cross-source facts inside the engine mains themselves - the ready_word
   strings the engines print, the include + call sites, the deepest_prefix_snap counts, the log lines - facts
   only running the engine can verify (the pins' own tests say so: "the parse lives in the host-testable header"
   is the half already host-testable; the rest is "the words are the truth" of the engine's source). Converting
   the header half would leave the source-text test standing (plan item 3 allows no deletion without a covering
   behaviour test), so pin-level conversion stays with item 8's saguaro-fake; the extractable header logic can
   join as new behaviour tests when item 8 lands (REPORT section 6 open question 1 records that choice). What
   the manager owes per the review: a Ken PLAN-UPDATE deferring these pins to item 8 explicitly, or an accepted-
   pins call - a coder-side deferral does not satisfy item 2 (VER-6), and none is claimed here.
6. **The lints by design (rows 3, 34, 35, 49, 53) - NOT CONVERTED, by the review's own acceptance.** The
   review: "converting a repo-wide scan into a 'behaviour test that runs code' is a category error, and I
   accept these as out of scope for item 2 provided Ken's PLAN-UPDATE says so." That PLAN-UPDATE is a Ken act,
   not a coder one; it is flagged here so the merge decision carries it. REPORT section 6 open question 2 hands
   them to the P1 items 9/11 lint machinery.

## F2 (minor) - the item-1 list misses two source-text tests: FIXED, `83aaa247b9`

- What changed: both pins added to the list with dispositions - row 54 (serve/test_server.py
  VisionRoomOnDemand.test_pictures_reserve_nothing_in_the_engine, the negative ik2_main.cu pin: engine side,
  remains for -b, joined to the engine-side family in section 2 and carried into -b's worklist as the review
  directs) and row 55 (tools/card_tests/test_page_load.py Panels.test_markers_live_in_the_app). The review's fix
  said "add both rows ... and carry them into -b's worklist"; row 55 is under tools/ - item 2's scope - and is
  the same family as row 50 (converted in this very pass with the same Node harness), so deferring it again
  would have recreated F1 at smaller scale: it is CONVERTED instead -
  test_the_app_really_draws_the_three_panels renders the real ChatPage (an empty chat: the greeting's ModelCard
  and its centred Composer) and the real Sidebar under Node, and the page-load check's own PL.missing_panels
  finds all three panels (the chat box, the model line, the Models link) in what the app draws. Counts now 55
  rows / 57 methods / 47 pure source-text, the "~45" estimate unaffected, as the review says.
- Tests: tools.card_tests.test_page_load 35 OK (1 skipped: the pre-existing sandboxed-browser RealStaticPage
  skip; the new test ran, not skipped).

## F3 (minor) - the converted queue test did not exercise its named property: FIXED, `4b059e93ad`

- What changed: serve/test_read_rate.py's ReadCountedQueueStaysAQueue.test_the_wrapped_slot_queue_takes_puts
  put its two lines into q0 directly, BEFORE _admission_wait installed the counting view on the generator's
  first advance - the view's __getattr__ put-forwarding (the exact property the old pin stood in for, and the
  class docstring's claim) never ran. The puts now go through eng.slot_q[slot] WHILE the view stands: a pump
  thread (the class's own words: "the QFN pump puts into slot_q[slot] while a request waits through the
  counting view") sleeps past the generator's first advance, records that the queue it puts into is the
  _ReadCounted view (saw_view - the test fails loudly if the timing assumption breaks), and puts BRP/BRA
  through it; the counting (5000) and the queue-restoration assertions stand.
- Tests: serve.test_read_rate 35 OK.

## F4 (nit) - the tautological `states` assertion; the report overstates it: FIXED, `79b241bde9`

- What changed: serve/test_dashboard.py's PageLogic.test_a_reading_row_shows_its_staging_and_the_new_tokens no
  longer reads the fixture object (`states: (m.live.read_states || []).length` - always 1, asserts nothing
  about the page). It now asserts the page: the reading row renders "staging · " + the page's own compact() of
  read_done (1200) and " / " + compact() of read_new (5600), and the Prefill slot shows "–" off live.read_states
  - the fixture gained prefill_tok_s: 4321 so the "–" can only come from the read_states consumption (a
  mostly-staging read suppresses the rate), not a missing rate - which is the monitor.js:174-176 consumption
  the review found unasserted. The genuine checks (staging prefix, old "cached · reading" gone, the Reading
  badge) stand. REPORT section 2's overstated sentence ("with the row's done/new" when the test never checked
  the figures) is corrected.
- Tests: serve.test_dashboard 103 OK (the render test ran, not skipped).

## F5 (nit) - the env-helper conversion tested one name: FIXED (the optional fix, taken), `ba15868dc8`

- What changed: tools/test_engine_env_names.py's EngineSources.test_helper_has_no_fallback fixture TU now
  loops the guarantee over five names - DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB and GLM_SPLIT (both
  families the rename touched plus one name outside them): the SAGUARO_ prefixed name answers for each, the
  bare one never does, an unset name answers nothing - covering the class the old structural pin
  (`h.count("getenv(") == 1`) guarded, not just DS4_READ_HELP. The class's repo-wide bare-name scan stays as a
  lint (REPORT row 35).
- Tests: tools.test_engine_env_names 8 OK (the host-compile test compiled and ran, not skipped).

## Test runs in this pass (one module at a time, /opt/llm/saguaro/.venv/bin/python, CPU only)

| Module | Result |
|---|---|
| tools.test_direct_read | 6 OK (row 28's conversion ran: host-compiled, not skipped) |
| tools.test_page_check | 13 OK (row 50's conversion ran; the mock-engine RealPage ran clean) |
| tools.card_tests.test_page_load | 35 OK, 1 skipped (the pre-existing sandboxed-browser RealStaticPage skip) |
| tools.test_update_cli | 53 OK (row 43's conversion ran: the real mock server started and answered) |
| serve.test_read_rate | 35 OK (F3) |
| serve.test_dashboard | 103 OK (F4) |
| tools.test_engine_env_names | 8 OK (F5) |

## GPU tests owed to the manager

None from this fix pass: it adds and runs no GPU test. Everything above is CPU-only (host C++ compiler, Node,
the mock engine - the tools' own fakes). The engine-side pins listed "remains for -b" in REPORT section 1 are
the ones that need P1 item 8's gpu::fake / saguaro-fake or a card; row 54 (the ik2_main.cu negative pin) joins
that list. They are listed there for -b, with the two decision points this pass surfaces above: the Ken
PLAN-UPDATE for rows 45-47 / the engine-side pins / the lints, or green-lighting the bench-pipeline harness.