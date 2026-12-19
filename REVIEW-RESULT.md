VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - crash-paths-audit (D-054), against PLAN-crash-paths-audit.md and REPORT-crash-paths-audit.md

Reviewed: `git diff 18591cb07eb5..HEAD` - 3 commits, 4 files:

- e770f5b84 - src/core/glm_fast_path.cu: GLM expert-shard `pread` retry before the abort (class (a))
- 4397b2f0e - serve/server.py + serve/test_shutdown_inflight.py: the stop's closes are quiet (class (b), 2 tests)
- e87804a8b - REPORT-crash-paths-audit.md: the audit table + proposed briefs 1-7

Base is int-14g as the plan names (18591cb07 is on saguaro/q1-int-14g). Working tree clean; nothing pushed (the
branch carries no upstream; origin/main is an ancestor of HEAD); no attribution trailers in the commit messages.

## What I re-ran (CPU only - no CUDA/HIP binary, no engine, no nvidia-smi)

| suite | my result | matches REPORT? |
|---|---|---|
| top-level ctest (scratch/build, -j 20, after an incremental rebuild that had nothing to redo) | 122/122 passed | yes |
| serve suite (`-m unittest discover -s serve -p "test_*.py" -t .`, 2444 tests) | OK, 24 skipped | yes (2444, 24 skipped) |
| serve.test_shutdown_inflight.CloseQuietly alone | 2/2 ok | yes (the 2 new tests) |
| engines/qfn ctest (scratch/build-qfn, -j 20) | 2 failed of 176 - pool_tasks_test (timeout), pool_cores_test (NUMA host state); 4 skipped | yes - the same two REPORT-int-14g.md:36 records as the base's host-state failures; this diff touches no engines/qfn file |

I also diffed the scratch harness's copied block against the file: scratch/read_slice_retry_test.cpp carries
src/core/glm_fast_path.cu:1272-1296 verbatim (only the harness's wrapper signature and closing brace differ).

## Findings

No correctness bug found in either change. By severity:

### Low

1. REPORT-crash-paths-audit.md:60 - the tq_cpu.cpp row says "ok: logged, abort", but
   engines/qfn/src/kernels/cpu/tq_cpu.cpp:204 and :212 are bare `std::abort()` with no log line (only the code
   comment "a caller bug..."; tq_isa_ok at :113 and cpu_avx512_ok / cpu_avx2_ok in
   engines/qfn/src/kernels/cpu/expert_layout.cpp:42,111 only return booleans). The class ((c) caller bug) and the
   abort stand - plan item 3's fix scope is the (a)/(b) items - but the row's "logged" is wrong, and these two
   sites carry the same missing-reason gap D-054's (c) shape ("keep the exit but log why") describes, which the
   report correctly flags at moe_fused_rdna4.cu (proposed 4). Fix the report's wording, or fold the two lines
   into a brief.

2. serve/test_shutdown_inflight.py:249-279 - the two new tests drive close_quietly() directly (a failing close,
   then the next close still runs; a clean close says nothing). Nothing in the repo drives main()'s stop path
   with a failing vision/hub close (serve/server.py:12990-12993): the helper's contract is pinned, the call-site
   wiring is not. The wiring is three lines and the whole suite is green, so this is depth, not a hole - a test
   that fails vision.close() through a fake stop would close it.

3. No committed test for the GLM retry (src/core/glm_fast_path.cu:1274-1296). The plan says "tests where a fake
   can drive it"; the fake cannot drive the file itself here - third_party/ggml carries no ggml.h (only
   ggml-common.h) and the host has no nvcc/hipcc (verified: neither on PATH), so the file cannot compile in this
   worktree. The harness drives a verbatim copy of the block and the limitation is disclosed in the report and
   the commit message. Residual risk: scratch/ is gitignored (.gitignore:22), so the harness is ephemeral - a
   later refactor of the block fails no test. The manager's compile check (observation 6) is the real gate.

### Observations for the manager (not plan violations)

