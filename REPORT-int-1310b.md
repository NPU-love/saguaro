# REPORT-int-1310b.md - the 1.3.10-beta.2 integration

Base: saguaro/q1-int-1310a (= 1.3.10-beta.1, tip bb4060d8ad). Plan: PLAN-int-1310b.md. Result: the four
code-carrying branches merged in the plan's order (merge 5 skipped - report-only, per the plan's rule),
VERSION 1.3.10-beta.2, the CHANGELOG's 1.3.10 section updated with one measured-claims-only bullet per merged
item, the release-tree check run and its named classes untracked. No GPU of any kind was touched: no CUDA/HIP
test binaries, no engine, no nvidia-smi load; every test below is CPU-only, run one module at a time with the
install's venv python (/opt/llm/saguaro/.venv/bin/python, Python 3.13.5); no full suite, no card time. Work
stayed inside this worktree; scratch under scratch/ (gitignored); relative paths only; no sub-agents; named-path
commits only, no attribution lines.

## The merges (in the plan's order)

Each merge: `git merge --no-ff`, conflicts resolved against our code, the branch's REPORT/REVIEW/FIX-REPORT
files NOT taken into the tree per the integration rules (the 1.3.10-beta.1 precedent: the merge carries the
branch's tree content only). After every merge the files the branch touched were diffed against the branch tip
at HEAD: ernie's five and p40's three are byte-identical to their tips, faster-cold-load's seven are identical
(NOTICE.md differs only by merge 4's later credit paragraph, +11 lines), port-cache-clear-api's four are
identical - no merge dropped content on either side.

1. **saguaro/q1-ernie-bench-split** (tip a59bf4744a, review MERGE-WITH-NITS) -> merge commit **6c3ae59c1b**.
   The three issue-#9 fixes: a plain `--bench` starts from a fresh throwaway conversations folder (the
   kept-conversation readback that printed 9 / 8 tok/s prompt lines where the split's reads ran 67), the bench
   line names what drafted ("prompt lookup", not DSpark, when the lookup drafts alone - ERNIE runs DSpark off),
   and ERNIE's decode profiling reports real stage times (layer_ernie's prof_mark stages + cpu_experts_iq's
   phase counters, both behind the existing switches, off unchanged). Files: docs/ERNIE55.md, saguaro.py,
   src/ds4/ds4_model.cu, tools/maya_bench.py, tools/test_bench.py (+162/-13).
   **Conflict:** REVIEW-RESULT.md, add/add - the branch was cut from 29b4387f77, before 1.3.10-beta.1's review
   commit put a root REVIEW-RESULT.md on the tree, and the branch replaced that file with its own review.
   **Resolution:** ours (the base's); the branch's review rewrite is a record, not tree content, and is not
   taken. REPORT-ernie-bench-split.md removed from the index in the merge commit.
2. **saguaro/q1-p40-thread-leftovers** (tip 2f675bbb07) -> merge commit **5b171e58b2**. Clean auto-merge.
   p40_sweep.sh's default run folder resolves with no HOME under `set -u` (XDG_CACHE_HOME, else $HOME/.cache,
   else the passwd database's home for this uid, else a named STOP; --out unchanged); the run's "before" card
   sample moves after the load's warm-up request (a between-runs sample catches the resting P40 at its idle
   clocks - sm=544 mem=405 - and the idle-clock befores fed the table's drift drops and SIGN-SPLIT rows;
   p40_gpu_state.run_sig's pairing unchanged); docs/MODELS.md gains the 12-07 MTP weights line (+5-7 % decode
   on the 2x P40 split, measured with the standalone file). The branch's items 2 and 4 were already fixed in
   the base (the branch verified and skipped them with evidence). Files: docs/MODELS.md,
   tools/card_tests/p40_gpu_state.py, tools/card_tests/p40_sweep.sh. REPORT-p40-thread-leftovers.md excluded.
3. **saguaro/q1-faster-cold-load** (tip bd5e595f9d, round-2 review MERGE) -> merge commit **3b6629472c**.
   Clean auto-merge. The I9 prefault port (idea from ikawrakow/ik_llama.cpp PR #3096, 3fb19c50e710, MIT,
   credited in NOTICE.md; no upstream code copied): platform::prefault_writable writes one ZERO byte per page
   from N threads over 8 MiB chunks (zero keeps the region byte-identical to a fresh mapping), wired into the
   expert arena's serial-lock paths only, behind the opt-in SAGUARO_ARENA_PREFAULT=1 +
   SAGUARO_ARENA_PREFAULT_THREADS (default 8, clamped 1..32) + the 8 GiB floor; the round-2 review's MEDIUM-1
   fix (a re-bound SHARED-file arena is never prefaulted - reserve()'s freshness out-param propagates to
   register_now and the ByNeed holes) and NIT-2 fix (try/catch around the thread pool, serial touch the
   fallback) are included. The PR's second half (O_DIRECT split reads) and the ple_reader item are
   DOES-NOT-APPLY / ALREADY-HAVE per the branch's report. serve/env_switches.py regenerated on the branch (the
   two switches, generator --check rc 0 re-run here), the switches classified NEUTRAL in
   tools/test_repeatable_switches.py. Files: engines/qfn's pinned.hpp/memory.hpp/pinned.cu/memory.cpp/
   memory_test.cpp, NOTICE.md, serve/env_switches.py, tools/test_repeatable_switches.py. FIX-REPORT.md and
   REPORT-faster-cold-load.md excluded; the branch's REVIEW-RESULT.md rewrite (round 2) not taken (ours kept).
