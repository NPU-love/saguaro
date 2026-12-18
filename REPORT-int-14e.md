# REPORT-int-14e - the 12-18 1.4 integration (P1/P2/P3/P5 branches, the P11/P4 server splits, CB2 fixes, v1.3.11)

Branch saguaro/q1-int-14e (worktree /data/llm/saguaro-q1-int-14e), base saguaro/q1-int-14d. Brief:
logs/opencode-dev/plans/q1/int-14e/PLAN.md + its UPDATE (manager 12-18). CPU only; no card ran.

## 1. Merge order (first-parent, every one --no-ff)

| # | Merge | Branch | Notes |
|---|---|---|---|
| 1 | 393521689d | setup-gpu0-falsy | (local agent, scripted) |
| 2 | 053f33487d | vision-smoke-shape-tie | (local agent) |
| 3 | 0a00887e0f | int-p11b (P11 server split A-E) | (local agent) |
| 4 | 98e8655643 | p11-server-split-f | (local agent) |
| 5 | 21ddee713c | p4-unit-6 (carries p4-unit-5) | (local agent) |
| - | dc9ebd25ef, 16b3b08f5b, 5d67de0f0e, 85ac9fc3a0 | CB2 fixes (cb2-p3d) | already applied by the local agent; `git cherry` shows 228ea5398f, ecf61ef4da, 6a5fcca817, 5b78ac949d, c3762ec838 all patch-present - nothing left to pick |
| 6 | c96cc5bad9 | p1-behaviour-tests-a | (local agent) |
| 7 | 0df01bc7ca | p2-concurrency-above-8 | the merge the stopped agent left half-done; resolved here |
| 8 | 3381bc20c6 | p2-mac-gate | |
| 9 | 3b7b2f0482 | p2-planner-report | |
| 10 | a1ddcef0f9 | p3-grow-path | |
| 11 | ecc324bac4 | p3-pregrow-wiring | |
| 12 | d87d499892 | p3-conformance-review | |
| 13 | 52b8133dc2 | p5-conv-identity | |
| 14 | aea4a82183 | v1.3.11 (the tag; v1.3.10 is already an ancestor) | forward-port, section 3 |
| 15 | d92636d216, 102d7ee127, 9c2b50af81 | integration fixes after the suites | section 4 |

Every brief branch checked with `git merge-base --is-ancestor saguaro/q1-<name> HEAD`: all contained.

## 2. Conflicts and how they were resolved

- **p2-concurrency-above-8 (the stopped merge, MERGE_HEAD = saguaro/q1-p2-concurrency-above-8):** saguaro.py -
  HEAD's side kept (its check_parallel already carried the branch's change patch-equivalently, through int-p11b's
  move) plus the branch's `return` after the one-at-a-time `fail(...)`; serve/test_models.py - ours (HEAD's
  RamBudget class, which the branch's tests also pass on); the staged REPORT-p2-concurrency-above-8.md kept (the
  branch REPORTs these merges carried stay tracked, as int-14d's did - test_repo_tidy's known category).
- **p2-mac-gate / p2-planner-report:** task files only (REVIEW-RESULT/FIX-REPORT deleted, the house rule; the branch REPORTs kept).
- **p3-grow-path:** engines/qfn/CMakeLists.txt (the strata executable gains src/program/evict_ple_cache.cpp + the
  runtime/conv include, HEAD's link list kept), engines/qfn/metal/CMakeLists.txt (evict_experts + evict_ple_cache,
  both include dirs), generate.cpp (union of HEAD's slot_backed_cells and the branch's ClaimBook/Broker/evictables;
  the vision-loan retry's slot_fit lost the floor argument - the Broker's walk gives).
- **p3-pregrow-wiring:** layer.hpp/layer.cpp - union (host_arena_set_dedicated from HEAD; qsa_set_host_unpin,
  pregrow_wiring() from the branch). The auto-merge silently dropped dded2cf010's lines (int-p3d had kept HEAD's
  layer files), so the PregrowWiring forward declaration, the pregrow_wiring.hpp include and the pieces tail
  (`post_arena_ensure_range` else `ensure_ahead`) were re-applied by hand; HEAD's anon-namespace host_arena_on
  removed and the branch's exported one honours `g_arena_dedicated`. generate.cpp: the branch's own inert
  pregrow_claims/broker/glue dropped for HEAD's grow_glue (`grow_glue.pregrow().set_worker(&pw.worker())`).