4. src/prefill/moe_fused_rdna4.cu:758, 760, 777, 791, 805 - five class-(c) aborts with no reason line. Plan item
   3 scopes fixes to the (a)/(b) items, so leaving these to proposed brief 4 (HIP-only file, not compilable
   here) is conformant; but D-054 rule (c) wants the reason logged, so brief 4 is the one worth doing soonest.
   Same family as finding 1's tq_cpu.cpp pair.

5. Generated file: serve/qfn_engine.py is untouched by the diff - conformant. Note for the record: the generator
   the review brief names (tools/saguaro/extract_qfn_engine.py, engines/qfn/serve/server.py) does not exist in
   this worktree, and serve/qfn_engine.py:1-3 declares "This file is the source: edit it directly" - the two
   layouts differ; nothing here needed regenerating.

6. GPU work left to the manager (agreed with REPORT-crash-paths-audit.md:150-157, verified reasonable):
   - compile check of src/core/glm_fast_path.cu with the real toolchain (CUDA 13.1 and HIP builds of the maya
     tree and engines/qfn) - this worktree carries no CUDA/HIP compiler and no ggml.h in third_party/ggml;
   - no card test is owed by either change beyond that: the GLM retry only changes behaviour on a failed shard
     read (no card can drive it without a failing disk), the serve change is Python;
   - the pool_tasks_test / pool_cores_test failures are host-state, pre-existing (REPORT-int-14g.md:36), not
     card tests.

## Correctness review of the two changes (the brief's checklist)

