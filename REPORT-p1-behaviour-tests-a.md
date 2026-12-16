# REPORT-p1-behaviour-tests-a - 1.4 P1 item 7, first half

Plan: ./PLAN-p1-behaviour-tests-a.md (ref/PLAN-migration.md P1 item 7: "The ~45 source-text tests become
behaviour tests (M x2)").  This job: list every test that asserts on SOURCE TEXT instead of running code,
convert the first half (the serve/ and tools/ ones that can run today), delete a source-text test only once its
behaviour test exists.  No GPU was used: nothing here builds or runs a CUDA/HIP binary, no engine, no nvidia-smi.

## 1. The full list (every test that asserts on source text)

Criterion: a test whose assertion reads the TEXT of a source file (.py/.cpp/.cu/.hpp/.js) and checks substrings /
regexes over it, instead of running the code.  Counted as source-text tests; "hybrid" = already a behaviour test
(it extracts a function's text, host-compiles it with the host C++ compiler and RUNS it - CPU only, no GPU);
"lint" = a repository-wide source scan that is a lint by design (P1 items 9/11 add the lint machinery).

### serve/ (26)

| # | Test | Subject | Disposition |
|---|---|---|---|
| 1 | test_batch_admit_fallback.py::EngineSpeaksIt::test_the_engine_speaks_it | generate.cpp error strings | remains for -b (engine side; needs the engine to run - P1 item 8 gpu::fake) |
| 2 | test_dashboard.py::QfnStatsToMonitor::test_the_lines_are_the_formats_the_engine_prints | generate.cpp printf formats | remains for -b (same) |
| 3 | test_dashboard.py::Offline::test_nothing_loaded_from_the_network | scans serve/web/*.{js,css,html,svg} | lint by design; remains (a lint, not convertible) |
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

### tools/ (24)

| # | Test | Subject | Disposition |
|---|---|---|---|
| 27 | test_check_pre75.py::test_the_ik2_mailbox_guard_is_load_bearing | ik2_kernels.cu text fed to the check tool | the tool RUNS on the text (its job is scanning source); the fixture half is behaviour.  Remains as the tool's own test |
| 28 | test_direct_read.py::test_ling_sys_direct_reader_contract_present | ling_sys.hpp class names | remains for -b (a host-compile harness for the header is the conversion) |
| 29 | test_ds4_prompt_skip.py::test_layer_split_eligibility | ds4_model.cu | hybrid - already behaviour (extracts the methods, host-compiles, runs) |
| 30 | test_ds4_prompt_skip.py::test_flow_starts_at_first_chunk_with_experts | ds4_model.cu | hybrid - already behaviour |
| 31 | test_ds4_ram_avail.py::test_arc_and_cgroup_limits | ds4_model.cu | hybrid - already behaviour |
| 32 | test_ds4_tp_uneven.py::test_splitb_and_split128 | ds4_model.cu | hybrid - already behaviour |
| 33 | test_ds4_tp_uneven.py::test_the_settings_are_documented_and_read_by_their_one_name | ds4_model.cu getenv + docs/SETTINGS.md | remains for -b (the rename-completeness lint family: gen_env_switch_table --check covers the names) |
| 34 | test_ds4_w4a8_switch.py::test_no_config_pins_the_switch_on | configs scan + saguaro.py launcher text | remains (the scan half is a repo audit; the launcher pin goes with it) |
| 35 | test_engine_env_names.py::EngineSources::test_no_bare_reads | every engine source | lint by design (the bare-name scan); remains until the P1 lints land |
| 36 | test_engine_env_names.py::EngineSources::test_helper_has_no_fallback | saguaro_env.hpp text | CONVERTED (host-compiles a TU against the real header and runs it: the SAGUARO_ prefix read, no bare fallback) |
| 37 | test_setup_clangcl.py::CheckFlowFamilyResolution::test_qwen4_is_in_the_family_dict | saguaro.py source (getsource) | CONVERTED (runs the real --check flow with the PC check faked; asserts the family it resolves) |
| 38 | test_setup_clangcl.py::CheckFlowFamilyResolution::test_ling_and_mm3_are_in_the_family_dict | saguaro.py source (getsource) | CONVERTED (same run) |
| 39 | test_setup_hy4.py::test_the_flags_are_the_engines_own | hy4_main.cpp + hy4_model.cu flags | remains for -b (engine side) |
| 40 | test_setup_ik2.py::test_the_flags_are_the_engines_own | ik2_main.cu flags | remains for -b |
| 41 | test_setup_ik2.py::test_flags_the_engine_reads | ik2_metal_main.cpp flags | remains for -b |
| 42 | test_tuning_doc.py::test_flags_are_real | saguaro.py source (argparse regex) | CONVERTED (runs the real parser's --help and reads the flags off it) |
| 43 | test_update_cli.py::ServerStaleWarning::test_server_py_prints_it_under_a_supervisor_and_says_it_in_health | server.py wiring text | remains for -b (the wiring stands in serve()'s start sequence; the behaviour test needs a started server over a stale-stamp fixture - engine_stale_note itself is behaviour-tested here and in test_update.py) |
| 44 | test_bench.py::EngineStartMatchesServer::test_bench_start_command_reads_the_servers_environment_function | maya_bench.py source (getsource) | CONVERTED (runs the real MB.start_command - a subprocess over the real serve.server functions - and compares its cmd/env with the server's own) |
| 45 | test_bench.py::OneCommandPerSide::test_compare_uses_this_builds_builder_not_the_others | saguaro.py bench_compare source (getsource) | remains for -b (orchestrator wiring; needs a bench-pipeline harness) |
| 46 | test_bench.py::PlainBenchKeptConversations::test_the_plain_bench_wires_it_and_removes_the_folder | saguaro.py bench source (getsource) | remains for -b (same) |
| 47 | test_maya_bench_compare.py::test_compare_gives_every_session_a_fresh_folder | saguaro.py bench_compare source (getsource) | remains for -b (same) |
| 48 | qwen4/test_qwen4_tools.py::EngineRule::test_the_rule_is_the_engines | generate.cpp rule line | remains for -b (the mirror it protects is behaviour-tested beside it) |
| 49 | qwen4/test_restore_check.py::RestoreCheckPins::test_port_pins | restore_check.py's own source | lint by design (a rename-residue scan of the tool); remains |
| 50 | test_page_check.py::ViewMarker::test_pages_match_the_app | serve/web/*.js + app.js route() text | remains for -b (the Node render harness is the conversion; the chromium RealPage test covers it where a browser exists) |
| 51 | test_crash_trace_page_parity.py::SharedHeader::test_the_header_is_the_qfn_handler_and_installs_the_five_signals | fatal_trace.hpp text | remains for -b (its sibling test_the_header_prints_a_stack_and_dies_by_the_signal IS the behaviour test - host-compiled and run) |
| 52 | test_crash_trace_page_parity.py::LineEngines (2 tests) + CrashPageRouting (4 tests) | engine mains / drivers / page text | remains for -b |
| 53 | test_repeatable_switches.py::test_every_switch_read_is_classified | engines/qfn/src scan | lint by design (the switch audit); remains |

Count: 53 numbered rows = 55 test methods (row 26 carries two, row 52 carries six), within the plan's "~45"
estimate once the hybrids (4) and the lints (6) are set aside: 45 pure source-text tests.

Not counted (checked and cleared): tests that read DATA files (configs, packs, fixtures, generated scripts,
CHANGELOG/VERSION, docs/*.md) or that run code and assert on its output (test_release_gate's generated-script
steps, test_qfn_build_sh's fake-python run, test_win_syntax_check, test_nightly, the setup tests' generated
files); tests that run the fake engines (fake_multi_engine.py and friends) are behaviour tests already.

## 2. What was converted (the first half that can run today)

(filled in below as the conversions land)

## 3. Tests run and results

(filled in at the end)

## 4. Rules checked

(filled in at the end)

## 5. GPU tests owed to the manager

None from this job: it adds no GPU test and runs none.  The engine-side pins listed "remains for -b" are the
ones that need a runnable engine (P1 item 8's gpu::fake / models/fake / saguaro-fake) or a card; they are not
runnable CPU-only today and were not touched.

## 6. Open questions

(filled in at the end)