4. **saguaro/q1-port-cache-clear-api** (tip 32cbddda52, review MERGE-WITH-NITS) -> merge commit **c541c5b491**.
   POST /v1/cache/clear - the server's conversation cache (Service.convs's Conversations rows and the client
   sessions' records) emptied while the engine runs, behind SAGUARO_CACHE_CLEAR_API (default off; without it a
   501 naming the switch); a row with a turn running is kept (in_flight), the engine's own tiers are answered
   (engine_held) rather than claimed; Basalt #2576's idea, no code copied, credited in NOTICE.md. Files:
   NOTICE.md, docs/SETTINGS.md, docs/USING.md, serve/server.py (+50/-1), serve/test_cache_clear.py (new, 218
   lines). REPORT-port-cache-clear-api.md excluded; the branch's REVIEW-RESULT.md rewrite not taken (ours kept).
   **Conflict:** NOTICE.md, content - both this and the faster-cold-load merge append a credit paragraph at the
   same place (the end of the engine-ports section). **Resolution:** both paragraphs kept, faster-cold-load's
   first, then a blank line, then cache-clear's - independent items, no overlap. No conflict markers remain
   (grep clean).
5. **saguaro/q1-port-metrics-running** (tip cfd5ea5d29) - **SKIPPED, not merged.** The branch's diff against
   the base is REPORT-port-metrics-running.md + REVIEW-RESULT.md only - no code, no build/generated/NOTICE/test
   file - and its verdict is Basalt #2609 DOES-NOT-APPLY / ALREADY-HAVE (GET /metrics already carries the asked
   running requests - live.active/writing/reading_n/queued/chats - and the slots as context.capacity.slots; the
   Monitor's Now card joins them; pinned by serve/test_right_now.py, test_context_panel.py, test_dashboard.py).
   The plan: "Do NOT merge DOES-NOT-APPLY or plan-only branches (their only change is a REPORT)." Its review
   (MERGE-WITH-NITS, two NITs both record items in the report text) changes nothing about that. No CHANGELOG
   bullet, no card test owed (nothing built, no switch to grade - the review agrees).

## Version + CHANGELOG (commit f858e3cb94)

- VERSION: 1.3.10-beta.1 -> **1.3.10-beta.2**.
- CHANGELOG section header: "### Saguaro 1.3.10 (beta.1, unreleased)" -> **"### Saguaro 1.3.10 (unreleased)"**.
  The plan's rule is "no rc/beta labels" and it quotes the section as "### Saguaro 1.3.10"; the stale beta.1
  label is dropped and the unreleased status kept. serve/test_update.py's version-prefix regex
  (`^### Saguaro (\d+\.\d+\.\d+)\b`) is unaffected: verified 1.3.10 == VERSION's base ("1.3.10-beta.2"
  split on "-"), using the test's own code - the module itself was NOT run (the plan names no test module for
  this step; see open questions 4).