- GLM retry, src/core/glm_fast_path.cu:1274-1296: errno is read into the log line before the sleep and after
  each failed pread (nothing between a failed pread and its log clobbers it); r == 0 (the file's end) is not
  retried; a partial read resumes from `done`, so no byte is skipped or repeated; the success path is unchanged
  (the retry loop is skipped when r >= 0; the only other edit is dropping `const`); the mapping fallback
  (SAGUARO_GLM_KEEP_MAP=1) is byte-identical; the abort now names the error (strerror, or "the file ended under
  the read"). Includes present: <cerrno> added; <chrono>, <thread>, <cstdio> were already there
  (src/core/glm_fast_path.cu:53, 56, 60, 68). Worst case adds 60 ms (20 + 40) per failed read, no lock held,
  one fprintf per line to stderr. An EINTR that once aborted the engine is now retried - a bonus the report does
  not claim. Feature-off behaviour: there is no flag; the happy path is unchanged by construction.
- close_quietly, serve/server.py:11758-11765 and :12986-12993: catches Exception, not BaseException - a
  KeyboardInterrupt during a close still reaches the existing second-Ctrl+C handler at :12994. The engine's
  failure line is byte-identical to the old one ("[saguaro] stopping: the engine did not end cleanly (...)" -
  what="the engine"). The vision/hub closes now always run; previously a raising vision.close() ended main()
  with a traceback and skipped hub.close(). The atexit registrations (end_spawned at :11826, hub.close at
  :12920) end the programs either way, as the report says - both verified. The hasattr(engine, "close") guard is
  kept.
- Feature-OFF / byte-identical paths: neither change adds a flag; both leave every success path byte-identical
  (above). The only behaviour changes are on the failure paths the plan targets.
- Locks / threads / stdout: no lock is acquired or held across either change (the retry's sleep holds nothing;
  close_quietly adds no lock, so no nested acquire of a non-reentrant lock is possible). One line per failure,
  flush=True - the file's existing convention; no new stdout interleaving beyond what every other stop line
  already has.
- Tests that exercise the change: serve side - yes (2 new fake-driven tests + the 2444-test suite green, re-run
  by me). GLM side - harness only, disclosed (finding 3).
- No test changed from answered to refused/fails; no assertion weakened - the test-file diff is purely additive
  (the new CloseQuietly class), and the suite is green.
- No paths outside the repo, no secrets: the diff adds none; the report's one absolute path is the sanctioned
  venv interpreter (/opt/llm/saguaro/.venv/bin/python, REPORT-crash-paths-audit.md:148), the convention
  REPORT-int-14g uses too.
- Spot-checks of the audit table (~30 cited sites across engines/qfn, src/ and serve/): every file:line exists
  and matches its row - engines/qfn: generate.cpp:17008, 20959, 27089, 31344; verify.cpp:4197, 4202;
  expert_source.cpp:147, 4903, 5112; prefill.cpp:726; pool.cpp:1140, 1179; ggml_cuda_host.cu:15;
  yarn_step.cu:23; s_gemv_pair.cu:131; qsa_prompt_attn.cu:2206; expert_layout.cpp:381-385. maya src/:
  generate.cpp:633; expert_layout.cpp:133; portable.cpp:25; ds4_main.cpp:912, 996, 5345; ds4_model.cu:14526,
  14978; ds4_iq.cu:2289; ik2_main.cu:146, 8672-8683; ik2_kernels.cu:60, 7944, 9338-9344; ik2_rdna.inc:668;
  ik2_pascal.cu:38; mm3_kernels.cu:2532; mm3_main.cpp:2613; hy4_main.cpp:2042, 2292; moe_fused_rdna4.cu:758-805;
  moe_mmq.cu:155, 208; ling_main.cu:2820. serve/: server.py:2126, 12709, 12975, 12987-12993; httpserver.py:92;
  admin.py:154; qfn_engine.py:739 and :76 (ENGINE_FATAL_EXIT_S = 10 s). One wording error: finding 1. The
  assert-in-release claim checks out: engines/qfn/CMakeLists.txt:152-153 and cmake/default_build_type.cmake
  (included at CMakeLists.txt:14) default to Release, and cmake/hip_backend.cmake:98 sets -O3 -DNDEBUG.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding; its binding references are ref/DECISIONS.md D-053/D-054 (read -
the GLM retry is D-054 rule 1's slower path taken and logged; the quiet closes are rules 2-3's containment shape)
and the base int-14g (verified). Every numbered item the PLAN requires:

| plan item | what it requires | state |
|---|---|---|
| 1 | every abort/exit/std::terminate/fatal/assert-in-release/unchecked CUDA/HIP error in engines/qfn, src/ (GLM/DS4/MM3/IK2/HY4) and every unhandled serve exception path that ends the server, listed with file:line and the condition | done (e87804a8b) - the report's three tables; ~30 cited sites spot-checked, all real (one wording error, finding 1); the assert-in-release sweep's Release/-DNDEBUG basis verified |
| 2 | each site classified (a) slower path / (b) request error / (c) unrecoverable | done (e87804a8b) - every table row carries a class |
| 3 | fix the small, local (a) and (b) items, one commit each, tests where a fake can drive it; leave the big ones as a list with a proposed brief each; do not touch issue #28's failed-save abort | done - e770f5b84 (GLM pread retry, (a)), 4397b2f0e (quiet closes, (b), with 2 fake-driven tests); proposed briefs 1-7 carry the rest, each brief saying why it is not small/local (prefill.cpp:726 needs a per-request error channel - a design step; the ik2_kernels cu_fail hook crosses a library boundary; moe_fused_rdna4.cu is HIP-only, not compilable here); #28's save path (engines/qfn/src/program/generate.cpp:30064) is untouched by the diff and listed "ok" |
| report shape | REPORT-crash-paths-audit.md: the table (site, condition, class, fixed/proposed); CPU only; serve suite + ctest for the fixes; named paths, plain messages, no attribution, no push | done (e87804a8b) - table present with all four columns; all three suites re-run by me, results above; no attribution; no push; working tree clean |

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md is not in this worktree (no plans/ directory, no
SPEC* file anywhere in the tree; verified by glob and git ls-tree). The diff changes no spec.lock-pinned
behaviour, and the pins around the touched areas pass at HEAD in my re-runs where they run on CPU: LIFE-15
(tests/exit_save_test.cpp - top-level ctest #42, inside the 122/122) and the serve-side pins (CTX-1's
serve/test_batch_admit_fallback.py, CTX-2's serve/test_room_wait_bound.py, MEM-13's
serve/test_vision_scale_server.py - all three inside the 2444-test serve suite, green). LIFE-16's
device_error_test is GPU-gated (engines/qfn/CMakeLists.txt:791, 1169-1172) and does not run in this CPU-only
build. The binding references that are present - ref/DECISIONS.md D-053/D-054 and PLAN-crash-paths-audit.md -
were checked against every finding above. tools/review_lint.py on this file: OK before committing.