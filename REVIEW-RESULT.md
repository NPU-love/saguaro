VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - int-1310b (the 1.3.10-beta.2 integration)

Reviewed `git diff bb4060d8ad9b2a6fd36d512b2cfeb6c4be53054b..HEAD` (28 commits; the eight first-parent ones: the
four merges 6c3ae59c1b / 5b171e58b2 / 3b6629472c / c541c5b491, the version commit f858e3cb94, the release-tree
check d1641ae8e9, the report 1d3244bd26 and its grep-listing follow-up 2b450526de) read-only against
PLAN-int-1310b.md and REPORT-int-1310b.md. The merge mechanics are sound and
every claim in the report re-verifies: the four merges are proper --no-ff commits whose second parents are the
named branch tips (a59bf4744a / 2f675bbb07 / bd5e595f9d / 32cbddda52), chained in the plan's order from the base;
each branch's touched files are byte-identical to its tip at HEAD (per-file `git diff <tip> HEAD` empty for ernie's
five, p40's three, faster-cold-load's seven and cache-clear's four - the sole HEAD-side deltas are NOTICE.md's
later merges' credit paragraphs, +11 / +17 lines, exactly the two paragraphs the NOTICE.md conflict resolution
kept, prefault first); merge 5's skip is right (its diff against the base is report-only, per the plan's
DOES-NOT-APPLY rule); no conflict markers anywhere (`git diff --check` clean, tree grep clean); no branch
REPORT/REVIEW/FIX-REPORT file is tracked (git ls-files: the only REPORT-class match is this run's own
REPORT-int-1310b.md, the house force-add; the two pre-existing pattern matches, docs/QUANT-PLAN.md and
ref/polystrata/.../q35_scratch_arena.hpp, are base content, present at bb4060d8ad, and neither the plan's grep
nor its removal clause names them). No new correctness bug found. The three NITs below are inherited from the
merged branches and were disclosed in their own reviews; nothing blocks the merge. No GPU touched by this review;
all runs CPU-only, one module at a time, outputs under scratch/.

## FINDINGS

### NIT-1 - docs/ERNIE55.md:209-210 - the §6 profiling note still reads as current though the same merge fixes it.

The note says `SAGUARO_DS4_PROF=1` and `SAGUARO_DS4_CPU_STATS=1` "print zeros for every stage on ERNIE's decode
path" in the present tense, while commit 0e4ecf9bdd (in this merge) makes the layer path emit real stage times
(src/ds4/ds4_model.cu:27836/:27845/:27853 for the layer's 0/1/5, :27644/:27754/:27808 for ernie_moe's 2/3/4,
:27618-27619 for ernie_dense's 3/4) and the IQ lane count its phases (:13697-13704, :13799/:13801/:13805). The
same page's §2 (:44-49) says both corrections land "in 1.3.10" - the page contradicts itself. Disclosed: the
branch's review (a59bf4744a) named this nit and the branch left historical docs as reported (its open question);
the integration took the branch's tree as reviewed. Doc-only; the fix's own card checks (REPORT's list item 1d/1e)
are where the note's replacement text will come from.

### NIT-2 - serve/server.py:10688-10692 - the off-switch 501 answers before reading a sent body.

`_cache_clear` answers 501 and returns without `self._body()` (:10693) when the switch is off/unset, while the
sibling refusals read the body first (:10417, :10617) - an HTTP/1.0 client that sent a body gets the RST edge the
siblings avoid. Inherited verbatim from port-cache-clear-api's review (32cbddda52's NIT-2, disclosed there); the
endpoint is opt-in and the shape matches the branch's reviewed port. The on-switch path reads the body and sets it
aside as documented.

### NIT-3 - serve/server.py:6416-6420 - engine_held also counts the in-flight rows; the docs do not note the overlap.

`held` is incremented (:6416-6417) before the `c.stat is not None` keep-check (:6418-6420), so a row with a turn
running that the engine also holds is counted in both `engine_held` and `in_flight`. The answer's docstring
(:10684-10687), the SETTINGS.md row (:2436) and the USING.md row (:176) describe the two figures without the
overlap. Inherited from the branch's review (32cbddda52's NIT-3); the figures are the engine's to give and the
overlap is the honest reading of "held at the clear", but a caller summing the two would double-count.

### INFO (no action owed)

