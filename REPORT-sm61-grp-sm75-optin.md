# REPORT-sm61-grp-sm75-optin - SAGUARO_SM61_EXPERT_GRP also runs on the T4 (sm_75), opt-in, for one A/B

Task: PLAN-sm61-grp-sm75-optin.md. Base: `int-1310d` (aaf9e5805a), branch `saguaro/q1-sm61-grp-sm75-optin`.
No GPU of any kind was touched for this run (no CUDA/HIP test binary, no engine, no nvidia-smi - a stub on PATH
for the test runs); every check below is CPU-only, and the card work is the manager's (§5). The plan's four asks
are done: the second switch, the parity test on sm_75, the sm_75 build + ctest, the SETTINGS.md line.

## 1. What changed (four commits, then this report)

| commit | step | files |
|---|---|---|
| e12da6441d | 1 - the switch and the precedence | `engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh`, `engines/qfn/src/kernels/cuda/iq_kernels.cu` |
| b94e8720d1 | 2 - the parity test on sm_75 | `engines/qfn/src/kernels/sm61_expert_grp_parity.cpp`, `engines/qfn/CMakeLists.txt` |
| fc76348097 | 3 - the switch table and the repeatable list | `serve/env_switches.py` (generated), `tools/test_repeatable_switches.py` |
| (no files) | 4 - the build + ctest | scratch/ only (build tree, logs, the llama.cpp fetch, the stub) |
| 5f60012041 | 5 - the docs line | `docs/SETTINGS.md` |

Step 1, `sm61_expert_grp.cuh`:

- `sm61_expert_grp_sm75_on()` reads `SAGUARO_SM61_EXPERT_GRP_SM75` (default off), the sweep's took-effect log
  line (`saguaro sm61-expert-grp-sm75:`), read once per process like its sibling.
- The per-device cache became `sm61_grp_dev_class()`: 0 unknown, 1 no, 2 cc 6.1, 3 cc 7.5 **with the switch on**.
  `sm61_grp_cc_ok()` is now that class >= 2, so compute capability 7.5 (dp4a native on Turing) joins 6.1 only
  with the switch; without it nothing changes on any card, and on a P40 the switch is inert (a P40 is class 2,
  never 3). The switch is a function-local static, so the cache cannot go stale under it. HIP: class 1, as before.
- `sm61_grp_precedence(L)` - the plan's precedence, documented at its head: true only where the launch would take
  the **whole** call - both switches on, dev class 3, the launch's own shape guards (n_embd kGeoN / n_ff kGeoFF /
  no tail / kGeoN 2048), **both** halves' types in {8, 12, 13, 14} (the kernel has no Q5_1 branch, so a layout
  either half lacks - Q5_1 7 among them - keeps the paths below), and `down_off % 16 == 0`.

Step 1, `iq_kernels.cu` (`native_expert_grouped`): `grp_wins` - `sm61_grp_precedence(L)` in the Qwen4 geo's copy,
`false` in the Flash-Next copy where the kernel does not exist - gates the four branches that would otherwise win
on sm_75, each falling to the default path whose `launch_gu` / `launch_down` heads try `sm61_grp_launch` first:

- the `SAGUARO_SM75_EXPERT_MMA` branch (opt-in),
- KQL (`kql_bits()`' Turing default 3 - the live 4x T4 box runs KQL=3 through its config's env),
- `SAGUARO_EXPERT_V2K` (the sm_75 table's row; its q36geo gate is exactly Qwen4's 2048 / 512),
- the fused SwiGLU's (`gu_swiglu_on()`, explicit on sm_75 only).

So with both switches on, the grp kernel is the path that wins on sm_75, and the T4 defaults table
(`SAGUARO_EXPERT_V2K`, `SAGUARO_KQ_SPLIT`, `SAGUARO_SM75_Q8ROWS1` - the plan's "EXPERT_V2K, KQ_SPLIT, S27,
Q8ROWS1") is untouched. No gate was needed elsewhere, by type/shape exclusion: the S26 branch (types 21/20),
expdec (gu 16/17/18/21/22; its down requires `!KG::kQwen4`), the AMD-layout fused/LDS/AM paths (gu 16-23/29/42,
down 20/23/42) and `down_ws` (d 20/42 at n_ff 640, cc 6.x) never meet a covered layout. Turing's exp mode (4, or
0 for 4+-entry groups) routes the covered types to `launch_gu` / `launch_down` whatever it is, so the heads are
reached. A P40 keeps today's precedence (v2k's q36geo gate/up ahead of the grp head) whatever the switch says -
dev class 2, `grp_wins` false - which is the "without it nothing changes on any card" clause's other half.