- One bullet per merged item, measured claims only: (1) the --bench kept-conversation readback fix + the
  drafter label + the ERNIE decode profiling - the 9 / 8 vs 67 tok/s prompt readback and the 33 % / 81 % lookup
  drafts measured on the 2x P40 split, the fix's card effect "not yet measured"; (2) the P40 sweep's
  warm-up-then-sample "before" (the idle-clock sm=544 mem=405 befores feeding the drift drops) + the no-HOME
  folder resolution + the MODELS.md MTP weights line (+5-7 % decode, measured); (3) the opt-in
  SAGUARO_ARENA_PREFAULT (upstream's measured ~40 vs ~120 GB/s, 387 GiB 10.7 -> 3.4 s; "not yet measured on
  our stack"); (4) the opt-in POST /v1/cache/clear (no card figure, "not yet witnessed on a real engine").
  Measured numbers only where measured, "not yet measured" elsewhere (the 1.3.10-beta.1 pattern); no rc/beta
  labels in the bullets; no host or person names - the CHANGELOG line names the upstream as "ik_llama.cpp
  #3096" and "Basalt #2576" (the house "Basalt #2403" style); NOTICE.md keeps the full credits including the
  handles. The skipped port-metrics-running carries no bullet (the 1.3.10-beta.1 precedent for unmerged
  items).

## The release-tree check (commit d1641ae8e9)

- `git rm --cached REPORT-int-1310a.md REVIEW-RESULT.md` - the plan's named classes, both tracked at the base
  (the 1.3.10-beta.1 report and review). Both stay on disk untracked and live in git history (58e98cd1a9,
  bb4060d8ad). No REPORT/PLAN/REVIEW/SWITCH-TABLE/scratch file remains tracked (verified with git ls-files
  over the patterns; PLAN-int-1310b.md and REPORT-int-1310b.md are in the shared info/exclude and this report
  is force-added past it, the house way).
- **The plan's grep still lists files** - `git diff --name-only --diff-filter=A v1.3.9 HEAD` minus
  engines/serve/tools/docs/tests/metal/cmake/configs/scripts lists
  bench/card-138/{README.md,arms.py,ports.py,run_batch.py,table.py,test_card138.py} (6 files). Decision:
  KEPT tracked, and why: the card batch runner is the manager's own card-box tools, written and reviewed
  before this integration (card-prep-138 / card-runner-fixes), bullet-ed in the 1.3.10-beta.1 CHANGELOG
  ("Tools: the card batch runner (bench/card-138/)"), and judged "all legitimate tree content, no agent work
  file to remove" by 1.3.10-beta.1's identical added-files check (REPORT-int-1310a.md's section of that name,
  verified by that branch's review). bench/ is a release directory v1.3.9 already ships (bench/hy4,
  bench/micro, bench/results, bench/p2p_fetch_probe.cu); the plan's grep exclusion list simply does not name
  it, and the plan's removal clause names only REPORT/PLAN/REVIEW/SWITCH-TABLE/scratch files - which
  bench/card-138 is not. Removing the manager's tools from the release tree (or rewriting them under tools/ to
  slip past the pattern) would contradict the reviewed beta.1 decision and the CHANGELOG; neither was done.
  **For the manager** (open question 1): add `bench` to the grep's exclusion list, or name the removal
  explicitly and the files come out.