- **p3-conformance-review:** read-only review records; REVIEW-RESULT deleted, its REPORT kept.
- **p5-conv-identity:** wire/schema.toml - both notes kept; bgen/bgeni take the slot-less line + an optional slot;
  **bplace renumbered 71 -> 74** (int-14d already holds paused=71, resumed=72, bwait=73); codecs regenerated
  (`tools/wire/gen.py --check` OK, 50 messages); wire_gen_test's Bgen initialiser; generate.cpp's BGEN placement
  parse qualified `strata::turbo::Turbo` / `turbo_key`; serve/qfn_engine.py sends rank= then conv=/gt=;
  serve/server.py keeps HEAD's `_turn_record` delegation and serve/metrics.py carries the branch's mode/tier.

## 3. v1.3.11 forward-port (v1.3.10..v1.3.11, 150 commits, merged as the tag)

Applied: spec-pipe (protocol_printf in place of printf), the P40 PR #19/#20/#21/#25 kernels (native_dense's
destructor/second-copy release through routed_cudaFree), grow-or-wait's card wait (slot_yarn's wait, GrowWait),
the Metal ctx-check, mac-slotgive, ctx-bar + the whole-context unbacked gauges, wait-forever-refusal
(ROOM_IDLE_REFUSALS_MAX), single-gpu-keep, peer-device-mismatch, root-ckpt-batch, prefill-pipe stale/explore, TSUM,
sm61 Q8ROWS1 off (in runtime/tuning/qfn.toml's sm_61 row, arch_rows_generated.hpp regenerated), hip-hide-igpu, the
rel-1311 checks, the Monitor's over-allocation notice line removal, the metal stubs, the tools-suite fixes, CHANGELOG
(the 1.4 beta section first, then 1.3.11's), VERSION 1.3.11.

Skipped / re-expressed because 1.4 replaced the mechanism:
- grow-or-wait's `slot_grow_or_end` decide()/EndMemory - superseded by p3-grow-path step 1 (HEAD's kept; only the
  "a stopped wait ends at once" check ported: `if (sl.bwait_mem && sl.stop) { slot_end(b, "cancel", !sl.lane); return 1; }`,
  slot_end clears bwait_mem + grow_waits[b].waiting). tools/test_grow_or_wait.py re-pinned to 1.4's grow path.
- nv_defaults.cpp's hand table - superseded by the arch-rows TOML (ours kept; 1.3.11's two row changes carried in the TOML).
- the HIP ExternalProject - superseded by one-CMake (HEAD's kept + `add_custom_target(saguaro-qfn DEPENDS strata strata-device)`).
- SPEC_PROB / MIN_TEMP switches - removed by p6-exact-verify; stay removed (env_switches.py regenerated).
- raw printf protocol lines - protocol_printf everywhere (1.3.11's new lines converted).
- 5 raw cudaMalloc/cudaFree sites 1.3.11 added (verify.cpp x3 areas, fused_gr.cu) routed through mem_route (the MEM-1 lint).
- /health: 1.3.11's `over_allocated` (whole context vs RAM) renamed `context_unbacked` - p3-force UPDATE 1 (D-041)
  retired that key name in favour of the load report's `overallocated`; unbacked_need/room_bytes kept.

Policy flags for the manager:
- 1.3.11's wait-forever-refusal (end after 2 idle refusals) was taken, as int-140b4 did; 1.4's older wording "never
  refused for memory at request time" now has that exception.
- **The int-14x line and the beta line diverge:** v1.4.0-beta.1/2/3 (int-140b2 / b4 / b5) are NOT ancestors of
  int-14e. int-140b4's nine 1.3.11 ports + setup-peer-device-mismatch and int-140b5's update-no-stamp /
  ci-stock-configure are reached here independently (v1.3.11 merged as the tag), not by merging those branches.
  Tagging beta.4 from int-14f means beta.4 does not descend from beta.3 - decide which line the tag sits on.
- Under one-CMake on HIP the top project owns `strata-device`, so it lands in build/ not build/qfn/ where serve's
  probe (`Path(exe).with_name("strata-device")`) looks - a follow-up (card-check on mortar).

## 4. Integration fixes after the suites (what the merge broke)

- d92636d216 - tests/mem_planner_test.cpp: the p3-force over-allocation pins were written against the old Mac
  fixture (2 x 1M); p2-planner-report made the live one (2 x 512K, K/V reservation counted). Re-pinned to the
  planner's own answer (`mem_plan --plan tests/fixtures/mem_planner/mac.txt`): guaranteed 2 x 473447, configured
  2 x 524288, short 2.22 GiB unified pool - still over-allocated, same report shape.
- 102d7ee127 - serve/test_line_pause.py's fakes answer BPLACE and read BGEN's slot-less form (p5-conv-identity
  changed the line under them); /health's 1.3.11 whole-context flag renamed `context_unbacked` (above);
  wire/fixtures/replay-exchange.frames re-recorded (`tools/wire/record_replay.py`) for the merged schema hash.
- 9c2b50af81 - tuning/qfn.toml's sm_61 row follows 1.3.11 (Q8ROWS1 out, TSUM in, the twin of the runtime row);
  config/env_reads_allow.txt regenerated (`tools/check_env_ban.py --write`, 21 additions, 0 removals: 1.3.11's
  SPEC_PIPE_* x10, ROUTER_P40(_DRY), SCORES_P40, TOPK_P40, HC_P40 and the other P40 kernel switches, two test-file
  reads) - **follow-up:** under the 1.4 env ban these belong in config/settings.toml; cfg7's pin table takes
  1.3.11's `no_peer` config read (as X(DESC), follow-up: a settings.toml entry).
- Earlier, inside the merges: the 5 raw-alloc sites, tools/test_grow_or_wait.py re-pinned to 1.4's grow path.

## 5. Test results (CPU only, CUDA_VISIBLE_DEVICES=, one suite at a time)

| Suite | int-14d base | int-14e |
|---|---|---|
| CPU engine build (Ninja -j16, MAYA_BUILD_TESTS=ON, + the 11 EXCLUDE test targets) | OK | OK |
| ctest | 105/105 | 1 fail (mem_planner_test, fixed d92636d216) -> **105/105** |
| serve (`unittest discover -s serve -t .`) | 2367, 0 F, 24 skipped | 2385 tests: 7F + 5E, all merge-caused (line_pause x6, wire_replay x5, server OverAllocationFacts x1); after 102d7ee127 the three modules + test_dashboard re-run: **366 OK + 9 OK** |
| tools (`tools/run_tests.py`) | 3449, 5F + 2E (glm_oracle, shards, api_doc, rename_upstream x2, repo_tidy, setup_ling flake) | 3535 tests, 3484 ok, 44 skipped, 7F: 3 merge-caused (cfg7_completeness, check_env_ban, tuning_tomls - fixed 9c2b50af81, the modules + settings_* re-run 139 OK) + the known set: rename_upstream x2 (34 strata:: sites, incl. 1.3.11-carried tests), repo_tidy (the tracked REPORT-int-* records), setup_ling (passes alone). glm_oracle/shards now skip and api_doc passes (1.3.11's fixes). |
| CUDA sm_75 saguaro-qfn (nvcc 13.1, llama.cpp at setup.py's LLAMA_CPP_COMMIT 3cf03257f2) | - | **rc 0** (scratch build only) |
| HIP gfx1201 syntax (tools/hip_syntax_check.py, rocm-7.1-syntax) | - | **91 of 91 clean** |
| wire codecs (`tools/wire/gen.py --check`) | - | OK, 50 messages |

The full tools suite was not re-run after 9c2b50af81 (targeted modules only); int-14f's full run covers it.

## 6. Card tests owed (union of the merged branches' lists; none ran here)

1. CUDA + HIP + Metal builds/links of the merged tree on the hosts (mangonel/Paul CUDA, mortar HIP, the Mac Metal);
   the strata-device location under one-CMake on HIP (serve's probe).
2. p2-concurrency-above-8: Ling `--parallel 16` on a 24 GB card at 32K (READY multi=16, 16 at once, per-rid STOP/PAUSE,
   reuse, /v1/status); `--parallel 17` refusal edge; GLM/DS4/MM3 regression sanity at their 8 caps.
3. p2-mac-gate: the Mac's GS / G1 / G3 / G4 / GM runs (local, posted back).
4. p2-planner-report: live configs through `mem-plan --plan` per host; P2 item 2's overhead measurement; P3 load-time
   use; R26's G3; Paul's engine load line verbatim; Mac/mortar/Paul live configs confirmed.
5. p3-grow-path: CB2 GM on all hosts; G1; G3 (resume, neighbour, decode during a 65K read); Q7 return_after_give TTFT.
6. p3-pregrow-wiring: a real-backend worker run + the link check.
7. p5-conv-identity: on-card BGEN intake / BPLACE / the "saguaro conv:" placement line.
8. v1.3.11 on the 1.4 tree: spec-pipe exactness (tools/card_tests/spec_pipe_exact.py); P40 kernel parity + dense-F32
   (Paul); hip-batch-fault repro + single-gpu-keep (mortar); ctx-bar / unbacked flag end to end; grow-or-wait's card
   wait; Metal ctx-check + mac-slotgive (Mac); peer-device-mismatch (Paul); root-ckpt-batch; prefill-pipe auto; TSUM.
