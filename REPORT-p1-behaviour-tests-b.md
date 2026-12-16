# REPORT-p1-behaviour-tests-b.md

P1 item 7, second half (./ref/PLAN-migration.md P1; ./PLAN-p1-behaviour-tests-b.md): take the source-text
tests that saguaro/q1-p1-behaviour-tests-a's REPORT lists as "remains for -b" - the engines/ and setup ones -
convert each into a behaviour test, and report converted / remaining.  No GPU was used for any of this work
(see "Rules checked" and "No GPU" below).

**Method.**  The conversions run the engines' own code on the host.  `tools/engine_lines.py` (added in step 1)
is a small harness: it extracts the engine's own statement - a printf, a classification expression, a small
function - from that C++/CUDA source by anchor, wraps it in a small fixture that stubs only the statement's
inputs, compiles it with the host C++ compiler (`c++`/`g++`, never `nvcc`/`hipcc`), runs it, and asserts the
exact line or figure the engine prints.  This is the extract-by-anchor pattern of
`tools/test_ds4_prompt_skip.py`.  This tree carries no `@rule` tags yet (P0 item 1 has not landed), so each
converted test keeps its rule's history in its docstring in place of a tag.

A pin whose behaviour can only be seen with the engine RUNNING - its serve loop, its protocol lines end to end -
cannot convert today: P1 item 8's `gpu::fake` / `models/fake` / `saguaro-fake` is not in this tree.  Those
remain, listed below with per-row reasons.