- At the final HEAD the grep also lists REPORT-int-1310b.md itself (this report - the run's record, committed
  per the task's instruction and force-added past the shared info/exclude that names it, the house way). It is
  the same named class as the two files untracked above: the 1.3.10-beta.1 pattern is that the integration
  commits its report and the release step untracks it (as this run untracked 1.3.10-beta.1's).

## Tests run (CPU-only, one module at a time; results reproduce every branch REPORT's counts)

Merge 1 - ernie-bench-split (the branch REPORT's list):
- tools.test_bench: 80 OK; tools.test_qfn_calibrate: 25 OK; tools.test_setup_ds4: 97 OK;
  tools.test_calibrate_ds4_tp: 26 OK; tools.test_setup_ling: 38 OK.
- tools/check_pre75.py: passes (184 Pascal-tier CUDA sources, rc 0) - the branch REPORT's item-3 gate.
- NOT run here: the branch's nvcc 13.1 compile of src/ds4/ds4_model.cu (no nvcc in this container - the
  branch and both its review did that compile; it rides the manager's build list).

Merge 2 - p40-thread-leftovers (the branch REPORT's test table):
- `bash -n` clean on tools/card_tests/p40_sweep.sh and minp_sweep.sh.
- measure()'s embedded python `ast.parse` clean (412 lines extracted to scratch/p40_measure_embedded.py).
- The fixed script under `env -u HOME -u XDG_CACHE_HOME --report-only`: resolves via the passwd database's home
  (/home/ken/.cache/saguaro-sweep/...) and behaves - the branch's resolution evidence reproduced on the merged
  tree (TMPDIR under scratch/).
- tools.test_p40_sweep_split: 13 OK; tools.test_setup_find_models: 19 OK; tools.test_models_doc: 6 OK.

Merge 3 - faster-cold-load (the branch REPORT's §3 list):
- Standalone g++ build (g++ 14.2, `-std=c++20 -Wall -Wextra -I engines/qfn/include` over memory.cpp +
  memory_test.cpp, rc 0; only the pre-existing -Wparentheses at memory_test.cpp:190): the new prefault cases
  PASS - 4/1/64-thread paths all "bytes untouched (zero) / pages all resident / resident before: 0 of 16384
  pages" (a fresh 64 MiB region: nothing resident before, everything after). The module's STANDING
  lock_resident check FAILS here only on this container's 8 MiB RLIMIT_MEMLOCK (`ulimit -l` = 8192 KiB; mlock
  of 256 MiB unraisable) - verified PRE-EXISTING by building the pre-merge pair (5b171e58b2's memory.cpp +
  memory_test.cpp) the same way: identical failure, identical line. The manager's box (higher ulimit -l) runs
  the module whole.
- tools.test_repeatable_switches: 5 OK (the two new switches NEUTRAL); serve.test_legacy_env_warn: 13 OK;
  tools.test_settings_doc: 5 OK; tools/check_hip_compat.py: rc 0 (the tool's own SyntaxWarning pre-existing);
  tools/gen_env_switch_table.py --check: rc 0 (serve/env_switches.py current with the scan).
- NOT run here: the branch's nvcc compile of engines/qfn/src/core/pinned.cu (no nvcc in this container - the
  branch's review noted the same; the nvcc compile heads the manager's build list).

Merge 4 - port-cache-clear-api (the branch REPORT's §5 list):
- serve.test_cache_clear: 5 OK (7.5 s, the mock engine); tools.test_settings_doc: 5 OK (the new SETTINGS.md
  row); tools.test_api_doc: 3 OK + 1 PRE-EXISTING failure - the POST /slots/ family's unmapped doc route,
  verified pre-existing at the pre-merge base (5b171e58b2: serve/server.py:10376 carries the same startswith
  branch, tools/test_api_doc.py's PREFIX_ROUTES and docs/USING.md carry no /slots entry - both greps empty);
  left as the branch's review found it, disclosed here. The new route passes both doc directions.
- py_compile clean on serve/server.py and serve/test_cache_clear.py.

Merge 5 - port-metrics-running: none (no code; the branch ran none and the review agreed).

Version step: the CHANGELOG/VERSION agreement checked manually with serve/test_update.py's own regex (above);
the module itself not run (not plan-named).

No full suite was run (the plan: no card time, no full suite). Nothing was built that touches a GPU; the only
builds here are the two CPU-only g++ ones above.

## The combined card test list owed (from each branch's REPORT; left to the manager)

1. **ernie-bench-split** (REPORT §"Card checks owed"):
   a. The reporter's shape: ERNIE Maya-M, 2x P40 layer split, `--bench` twice in a row on the same
      pack/config - prompt figures cold on both runs (the split's ~67 tok/s class; the 2K / 8K bench prompts up
      from 9 / 8), no "prompt reuse seen", decode unchanged (the 12.9 tok/s class); the user's own kept
      conversations untouched (the bench's folder is `.bench-builds/conversations/bench`, removed with the
      run; the config's `SAGUARO_DS4_SLOT_DIR` / the pack's `slots/` keep what they held).
   b. Any ERNIE `--bench` line: the drafter names "prompt lookup" (not DSpark) with the accepted share (the
      33 % / 81 % class); a DeepSeek DSpark run still says DSpark.
   c. ERNIE decode with both profiling switches off vs the v1.3.9 build: within noise (the switches-off path
      is unchanged - the BAR the branch verified in code).
   d. With `SAGUARO_DS4_PROF=1`: nonzero stage times that add up to roughly the token time - the six stages of
      "GPU per token (DS4_PROF)" summing to about the decode's per-token ms; per-GPU lines on the split.
   e. With `SAGUARO_DS4_CPU_STATS=1`: "per call: gate/up / bands / down" nonzero on ERNIE's IQ experts (bands
      = the h quantization; "down bands" stays 0.000 by design), and the profiled run answering the same tokens
      as with the switch off (`SAGUARO_DS4_CPU_FLOW_CHECK=1` compares in-tree).
   Plus the manager's build: the engine build compiles src/ds4/ds4_model.cu (the branch's nvcc 13.1 check is
   recorded, not reproduced here - no nvcc in this container).
2. **p40-thread-leftovers** (REPORT §"Left to the manager (card time)"):
   a. The next real p40_sweep.sh run on the 2x P40: the per-run "card before" line should show the card up at
      its working clocks (not sm=544 mem=405), and pairs should drop less often for an idle-clock "before".
   b. One sweep started under systemd-run with no HOME (or trust the dry-run evidence): it should resolve the
      folder via the passwd database instead of dying on the unbound variable.
   c. Optional, to settle the MMQ_DIRECT decode question: decode-only A/B `--only SAGUARO_MMQ_DIRECT=1` (the
      sweep's own noise floor then judges the -3 to -4 %), and/or the MMQ_DIRECT_LOG totals line
      (prefill.cpp:7106-7113).
   d. Optional re-pin: session_dir_test under a CPU-only engine-test configure (CUDA hidden), the way the
      stall-disk-wait round ran it (the test source is unchanged; the C++ test was not built here).
3. **faster-cold-load** (REPORT §4 + the round-2 review):
   a. The manager's build first: the nvcc compile of engines/qfn/src/core/pinned.cu (no nvcc here) and the
      full build - it heads the list.
   b. **Prefault A/B on a host whose arena takes a serial lock** (the switch is a no-op where
      cudaHostRegister succeeds): arm shape A (sliced tail) `SAGUARO_ARENA_PIN_GIB=4` on a host whose arena is
      >= ~12 GiB, or arm shape B (whole-arena UMA lock) `SAGUARO_ARENA_PIN_GIB=none`; arms
      `SAGUARO_ARENA_PREFAULT=0` vs `=1`, optionally the width (1 / 8 / 32); shape: cold start (fresh process,
      cold page cache), the engine's server-ready timing, and the arena note line - the `=1` arm must carry
      "; prefaulted X.X GiB on N threads before the lock (SAGUARO_ARENA_PREFAULT)" ("thread" singular at
      width 1; this is the string the code actually emits) and the `=0` arm nothing of the kind; bar:
      server-ready equal or better in the `=1` arm and the greedy 8/8 answers IDENTICAL across the arms (the
      byte-neutral zero-write makes the identity structural; the gate is still run).
   c. **Shared-arena exclusion / preservation** (the MEDIUM-1 fix): the A/B runs WITHOUT
      --shared-expert-arena on an EXISTING backing file; optionally instead the preservation arm - engine A
      fills the shared file and serves from it (pinned_shared_test's 0x5a contract), engine B starts on the
      same file with `=1` - B's arena note must carry NO prefault text, and A's answers stay correct
      throughout.
   d. **Feature-off no-op check**: a default start (no new env) - the arena note carries no prefault text and
      the start timing matches the base build's.
   e. The up-forks §9 item 5 repro (cold-start server-ready timing before/after + the greedy 8/8 on the RAID0
      host), with the correction: upstream's 62.7 -> 45 s came from BOTH halves; only the prefault half is
      reproducible here, on the serial-lock shapes above, not the default registration-succeeds path.
4. **port-cache-clear-api** (REPORT §5): the real-engine witness - arms (a) a real QFN serve config (solo,
   --session-dir on) with the switch off, (b) the same with `SAGUARO_CACHE_CLEAR_API=1`; shape: two turns of
   one conversation, between turns POST /v1/cache/clear, then a third turn continuing; /metrics after each
   step; a second arm posting the clear mid-answer. Bar: (a) 501 naming the switch, no state touched; (b) 200
   with `cleared.conversations`/`cleared.sessions` matching the Monitor's table, `engine_held` matching the
   rows the Context panel counted held, the Conversations card empty afterwards; the third turn CONTINUES the
   conversation exactly as before the clear (same reused tokens, same first-token time class); mid-answer
   clear -> `in_flight`=1 and the row present until the answer ends. Plus the optional engine-wire BCLEAR
   follow-up (§6.1's shape), card-gated if taken - engine work, listed not attempted.
5. **port-metrics-running**: none (nothing built, no switch to grade).

Standing from 1.3.10-beta.1 (not re-listed here): 1.3.10-beta.1's owed card list stands as written
(REPORT-int-1310a.md, untracked but in history at 58e98cd1a9), headed by that review's addition - the merged
generate.cpp (SAGUARO_SFX_SKIP + SAGUARO_CACHE_ROOT_RUN wiring) has never been compiled by anyone and the
first full compile rides ahead of its switch items.

## Open questions

1. **bench/card-138 in the release-tree grep** (above): the plan's grep lists the six files; they are kept
   tracked as reviewed tree content. The manager's call: extend the grep's exclusion list with `bench`, or
   name the removal and they come out (the CHANGELOG bullet and the beta.1 review's judgment are the reasons
   for keeping).
2. **The CHANGELOG section header** now reads "### Saguaro 1.3.10 (unreleased)" (the plan's no-rc/beta-labels
   rule; the stale beta.1 label dropped). At release the house pattern dates it ("### Saguaro 1.3.9
   (2026-12-14)").
3. **Carried from the branches, not decided here:** ernie - the MXFP4 / mixed CPU paths' phase times still
   zero (DeepSeek's MX quants, outside issue #9's ERNIE scope; the same fix shape applies) and the
   throwaway folder's removal-always policy; p40 - minp_sweep.sh:70 carries the identical no-HOME shape
   (left alone; the one-line fix is the same chain), the find-models look-aside is Qwen4-only, and item 4's
   residual shapes (the batch admission's ungated job wait, the prefix-match-then-refuse read, the
   restore_ms-is-stage_ms field question); faster-cold-load - whether cudaHostRegister on a FRESH arena
   populates serially (the tree's two comments contradict; the A/B with SAGUARO_PARALLEL_LOAD=0 vs =1 settles
   it) and whether the setup should write the new switch (the manager's call after the A/B);
   port-cache-clear-api - the engine-side BCLEAR wire follow-up (card-gated), the switch's default, the
   pre-existing POST /slots doc gap, and the supervisor refusal-list question.
4. **serve.test_update was not run** (the plan names no test module for the version step; the run-rule is
   "only the test modules the plan names"). The VERSION/CHANGELOG agreement was verified with the module's
   own regex by hand; the manager may re-run the module as a formality.

## Files changed / commits (this run, on saguaro/q1-int-1310b)

- 6c3ae59c1b merge ernie-bench-split (docs/ERNIE55.md, saguaro.py, src/ds4/ds4_model.cu, tools/maya_bench.py,
  tools/test_bench.py)
- 5b171e58b2 merge p40-thread-leftovers (docs/MODELS.md, tools/card_tests/p40_gpu_state.py,
  tools/card_tests/p40_sweep.sh)
- 3b6629472c merge faster-cold-load (engines/qfn's pinned.hpp/memory.hpp/pinned.cu/memory.cpp/memory_test.cpp,
  NOTICE.md, serve/env_switches.py, tools/test_repeatable_switches.py)
- c541c5b491 merge port-cache-clear-api (NOTICE.md, docs/SETTINGS.md, docs/USING.md, serve/server.py,
  serve/test_cache_clear.py)
- f858e3cb94 VERSION 1.3.10-beta.2 + the CHANGELOG's 1.3.10 section (header + four bullets)
- d1641ae8e9 the release-tree check's named classes untracked (REPORT-int-1310a.md, REVIEW-RESULT.md)
- (this report) REPORT-int-1310b.md, force-added past the shared info/exclude that names it, the house way

serve/qfn_engine.py and engines/qfn/serve/server.py were not touched (the generated-file rule moot;
serve/env_switches.py is the generator's output, --check rc 0). No branch REPORT/REVIEW/FIX-REPORT file is in
the tree; the branch tips' content is in the tree byte-identical (verified per merge above).