# REPORT-int-14i - the 12-19 1.4 integration onto v1.4.0-beta.9

saguaro/q1-int-14i on rel-140b9 (ba4dc3f9b = v1.4.0-beta.9: beta.8 + the update's over-allocation warning):
all 6 branches merged (--no-ff, one each, in the plan's order): slot-alone-speed-14 (dee744ce3),
p3-qe-refusals-reland (6d8564a32), crash-paths-audit (6b50917e6) - the first three clean auto-merges -
p4-unit-9 (3889e3cf4), mu-2-mac-drain (3166569d6), nc-n0-9 (e2cff5ad8). None left out. Every branch's task
files (REPORT-<branch>, REVIEW-RESULT, FIX-REPORT) dropped at its merge.

Integration fixes, three commits:

- 3fb394dc5 - the Metal build compiles src/obs/batch_stall.cpp: p4-unit-9 moved the batch stall detector +
  the stall report + the adaptive-tier readers there and listed the file in the CUDA/HIP builds only; the
  Metal strata target compiles generate.cpp, which calls them. The int-14h 39669772d fix's shape for unit 8.
  vram_policy.hpp's safe_floor_mib is a header constexpr and conv/checkpoint.hpp is header-only, so neither
  needs a seat.
- a11be26d4 - config/env_reads_allow.txt regenerated (check_env_ban --write): the 5 env reads that moved
  with the obs/ region take their new (file, name) pairs - batch_stall.hpp's SAGUARO_STALL_WARN_MS +
  batch_stall.cpp's SAGUARO_ADAPT_EVICT_SYNC / ADAPT_LAG / ADAPT_NOWAIT / ADAPT_OVERLAP - and the 4 stale
  generate.cpp pairs drop; generate.cpp's own SAGUARO_ADAPT_OVERLAP read (the say-what-stopped-it getenv)
  stays. check_env_ban rc 0 after: 3125 reads, all in the allowlist (2272 pairs).
- 664148e76 - tools/test_repeatable_switches.py's NEUTRAL loses SAGUARO_STALL_WARN_MS: the move took its
  only read out of engines/qfn/src (generate.cpp's getenv became strata/obs/batch_stall.hpp:51's, under
  include/, which the test does not scan), so the entry went stale and test_neutral_has_nothing_stale
  failed the first tools pass. The test's own message routes it (delete from here) and the house precedent
  is the same (e2b092b53 dropped nine NEUTRAL entries when their reads left src for the settings store);
  include/-only switches stay out of the lists, as SAGUARO_MMQ_IDS_PAD (moe_mmq.hpp) already is. The module
  re-runs 5 OK.

Conflicts and how resolved:

- p4-unit-9 (3889e3cf4), three files. engines/qfn/CMakeLists.txt: the GPU-gated strata link line keeps both
  sides (strata_obs prepended ahead of strata_platform, the unit-8 pattern, with unit 11's strata_model and
  strata_mem kept), and the strata_obs (unit 9) and strata_model (unit 11) library blocks both stand.
  tools/gen_region_map.py: the MOVED dict keeps both R22/R24/R35 (our side) and R08/R21 (the branch).
  engines/qfn/src/program/generate.cpp, four hunks: the obs include kept beside unit 11/12's includes;
  slot_fit keeps fix-140b4-pair's floor parameter with the qualified strata::obs::BatchStallPhase; the
  take-back cap keeps the mutable want with the qualified marker; the copy_to_slot hunk resolves to our
  side's deletion - p3-delete-solo-session (a1e5c040e, in the base) removed the lambda the branch's
  qualification sat in, so the branch's 43rd qualified call site goes with it (42 strata::obs:: sites in the
  merged file, no leftover markers). The merged generate.cpp passes g++ -std=c++20 -fsyntax-only rc 0.
- mu-2-mac-drain (3166569d6): clean auto-merge, verified after: the beta.8 stopgap pressure_tick is deleted
  in the same change that wires the real path (only comment mentions remain), arena_give / arena_grow /
  unified_free + the four seams are in, our side's mac-sampling logits_row/head_rows_ (dbbaabd54) coexist,
  unified_drain_test's ctest seat sits after mac_pressure_test's, the MU-2 blocks are correctly under
  #if defined(SAGUARO_GPU_METAL), the card-0 drain excludes Where::unified, and Samplers::mac is MU-3's
  adapter. The merged generate.cpp passes g++ -fsyntax-only rc 0.
- nc-n0-9 (e2cff5ad8), one file: models/nemochonk/CMakeLists.txt - n0-3 (our side, via int-14h) and n0-9
  (the branch) each created the family's nemochonk_kernels target. Merged into ONE target: all three
  components' sources (gdp + mm + hc; the CPU arm's *_cpu.cpp, the GPU arm's *.cu), the HIP LANGUAGE
  property for all three .cu files, both sides' tests kept (nemochonk_gdp_test + nemochonk_dense_test,
  nemochonk_gdp_fixture_test + nemochonk_dense_fixture_test), and the python3-absent WARNING naming all six
  gated tests (the n0-2 review's N1 pattern).

Post-merge checks: gen_region_map --check rc 0 (R01-R91 listed; the moved regions resolve - R08/R21 to
obs/, R18/R19 to host_telemetry.cpp, R22 to checkpoint.hpp, R24 to control_vectors.cpp, R35 to
chunk_plan.cpp; R20 resolves at its call site). check_env_ban rc 1 on the moved reads -> regenerated with
--write (a11be26d4) -> rc 0. gen_env_switch_table --check rc 0.

Host suites (CPU only, one at a time, the GPU hidden with CUDA_VISIBLE_DEVICES=, temp under scratch/; the
Python suites on the house venv's /opt/llm/saguaro/.venv/bin/python - the system python3 carries no
jinja2/regex, which on the first serve pass produced 90 loader errors and no code signal):

- serve (python -m unittest discover -s serve -t .): 2458 tests, OK (skipped=24). int-14h: 2443 OK.
- tools (tools/run_tests.py): 3758 tests - 3704 ok, 51 skipped, 3 failed = the known base set one for one
  (test_rename_upstream RealTree x2, test_repo_tidy - the 24 tracked REPORT-* task files pre-date this
  merge). The first pass carried a 4th failure, test_neutral_has_nothing_stale: merge-caused by the
  p4-unit-9 move, fixed in 664148e76; the module re-ran 5 OK and the suite re-run shows exactly the known
  set. int-14h: 3756 with beta.7's 3 failures.
- Top-level ctest (cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
  -DMAYA_GGML_DIR=<worktree>/third_party/llama.cpp - the pinned checkout 3cf03257 fetched into the
  worktree's gitignored third_party/llama.cpp by the repo's own setup.get_llama_cpp(); build
  scratch/build-cpu, --parallel 16, 332/332 targets plus the 11 EXCLUDE_FROM_ALL programs built by name, as
  CI's cpu-ctest job does): 134/134 passed, 0 failed. int-14h: 131/131; the +3 are mu-2's
  unified_drain_test and n0-9's nemochonk_dense_test + nemochonk_dense_fixture_test. expert_parity is not
  registered (pack/full/experts.bin absent - the EXISTS guard working as designed). The nemochonk label:
  8/8. (The configure log's "ggml commit" stamp shows the worktree's HEAD - the zip-extracted checkout has
  no .git, so the stamp walks up; cosmetic, ggml is 0.24.0.)
- engines/qfn ctest (standalone, -DSAGUARO_BUILD_TESTS=ON -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, same ggml
  dir, scratch/build-qfn, 466/466 targets): 180 tests - 174 passed, 4 skipped (expert_multi_test,
  native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2: this Ivy Bridge host has no AVX-512), 2 failed =
  the known host-NUMA pair one for one: pool_tasks_test (Timeout) + pool_cores_test (Failed) - the host
  has 2 NUMA nodes and the tests assume a single-node topology. No merge branch adds or changes a ctest
  seat in engines/qfn (diff ba4dc3f9b..HEAD verified), so the count differs from int-14h's split
  144/146 + 178/178 runs by configuration (this run folds the conversation tests in) and conditional
  seats. session_dir_test failed the first full pass (the LRU-cap check's mtime ordering under load) and
  passed alone (201 checks) and on the second full pass - a flake, not merge-caused: no branch touches
  session_dir's code or its test.
- check_non_linux.py: rc 0 - "33 of 33 source(s) checked", with the tool's own two documented SKIPs
  (kernels/cpu/pool.cpp: the platform header declares nothing in this box's Mac-approximation world;
  program/generate.cpp: settings_file.hpp includes strata_fmt/sf_json.h, which only the real Mac SDK
  provides - the qfn-metal CI job compiles both with the real SDK).

Comparison basis: beta.9's suites were not re-run on the base in this worktree; the plan's known-failure
list plus int-14h's numbers (the beta.7 -> beta.8 integration) are the comparison. Every failure above is
either on the known list or fixed and re-verified above.

Review nits not folded (each review routed them to a later cleanup / card job, so they stay open by design):

- p4-unit-9 (MERGE-WITH-NITS): O1 the two new files' missing trailing newline; O2 the MOVED-dict
  append-after-R19 placement (the source of the int-14g/int-14h gen_region_map convergence conflicts); O3
  the map's SwapHome description omits the cudaStream_t member; O4 strata_obs links into no CPU test
  executable (the unit-8 strata_platform pattern; on-card exercise owed). The review also discloses
  SwapHome's stay in generate.cpp (F1) as build-forced - the manager's call on an exec/ follow-up.
- nc-n0-9 (MERGE-WITH-NITS): N1 the trailing newline; N2 the mm_round_act check/sync; N3 comment density.
- mu-2-mac-drain: no REVIEW-RESULT on the branch; the integration read the merged code directly (the
  verification list above).

Card / GPU owed to the manager (nothing in this run touched a GPU - no CUDA/HIP test binaries, no engine
run, no nvidia-smi; GPU code was built and syntax-checked only):

- CUDA sm_75 saguaro-qfn build (nvcc 13.1): the merged generate.cpp hunks + the strata_obs link + unit 9's
  moved regions (the branch's review proved the link order at the binary level; the merged tree needs the
  re-proof).
- HIP builds: n0-9's three .cu files (gdp/mm/hc) + the merged generate.cpp through hipcc (int-14h's owed
  list already carries nc-n0-3's gdp.cu hipcc).
- Metal/macOS: the build + gate + soak for mu-2's unified drain (the SAGUARO_GPU_METAL blocks,
  arena_give/arena_grow/unified_free, foreign_unified_tick) and a verification of 3fb394dc5's host-source
  seat; ctx_check_test + the top-level mac_facts_test.
- Windows clang-cl: stall_report's _WIN32 arm (batch_stall.cpp:64-83) and the merged tree generally.
- On-card execution: unit 9's stall line / report / env reads (O4), mu-2's unified drain on a Mac, n0-9's
  dense kernels, slot-alone-speed-14's slot-session changes, p3-qe-refusals-reland's refusal paths,
  crash-paths-audit's crash paths.
- The SAGUARO_QFN=ON parent build (the saguaro-qfn target) and G0 on CUDA/HIP (unit-9 review's owed list).

Open questions:

1. session_dir_test's flake under full-suite load (the LRU-cap check's mtime ordering): failed once in two
   full passes. A follow-up guard (a deterministic clock, or a tolerance on the tick width) is worth a
   ticket; it is not this merge's to make.
2. pool_tasks_test manifests as a Timeout on this host where int-14h recorded a failure - same NUMA
   root cause, same two tests, both on the plan's known list.
3. Whether the manager wants the p4-unit-9 exec/ follow-up (SwapHome's device half) decided now or with
   the next unit - the review left it as the manager's call, not a parked item.

No card time, no tags, no VERSION change. Base + six merges + three integration fixes only; the tree is
clean (the prior run's .merge-rc and MERGE-STATUS.md moved to scratch/).