Step 2, the parity test: both arms set `SAGUARO_SM61_EXPERT_GRP_SM75` alongside `SAGUARO_SM61_EXPERT_GRP`
(dump 0 / check 1, before the first kernel call - the switches are read once per process), and the card gate
widens from 6.1 to 6.1 **or** 7.5 - on a 7.5 card the check arm's own `set_env` gates the kernel in and the
precedence routes the covered calls to it. The ctest check arm's ENVIRONMENT carries
`SAGUARO_SM61_EXPERT_GRP=1;SAGUARO_SM61_EXPERT_GRP_SM75=1` (fixture pair and the 77 skips unchanged; verified in
the generated CTestTestfile.cmake). The bitwise arms stay bitwise on a T4: the declined shape (2560) and the
uncovered type (Q2_0 42) fail `sm61_grp_precedence`, so both arms run the same per-entry kernels there; the
unaligned-base case keeps exercising the kernel's byte-copy path. On a T4 the dump arm's reference is what the
card answers with the switches off - KQL's bits there (bitwise the row_dot kernels'), the per-entry kernels on a
P40 - so the check arm compares grp against the same row_dot family the P40 arm does, under the house 3e-2 bound.

Step 3: `serve/env_switches.py` regenerated (`tools/gen_env_switch_table.py`'s scan picks the new `std::getenv`
up; 1896 switches, the one addition in sort order; `--check` rc 0 re-run). `serve/qfn_engine.py` untouched (no
`engines/qfn/serve/server.py` change, so no `tools/saguaro/extract_qfn_engine.py` run was owed).
`tools/test_repeatable_switches.py`: the new read classified NEUTRAL beside its sibling - `--repeatable` (level
1) does not touch the routing switch any more than it touches the sibling.

Step 5: the `docs/SETTINGS.md` row beside `SAGUARO_SM61_EXPERT_GRP`'s - the gate, the precedence (naming the
four yielding branches and the untouched T4 table), the not-token-identical accuracy bar, the parity test's two
arms on a 7.5 card, the log line.

## 2. The build (step 4)

New build dir `scratch/build-sm75-optin`, the production top-level line with `/usr/local/cuda-13.1/bin/nvcc`:

    cmake -S . -B scratch/build-sm75-optin -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 \
      -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DSAGUARO_QFN=ON \
      -DMAYA_GGML_DIR=$PWD/scratch/llama.cpp -DSAGUARO_QFN_GGML_DIR=$PWD/scratch/llama.cpp

- The worktree has no `third_party/llama.cpp` (never tracked), so the pinned commit `3cf03257f`
  (== `third_party/ggml/VERSION.txt`) was fetched (`git fetch --depth 1 origin <sha>` from
  github.com/ggml-org/llama.cpp) into `scratch/llama.cpp` and both GGML dirs pointed there - int-1310d's
  disclosed deviation from FetchContent, same commit, one configure. The top level configured rc 0
  ("Saguaro: saguaro-qfn for sm_75 (this build's arch list)").
- `cmake --build ... --target saguaro-qfn`: 202 steps, rc 0, `saguaro-qfn` linked; the ExternalProject gave
  engines/qfn the production flags (Release, the same nvcc, arch 75, `SAGUARO_ENABLE_CUDA=ON`,
  `SAGUARO_ISA_FLOOR=avx`, `SAGUARO_BUILD_TESTS=ON` + conversation tests, `SAGUARO_GGML_DIR`,
  `SAGUARO_MMQ_TAB=ON` + the five kq types), so `libsaguaro_kq(+_tab)` and the engine are the live T4 build's
  compiled code. 275 warning lines, all at pre-existing spots (native_mmvq 147 / iq_kernels 38 - the int-1310d
  baseline's count, all in unchanged regions / native_bf16 32 / the rest s2_gemv_quads, gdn, gr, shared_expert,
  verify_kernels and the like), **zero in `sm61_expert_grp.cuh` and zero in the changed dispatch region** (the
  iq_kernels warnings sit at 763/764/1143/3828/3939/3956/4107/4190/5675/6056/6847 - the unreachable-loop and
  helper lines of the baseline, none near the edited 6384-6560 region).
