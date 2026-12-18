# REPORT-p1-behaviour-tests-a - 1.4 P1 item 7, first half

Plan: ./PLAN-p1-behaviour-tests-a.md (ref/PLAN-migration.md P1 item 7: "The ~45 source-text tests become
behaviour tests (M x2)").  This job: list every test that asserts on SOURCE TEXT instead of running code,
convert the first half (the serve/ and tools/ ones that can run today), delete a source-text test only once its
behaviour test exists.  No GPU was used: nothing here builds or runs a CUDA/HIP binary, no engine, no nvidia-smi.

## 1. The full list (every test that asserts on source text)

Criterion: a test whose assertion reads the TEXT of a source file (.py/.cpp/.cu/.hpp/.js) and checks substrings /
regexes over it, instead of running the code.  Counted as source-text tests; "hybrid" = already a behaviour test
(it extracts a function's text, host-compiles it with the host C++ compiler and RUNS it - CPU only, no GPU);
"lint" = a repository-wide source scan that is a lint by design (D-040, ref/DECISIONS.md, Ken-signed
12-16, keeps the three remaining ones as lints by design).

### serve/ (28)

| # | Test | Subject | Disposition |
|---|---|---|---|
| 1 | test_batch_admit_fallback.py::EngineSpeaksIt::test_the_engine_speaks_it | generate.cpp error strings | remains for -b (engine side; needs the engine to run - P1 item 8 gpu::fake) |
| 2 | test_dashboard.py::QfnStatsToMonitor::test_the_lines_are_the_formats_the_engine_prints | generate.cpp printf formats | remains for -b (same) |
| 3 | test_dashboard.py::Offline::test_nothing_loaded_from_the_network | scans serve/web/*.{js,css,html,svg} | lint by design - D-040 (ref/DECISIONS.md, Ken-signed 12-16) keeps it a lint, not convertible; remains (a later behaviour test may add to it, never replace it) |
| 4 | test_dashboard.py::Offline::test_the_vendored_code_keeps_its_notices | vendored preact.js / LICENSE texts | asset check, not a behaviour seam; remains |
| 5 | test_dashboard.py::Offline::test_the_index_favicon_version_is_the_placeholder | web/index.html text | asset check; remains |
| 6 | test_engine_exit_save.py::EveryEngine::test_each_engine_uses_the_helper | 5 engine mains + ik2_convs.hpp | remains for -b (engine side) |
| 7 | test_lone_in_main.py::SlotsThatDraft::test_the_engine_says_whether_its_slots_draft | generate.cpp | remains for -b |
| 8 | test_new_engines_ui.py::Hy4KvBytesToken::test_the_info_line_fills_the_field | hy4_main.cpp INFO format | remains for -b |
| 9 | test_new_engines_ui.py::LingPauseWords::test_the_words_of_the_ready_line_are_the_ones_ling_prints | ling_main.cu + ling_serve_wire.hpp | remains for -b (driver-side fake-engine behaviour tests exist beside it) |
| 10 | test_new_engines_ui.py::Ds4PauseWords::test_the_words_of_the_ready_line_are_the_ones_ds4_prints | ds4_main.cpp + ds4_serve_wire.hpp | remains for -b (same) |
| 11 | test_new_engines_ui.py::Mm3PauseWords::test_the_words_of_the_ready_line_are_the_ones_mm3_prints | mm3_main.cpp + mm3_serve_wire.hpp | remains for -b (same) |
| 12 | test_new_engines_ui.py::Page::test_the_engines_lines_are_the_ones_read_here | hy4_main.cpp + ik2_main.cu | remains for -b |
| 13 | test_new_engines_ui.py::Page::test_monitor_qfn_stats_and_context_facts | generate.cpp formats + Node behaviour | mixed: the Node half IS the behaviour test; the generate.cpp pins remain for -b |
| 14 | test_priority.py::test_the_three_engines_print_the_words_and_fields_the_driver_reads | mm3/hy4/ik2 mains | remains for -b |
| 15 | test_qfn_read_beats.py::test_the_engine_speaks_it | generate.cpp RHB format | remains for -b |
| 16 | test_qwen4_yield.py::test_the_engine_speaks_it | generate.cpp YIELDED | remains for -b |
| 17 | test_read_heartbeat.py::EngineSideContract::test_the_engine_prints_the_documented_fields | generate.cpp RHB formats | remains for -b |
| 18 | test_read_heartbeat.py::EngineSideContract::test_the_driver_keeps_the_heartbeat_per_reader | serve/qfn_engine.py source | CONVERTED: deleted - the behaviour test exists (DriverReadLive drives the real QfnEngine._rhb with fake lines: solo vs per-slot read_live) |
| 19 | test_read_heartbeat.py::EngineSideContract::test_the_server_marks_the_heartbeat_fields_on_the_live_view | serve/server.py + web/monitor.js source | CONVERTED: the server half deleted - LiveEverySecond drives the real Service.metrics() over fake RHB lines and asserts read_states + the row's read_stage/read_done/read_new/read_reused; the monitor.js half becomes a Node behaviour test (test_dashboard.py, renders MonitorPage over a reading row) |
| 20 | test_read_rate.py::ReadCountedQueueStaysAQueue::test_the_wrapped_slot_queue_takes_puts | server.py source (_ReadCounted) | CONVERTED (runs the real _admission_wait over a fake queue) |
| 21 | test_read_rate.py::OnReadTakesTheProvisionalFlag::test_on_read_lambda_signature | server.py source (the tls.on_read lambda) | CONVERTED (runs the real Service request path; the engine-side positional call lands prov/rms on the stat) |
| 22 | test_read_rate.py::RestoredConversationIsNotARead::test_no_resume_no_counting | server.py source (RESUME base) | CONVERTED (qfn_harness: the real driver over canned lines, no RESUME -> nothing counted until RDONE) |
| 23 | test_read_rate.py::test_qwen4_runtime_lines_count_their_read | behaviour (harness) + generate.cpp pins at its end | mixed: the behaviour half exists; the generate.cpp pins remain for -b |
| 24 | test_server.py::test_the_line_is_the_one_the_engine_prints | engines/qfn/src/core/layer.cpp | remains for -b |
| 25 | test_server.py::test_maya_ling_prints_the_pair_on_every_pp_line | ling_main.cu | remains for -b |
| 26 | test_turbo.py::ResidentSkip::test_the_engines_read_the_options_and_the_docs_name_them + test_a_dropped_expert_is_a_null_plan_entry_and_the_top_one_stays | ds4_kernels.cu, glm_fast.cu, glm_fast.hpp, docs | remains for -b (2 tests; the kernel rule runs on the GPU) |
| 54 | test_server.py::VisionRoomOnDemand::test_pictures_reserve_nothing_in_the_engine | src/ik2/ik2_main.cu (a negative pin: "IK2_VISION_GIB" must not be there) | remains for -b (fix pass, REVIEW F2 - the list missed it: engine side, its behaviour test needs the engine to run, P1 item 8; the test's own docstring notes the companion serve/server.py pin is gone and the class's start tests assert the vision process's exact argv and env) |
| 56 | test_conv_titles_ui.py::ConvTitleStyles::test_the_group_styles_carry_both_themes | serve/web/monitor.css + tokens.css text (selector / per-theme token counts) | remains (asset check - pass-2 fix, REVIEW N1: .css is outside the criterion's extensions, but listed here for -b's worklist completeness beside the comparable web-asset checks rows 3-5; no conversion owed) |

### tools/ (28)

| # | Test | Subject | Disposition |
|---|---|---|---|
| 27 | test_check_pre75.py::test_the_ik2_mailbox_guard_is_load_bearing | ik2_kernels.cu text fed to the check tool | the tool RUNS on the text (its job is scanning source); the fixture half is behaviour.  Remains as the tool's own test |
| 28 | test_direct_read.py::test_ling_sys_direct_reader_reads_exact_spans (was test_ling_sys_direct_reader_contract_present) | ling_sys.hpp class names | CONVERTED (fix pass, REVIEW F1: host-compiles a fixture TU against the real header and runs the real ling::sys::DirectGgufReader over a real file - exact spans, and the same exact bytes when the unbuffered descriptor is refused at open or mid-read) |
| 29 | test_ds4_prompt_skip.py::test_layer_split_eligibility | ds4_model.cu | hybrid - already behaviour (extracts the methods, host-compiles, runs) |
| 30 | test_ds4_prompt_skip.py::test_flow_starts_at_first_chunk_with_experts | ds4_model.cu | hybrid - already behaviour |
| 31 | test_ds4_ram_avail.py::test_arc_and_cgroup_limits | ds4_model.cu | hybrid - already behaviour |
| 32 | test_ds4_tp_uneven.py::test_splitb_and_split128 | ds4_model.cu | hybrid - already behaviour |
| 33 | test_ds4_tp_uneven.py::test_the_settings_are_documented_and_read_by_their_one_name | ds4_model.cu getenv + docs/SETTINGS.md | remains for -b (the rename-completeness lint family: gen_env_switch_table --check covers the names) |
| 34 | test_ds4_w4a8_switch.py::test_no_config_pins_the_switch_on | configs scan + saguaro.py launcher text | CONVERTED (pass-21 fix, REVIEW F1': runs the real start path - maya.read_json + the two renames server_command runs (saguaro.py:6855-6856) + SV.child_env (serve/server.py:12726's builder) over every repo config, the switch scrubbed from the shell env; the bare and MAYA_ spellings the text scan could not see are negative controls in the test, so it is not vacuous) |
| 35 | test_engine_env_names.py::EngineSources::test_no_bare_reads | every engine source | lint by design (the bare-name scan) - D-040 (ref/DECISIONS.md, Ken-signed 12-16) keeps it a lint; remains (a later behaviour test may add to it, never replace it) |
| 36 | test_engine_env_names.py::EngineSources::test_helper_has_no_fallback | saguaro_env.hpp text | CONVERTED (host-compiles a TU against the real header and runs it: the SAGUARO_ prefix read, no bare fallback) |
| 37 | test_setup_clangcl.py::CheckFlowFamilyResolution::test_qwen4_is_in_the_family_dict | saguaro.py source (getsource) | CONVERTED (runs the real --check flow with the PC check faked; asserts the family it resolves) |
| 38 | test_setup_clangcl.py::CheckFlowFamilyResolution::test_ling_and_mm3_are_in_the_family_dict | saguaro.py source (getsource) | CONVERTED (same run) |
| 39 | test_setup_hy4.py::test_the_flags_are_the_engines_own | hy4_main.cpp + hy4_model.cu flags | remains for -b (engine side) |
| 40 | test_setup_ik2.py::test_the_flags_are_the_engines_own | ik2_main.cu flags | remains for -b |
| 41 | test_setup_ik2.py::test_flags_the_engine_reads | ik2_metal_main.cpp flags | remains for -b |
| 42 | test_tuning_doc.py::test_flags_are_real | saguaro.py source (argparse regex) | CONVERTED (runs the real parser's --help and reads the flags off it) |
| 43 | test_update_cli.py::ServerStaleWarning::test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health (was test_server_py_prints_it_under_a_supervisor_and_says_it_in_health) | server.py wiring text | CONVERTED (fix pass, REVIEW F1: the real server starts - mock engine, no GPU, SAGUARO_SUPERVISOR set - over a stale-stamp fixture in build/ (gitignored, removed with the test): the start log carries the loud ENGINE STALE line and the loaded /health answers with the note; engine_stale_note itself was already behaviour-tested here and in test_update.py) |
| 44 | test_bench.py::EngineStartMatchesServer::test_bench_start_command_reads_the_servers_environment_function | maya_bench.py source (getsource) | CONVERTED (runs the real MB.start_command - a subprocess over the real serve.server functions - and compares its cmd/env with the server's own) |
| 45 | test_bench.py::OneCommandPerSide::test_compare_uses_this_builds_builder_not_the_others | saguaro.py bench_compare source (getsource) | CONVERTED (pass-17 fix, REVIEW F1': runs the real bench_compare over fakes - every session's command comes from this build's one builder, the other build's MB.start_command barred and never called) |
| 46 | test_bench.py::PlainBenchKeptConversations::test_the_plain_bench_wires_it_and_removes_the_folder | saguaro.py bench source (getsource) | CONVERTED (pass-17 fix, same: runs the real bench() plain - the throwaway folder is wired, carried by the session's command and removed with the run) |
| 47 | test_maya_bench_compare.py::test_compare_gives_every_session_a_fresh_folder | saguaro.py bench_compare source (getsource) | CONVERTED: deleted - the behaviour test exists and runs (tools/test_bench.py CompareFreshSessions drives the real bench_compare: every session its own fresh empty folder, the folders gone with the run) |
| 48 | qwen4/test_qwen4_tools.py::EngineRule::test_the_rule_is_the_engines | generate.cpp rule line | remains for -b (the mirror it protects is behaviour-tested beside it) |
| 49 | qwen4/test_restore_check.py::RestoreCheckPins::test_port_pins | restore_check.py's own source | CONVERTED (pass-21 fix, REVIEW F1': runs the real tool over the fake engine - the ram item's launch record in its own sessions-ram/ folder carries the new names (--layer-split auto, SAGUARO_NO_LARGEPAGES=1) and none of the old, the real parser refuses --split-gpus/--mtp, the deleted saves_check item runs nothing, --save-timeout rides along and the real --help carries the new flag and none of the old spellings; the sess_event=/ctx_source= and tokenizer.ggml.tokens presence checks have behavioural twins beside it - test_engine_line_regexes, test_chat_ids_from_the_model) |
| 50 | test_page_check.py::ViewMarker::test_pages_match_the_app | serve/web/*.js + app.js route() text | CONVERTED (fix pass, REVIEW F1: each PAGES entry's view component renders under Node with the real preact and the check's own view_drawn says the page drew its view, and the real app.js route() is driven over the PAGES addresses, asserting the view/dialog state each lands; the chromium RealPage test still covers it end to end where a browser exists) |
| 51 | test_crash_trace_page_parity.py::SharedHeader::test_the_header_is_the_qfn_handler_and_installs_the_five_signals | fatal_trace.hpp text | remains for -b (its sibling test_the_header_prints_a_stack_and_dies_by_the_signal IS the behaviour test - host-compiled and run) |
| 52 | test_crash_trace_page_parity.py::LineEngines (2 tests) + CrashPageRouting (4 tests) | engine mains / drivers / page text | remains for -b |
| 53 | test_repeatable_switches.py::test_every_switch_read_is_classified | engines/qfn/src scan | lint by design (the switch audit) - D-040 (ref/DECISIONS.md, Ken-signed 12-16) keeps it a lint; remains (a later behaviour test may add to it, never replace it) |
| 55 | card_tests/test_page_load.py::Panels::test_the_app_really_draws_the_three_panels (was test_markers_live_in_the_app) | chat-view.js + sidebar.js text | CONVERTED (fix pass, REVIEW F2 - the list missed it, and tools/card_tests/ is in item 2's scope: the real ChatPage and Sidebar render under Node and the check's own missing_panels finds all three panels - the chat box, the model line, the Models link - in what the app draws) |

Count: 56 numbered rows (28 serve/ + 28 tools/) carry 62 test methods counted literally - the 54
single-test rows carry one each, row 26 carries two, row 52 carries six (two LineEngines + four
CrashPageRouting).  Rows 54-55 were added by the fix pass (REVIEW F2); row 56 by the pass-2 fix (REVIEW
N1 - out-of-criterion CSS, listed for worklist completeness).  Pass-3 REVIEW N4 corrected here: the
tools/ header's 25 was stale against its 28 rows, and the earlier "55 rows / 57 methods" and "56 rows /
58 methods" counts carried row 52's six tests as two; the list itself is unchanged and complete.  Once
the hybrids (4, rows 29-32) and the lints by design (5, rows 3, 34, 35, 49, 53 - the set section 2
lists) are set aside, 53 pure source-text methods remain - the inventory against the plan's "~45"
estimate (converted rows count: they were source-text pins when listed); the excess over the estimate is
the engine-side family, row 52's six included.  The fix passes have since converted or deleted 17 of
the 53 (section 2 - rows 45-47 in the pass-17 fix), leaving 36: the engine-side family (remains for -b,
P1 item 8), row 27's tool-test and the asset checks (rows 4, 5, 56).  The pass-21 fix converted two of
the five lints by design (rows 34 and 49 - section 2): the lint set stands at three (rows 3, 35, 53),
none replaceable by a CPU-only run (section 2's why-not) and D-040 (ref/DECISIONS.md, Ken-signed
12-16) keeps these three as lints by design; the 53-method pure bucket is unchanged, the lints having
been set aside from it at the count above.

Not counted (checked and cleared): tests that read DATA files (configs, packs, fixtures, generated scripts,
CHANGELOG/VERSION, docs/*.md) or that run code and assert on its output (test_release_gate's generated-script
steps, test_qfn_build_sh's fake-python run, test_win_syntax_check, test_nightly, the setup tests' generated
files); tests that run the fake engines (fake_multi_engine.py and friends) are behaviour tests already.

## 2. What was converted (the first half that can run today)

Ten source-text tests were converted or deleted (each deletion only after its behaviour test was shown to
exist, per plan item 3), and one behaviour test was added; the fix pass below (REVIEW-RESULT) converts
four more, the pass-17 fix the three bench-orchestrator pins (rows 45-47), and the pass-21 fix the two lints
a run can replace (rows 34, 49).  Commits, in order:

1. `ea9287a376` - step 1: this list.
2. `03042be156` - serve/test_read_heartbeat.py: the two Python/JS source pins in EngineSideContract are gone.
   The driver pin over serve/qfn_engine.py was deleted because DriverReadLive (same file) already runs the real
   QfnEngine._rhb over fake RHB/BRP/BRA lines and asserts the per-reader read_live.  The server+page pin over
   serve/server.py and serve/web/monitor.js was deleted because LiveEverySecond (same file) already runs the real
   Service.metrics() over fake beats and asserts live.read_states and the row's read_stage/read_done/read_new/
   read_reused; the page's half became a real render: serve/test_dashboard.py gains
   PageLogic.test_a_reading_row_shows_its_staging_and_the_new_tokens, which renders MonitorPage under Node and
   asserts the Now card says "staging · " and that the old "cached · reading" sentence is gone from what the
   page draws.  (The review's F4: the first cut also claimed the row's done/new and read_states' Prefill-slot
   feeding, but asserted neither - a tautological fixture read stood in.  The fix pass made the test assert the
   row's rendered done/new figures and the Prefill slot's "–" off live.read_states, and the sentence says what
   runs.)
3. `0edc2aa44f` - serve/test_read_rate.py: the three inspect.getsource pins over serve/server.py now run the
   code.  ReadCountedQueueStaysAQueue runs the real QfnEngine._admission_wait (the pump-side puts land in the
   queue under the counting view, the read is counted through it, the real queue is back after the wait);
   OnReadTakesTheProvisionalFlag (now test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat) runs
   the real Service request path over a fake engine calling the installed hook with the QFN view's positional
   shape (the 4th argument lands as prov, the 5th as read_ms on the request's stat);
   RestoredConversationIsNotARead.test_no_resume_no_counting runs the real driver over canned lines
   (qfn_harness): no RESUME means the PP positions count nothing, RDONE's exact figures are the count.
4. `cc59285022` - tools/test_engine_env_names.py: EngineSources.test_helper_has_no_fallback now host-compiles a
   fixture TU against the real include/maya/platform/saguaro_env.hpp and runs it: the SAGUARO_ prefixed name
   answers, the bare name never does, an unset name answers nothing (the old pin's "exactly one getenv(" stood
   in for this).  The class's repo-wide bare-name scan (test_no_bare_reads) is a lint by design and stays.
5. `0286043169` - tools/test_setup_clangcl.py: CheckFlowFamilyResolution's two getsource pins over saguaro.py's
   --check flow now run the real main() with --check --model <name> and the PC check faked (no card probed):
   Qwen4 resolves to "qwen4", Ling-3.2-air to "ling", MiniMax-M3.1-Flash to "minimax", main() returns 0 and
   consults the PC check exactly once.  (SAGUARO_SH is set in the test so a system Python never re-execs
   through saguaro.sh.)
6. `f7c8d0b3f1` - tools/test_tuning_doc.py: test_flags_are_real no longer regexes saguaro.py's source; it runs
   `saguaro.py --help` as a subprocess and reads the options off the real parser (a superset of the old
   source-read set).  The dead FLAG_IN_CODE regex is gone.
7. `7438b14c9f` - tools/test_bench.py: test_bench_start_command_reads_the_servers_environment_function now runs
   the real maya_bench.start_command - its subprocess imports this build's serve.server - and asserts the
   command equals [exe, --serve] + SV.engine_args(cfg) and the environment equals SV.engine_environment(cfg,
   the cache beside the config file).

Fix pass (REVIEW-RESULT F1/F2/F3-F5; the commits are mapped in FIX-REPORT.md):

- Row 28 - tools/test_direct_read.py: test_ling_sys_direct_reader_contract_present (a pin over ling_sys.hpp's
  class/method names) became test_ling_sys_direct_reader_reads_exact_spans: a fixture TU host-compiled against
  the real headers (src/ling + src/ds4 + include) and run - the real ling::sys::DirectGgufReader over a real
  file returns the exact spans with O_DIRECT wanted, and the same exact bytes when the unbuffered descriptor is
  refused at open (open_direct_refused_for_test) or mid-read (force_direct_read_refusal_for_test): the
  open_direct / direct_is_refused / pread_full contract the old names stood in for.
  Tests: tools.test_direct_read 6 OK (CPU only, host compiler).
- Row 50 - tools/test_page_check.py: ViewMarker.test_pages_match_the_app no longer reads serve/web/*.js and
  app.js's text.  It renders each PAGES entry's view component under Node (the real module, the real preact -
  ChatPage, ModelsPage, MonitorPage, SettingsDialog) and puts the rendered markup through the check tool's own
  view_drawn: the page drew its view.  And it drives the real app.js route() over the PAGES addresses (the
  hashchange listener the app registers): #models/#monitor land S.view on the view, #settings opens the dialog,
  an empty hash pulls the view back to chat - the state each address has to land for the check to read the right
  view.  A renamed root class or a changed hash route still trips here; the chromium RealPage test in the same
  file covers it end to end where a browser exists.
  Tests: tools.test_page_check 13 OK (CPU only, Node 20; the mock-engine RealPage ran too).
- Row 55 (added by the fix pass, REVIEW F2) - tools/card_tests/test_page_load.py: Panels'
  test_markers_live_in_the_app (a pin over chat-view.js's and sidebar.js's text) became
  test_the_app_really_draws_the_three_panels: the real ChatPage (an empty chat: the greeting's ModelCard and
  its centred Composer) and the real Sidebar render under Node over the real preact, and the page-load check's
  own missing_panels finds all three panels - the chat box, the model line, the Models link - in what the app
  draws.  Row 54 (the ik2_main.cu negative pin) is engine-side and joins -b's worklist above.
  Tests: tools.card_tests.test_page_load 35 OK (1 skipped: the pre-existing sandboxed-browser RealStaticPage
  skip; CPU only, Node 20).
- Row 43 - tools/test_update_cli.py: ServerStaleWarning.test_server_py_prints_it_under_a_supervisor_and_says_it_in_health
  (a pin over serve/server.py's four wiring strings) became
  test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health: the real server starts - the mock
  engine, no GPU, SAGUARO_SUPERVISOR set - over a stale-stamp fixture (build/MAYA-BUILD.json, gitignored, saved
  and restored, removed with the test): the start log carries the loud "ENGINE STALE" line with the fixture's
  stamp, and the loaded /health answers with the note (the stamp, the --update command).  The wiring from
  engine_stale_note(ROOT, cfg) into both ends runs end to end.
  Tests: tools.test_update_cli 53 OK (CPU only).
- F3 - serve/test_read_rate.py: ReadCountedQueueStaysAQueue's converted test put its two lines into q0 BEFORE
  _admission_wait installed the counting view, so the view's put-forwarding - the property the old pin stood in
  for - never ran.  The pump is now a thread that puts through eng.slot_q[slot] WHILE the view stands (the
  generator's first advance installs it; the test says so), and the counting and the restoration assertions
  stand.  Tests: serve.test_read_rate 35 OK.
- F4 - serve/test_dashboard.py: the reading-row render test's `states` field read the fixture object, not the
  page (tautological).  It now asserts the row's rendered done/new figures ("staging · " + the page's own
  compact() of 1200 / 5600) and that the Prefill slot shows "–" off live.read_states (a mostly-staging read,
  with a prefill_tok_s to show); section 2's overstatement of the test is corrected above.
  Tests: serve.test_dashboard 103 OK.
- F5 - tools/test_engine_env_names.py: the env-helper conversion exercised DS4_READ_HELP only; the old pin's
  structural "exactly one getenv(" also caught a fallback added for ANY name.  The fixture TU now loops the
  guarantee over DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB and GLM_SPLIT (both families plus one name
  outside them): the prefixed name answers, the bare one never does, for each.
  Tests: tools.test_engine_env_names 8 OK.

Pass-17 fix (REVIEW-RESULT F1', rows 45-47; commit e883d34cbc):

- The bench-pipeline harness now exists, and rows 45-47 are converted with it.  tools/test_bench.py runs the
  REAL maya.bench() and maya.bench_compare() orchestrators (saguaro.py) end to end over fakes: MB.other_root
  (the other checkout's git worktree + cmake), MB.LearnedState, MB.run_session, MB.summarize, MB.commit_of
  (git), MB.wait_quiet (the quiet check - the card probe - answered "quiet"), S.gpus() (a fake card),
  the GPU locks (take/release/asked), the health probe (urlopen -> OSError), the tokenizer (sys.modules'
  strata_tokenizer), select_build_backend, installed_version and the SV child_env are faked; MB.start_command
  (the other build's own builder), MB.machine_quiet, S.amd_gpus()/S.intel_gpus() and every real
  subprocess.run / subprocess.Popen / os.system call are BARRED with an AssertionError, so a mock the list
  misses fails loudly on this box instead of probing it.  The mock list is checked against the code, not
  memory: scratch/check_bench_calls.py (ast) lists every call inside bench() / bench_compare() / bench_text /
  bench_json / bench_start_command / bench_prompt_text and each entry is mocked, barred or shown pure (the
  card-probing paths - MB.wait_quiet/machine_quiet, S.gpus family, serve.qfn_engine's drafting card class -
  are the mocked/barred/seeded ones).  maya.bench_start_command is WRAPPED, the real one underneath (it is
  pure argument/path building - the tests above run it as it is - and every call is recorded with the state of
  its session folder while the run stands), with serve.qfn_engine's card-class cache seeded ("other", what an
  unknown card answers) so the builder's drafting suggestion never asks the cards.
- Row 45 - OneCommandPerSide.test_compare_uses_this_builds_builder_not_the_others (was a getsource pin over
  maya.bench_compare) now runs the real bench_compare, 2 rounds: all four sessions' commands come from THIS
  build's one builder - the mapped exe per side, the same arguments but for the exe and the session's own
  throwaway folder - MB.start_command barred and never called, one run_session per session.
- Row 46 - PlainBenchKeptConversations.test_the_plain_bench_wires_it_and_removes_the_folder (was a getsource
  pin over maya.bench) now runs the real bench() as a plain run: the one session's command carries the
  throwaway BENCH_CONV_DIR folder (existed, empty, while the run stood), the folder is gone after the run,
  saguaro-bench.txt and the result line are written, ret 0.
- Row 47 - new CompareFreshSessions.test_every_compare_session_gets_its_own_fresh_folder_and_they_go_with_
  the_run: the real bench_compare gives every session its own fresh empty folder (r1-this / r1-other /
  r2-this / r2-other, none shared, none reused), the folders go with the run, 2x2 sessions from side_start's
  own starts (no fixed per-side start).  Row 47's pin in tools/test_maya_bench_compare.py is DELETED with
  this test in place (plan item 3); that module was NOT run - it is not among section 3's eleven named
  modules - the deletion is a pure removal of one self-contained test method and its now-unused
  "import saguaro as maya", verified by ast.parse and grep (no other use of maya in the file).
   Tests: tools.test_bench 81 OK (was 80: two pins converted in place, one test added).

Pass-21 fix (REVIEW-RESULT pass-19 F1', rows 34 and 49 - the two lints a run CAN replace; commits 9cf78a407e
and 99af28cdf8):

- Row 34 - tools/test_ds4_w4a8_switch.py: test_no_config_pins_the_switch_on no longer text-scans configs/*.json
  + root *.json + saguaro.py for the switch name.  It runs the real start path over every config in the repo:
  maya.read_json, the two renames server_command runs (migrate_env_names, then migrate_engine_env_names,
  saguaro.py:6855-6856), and SV.child_env - the engine environment serve/server.py:12726 starts the
  line-protocol engines (DeepSeek's among them) with - with SAGUARO_DS4_MXFP4_WMMA_FP8 scrubbed from the
  shell's env (mock.patch.dict): no config may put the switch in the engine's environment.  Strictly stronger
  than the scan: a config carrying the OLD spelling (DS4_MXFP4_WMMA_FP8 or MAYA_DS4_MXFP4_WMMA_FP8) is
  rewritten to SAGUARO_DS4_MXFP4_WMMA_FP8 on its way to the engine - the text scan never saw those - and the
  test carries both synthetic pins as negative controls, so it is not vacuous.  The launcher half needs no
  text pin: on this path the launcher adds no env of its own (the renames are saguaro.py's, the merge is
  serve's).  QE.child_env deliberately not run: ordered_gpus may probe the cards for a multi-GPU layer split;
  SV.child_env is the pure-config builder on the DeepSeek engine's own start path.
- Row 49 - tools/qwen4/test_restore_check.py: RestoreCheckPins.test_port_pins (the rename-residue scan of
  restore_check.py's own source) is deleted with RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_
  refuses_the_old in place (plan item 3).  It runs the REAL tool over the fake engine, which records every
  launch's argv and env: --items ram --save-timeout 30 runs green, the ram item's engine lands in its own
  sessions-ram/ folder (--session-dir .../sessions-ram), the launch record carries the new names
  (--layer-split auto in argv, SAGUARO_NO_LARGEPAGES=1 in env) and none of the old (no --split-gpus / --mtp
  in argv, no SAGUARO_Q36* in env); the real parser refuses --split-gpus and --mtp (SystemExit 2); the
  deleted saves_check item runs nothing (--items saves_check: no verdict, ret 1); --save-timeout rides along
  and the real --help carries the new flag and none of the old flags / the deleted item's wording / the old
  descriptions.  The pin's sess_event= / ctx_source= and tokenizer.ggml.tokens presence checks have
  behavioural twins beside it (test_engine_line_regexes runs the real regexes over the engine's exact lines,
  test_chat_ids_from_the_model runs the real rc.Chat over a real GGUF) and the run's "PASS ram" needs the
  ctx_source= attribution; what only the scan caught - an old spelling in source text no code path reads -
  is the rename lint machinery's (P1 items 9/11) home, noted in the test.
  Both modules are NOT among section 3's eleven named modules, so neither was run (the pass-17 precedent:
  tools.test_maya_bench_compare); each conversion's logic was run on this box first from scratch/
  (verify_row34.py: all five repo configs clean, both negative controls caught; verify_row49.py: the real
  tool ran green over the fake engine, all four parts asserted - CPU only, nvidia-smi never ran) and the
  edits re-verified by ast.parse.

What did NOT convert, and why (all listed "remains for -b" above):

- The engine-side C++/CUDA pins (generate.cpp, the engine mains, the kernels, the wire headers - rows 1, 2,
  6..17, 23..26, 33, 39..41, 48, 51, 52, and row 54's negative ik2_main.cu pin): their behaviour test needs the
  engine to RUN.  That is P1 item 8's
  gpu::fake / models/fake / saguaro-fake (or, per pin, a host-compile extraction harness in the style of
  test_ds4_prompt_skip's).  None of them can become a CPU-only behaviour test today, and per plan item 3 none
  was deleted.
- The bench-orchestrator getsource pins (rows 45..47): CONVERTED in the pass-17 fix (section 2 above) -
  the bench-pipeline harness runs the real bench() / bench_compare() over fakes with every card-, build- and
  subprocess-touching path mocked or barred.  The pieces they pin were already behaviour-tested beside them
  (bench_start_command itself, throwaway_conversations, the one-command-per-side pair).
- The lints by design that remain (rows 3, 35, 53 - rows 34 and 49 CONVERTED in the pass-21 fix above;
  D-040, ref/DECISIONS.md, Ken-signed 12-16, keeps these three as lints by design):
  repo-wide source scans whose subject IS source text and whose code path cannot run on this box:
  - row 3, test_dashboard.py::Offline::test_nothing_loaded_from_the_network: the subject is serve/web's
    html/css/svg/webmanifest references - the only thing that RUNS them is a browser.  This box has no
    playwright and its chromium sandbox is environment-dependent (the existing RealStaticPage test skips
    when the browser cannot reach a local server), so a browser-based replacement would not run here today;
    the JS runtime half IS Node-runnable, but the static half has no runner, and plan item 3 forbids
    deleting the scan until a behaviour test covering the whole guarantee exists.  Replacing a deterministic
    scan with a skip-prone browser test would also trade coverage for coverage.
  - row 35, test_engine_env_names.py::EngineSources::test_no_bare_reads and row 53,
    test_repeatable_switches.py::test_every_switch_read_is_classified: the subjects are the C/C++/CUDA
    engine sources (src/ + include/ + tests/ for row 35; engines/qfn/src - 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh
    and the rest includes, re-counted this pass - no Python in it - for row 53).  A behaviour test would
    need the engine to RUN: GPU work, P1 item 8's gpu::fake / models/fake / saguaro-fake, barred on this
    box.  No host-compile extraction harness reaches them: row 35's guarantee is a universal negative over
    every file (extracting and running one function proves nothing about the others' getenv calls), and
    row 53's audit enumerates getenv literals across the whole tree.  D-040 (ref/DECISIONS.md,
    Ken-signed 12-16) settles their status: the three stay LINTS BY DESIGN, kept unchanged and labelled
    as such in the inventory; a later behaviour test may add to them, never replace them.
- The hybrids (rows 29..32) and the host-compiled crash-trace test (row 51's sibling): already behaviour tests
  - they extract C++ text, host-compile it with the host C++ compiler and RUN it.  Left as they are.

@rule tags: this tree carries none yet (P0 item 1 - "@rule tags on existing tests" - has not landed: no
@rule markers, no spec.lock, no tools/spec/trace.py anywhere in the tree).  "Each converted test keeps its
@rule tag" is therefore vacuous here; every converted test keeps its class and method docstrings, and each
conversion carries a "(was a pin over ...; P1 item 7: it runs ...)" note so the rule history stays readable.

## 3. Tests run and results

All CPU only, one module at a time, with /opt/llm/saguaro/.venv/bin/python (the sanctioned venv).  No GPU, no
CUDA/HIP binary, no engine, no nvidia-smi was run; the Node 20 page tests are CPU only.

| Module | Result |
|---|---|
| serve.test_read_heartbeat | 17 tests OK (was 19: the two source pins deleted) |
| serve.test_dashboard | 103 tests OK (incl. the new Node render test) |
| serve.test_read_rate | 35 tests OK (incl. the three converted tests) |
| tools.test_engine_env_names | 8 tests OK (incl. the host-compiled helper test; fix pass: the env-helper fixture now loops five names) |
| tools.test_setup_clangcl | 29 tests OK (incl. the two --check flow runs) |
| tools.test_tuning_doc | 3 tests OK |
| tools.test_bench | 81 tests OK (pass-17 fix: the two orchestrator pins converted in place, CompareFreshSessions added - runs the real bench()/bench_compare() over fakes) |
| tools.test_direct_read | 6 tests OK (fix pass: incl. the host-compiled DirectGgufReader test) |
| tools.test_page_check | 13 tests OK (fix pass: incl. the Node render + route test; the mock-engine RealPage ran) |
| tools.card_tests.test_page_load | 35 tests OK (fix pass: incl. the Node render panels test; 1 pre-existing sandboxed-browser skip) |
| tools.test_update_cli | 53 tests OK (fix pass: incl. the started-server stale-warning test) |

The pass-21 fix's two conversions live in modules that are NOT among the eleven above
(tools/test_ds4_w4a8_switch.py, tools/qwen4/test_restore_check.py), so neither module was run (the rule:
only the named modules are run, one at a time; the pass-17 precedent: tools.test_maya_bench_compare was not
run either) - each conversion's logic was run on this box first from scratch/verify_row34.py (the real start
path - read_json + the two renames + SV.child_env - over every repo config, both negative controls caught)
and scratch/verify_row49.py (the real restore_check tool over the fake engine, all four parts asserted;
nvidia-smi never ran - run_tool patches rc.subprocess.run to fail), both CPU only; the edits were re-verified
by ast.parse (the untouched methods stand, the converted ones parse clean).

Scratch work (the --check flow experiments, the --help flag-set comparison) lived under scratch/ and is
gitignored; nothing outside the worktree was read, listed or written.

## 4. Rules checked

- Plan item 1 (list every source-text test, expect ~45): done - section 1, 56 rows / 62 test methods
  counted literally, 53 pure source-text methods once the hybrids (4) and the lints by design (5) are set
  aside (pass-3 REVIEW N4: row 52's six counted literally, the tools/ header's stale 25 corrected to 28).
- Plan item 2 (convert the first half, the serve/ and tools/ ones, into behaviour tests that run the code with
  fakes; keep @rule tags): done for every serve/ and tools/ test that can run today without an engine -
  section 2, including the three bench-orchestrator pins (rows 45-47, converted in the pass-17 fix over the
  bench-pipeline harness: the real bench() / bench_compare() run end to end with every card-, build- and
  subprocess-touching path mocked or barred) and the two lints a run can replace (rows 34, 49, converted in
  the pass-21 fix: the real start path over every repo config; the real restore_check tool over the fake
  engine).  The @rule tag mechanism does not exist in this tree yet (P0
  item 1 not landed), so there were no tags to keep; docstrings and conversion notes carry the history
  instead.
- Plan item 3 (delete a source-text test only when its behaviour test exists): honoured - the deletions
  (test_read_heartbeat's driver and server pins; row 47's pin in test_maya_bench_compare.py; row 49's
  test_port_pins - its converted test stands in the same module's RestoreCheckFlow) each name the behaviour
  test that covers them, in the same file or the one added here; row 34's pin was converted in place (its
  method name stands); every other source-text test is untouched.
- Plan item 4 (this REPORT): sections 1-6.
- No test was weakened (migration risk R10): every conversion runs strictly more code than the pin it replaces
  (the real driver / request path / parser / header / start command, over fakes where a card or an engine
  would otherwise be needed).
- No GPU: nothing built with CUDA/HIP, no engine run, no nvidia-smi; the host C++ compiler was used only for
  the two CPU-only fixture TUs (the env header and, pre-existing, the crash-trace smoke).  The pass-17 bench
  harness bars every real subprocess.run / subprocess.Popen / os.system call (AssertionError), so no card
  probe can run even if a mock were missed - and the mock list was ast-checked against the code
  (scratch/check_bench_calls.py).

## 5. GPU tests owed to the manager

None from this job: it adds no GPU test and runs none.  The engine-side pins listed "remains for -b" are the
ones that need a runnable engine (P1 item 8's gpu::fake / models/fake / saguaro-fake) or a card; they are not
runnable CPU-only today and were not touched.

## 6. Open questions

1. -b's shape for the engine-side pins: per pin, either a host-compile extraction harness (test_ds4_prompt_skip's
   style - works for pure logic like the wire classifiers and the exit-save helper) or deletion once P1 item 8's
   saguaro-fake can run the engine's protocol lines end to end.  The READY-word and RHB/YIELDED pins are the
   ones saguaro-fake would cover first (their driver-side fakes already exist).
2. RESOLVED by D-040 (ref/DECISIONS.md, Ken-signed 12-16): the three lints by design that remain (rows
   3, 35, 53 - test_nothing_loaded_from_the_network, test_no_bare_reads, test_every_switch_read_is_
   classified; rows 34 and 49 were CONVERTED in the pass-21 fix, section 2) stay as lints by design, not
   converted to behaviour tests - each is a universal property over every file that no run can prove.
   Kept unchanged and labelled lint-by-design in the inventory; a later behaviour test may add to them,
   never replace them.  No open question remains on this item.
3. The three bench-orchestrator pins (rows 45..47): DONE in the pass-17 fix - the bench-pipeline harness
   exists (tools/test_bench.py: the real bench() / bench_compare() over fakes, every card-, build- and
   subprocess-touching path mocked or barred, the mock list ast-checked against the code).  If the harness
   grows, it must keep every card-touching path mocked or barred before any run on a card-serving box.
4. Row 43 (the server's engine-stale wiring): DONE in the fix pass - the started-server harness over a
   stale-stamp fixture is test_update_cli.py's test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health.
5. This tree has no @rule tags and no spec.lock yet (P0 item 1).  When they land, the converted tests should be
   tagged with the rules they prove (the read-heartbeat / read-rate rules, the env-name rename rule, the
   --check family rule, the bench one-command rule, the tuning-doc rule).