**Result.**  13 of the 29 "remains for -b" rows are converted (steps 1-11, one commit each); the other 16
remain, each with a reason.  All 12 touched test modules pass on CPU.  No test was deleted (item 3: a
source-text test is deleted only when its behaviour test exists - the conversions are in-place, the same test
id now runs behaviour instead of reading text, and every remaining row's pin is left in place).

## Converted

| Row | Test (was a source-text pin over) | Now runs (the engine's own code) | Step |
|----|----------------------------------|----------------------------------|------|
| 16 | serve/test_qwen4_yield.py::Qwen4GivesWay::test_the_engine_speaks_it (generate.cpp YIELDED) | generate.cpp's BYIELD classification loop and its `YIELDED %d %lld` printf | 1 |
| 23 | serve/test_read_rate.py::PerRequestEngineStats::test_qwen4_runtime_lines_count_their_read (the generate.cpp pins at its end) | generate.cpp's PP and RDONE printf statements | 2 |
| 17 | serve/test_read_heartbeat.py::EngineSideContract::test_the_engine_prints_the_documented_fields (generate.cpp RHB formats) | the solo `rhb_print` lambda (incl. its ~230 ms per-reader gate), the batch RHB printf and the BRP printf | 3 |
| 15 | serve/test_qfn_read_beats.py::Qwen4LiveReadRate::test_the_engine_speaks_it (generate.cpp RHB format) | the batch RHB printf | 4 |
| 1  | serve/test_batch_admit_fallback.py::EngineSpeaksIt::test_the_engine_speaks_it (generate.cpp error strings) | the refusal classification and the BADM line | 5 |
| 7  | serve/test_lone_in_main.py::SlotsThatDraft::test_the_engine_says_whether_its_slots_draft (generate.cpp) | the `" slot_drafts="` expression | 5 |
| 48 | tools/qwen4/test_qwen4_tools.py::EngineRule::test_the_rule_is_the_engines (generate.cpp rule line) | generate.cpp's native-pack condition | 6 |
| 24 | serve/test_server.py::ExpertRamGiveback::test_the_line_is_the_one_the_engine_prints (layer.cpp) | `host_make_room` from engines/qfn/src/core/layer.cpp | 7 |
| 25 | serve/test_server.py::MayaOwnReadFields::test_maya_ling_prints_the_pair_on_every_pp_line (ling_main.cu) | ling's three PP statements | 7 |
| 8  | serve/test_new_engines_ui.py::Hy4KvBytesToken::test_the_info_line_fills_the_field (hy4_main.cpp INFO format) | hy4_main.cpp's INFO printf | 8 |
| 39 | tools/test_setup_hy4.py::Fit::test_the_flags_are_the_engines_own (hy4_main.cpp + hy4_model.cu flags) | hy4's real parser (the real hy4_model.hpp Options + parse_list + decls + loop) and its `SAGUARO_HY4_HOT` getenv line | 9 |
| 41 | tools/test_setup_ik2.py::Metal::test_flags_the_engine_reads (ik2_metal_main.cpp flags) | ik2_metal_main.cpp's parser (its `usage()` stubbed) | 10 |
| 51 | tools/test_crash_trace_page_parity.py::SharedHeader::test_the_header_is_the_qfn_handler_and_installs_the_five_signals (fatal_trace.hpp text) | the real fatal_trace.hpp handler, host-compiled and run for each of the five signals (SIGSEGV/SIGBUS/SIGABRT/SIGFPE/SIGILL): each prints the `saguaro: FATAL signal <n> - stack` line and the process then dies by that signal | 11 |

Modules touched - all pass on CPU, each run as its own `python -m unittest`: serve.test_qwen4_yield,
serve.test_read_rate, serve.test_read_heartbeat, serve.test_qfn_read_beats, serve.test_batch_admit_fallback,
serve.test_lone_in_main, tools.qwen4.test_qwen4_tools, serve.test_server, serve.test_new_engines_ui,
tools.test_setup_hy4, tools.test_setup_ik2, tools.test_crash_trace_page_parity.

## Remaining

Still source-text pins, with per-row reasons.  None deleted.  (16 rows.)

**Awaiting P1 item 8's fake engine (saguaro-fake) - the behaviour needs an engine main to run:**

- Row 2 - serve/test_dashboard.py::QfnStatsToMonitor::test_the_lines_are_the_formats_the_engine_prints
  (generate.cpp printf formats).  The stats/monitor lines are built deep in generate.cpp's serve loop over live
  engine state (~7-25 printf args, `strata::*`, globals); a host fixture cannot stub enough to run them.
- Rows 9, 10, 11 - serve/test_new_engines_ui.py::{LingPauseWords,Ds4PauseWords,Mm3PauseWords}::
  test_the_words_of_the_ready_line_are_the_ones_{ling,ds4,mm3}_prints (the engine mains + *_serve_wire.hpp).
  The READY line is assembled in each engine's main (its usage text, the `deepest_prefix_snap` counts, the
  fatal_trace install order); the wire-header parsing half is already behaviour-tested beside it
  (tests/ds4_serve_wire_test.cpp, tests/mm3_serve_wire_test.cpp, ling_unit_test.cpp part 9), so what remains is
  the main-wiring half.
- Row 12 - serve/test_new_engines_ui.py::Page::test_the_engines_lines_are_the_ones_read_here
  (hy4_main.cpp + ik2_main.cu).
- Row 13 - serve/test_new_engines_ui.py::Page::test_monitor_qfn_stats_and_context_facts.  Mixed row: the Node
  half IS the behaviour test (it renders MonitorPage); the generate.cpp format pins remain.
- Row 14 - serve/test_priority.py::test_the_three_engines_print_the_words_and_fields_the_driver_reads
  (the mm3/hy4/ik2 mains).
- Row 52 - tools/test_crash_trace_page_parity.py::LineEngines (2 tests: every engine main installs the trace at
  the top of main; QFN keeps its own copy of the handler).  Each engine main installs the trace structurally at
  the top of `main()`, and the mains are engine files that cannot host-compile.  (The row's CrashPageRouting
  half - 4 tests - is already behaviour tests; -a's note listing them as source-text is stale.)

**Runs on the GPU (not convertible CPU-only):**

- Row 26 - serve/test_turbo.py::ResidentSkip (2 tests: test_the_engines_read_the_options_and_the_docs_name_them,
  test_a_dropped_expert_is_a_null_plan_entry_and_the_top_one_stays).  The resident-skip / dropped-expert kernel
  rule runs on the GPU.

**Lint family (name-presence / rename-completeness; no runnable behaviour):**

- Row 33 - tools/test_ds4_tp_uneven.py::test_the_settings_are_documented_and_read_by_their_one_name.
  Rename-completeness lint; `tools/gen_env_switch_table.py --check` already covers the names.  Worth a look:
  src/ds4/ds4_model.cu:4799-4800 reads `SAGUARO_DS4_TP_GGUF_UNEVEN` twice in a row (the fallback re-reads the
  same name, so it is a no-op) - a likely rename leftover.
- Row 40 - tools/test_setup_ik2.py::test_the_flags_are_the_engines_own.  A source-text pin over the CUDA
  ik2_main.cu: for each flag a layout writes it asserts the parser comparison `a == "flag"` is present, and for
  each env key (the layout's own, plus SAGUARO_IK2_WARM / SAGUARO_IK2_KV) that the key's name appears in the
  source.  Unlike row 41's Metal main (host C++, converted at step 10), ik2's non-Metal parser lives in the CUDA
  ik2_main.cu with no host-clean boundary to extract, so a CPU-only host-compile-and-run conversion is not
  available; and the env-key half checks the name's presence in the source, not that the engine reads the key.

**Needs the engine to run (helper-usage / negative pin):**

- Row 6 - tools/test_engine_exit_save.py::EveryEngine::test_each_engine_uses_the_helper.  The exit_save helper
  (include/maya/program/exit_save.hpp) is host-only and already behaviour-tested by tests/exit_save_test.cpp;
  "each of the 5 mains uses it" is a structural assertion over the engine mains.
- Row 54 - serve/test_server.py::VisionRoomOnDemand::test_pictures_reserve_nothing_in_the_engine.  A negative
  pin ("IK2_VISION_GIB" must NOT be in ik2_main.cu); absence has no runnable behaviour without the engine.

**Outside this plan's scope (bench orchestrator, not engines/setup; needs a bench-pipeline harness):**

- Rows 45, 46, 47 - tools/test_bench.py::OneCommandPerSide::test_compare_uses_this_builds_builder_not_the_others,
  tools/test_bench.py::PlainBenchKeptConversations::test_the_plain_bench_wires_it_and_removes_the_folder,
  tools/test_maya_bench_compare.py::test_compare_gives_every_session_a_fresh_folder.  These are getsource pins
  over saguaro.py's bench orchestrator; a behaviour test would need the bench pipeline to run.  This plan covers
  "the engines/ and setup ones", so these are left for a manager decision (-a likewise listed them for -b with no
  conversion path).

**Not conversion targets (per -a's dispositions; untouched):**  the lint-by-design and asset-check rows
(3, 4, 5, 34, 35, 49, 53, 56) and the hybrid-already-behaviour rows (27, 29-32).

## Rules checked

- **No GPU.**  No CUDA/HIP binary was run, no engine was built, and `nvidia-smi` was never called.  Every
  conversion host-compiles with the host C++ compiler (`shutil.which("c++") or shutil.which("g++")` in
  tools/engine_lines.py - never `nvcc`/`hipcc`) and runs on the CPU.  The one row whose rule genuinely runs on a
  card (row 26) is left, not converted.
- **Stayed inside the worktree; relative paths only** (the one exception is the venv interpreter,
  /opt/llm/saguaro/.venv/bin/python).  No other /data/llm directory was touched; no command was refused.
- **Temp and output only under scratch/** (gitignored): tools/engine_lines.py builds each fixture in
  `tempfile.TemporaryDirectory(dir=scratch)`.
- **Ran only the named test modules, one at a time.**  The 12 touched modules were each run as a separate
  `python -m unittest <module>`; the full suite and any GPU test were never run.
- **serve/qfn_engine.py was never hand-edited** (it was not touched at all).
- **A commit after each numbered step, `git add <files>` only** (never `-A`): steps 1-11 above are one commit
  each.  No Co-Authored-By / Claude-Session / Assisted-by lines.
- **Item 3 - a source-text test is deleted only when its behaviour test exists.**  No test was deleted: the 13
  conversions are in-place (the behaviour run replaces the text pin under the same test id), and every remaining
  row's source-text pin is left in place.
- **Item 2 - "keeping @rule tags".**  This tree carries no `@rule` tags (P0 item 1 has not landed), so each
  converted test keeps its rule's history in its docstring instead of a tag.
- **Unattended.**  No questions were asked and no sub-agents were started.

## No GPU

This report's work used no GPU: no engine, no CUDA/HIP toolchain, no `nvidia-smi`.  All 13 conversions are
CPU-only host-compile-and-run tests, and the 12 touched modules pass on CPU.