- `cmake --build scratch/build-sm75-optin/qfn` (the sub-build's tests; the ExternalProject's build command
  covers strata + the kq libs only): 604 steps, rc 0, `sm61_expert_grp_parity` built. 25 warning lines, all in
  test/parity files this branch does not touch (split_lend_complement_test, the conversation tests, memory_test,
  the pf_wmma / gdn_chunk / rope / ple / iq_multi / gdn parity programs); **zero in `sm61_expert_grp_parity.cpp`**.
- Both geo copies of `iq_kernels.cu` compiled (the Qwen4 copy with the kernel and `grp_wins`, the Flash-Next copy
  with the `false` fallback). The top-level maya/ds4 targets were not built - the diff touches nothing they
  compile (the six files above are engines/qfn + serve/ + tools/ + docs/) - disclosed as a scope choice.

## 3. Tests run and their results

The plan names ctest; the no-GPU rule filters it to the CPU-only subset, run one test at a time
(`ctest -R ^name$`, `scratch/bin/nvidia-smi` stub on PATH so nothing shells out to a card). The qfn sub-build
registers 290 tests; each was classified by its sources (a test is GPU when its executable's sources mention
`cuda_runtime` / launch kernels / link the CUDA runtime): **174 CPU** (`scratch/ctest-cpu-final.txt`), **116 GPU**
(`scratch/ctest-gpu-final.txt`, the manager's - §5).

- **174 CPU tests, one at a time: 172 passed, 2 failed - both host-environment, neither related to the diff**
  (`scratch/ctest-cpu-results.txt`):
  - `pool_cores_test` - the host is a 2-NUMA-node box with an asymmetric pool split (slice 0 = node 0, 2 threads;
    slice 1 = node 1, 1 thread) and the test's default-placement assertion ("the workers sit on the topology's
    cores, in its order") fails on that topology; it **passes with the `SAGUARO_NUMA_POOL=0` the test's own output
    prints**.
  - `pool_tasks_test` - hit ctest's 180 s TIMEOUT (and was still running after 500 s direct): a threading /
    timing-sensitive pool-parity test (parked workers, naps, spin waits) on a host whose cards serve other work.
  - Both link only `strata_kernels_cpu`, built solely from `src/kernels/cpu/*` - none of this branch's six files
    compiles into them (the diff touches `src/kernels/cuda/`, `src/kernels/sm61_expert_grp_parity.cpp`,
    `CMakeLists.txt`'s CUDA test block, `serve/`, `tools/`, `docs/`), so a base-commit build on this host would
    behave identically. Attributed to the host, not the change; the manager may re-run them wherever it likes.
- `tools/test_repeatable_switches.py` - run once, 5 tests OK (every read classified, nothing stale, no overlap).
  Not one of the plan's named modules; run because step 3 edits the file the module gates (the house precedent:
  the int-1310c merge-fix ran it after its own edit of the same list).
- `tools/gen_env_switch_table.py --check` - rc 0 (the generated table is the scan's).
- `tools/test_settings_doc.py` - NOT run (not the plan's named module); read instead: its checks are unaffected
  by an added row (the switch is an engine read, not a serve/ or saguaro.py one; ENGINE_CHECKED untouched).

No GPU test binary was run. The two pool failures are the only non-passes; everything else the CPU subset holds
passed first time.

## 4. What the switch does NOT change

- Unset (the default): every card byte-identical to int-1310d - cc 7.5 stays out of `sm61_grp_cc_ok`, `grp_wins`
  is false (it returns before any device query when either switch is off), the four branches dispatch as before,
  the parity test skips 77 on anything but 6.1/7.5 exactly as it skips on other cards today.
- On a P40 (6.1), with or without the switch: class 2, `grp_wins` false - today's precedence (the v2k q36geo
  gate/up ahead of the grp head) stands, and the switch's log line is the only observable difference when it is
  explicitly set there.
- The T4 defaults table (`nv_defaults.cpp`'s 7.5 rows) and `nv_defaults_test`'s expectations: untouched.

## 5. GPU owed to the manager (none run here)

1. **The settling pair, on the T4** - `ctest --test-dir scratch/build-sm75-optin/qfn -R sm61_expert_grp -V`
   (ref/REPORT-sm61-grp-kl-gap.md §7.1 asked for it on a P40 and it has never run on any card; the check arm now
   carries both switches). Read the per-case relative L1 against that report §5's decision rule (~1e-7..1e-3 =
   amplified re-ordering, the expected cost of a non-bitwise switch; O(1) = a GPU-only extraction bug). The same
   pair on a P40 remains owed (the switch is inert there, but the arms were never run).
2. **The plan's A/B on the T4**: UD-Q4_K_XL, T4 with the sm_75 stack vs the same with
   `SAGUARO_SM61_EXPERT_GRP=1 SAGUARO_SM61_EXPERT_GRP_SM75=1` - decode / reads, greedy byte-compare and the
   KL / checkable-question set (the switch is **not** token-identical; the 2x P40 numbers +15..+24 % decode are
   the reporter's, until a T4 re-measurement). The start log must show both `saguaro sm61-expert-grp:` and
   `saguaro sm61-expert-grp-sm75:` lines, and the grp kernel's take is proved by the KQL/V2K lines going quiet
   for the covered layers.
3. The KL confirmation flow (ref/REPORT-sm61-grp-kl-gap.md §7.2's commands, with `ref/cfg-grp1.json`'s env and
   the session-folder caveat), on the T4 this time.
4. The rest of the 116 GPU tests (`scratch/ctest-gpu-final.txt`), the ones this branch's dispatch could touch
   first: `iq_multi_parity` (+ its `_kq_nov2k` / `_kq_swiglu` / `_sm75_mma` arms), `native_grouped_parity`,
   `s2_expert_grouped_parity`, the nine `native_expert_parity_*`, `shared_expert_parity`, `batch_rows_parity`,
   `cuda_device_selftest`.
5. Carried over, unchanged by this branch: the sm_61-target compile (CUDA 12.x, not on this box), the HIP
   compile (no hipcc/ROCm here), the sm_75-expert-mma card half.

## 6. Open questions

1. `native_expert_sm75_mma_takes()` (the query `iq_multi_parity` and the card tests use) does not consult the
   precedence: with both grp switches on it still reports the mma branch takes a covered layout, while the
   dispatch yields to grp. Left as is (a bench/card-test query, and gating it would need the predicate in the
   Flash-Next geo's copy too); if the manager's card tests ever run with the grp switches on, the query's answer
   and the dispatch will disagree - noted here, not fixed.
2. The parity test's T4 reference is KQL's output (the Turing default with the switches off) rather than the
   per-entry kernels' - both are row_dot bits, so the bound covers it, but the dump arm's stderr will show the
   KQL takes. If the manager wants the reference to be the per-entry kernels' on a T4, `SAGUARO_KQL=0` in the
   dump arm's environment does it (the check arm is unaffected - grp wins either way).
3. `bench/card-1310/ports.py` has no port entry for the new switch (the plan does not name it; the P40
   `sm61-expert-grp` entry stays as it is). If the A/B joins the card runner's table, the T4 arm needs one
   (`hosts: ("t4",)`, companion `SAGUARO_SM61_DEFAULTS=1`, gate = the two log lines).
4. CHANGELOG.md carries no bullet (the plan does not ask; the house adds the bullet with the measured numbers,
   which the card A/B has not produced yet).
5. The two pool-test failures (§3): if the manager's base build on this host fails them too, they close as
   host-known; if not, they deserve a second look (the sources are identical, so the expectation is the former).
6. The `sm61_grp_dev_class` cache is per process; an engine that changes `CUDA_VISIBLE_DEVICES` after the first
   expert call would keep the first card's class - the same shape every per-device cache in this file has
   (`gu_swiglu_on`, `sm75_mma_device`), so no new behaviour, noted for completeness.

## 7. Constraints observed

No GPU, no engine, no nvidia-smi load (stub on PATH); no sub-agents; no questions asked; relative paths only
(the one `$PWD` use is the worktree's own path for the cmake cache vars); no `cd`, no `git stash`, no `git add -A`
(every commit named its paths; this report is force-added past the shared `info/exclude` that names it, the house
way); scratch/ (the build tree, the llama.cpp fetch, the stub, the logs, the classifier and runner scripts) stays
out of git; no attribution lines. PLAN-sm61-grp-sm75-optin.md and ref/ stay untracked.