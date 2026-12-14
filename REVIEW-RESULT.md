# REVIEW-RESULT — ernie-bench-split (diff 29b4387f..HEAD vs PLAN-ernie-bench-split.md / REPORT-ernie-bench-split.md)

**VERDICT: MERGE-WITH-NITS**

The three commits (067c23244a bench kept-conversation readback, 48b61db647 drafter label, 0e4ecf9bdd ERNIE decode
profiling) are correct, the causes in the REPORT check out against the code, the switches-off BAR holds, and every
test count in the REPORT reproduces. No blocking finding. Nits and observations below; the card checks owed are
listed for the manager at the end.

## What I checked (and how)

- **Diff scope**: `git diff 29b4387f..HEAD` touches docs/ERNIE55.md, saguaro.py, src/ds4/ds4_model.cu,
  tools/maya_bench.py, tools/test_bench.py (+ the REPORT). Nothing else: serve/qfn_engine.py and every generated
  file untouched (the brief's warning is moot here - no generator round-trip was needed), no secrets, no paths
  outside the repo (the tests run inside tempfile.TemporaryDirectory; the fake `--pack /m/p` in
  tools/test_bench.py:1152 is a string nothing touches).
- **Item 1's cause verified in the engine**: `feed_mark` checkpoints at the position before the prompt's last
  token (src/ds4/ds4_model.cu:29261, `p.checkpoint(slot)` at :29275 before the last row), `slot_best` matches a
  kept conversation at `prompt.size() - 1` (src/ds4/ds4_main.cpp:1408-1429), keeping is on by default
  (SAGUARO_DS4_SLOT_KEEP, src/ds4/ds4_main.cpp:1011), and the bench's prompt figure is `(prompt - reused) /
  prompt_ms` (tools/maya_bench.py:129-131) with "prompt reuse seen" from the summed `reused` (saguaro.py:7763).
  The fix redirects the session's kept-conversation folder: `bench_session_conversations`
  (tools/maya_bench.py:1485-1497) wraps the 12-01 `throwaway_conversations` (tools/maya_bench.py:1450) at a fresh
  `.bench-builds/conversations/bench` (git-ignored, .gitignore:59), leftovers removed first; `bench()` starts the
  non-compare session from it (saguaro.py:7741-7743) and the `finally` removes it with the run, the smoke run
  included (saguaro.py:7792). The redirect reaches the engine: `child_env` merges the config's env
  (serve/server.py:3659-3661), the engine reads SAGUARO_DS4_SLOT_DIR (src/ds4/ds4_main.cpp:1601), and ERNIE's
  config reads family "deepseek" (tools/maya_quants.py:483-485), so the KEEP_BY_DEFAULT setdefault
  (tools/maya_bench.py:1464-1465) covers it; a config that names the folder gets it redirected by the `*_SLOT_DIR`
  loop. `--compare` keeps its own per-side folders (saguaro.py:7893) - untouched.
- **Item 2's cause verified**: ERNIE clears DSpark (`o.dspark = false`, src/ds4/ds4_model.cu:27312 in
  `ernie_supported`), the suffix drafter is created for every family (`suffix_draft = 3` default,
  src/ds4/ds4_main.cpp:5296; `lk` built at :5539-5540, not gated on DSpark), and the engine's lines are
  `(DSpark 0 of 0)` in the per-request line (src/ds4/ds4_main.cpp:2533) plus `prompt lookup: N rounds` (:2550).
  The new branch (tools/maya_bench.py:177-182) names DSpark only when its own share is over zero or the CLI's
  `dspark:` line (:5854) says it ran, else prompt lookup when its rounds did - the regexes match the engine's
  lines (case folded via `text.lower()` at tools/maya_bench.py:169), and the DeepSeek-default and CLI shapes keep
  their old answers (the existing test at tools/test_bench.py:409 and :411-419 unchanged and passing). The docs
  corrections (docs/ERNIE55.md §2 :44-49, §6 :168-170, :208; saguaro.py:9557-9561, :9638-9639) match the engine's
  behaviour.
- **Item 3's marks verified against the profiler's labels**: the line's six stages are "between layers, attention,
  routing + shared expert, experts gate/up, waiting for the CPU lane, down + post" (src/ds4/ds4_main.cpp:357-359),
  and the new marks sit where those labels say, mirroring DeepSeek's own placements (mark 0 at :27836 vs :27878,
  1 at :27845 vs :28012, 2 at :27644 vs :28139, 3 at :27754 vs :28161, 4 at :27808 vs :28174, 5 at :27853 vs
  :28243; ernie_dense's adjacent 3/4 at :27618-27619 leave 2 and 4 empty as documented). `prof_window` is set for
  T == 1 windows (src/ds4/ds4_model.cu:25451) and `prof_collect` runs after the window's sync (:25474); ERNIE's
  windows are host-routed (`wp.async = false`, :25276) and the chunk path's marks pre-exist (layer_chunk_ernie,
  :21956 ff). The CPU-lane story checks out too: typed expert layouts take `kFmtMXFP4` (src/ds4/ds4_model.cu:4088),
  the dispatcher increments `cpu_calls` before dispatch (:14196-14202), all-IQ layers delegate to `cpu_experts_iq`
  (:13536), and the new stats/phase pattern (:13694-13704, :13796-13806) copies the EXL3 dispatcher's own
  (:14188-14195, :14230-14234) - including the flow-off-under-the-switch rule (`!stats && (...)` at :13759 vs
  :14233).
- **Switches-off BAR (item 3) - holds**: the eight new `prof_mark` calls each hit the early return
  `if (!prof_window && !prof_chunk) return;` (src/ds4/ds4_model.cu:2939) before the `prof_mu` lock (:2940) - no
  events, no lock, no timing; `prof_window` is false without SAGUARO_DS4_PROF (:25451, `prof_on` from :2919). In
  `cpu_experts_iq` without SAGUARO_DS4_CPU_STATS the `phase` lambda returns at :13700, `tph` takes no timestamp
  (:13698), and the flow expression at :13759 reduces to its former form - same path, same batches. No nested
  acquire: `prof_mu` is taken only in `prof_mark`/`prof_collect`, never from within the other; the new code adds no
  lock. `cpu_ph_ms` is written without a lock, exactly as the pre-existing `cpu_experts`/`cpu_experts_packed` do
  (:14048, :14060, :14193) from the same single serve thread - no new race. No stdout/stderr line added anywhere in
  the diff, so no interleaving change.
- **Tests re-run (CPU-only, one module at a time, venv python), all matching the REPORT**:
  `tools.test_bench` 80 OK (the 4 new kept-conversation tests and the ERNIE drafter test included),
  `tools.test_qfn_calibrate` 25 OK, `tools.test_setup_ds4` 97 OK, `tools.test_calibrate_ds4_tp` 26 OK,
  `tools.test_setup_ling` 38 OK, `tools/check_pre75.py` passes (184 sources). The nvcc compile check reproduced:
  nvcc 13.1 `-std=c++20` compiles src/ds4/ds4_model.cu clean after the change (exit 0) and the base revision's copy
  clean too (exit 0); logs under scratch/. The tests exercise the change: the three kept-conversation tests call
  `bench_session_conversations` for real (fresh folder, leftovers gone, default-folder redirect, user's folder
  untouched); the drafter test calls `drafting_choice` with the engine's real line shapes.
- **Commit hygiene**: one commit per item plus the REPORT; named-path commits, no stray files, no attribution
  lines; PLAN-ernie-bench-split.md stays uncommitted per the shared exclude, the REPORT force-added past it as the
  report says.

## Findings by severity

### Blocking

None.

### Nits

1. **docs/ERNIE55.md:209-210 - the profiling note reads as still true.** §6's last parenthetical ("SAGUARO_DS4_PROF=1
   and SAGUARO_DS4_CPU_STATS=1 print zeros for every stage on ERNIE's decode path...") is present tense, but
   commit 0e4ecf9bdd fixes exactly that in 1.3.10. The section's two other historical notes were annotated
   "corrected in 1.3.10" (docs/ERNIE55.md:168-170, :201-205); this one was not, while the REPORT's open questions
   say §6's notes "now carry the corrections". One clause ("fixed in 1.3.10: the decode path marks its stages and
   the IQ CPU lane times its phases") would close it.
2. **tools/maya_bench.py:177 - the parallel-mode serve line still evades the drafter regexes (pre-existing).**
   The `--parallel` serve line carries "drafts X of Y kept, DSpark A of B)" with no "(" before DSpark and not at a
   line start (src/ds4/ds4_main.cpp:2880-2886), so neither `\(dspark \d` (old) nor `\(dspark (\d+) of (\d+)`
   (new) matches it; a bench with parallel rounds would fall back to "drafting on". The old regex had the same
   gap, ERNIE refuses `--parallel` (src/ds4/ds4_model.cu:27300-27303) so issue #9's shape is unaffected, and the
   plain bench's measured lines are the single-conversation ones - but the new regex was a chance to widen it
   (e.g. `dspark (\d+) of (\d+)"` without the paren) and it did not.
3. **src/ds4/ds4_model.cu:13698 vs :13727-13756 - phase 0 carries more than gate/up.** `tph` is taken at function
   entry, so the first phase includes the non-resident experts' prefetch block (:13728-13738) and the x
   quantization (:13747-13756) before the gate/up batch. The line labels it "gate/up". The EXL3 dispatcher's own
   phase 0 has its own attribution quirks (its prepare work sits inside the jobs, :14096-14103), profiling is
   approximate by nature, and the REPORT describes the placement accurately - but the first number reads a little
   high next to the label, which is worth knowing when the manager reads the card check's output.
4. **tools/test_bench.py:1166-1171 - the wiring test is a source-string assertion.** It pins that
   `bench()` calls `bench_session_conversations` and removes the folder, but nothing executes the path. Accepted
   precedent (test_maya_bench_compare.py does the same for the compare wiring) and the other three tests exercise
   the function for real - noted, not a defect.

### Observations

- Two plain `--bench` runs on the same root but different backends/GPUs would share the one
  `.bench-builds/conversations/bench` folder (the compare path gives each side its own, saguaro.py:7893), and each
  run's start rmtree's it. The bench takes the machine's quiet locks (saguaro.py:7706), so two such runs cannot
  practically overlap on one machine; the per-root folder matches the report's stated policy (open question 3).
- With SAGUARO_DS4_CPU_STATS=1 the flow check no longer runs in `cpu_experts_iq` (`flow_check = flow && ...`,
  :13760, flow forced off by stats) - same rule as the EXL3 dispatcher (:14234), and the REPORT's card check 5
  pairs the switch-off comparison with FLOW_CHECK separately, so the contract stays testable.
- The REPORT's line references all check out (spot-checked every one cited above, plus feed_mark at
  src/ds4/ds4_model.cu:29261, slot_best at src/ds4/ds4_main.cpp:1408, the early return at :2939, the flow_check
  contract at :13856).

## GPU / card work left to the manager (none run here - no GPU touched)

Per the REPORT's "Card checks owed", none of which needs more than the reporter's shape:

1. ERNIE Maya-M, 2x P40 layer split: `--bench` twice in a row on the same pack - cold prompt figures both runs
   (~67 tok/s class), no "prompt reuse seen", decode unchanged; the user's kept conversations untouched.
2. Any ERNIE `--bench` line: drafter named "prompt lookup" with the accepted share; a DeepSeek DSpark run still
   says DSpark.
3. ERNIE decode with SAGUARO_DS4_PROF=1 and SAGUARO_DS4_CPU_STATS=1 off vs the v1.3.9 build: within noise (the
   BAR above is the off-card argument).
4. With SAGUARO_DS4_PROF=1: nonzero stage times on the six "GPU per token (DS4_PROF)" stages summing to about the
   decode's per-token ms; per-GPU lines on the split.
5. With SAGUARO_DS4_CPU_STATS=1: nonzero "per call: gate/up / bands / down" on ERNIE's IQ experts ("down bands"
   0.000 by design), and the profiled run answering the same tokens as with the switch off
   (SAGUARO_DS4_CPU_FLOW_CHECK=1).
6. The C++ tests that could touch the changed lane code (tests/ds4_cpu_flow_test.cpp and friends) were not run
   here - they are CPU-only by their header, but the plan names no C++ module and the coder did not run them; the
   manager may want them on the card box's build alongside the above.