- tools/test_bench.py:1166-1172 - the plain-bench wiring test is a source assertion (`inspect.getsource` on
  `maya.bench`), not a behavioural run of `bench()`; the branch review accepted the precedent. The class's first
  three tests (:1133-1164) do exercise the folder logic for real (fresh/empty, leftovers removed, default-folder
  redirect, the config itself and the user's slots untouched).
- The wiring the tests prove covers the bug's own shape: ERNIE's config reads family "deepseek" (saguaro.py:2989
  `config_family` -> maya_quants.family_of; ERNIE is "a deepseek-family config", maya_quants.py:209-211), so
  `KEEP_BY_DEFAULT` (tools/maya_bench.py:1445) redirects `SAGUARO_DS4_SLOT_DIR` even on a hand-made config that
  names no slot dir - the exact shape the 2x P40 readback happened on (test_bench.py:1159-1165).
- tools/maya_bench.py:177-182 - a log carrying "(dspark 0 of 0)" with NO prompt-lookup line is labelled "prompt
  lookup": the degenerate DSpark-on-zero-drafts shape. Pinned as intended by test_bench.py:421-439; DSpark over
  zero and DSpark-plus-lookup still say DSpark (same test).
- tools/card_tests/p40_sweep.sh - the new "before" sampling placement (measure()'s embedded python, :1272-1275)
  has no direct automated test: the embedded python drives a live engine, so bash -n + ast.parse + the dry-run
  tests + the live no-HOME resolution (all reproduced here) plus the manager's card item 2a are the coverage. The
  jsonl schema is unchanged ({"before"/"during"/"after"}, :1313-1316) and p40_gpu_state.run_sig still pairs on the
  two hot samples (p40_gpu_state.py:153-162, HOT_SAMPLES :44), so old runs.jsonl files read the same.
- NOTICE.md:437-438 - the prefault credit cites "REPORT-faster-cold-load.md", a file not in the tree (the
  integration rule keeps branch reports out); it lives in git history at bd5e595f9d. A dangling reference in
  credit text only.
- serve/server.py:10404 - the new route is not in the supervisor refusal list (:10414-10425); the branch report
  disclosed it as an open question (§6.4). The route sits behind the do_POST door's `_authorized` (:10385) and
  matches only the exact path (rstrip("/") at :10387), so every existing route and the feature-off behaviour are
  untouched.
- The two disclosed test failures are pre-existing: tools/test_api_doc's POST /slots/ family, re-proven here at
  the base (bb4060d8ad's server.py:10376 carries the same startswith branch; base test_api_doc.py and USING.md
  carry no /slots entry - both git-show greps empty); and memory_test's lock_resident check, whose failing line
  predates the diff (the diff only appends `| fail_pref` to it, memory_test.cpp:190) and fails on this container's
  `ulimit -l` = 8192 KiB - the 256 MiB mlock is unraisable here whatever the sources; the branch's review built
  the base's untouched pair to the identical failure. The prefault cases themselves pass (below).

## VERIFICATION (the brief's checklist)

- **Merge fidelity:** parents and order verified (rev-list --parents); per-file byte-identity against each branch
  tip verified (the empty diffs above); the two conflicts resolved as reported (REVIEW-RESULT.md add/add -> ours;
  NOTICE.md -> both paragraphs, prefault first, blank line between, no markers left).
- **Correctness:** ernie - the bench redirect keeps the user's folder out of the run entirely (throwaway under
  `.bench-builds/conversations/bench`, maya_bench.py:1482 / :1485-1499) and saguaro.py:7792's finally-removal
  targets that one folder only (compare's tagged folders, saguaro.py:7893, are untouched by it). p40 - measure()'s signature
  change (16 -> 15 argv) is consistent at both call sites (:1376, :1411) and the embedded unpack (:1208-1209);
  `state0` is gone from the file; `card_sample` (:1223) is defined before its new use (:1275); the no-HOME chain
  is safe under `set -u` (no `set -e`; the `&&` chain at :191 cannot exit the shell; getent guarded
  `2>/dev/null`; the STOP check :230 fires only when nothing resolves, and `--out` is parsed after it). fcl -
  `prefault_writable` (memory.cpp:271-315) writes one zero byte per page over disjoint 8 MiB chunks (page size
  divides the chunk on every supported platform, so no two threads share a page), drains via one atomic counter,
  joins every created thread before returning, and the NIT-2 try/catch leaves created threads joinable-then-joined
  (no destructor-through-joinable std::terminate); the freshness out-param (pinned.cu:156, :234-235 `st.st_size ==
  0`) propagates through both shared-file-capable constructors (:507/:516, :649-650/:730) to all three register_now
  arms (:542, :604, :633) and gates the ByNeed holes (:730); register_filled keeps the defaulted false
  (pinned.hpp:108-112, pinned.cu:531); register_slices deliberately not wired (:773-774 - correct: that thread
  runs beside the fill's readers); the Windows shared-file path returns nullptr before any prefault (:159-162) and
  anonymous VirtualAlloc stays fresh (:156). cache-clear - `clear_conversation_cache` (server.py:6401-6427)
  acquires `status_lock` (:4220, a plain non-reentrant Lock) exactly once; the only out-of-Service call inside is
  `_conv_held` (:6213-6225) -> the engine's `holds_conversation`, which takes no lock (qfn_engine.py:3044-3056
  reads the driver's tables) - the same under-lock pattern `_convs_list` already uses (:6311); no nested acquire;
  the del-while-iterating walks a snapshot (:6414) and conv_sessions is touched only under the lock elsewhere
  (:6027-6037). ds4_model.cu - the eight new `prof_mark` calls sit behind prof_mark's early return (:2939, before
  the mutex at :2940) when DS4_PROF is off; cpu_experts_iq's phase lambda returns immediately, `tph` takes no
  timestamp and the `flow` expression reduces to its former form when DS4_CPU_STATS is off (:13697-13704,
  :13758-13759); under the switch the flow goes off as the EXL3 dispatcher's does, and flow/steps are bit-for-bit
  identical by the lane's own contract (:14033-14044's check).
- **Feature OFF unchanged:** every prefault statement is gated on `arena_prefault_on()` + `fresh` + the 8 GiB
  floor + a non-null base (pinned.cu:134); the two new switches default off (arena_prefault_on :116-122 reads
  SAGUARO_ARENA_PREFAULT once; threads default 8 clamped 1..32, :124-132); the cache-clear route adds one exact-
  path branch to do_POST and reads the switch per request (:10688) - unset/=0 answer 501 (tested,
  test_cache_clear.py:85-92); ernie's profiling changes are behind the existing switches as above; the bench fix
  and the sweep's before-sample move are the intended behaviour changes (no switch) and touch nothing outside
  `--bench` / the sweep. serve/qfn_engine.py is not in the diff (untouched; the engines/qfn/serve/server.py +
  extract_qfn_engine.py rule is moot - those paths do not exist in this tree, as the p40 branch's report noted).
- **Locks / threads / stdout:** no nested acquire anywhere in the diff (above); the prefault threads write zero
  bytes only, are all joined before prefault_writable returns, and print nothing; the sweep's new "card before"
  line prints from the one embedded python process sequentially (:1326-1328); server.py adds no print; no new
  shared mutable state outside status_lock's door (cpu_ph_ms follows the EXL3 dispatcher's existing
  single-threaded-lane pattern, ds4_model.cu:14048-14062).
- **Generated file:** serve/env_switches.py carries the two new switches (sorted, :30-31) and is the generator's
  output - `tools/gen_env_switch_table.py --check` rc 0 re-run here; the switches are classified NEUTRAL in
  tools/test_repeatable_switches.py:121-122 (the 7-space indent around them is pre-existing base formatting).
- **Tests exercise the change:** test_bench's five new tests (80 OK here), test_cache_clear's five over HTTP +
  the direct Service call including the mid-turn in_flight keep (5 OK here), memory_test.cpp's prefault cases
  (mincore 0-of-16384 -> all resident, bytes zero, 4/1/64-thread paths - pass here under a standalone g++ build),
  test_p40_sweep_split's 13, test_repeatable_switches' 5. The pinned.cu wiring itself has no off-card test
  (inherent - it is CUDA compilation; disclosed and on the manager's build list).
- **Paths / secrets:** the code adds no out-of-repo path and no secret (the sweep's chain uses $HOME/.cache,
  getent, relative folders); the committed REPORT narrates the venv python path and the resolved cache folder as
  test evidence - the house pattern, and the venv path is the sanctioned one. No attribution trailers in any of
  the 28 commits (grep clean; single author).
- **Version / CHANGELOG / release tree:** VERSION 1.3.10-beta.2; the section header drops the stale beta label
  ("### Saguaro 1.3.10 (unreleased)") and serve/test_update.py:112-119's own regex (`^### Saguaro (\d+\.\d+\.\d+)\b`
  -> 1.3.10 == VERSION's base) agrees - verified by hand with the test's code, the module not run (the plan names
  no module for the step; the report says the same). One bullet per merged item, measured claims only, "not yet
  measured" elsewhere, no rc/beta labels, no person/host names in the bullets (the upstream refs "ik_llama.cpp
  #3096" / "Basalt #2576" are the house style; the handles stay in NOTICE.md). The plan's added-files grep lists
  bench/card-138's six files + this run's REPORT - both disclosed with verified reasons (bench/ ships since
  v1.3.9; card-138 is base content b8742f9f59, bullet-ed in the 1.3.10 CHANGELOG section at :48, judged
  legitimate by beta.1's identical check) and routed to the manager as open question 1; REPORT-int-1310a.md and
  the beta.1 REVIEW-RESULT.md are untracked per the plan's clause and stay on disk.

## Tests re-run here (CPU-only, one module at a time; every count reproduces the report's)

- Merge 1: tools.test_bench 80 OK; tools.test_qfn_calibrate 25 OK; tools.test_setup_ds4 97 OK;
  tools.test_calibrate_ds4_tp 26 OK; tools.test_setup_ling 38 OK; tools/check_pre75.py rc 0 (184 sources).
- Merge 2: `bash -n` clean on p40_sweep.sh and minp_sweep.sh; ast.parse clean over all 5 embedded python blocks;
  the fixed script under `env -u HOME -u XDG_CACHE_HOME --report-only` resolves via the passwd database's home
  (/home/ken/.cache/saguaro-sweep/...) and exits 0 (read-only path - report() writes nothing); tools.
  test_p40_sweep_split 13 OK; tools.test_setup_find_models 19 OK; tools.test_models_doc 6 OK.
- Merge 3: standalone g++ 14.2 build (`-std=c++20 -Wall -Wextra -I engines/qfn/include`, rc 0; only the
  pre-existing -Wparentheses at memory_test.cpp:190) - the prefault cases PASS: 4/1/64-thread paths all "bytes
  untouched (zero) / pages all resident / resident before: 0 of 16384 pages"; the module's standing lock_resident
  check fails on this container's 8 MiB RLIMIT_MEMLOCK (`ulimit -l` = 8192), as disclosed. tools.
  test_repeatable_switches 5 OK; serve.test_legacy_env_warn 13 OK; tools.test_settings_doc 5 OK; tools/
  check_hip_compat.py rc 0; tools/gen_env_switch_table.py --check rc 0.
- Merge 4: serve.test_cache_clear 5 OK (7.6 s, the mock engine); tools.test_settings_doc 5 OK; tools.test_api_doc
  3 OK + the one failure proven pre-existing at the base (above); py_compile of the two touched serve files is
  covered by the modules importing them.
- Merge 5: none (no code). Version step: the regex agreement checked by hand (above); serve.test_update not run
  (not plan-named).
- Not run here, owed to the manager (no GPU here, per the run's rules): the nvcc 13.1 compiles of
  src/ds4/ds4_model.cu and engines/qfn/src/core/pinned.cu and the full engine build (they head the card list);
  ernie's five card checks (the reporter's two-run --bench shape, the drafter label, the switches-off noise bar,
  DS4_PROF stage sums, DS4_CPU_STATS phases); p40's four (the next real sweep's before-line at working clocks,
  the no-HOME systemd-run check, the optional MMQ_DIRECT A/B, the optional session_dir_test re-pin);
  faster-cold-load's five (prefault A/B on a serial-lock arm, the shared-arena exclusion/preservation arm, the
  feature-off no-op, the up-forks §9 item 5 repro); cache-clear's real-engine witness (off 501 / on 200 with the
  counts matching the Monitor and engine_held matching the panel, the third turn continuing exactly, the
  mid-answer clear keeping the row) plus the card-gated engine-wire BCLEAR follow-up. The combined list as the
  report writes it (REPORT-int-1310b.md §"The combined card test list owed") stands.

REVIEW-RESULT.md the only file written and committed; no GPU touched; no sub-agents; no questions asked;
relative paths only, no cd, no git stash, no git add -A; scratch under scratch/.