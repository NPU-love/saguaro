# REPORT-p4-unit-12.md - P4 item 1's twelfth step: the chunk plan out of QFN main() (mem/, R35)

The plan (`PLAN-p4-unit-12.md`): move the map's R35 - the prefill chunk plan - out of
`engines/qfn/src/program/generate.cpp`'s `main()` into `engines/qfn/src/mem/` as
`strata::mem`, the unit-5/6/7 way (one verbatim move commit, header + namespace, call sites
unchanged, separate from any cleanup), behaviour identical, checked by CPU build + ctest, the
launch-order check p4-unit-1 used, a CUDA sm_75 build of saguaro-qfn and the HIP syntax check;
then this report (regions moved, lines, expected conflicts with units 8-13) and its commit.
Named paths, plain commit messages, no attribution lines, no push. Unattended: no questions
asked, every deviation disclosed in section 7.

Move commit: `d55d9edda` (7 files, +543/-327). This report: the second and last commit.

## 1. The unit and why

The map (`ref/REPORT-p4-split-map-2.md` section 7, "Unit 12 - mem/ (M14's now-eligible
core): R35 the chunk plan") assesses this unit **"Rank 5 - collision-free"**, **"GPU owed:
none"**, **dev=2 (comments)**, and states **"no active branch touches R35 or these envs
(p3-engine-settings' single commit hits R85/R10 only)"**. The first map's M14 defers R36
(kvg backing), R49 (vision loan) and R54 (give-way) to Wave 4 - "R35 is not deferred". The
map's two structural notes - "host_plan_chunk takes its chunk parameters by value;
request_chunk is pure" - are preserved (section 2), and its state-struct sketch
`ChunkPlanState { strata::core::ExpertCache& xcache (R33@8503 - stays in main until M13),
const int64_t& kAutoLendPct }` names the two reference members the map itself calls
"the unit-5/7 pattern (a state struct holding an out-of-unit reference is how
PromptPoolState/DecodeTurnState already work)"; both are present with exactly those types
(chunk_plan.hpp:46-47). The struct grew to 21 members because every other `[&]` capture had
to become one too (section 2, deviation 7.3).

**Coordinates.** The map's line numbers are stale for this base - the plan says so ("Line
numbers are the map's base - find by symbol"), and the map's own "current 10371-10712 (342
lines)" is the *first* map's coordinates, not int-14f's. The region was located by symbol at
base `e4bfb933b6` (int-14f): **generate.cpp lines 11271-11591, 321 lines**, anchored by the
region map's own R35 manifest anchor (`("R35", "plan_lend", "lam")`, tools/gen_region_map.py:81)
and confirmed by the extent survey (the region runs from the `slots_from_bytes` lambda to the
end of `host_plan_chunk` + the plan's input line). The map's contents list reconciles against
what is actually there - section 7.3.

**Contents as found** (base extract `scratch/p4/base_region.txt`, 321 lines): 8 top-level
lambdas (`slots_from_bytes`@3, `bytes_from_slots`@16, `lend_slots`@22, `request_chunk`@27 -
capture-free, `equal_chunk`@50, `planned_chunk`@59, `plan_lend`@142, `host_plan_chunk`@234),
the `equal_chunks` lazy static@45 (`static const bool equal_chunks = [] {...}`),
`biggest_chunk`@133 (the `auto&&`-parameter lambda), the four nested lambdas the map lists
(`old_rule`@145, `room_of`@184, `scan`@190 - all inside `plan_lend`'s body; `add`@271 - inside
`host_plan_chunk`'s), the region's imperative ceiling statements@82-126 (the SPLIT_CHUNK16K
arm, the #2090 gfx12 arm, the auto-cap clamp, the scan that picks the ceiling), the two dev
comments (the 0.1.44 chunk-pipeline comment and the #2090 comment - both inside the ceiling
statements), and the two declarations that stay (section 2): `kAutoLendPct` + its comment and
the `auto_ceiling` declaration@81. The elastic K/V preamble (the `guard_loans`/`guard_regions`/
`KvGrow` comment + statements) sits directly after the region and stays - R36/Wave-4 territory,
not this unit's.

**Env reads.** The map's unit-12 row says "The 7 env reads move with the plan" and lists
`SAGUARO_PREFILL_LEND_PCT` among them - while the same row says "The kAutoLendPct definition@10442
stays in main: R37 (@11057/11483/11515/11621), R49 (@16341) and R82 (@29740) consume it". The
`SAGUARO_PREFILL_LEND_PCT` read lives inside the `kAutoLendPct` definition, so the two halves of
the row contradict each other. Resolved in favour of the specific (deviation 7.1): **6 reads move
with the code** (`SAGUARO_QFN_EVEN_CHUNKS`, `SAGUARO_PREFILL_EQUAL`, `SAGUARO_SPLIT_CHUNK16K`,
`SAGUARO_GFX12_CHUNK`, `SAGUARO_PREFILL_HOST_PLAN`, `SAGUARO_PREFILL_PLAN_TOKS` - all inside the
moved bodies) and **`SAGUARO_PREFILL_LEND_PCT` stays in main** with `kAutoLendPct`, exactly as
the map's R37/R49/R82 note requires. The ledger follows that resolution (section 2).

**Device assessment.** The moved code is host-only planning arithmetic - mechanically verified
device-free (section 4, arm 1: zero `cuda*`/`hip*`/`cu*` calls, zero `<<<`/`__global__`/
`blockIdx`/`threadIdx`/`cudaMemcpy`/`cudaDevice`, and zero `#if` conditionals once comments are
stripped; the 6 "cuda" tokens in the new files are all prose comments, including the region's
own two dev comments). It is nevertheless **not a CPU-library unit**: the moved bodies call
`strata::prefill::Prefill` (the loan prices, the ring's budget), whose header reaches
`<cuda_runtime.h>` via `prefill.hpp -> session.hpp` - the coupling `REPORT-p4-unit-1.md`
section 2 names - so the new `strata_mem` library joins the GPU gate beside `strata_prefill`,
has no CPU test seat, and the Metal build compiles the file under `metal_compat` (section 2).
The map's "GPU owed: none" is about correctness (nothing numerical or device-side moved); the
platform-build confirmations this host cannot run are listed in section 5, per the house pattern.

## 2. The move (d55d9edda)

7 files, +543/-327, one commit, no cleanup mixed in (the plan: "separate from any cleanup"):

| file | change |
|---|---|
| `engines/qfn/include/strata/mem/chunk_plan.hpp` | new, 160 lines: the `ChunkPlanState` struct (21 members), the 10 function declarations, and `biggest_chunk` as a header-inline `template <class F>` |
| `engines/qfn/src/mem/chunk_plan.cpp` | new, 330 lines: `strata::mem`'s 10 functions - `slots_from_bytes`, `bytes_from_slots`, `lend_slots`, `request_chunk`, `equal_chunks`, `equal_chunk`, `planned_chunk`, `chunk_ceiling`, `plan_lend`, `host_plan_chunk` |
| `engines/qfn/src/program/generate.cpp` | +33/-321 (33,427 -> 33,139 lines): the include, the region removal, the state construction at the region's exact position, the 19 qualified call-site rewrites |
| `engines/qfn/CMakeLists.txt` | the `strata_mem` STATIC library inside the GPU gate (PUBLIC `include` + `_strata_gpu_include_directories`, PUBLIC link `strata_prefill`) + `strata_mem` on the `strata` link list |
| `engines/qfn/metal/CMakeLists.txt` | `${S}/mem/chunk_plan.cpp` on the Metal host list, after the `sched/group_policy.cpp` line, with the not-CPU-only/metal_compat note |
| `config/env_reads_allow.txt` | +6/-5 via the house tool (`python3 tools/check_env_ban.py --write`): the 6 moved reads' new `(engines/qfn/src/mem/chunk_plan.cpp, name)` pairs in, the 5 stale `generate.cpp` pairs out; the `(generate.cpp, SAGUARO_GFX12_CHUNK)` pair stays (the read at generate.cpp:4355 remains) and `(generate.cpp, SAGUARO_PREFILL_LEND_PCT)` stays (section 1) |
| `tools/gen_region_map.py` | +1: the MOVED dict gains `"R35": "engines/qfn/src/mem/chunk_plan.cpp"` (unit-8's R18/R19 entry pattern; the dict's lookup takes the MANIFEST anchor - `plan_lend` - which resolves in the new home at def@149 range 149-225, `(moved: ...)`; `--check` rc 0, zero MISSING) |

**The state struct.** `ChunkPlanState` is what the region's `[&]` captures became (the
unit-5/6/7 pattern): every reference binds the same `main()` local the capture had, seeing every
later write, as the capture did - the region-seat comment in generate.cpp says exactly that.
21 members: the map's two sketch members with the map's exact types (`strata::core::ExpertCache&
xcache` - R33's cache, stays in main until M13; `const int64_t& kAutoLendPct`), `int64_t&
auto_ceiling` (by reference - `chunk_ceiling`'s writes land on main's local, and the serve loop
reads it past the region at generate.cpp:11644 and 12174, post-move coordinates), the eight
`Options`/plain captures (`g`, `ss`, `srcp`, `src`, `multi_gpu`, `o.prefill_auto`,
`o.prefill_auto_max`, `o.prefill_auto_cap`, `o.max_context`, `o.prefill_chunk`,
`o.prefill_gfx12_16k`, `o.resident_cpu_experts`, `o.native_preset`, `o.pack`, `o.ple_gguf` -
the Options fields by value, as the capture's copies were read), and the three injected
dependencies (below).

**The disclosed rewrites** - the complete list, each verified by the verbatim check (below):

1. **The captures -> the 21-member struct**, passed `const&` to each qualified call. The map's
   2-member sketch is the subset it named; the other 19 members are the region's remaining
   captures (deviation 7.3).
2. **The three generate.cpp anonymous-namespace dependencies, injected per the unit-7 pattern**
   (chunk_plan.hpp:64-66): `mem_sample()`'s available-MiB fallback rides in as
   `std::function<uint64_t()> host_avail_mib` (bound in main to `[] { return mem_sample().avail_mib; }`);
   `drive_read_gbps` as `std::function<double(const std::string&, std::string&)>` (bound to a
   forwarding lambda); `g_last_h2d_gbps` as `const double&` (R25's global - it stays in
   generate.cpp, a later wave's territory; unit 8 does not move it, verified at the merge
   simulation, section 6). These are R18/R19/R25's territory - units 8's and a later wave's -
   so the moved code cannot call them directly; the struct carries them one indirection later,
   exactly as unit-7's `DecodeTurnState` carried `pump`/`pipe_inflight`.
3. **`biggest_chunk` -> header-inline `template <class F>`**: its lambda's `auto&& ok` parameter
   cannot be split from its body, so the one function whose signature is generic lives in the
   header (the body is verbatim, 10 lines).
4. **`equal_chunks` (the `static const bool` lazy static) -> `bool equal_chunks()` accessor**:
   preserves the first-use static initialisation (the base's `static const bool equal_chunks = []
   {...}` runs once, on first use, inside the same call); the call site becomes
   `strata::mem::equal_chunks()`. The map's contents list names `equal_chunk` but not
   `equal_chunks`; both moved (deviation 7.3).
5. **The region's imperative ceiling statements -> `void chunk_ceiling(const ChunkPlanState& st)`**
   (a new name - deviation 7.3): the statements are verbatim at main's indent (base extract
   lines 82-126, 47 lines per the verbatim check), with `st.` qualification on the state reads,
   `lend_slots(st, ...)` at the call sites, and `st.host_avail_mib()` for the `mem_sample()`
   fallback. The two dev comments move inside it, verbatim.
6. **The 19 call-site rewrites**: same statement, same position, same condition - only the callee
   qualified `strata::mem::` and the struct added as the new argument (the unit-5/6/7 practice:
   unit-5 "the 6 call lines rewritten qualified, arguments and positions unchanged", unit-6's
   single site, unit-7's single site; the plan's "call sites unchanged" is read as that practice -
   deviation 7.4). Enumerated from the diff: `plan_lend` x4, `lend_slots` x4, `request_chunk` x3,
   `planned_chunk` x2, `host_plan_chunk` x2, `equal_chunks` x1, `equal_chunk` x1,
   `bytes_from_slots` x1, `biggest_chunk` x1 (= 19), plus the new `strata::mem::chunk_ceiling(chunk_plan);`
   call at the region's exact position and the `strata::mem::ChunkPlanState chunk_plan{...}`
   construction (5-line comment + 7-line construction + 1 call = 13 region-seat lines). The 33
   insertions are exactly 1 include + 13 region-seat + 19 rewrites; the 321 deletions are exactly
   the region (11271-11332 + 11352-11591). Nothing else changed - reviewed hunk by hunk.
   `slots_from_bytes` has no main() call site (it is called only from inside the moved bodies -
   `lend_slots`/`bytes_from_slots`'s pricing path), so it contributes no rewrite.

**What stayed in main(), and why** (the map's own notes plus the code's readers):

- `kAutoLendPct` + its comment: the map - "The kAutoLendPct definition@10442 stays in main: R37
  (@11057/11483/11515/11621), R49 (@16341) and R82 (@29740) consume it - and it is NOT R30's
  separate region-local@6110 (same formula, two definitions; section 10 Q2)". The state carries
  it by `const int64_t&`.
- The `auto_ceiling` declaration (base line 11351, post-move 11290): read outside the region at
  post-move generate.cpp:11644 (`const int64_t bound = o.prefill_auto ? auto_ceiling :
  o.prefill_chunk;`) and 12174 (`return strata::mem::biggest_chunk(auto_ceiling, ...)`); the
  state carries it by `int64_t&` so `chunk_ceiling`'s writes land on main's local.
- The elastic K/V preamble (`guard_loans`/`guard_regions`/`KvGrow`): R36/Wave-4 territory per the
  map's M14 deferral note - not this unit's to move.
- `SAGUARO_PREFILL_LEND_PCT`'s read (inside `kAutoLendPct`) - section 1's resolution.

**The verbatim check** (`scratch/p4/check_verbatim.py`, the base region extract
`scratch/p4/base_region.txt` vs the new files): **FAILS: 0** - all 11 compared blocks identical
modulo exactly the disclosed rewrites above (blank lines between functions dropped from both
sides): `slots_from_bytes` (+doc comment) 12 lines; `bytes_from_slots` (+comment) 12; `lend_slots`
3; `request_chunk` (+comment) 9; `equal_chunks` (+comment) 19; `equal_chunk` 5; `planned_chunk`
(+comment) 8; `chunk_ceiling` (base 82-126, statements keep main's indent) 47; `biggest_chunk`
(header template) 10; `plan_lend` 77; `host_plan_chunk` (+comment) 103.

**The ledger and the map tool.** `config/env_reads_allow.txt` was regenerated with the house
tool (`--write`), not hand-edited: the diff is exactly the 6 new `mem/chunk_plan.cpp` pairs in
and the 5 stale `generate.cpp` pairs out (+6/-5, no re-sorting noise), and `check_env_ban` went
rc 1 (expected: 6 new reads, 5 stale pairs - the pre-update run is logged at
`scratch/logs/env_ban.log`) to **rc 0** ("env ban: 3144 reads, all in the allowlist (2289
pairs)", zero stale). Precedent: unit-10's branch updated the ledger for its two moved reads in
its move commit ("CFG-2, a read that moves is a read that gets reviewed"); unit-8's did not (its
`SAGUARO_SSD_GBPS` pair goes stale on its branch - unit 8's integration problem, disclosed
there). The int-14d precedent (the integrator regenerates once with `--write`) lands the same
pairs either way; this branch is lint-clean under both readings (deviation 7.6).
`tools/gen_region_map.py`'s MOVED dict gained the R35 entry per unit-8's pattern - without it the
tool reports R35 MISSING (`--check` rc 1); with it, **rc 0, zero MISSING**, the anchor resolved
in its new home. Unit-8's and unit-10's reports both disclose the append-vs-append MOVED conflict
this creates at integration (section 6).

**EOF newlines.** Both new files end without a trailing newline (last byte `m`, 0x6d), matching
the tree's pattern (826 files tree-wide lack it) and unit-7's section 7.9 / unit-8's section 3
stance: a dedicated pass is the right vehicle, not a partial fix here. A next-cleanup nit.

## 3. Tests (CPU only + the plan's CUDA build, the plan's named checks, one at a time)

cmake 3.31.6, ninja 1.12.1, g++ 14.2.0 (Debian 14.2.0-19), nvcc 13.1 (cuda_13.1.r13.1, at
/usr/local/cuda-13.1/bin/nvcc - not on PATH, used by the absolute path the plan names). Every
log is under `scratch/logs/`; the build trees are `scratch/build-p4u12-base` (CPU, pre-move
baseline), `scratch/build-p4u12-new` (CPU, post-move fresh) and `scratch/build-p4u12-cuda`
(CUDA sm_75). **The CPU build does not compile the moved files** - `strata_mem` joins the GPU
gate (section 1) - so the CPU suite is the regression baseline and the CUDA sm_75 build is the
compile/link proof for the new code, exactly as unit-8's section 3 shapes its arms.

| check | command | result |
|---|---|---|
| CPU configure (baseline) | `cmake -S engines/qfn -B scratch/build-p4u12-base -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - the default) at the pre-move tree | rc 0 (`scratch/logs/base_configure.log`) |
| CPU build (baseline) | `cmake --build scratch/build-p4u12-base -j 8` | rc 0, **353/353** steps, zero warnings (`scratch/logs/base_build.log`) |
| CPU ctest (baseline) | `CUDA_VISIBLE_DEVICES= ctest --test-dir scratch/build-p4u12-base -j 8` | 143 tests: **137 passed, 4 GPU-gated skipped, 2 failed**. The 2 failures are this host's known env pair: **#113 pool_tasks_test (Timeout)** + **#130 pool_cores_test**; the 4 skips are #124 expert_multi_test, #126 native_hadamard_test, #127 tq_cpu_parity, #128 tq_cpu_parity_avx2. One for one with p4-unit-3/4/5/6/7/8's baselines on this tree generation (int-14f carries 143 tests) (`scratch/logs/base_ctest.log`) |
| post-move incremental build + ctest | `cmake --build scratch/build-p4u12-base` + the same ctest line | build rc 0 (`ninja: no work to do` - the CPU tree never compiled the moved files, section 3's premise); ctest identical to the baseline: 137 passed + 4 skipped + the same 2 known failures, one for one (`scratch/logs/post_build.log`, `scratch/logs/post_ctest.log`) |
| CPU build + ctest (post-move fresh) | fresh configure + `cmake --build scratch/build-p4u12-new -j 8` + ctest | build rc 0, 353/353, zero warnings; ctest **140/143**: the known pair (#113/#130) **plus #58 platform_numa_test, which passes when re-run alone** - the documented load-flake (REPORT-p4-unit-1's record; the CPU tree compiles none of the diff, so the failure cannot be attributed to it; re-run verified, `scratch/logs/new_ctest.log`) |
| syntax checks (the fast pre-check) | `g++ -std=c++20 -fsyntax-only` over `engines/qfn/src/program/generate.cpp` and `engines/qfn/src/mem/chunk_plan.cpp` with `-I engines/qfn/metal/include/metal_compat -I engines/qfn/metal/include -I engines/qfn/include -I runtime/{artifact,conv,exec,mem,platform,sample,sched}/include -I include -I src -DCUDART_VERSION=12060 -DSTRATA_VERSION='"0.1.48"'` | rc 0, zero output both (unit-1..7's metal_compat-stub method; `scratch/logs/syn_gen.log`, `syn_chunk.log`). Extra assurance beyond the plan's named checks - the CUDA build below compiles both TUs for real with the real CUDA headers (unit-8's stronger method; noted there, int-14f's generate.cpp gained includes the stub predates - this is the fast pre-check either way) |
| **CUDA sm_75 build of saguaro-qfn** (the plan's named check) | `cmake -S engines/qfn -B scratch/build-p4u12-cuda -G Ninja -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75` + `cmake --build scratch/build-p4u12-cuda --target strata` | configure rc 0; build **rc 0** (`scratch/logs/cuda_configure.log`, `cuda_build.log`, `cuda_rc.txt`). **saguaro-qfn linked (117,530,760 bytes)**; `strata_mem.dir/src/mem/chunk_plan.cpp.o` compiled + archived under CUDA with **zero warnings from either new file** (`grep` over the log for `chunk_plan`/`generate.cpp` warnings: the only hit is the pre-existing one below); no `undefined reference` anywhere - the moved bodies' `strata::core::sample_host_memory` / `strata::kernels::cpu::expert_layout` / `strata::prefill::Prefill` / `strata::program::prefill_plan` references all resolve through the `strata` link list (`strata_engine` before `strata_mem`, `strata_mem` PUBLIC-linking `strata_prefill`). The one generate.cpp warning (`-Waddress` at 19951, `why == "no VRAM for its YaRN RoPE rows"`) is **pre-existing**: the same line at base 20239 (the -288 shift), and unit-8's report confirms the identical warning at their 20017/HEAD:20239 - not introduced, not touched by this diff |
| HIP syntax check (the plan's named check) | `python3 tools/check_hip_compat.py` | **rc 0** - with the scope note unit-8's section 3 carries: the tool scans the top-level `src`/`include`/`tests`, not `engines/qfn`, so it is a no-op for this move's files; `tools/hip_syntax_check.py` covers top-level `.cu` only and needs ROCm (absent on this host). The real hipcc/ROCm compile is owed - section 5. The file itself is build-invariant: zero `#if` conditionals (section 4, arm 1), so the HIP arms add nothing this g++ arm did not exercise |
| `gen_env_switch_table --check` | `python3 tools/gen_env_switch_table.py --check` | rc 0 (`scratch/logs/env_switch_check.log`) - the 6 moved reads' switch-table arms unchanged (the reads moved, the names and semantics did not) |
| `check_env_ban` | `python3 tools/check_env_ban.py` before / after the ledger update | before: **rc 1, expected** - 6 new `(engines/qfn/src/mem/chunk_plan.cpp, name)` reads (lines 79/80/106/121/248/264 of the new file) + 5 stale `generate.cpp` pairs; the `(generate.cpp, SAGUARO_GFX12_CHUNK)` pair stays valid (the 4355 read remains). After `--write`: **rc 0**, 3144 reads, 2289 pairs, zero stale (`scratch/logs/env_ban.log`, `env_ban_final.log`) |
| `gen_region_map --check` | `python3 tools/gen_region_map.py --check` (default file) | **rc 0, zero MISSING** - R35 resolves via the MOVED entry: `plan_lend [lam] def@149 range 149-225 (moved: engines/qfn/src/mem/chunk_plan.cpp)` (`scratch/logs/regionmap_check.log`). Note the tool's MOVED lookup only fires for the default `--file` path (gen_region_map.py:275, `path == DEFAULT_FILE`) - an explicit relative `--file` silently skips it; unit-8's report does not carry this, worth knowing for the next unit |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order' tests/ engines/qfn/tests/ serve/ tools/` | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1..8 re-verified); the substitute arms are section 4 |
| source-text pins | grep over `serve/ tools/ tests/ engines/qfn/tests/ runtime/` for the moved names | no test or tool C++-links a moved name. The only hits are benign: `tools/gen_region_map.py`'s MANIFEST anchor + the new MOVED entry (the intentional tracking, unit-8's section 3 pattern); `engines/qfn/tests/hy4_kernels_test.cu`'s `test_lend_slots()` (its own unrelated function - the substring `lend_slots`); `engines/qfn/tests/program/prefill_plan_test.cpp` (the substring `prefill_plan`, a different unit's name). No pin on `ChunkPlanState`, `chunk_ceiling`, `plan_lend`, `host_plan_chunk`, `planned_chunk`, `equal_chunk(s)`, `slots_from_bytes`, `bytes_from_slots`, `request_chunk`, `biggest_chunk` |
| generated-file / engine diff | `git diff --stat e4bfb933b6..HEAD -- serve/` | 0 lines - no generated file, no serve diff. `engines/qfn/serve/` and `tools/saguaro/extract_qfn_engine.py` do not exist in this tree (verified), so the generator path is not applicable - the int-14d record's shape; `serve/qfn_engine.py` was never hand-edited (it is not there to edit) |
| no test added or weakened | - | pure verbatim move (the map: no behaviour change; "GPU owed: none"); the ctest suite's count is unchanged at 143 and nothing was answered -> refused. (Unit-7 added +5 arms for its new struct; this move adds no new behaviour to arm - the moved code is the same statements, and the struct's references are pinned by the existing suite's engine-level runs on the card hosts) |

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1..8 did - the grep above,
0 matches). What was checked instead, for "no kernel launch order changes" - p4-unit-1's three
arms, as unit-7's and unit-8's section 4:

1. **The moved code contains no kernel launch, no CUDA call and no device interaction at all.**
   Mechanical (comments stripped, identifier-followed-by-`(` grep over both new files): zero
   `cuda*`/`hip*`/`cu*` calls, zero `<<<`, `__global__`, `blockIdx`, `threadIdx`, `cudaMemcpy`,
   `cudaDevice` - and zero `#if` conditionals, so the file is build-invariant across the
   CUDA/HIP/Metal/Windows arms (the header-side guards live in `prefill.hpp`/`session.hpp`,
   untouched). The 6 "cuda" tokens in the new files are all prose comments - including the
   region's own two dev comments (the 0.1.44 chunk-pipeline note and the #2090 note), which the
   move preserves verbatim inside `chunk_ceiling`. The `strata::prefill::Prefill` calls the
   bodies make (`ring_default_slots()`, `set_ring_budget()`) are host-side budget bookkeeping -
   the device work sits in the untouched callees. The moved code is env reads, arithmetic,
   cache-slot pricing and two `fprintf` sayings - it cannot reorder a launch.
2. **The 19 call-site lines are the same statement in the same position with the same condition** -
   only the callee name is qualified `strata::mem::` and the struct added as the new argument.
   The diff was reviewed hunk by hunk (section 2, rewrite 6): the 33 insertions are exactly
   1 include + 13 region-seat lines + 19 qualified rewrites; the 321 deletions are exactly the
   region. No call site moved, changed condition, or changed argument order.
3. **No compile flag, kernel source, or kernel-target input changed.** The move's CMake change
   adds a host library (`strata_mem`) inside the GPU gate and appends it to the GPU-gated
   `strata` binary's link list - `grep` over the CMake diff for
   `CUDA_ARCH|sm_|ARCHITECTURES|add_compile|target_compile|.cu|kernel|SAGUARO_ENABLE|CMAKE_CXX_FLAGS|CMAKE_CUDA_FLAGS`
   returns nothing (rc 1): no kernel target, no file list, no flag, no arch change. The Metal
   host list gains the file under `metal_compat` beside the prefill sources (a host-source list,
   not a kernel target). G0's premise holds (as p4-unit-4/6/7/8's); the card-side G0
   confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

The map assesses **"GPU owed: none"** for this unit's *correctness* - the moved code is
host-only planning arithmetic (no numerics, no kernel, no device path, no behaviour change: it
is the chunk-plan machinery, moved verbatim, the two dev comments preserved), and the CUDA sm_75
build (section 3) already confirms the CUDA arm compiles + links. What is owed is platform-build
confirmation the agent's host cannot run, listed per the house pattern (unit-7's section 5,
unit-8's section 5):

1. **The `strata` target's real builds with the moved file** on the hosts this one is not:
   **HIP (hipcc/ROCm)** - the gfx906/gfx1201 arms; the file has zero `#if` conditionals, so the
   HIP arms are plain C++20 plus the headers' own guards (`check_hip_compat` rc 0 but scans
   top-level only; `tools/hip_syntax_check.py` needs ROCm, absent here - section 3); **Metal
   (macOS)** - no macOS on this host; the file joins the Metal host list under `metal_compat`
   like the prefill sources above it; **Windows clang-cl** - zero `_WIN32` conditionals in the
   moved files (verified), plain C++20, build-invariant; and the **`SAGUARO_QFN=ON` parent**
   build (the one-CMake path, where ggml is the top's).
2. **G0 on the CUDA/HIP arms** (G1 not owed - no numerics, no kernel change, no behaviour path
   changed; the map: "GPU owed: none").
3. **The host-env pair's card-side status** (pool_tasks_test Timeout + pool_cores_test - this
   host's known pair, one for one across p4-unit-3/4/5/6/7/8's baselines and post-moves, and
   the #58 platform_numa_test load-flake re-verified here; whether they pass on a card host is
   the manager's to confirm).
4. **The engine run** - the map owes none for correctness, but the moved code is on the prefill
   planning path, so the card-side engine run (the manager's, per the run instructions) is the
   behavioural confirmation that the plan's "behaviour identical" holds end to end.
5. **`config/env_reads_allow.txt` at integration** - this branch's ledger is updated and lint-clean
   (section 2); the integrator may still regenerate once with `--write` at merge time (the
   int-14d precedent) - the same pairs land either way (deviation 7.6).

## 6. Expected conflicts per active branch

`git merge-tree --write-tree` at the branches' **current** tips, with the merged blobs extracted
and sanity-checked. Branch states surveyed: unit-8 `89a9e157e` (move `df6248e79f` + report),
unit-10 `f7b4a6023` (move `73cf6b502` + the MOVED-dict commit - **the tip moved during this
unit**: the early survey saw `73cf6b502` alone; the simulations below are at the current tip,
the p4-unit-7/8 review-N5 pattern), units 11 and 13 at `e4bfb933b` == base (no commits yet -
nothing to simulate), unit 9 has no branch yet.

**vs unit-8 (R18+R19 -> `strata/platform/host_telemetry.*`): 3 files, 4 conflict regions.**

1. `engines/qfn/src/program/generate.cpp`, the include block - both branches insert at the same
   seat (before `strata/core/arch_defaults.hpp`). **Union: keep both includes** (mine:
   `strata/mem/chunk_plan.hpp`; theirs: `strata/platform/host_telemetry.hpp`).
2. `engines/qfn/src/program/generate.cpp`, the region - **modify/delete**: unit-8 qualifies the
   R18/R19 call sites *inside this unit's region* (their hunks at base 11372/11522 -
   `strata::platform::mem_sample()` in the #2090 arm and the serve-loop reader), while this move
   deletes those statements (they moved to `chunk_plan.cpp`, the `mem_sample()` fallback carried
   by the injected `host_avail_mib` callable). **Resolution: keep ours (the deletion)** - the
   moved code already carries the injection. **Semantic fix owed at integration (disclosed):**
   the state construction's two lambda bindings (resolved-file lines 11078-11079) must be
   qualified - `[] { return strata::platform::mem_sample().avail_mib; }` and
   `[](const std::string& path, std::string& why) { return strata::platform::drive_read_gbps(path, why); }`
   - because unit-8's move removes the anonymous-namespace originals from generate.cpp; the
   `g_last_h2d_gbps` binding needs no fix (R25 stays in generate.cpp - verified: the resolved
   file still defines it at 2579). This branch cannot pre-apply the fix: `strata::platform::*`
   does not exist here (unit-8's files are not in this history). Two lines, the integrator's.
3. `engines/qfn/CMakeLists.txt`, the `strata` link line - **union**:
   `strata_platform strata_engine strata_prefill strata_spec strata_turbo strata_sched strata_mem
   ${_strata_gpu_runtime_target}` - unit-8's platform-before-engine order preserved (their
   report: that order resolves `memory_source_name`); `strata_mem` last before the runtime
   target; no new order obligation (`strata_mem` PUBLIC-links `strata_prefill`, and its
   engine/core/kernels references resolve through `strata_engine` ahead of it - the CUDA build
   proves the order on this branch). The two library *blocks* (theirs `strata_platform`, mine
   `strata_mem`) auto-merge - different seats.
4. `tools/gen_region_map.py`, the MOVED dict - **append-vs-append after R31** (theirs: R18/R19;
   mine: R35). **Union: keep all** - the benign class unit-8's and unit-10's reports already
   disclose ("keep both/all").

**Simulated resolution verified** (the unit-8 section 6 pattern - resolve, then sanity-check the
merged generate.cpp): include union + region keep-ours -> **0 conflict markers, 32,917 lines,
the `ChunkPlanState` construction + the `chunk_ceiling` call present, the old `plan_lend` lambda
gone, 20 qualified `strata::mem::` call tokens (19 rewrites + chunk_ceiling), 0 unqualified
`lend_slots(` left in main, both includes present** (`scratch/logs/m8_gen_merged.cpp`,
`m8_gen_resolved.cpp`). The two-line semantic fix above is the only thing between that resolution
and a compiling merged tree.

**vs unit-10 (R22 -> `strata/conv/checkpoint.hpp`): 1 file, 1 conflict region.**

1. `tools/gen_region_map.py`, the MOVED dict - append-vs-append (theirs: R22 `CheckpointPool`;
   mine: R35). **Union: keep all.**
- `config/env_reads_allow.txt` **auto-merges clean** (verified): their conv/ pairs + the
  `SAGUARO_ADAPT_JOB_CPU` removal vs my mem/ pairs + the 5 generate.cpp removals - disjoint
  hunks. `engines/qfn/src/program/generate.cpp` **auto-merges clean** (verified): their R22
  region + the 12 using-declarations miss my hunks entirely. No new-file collision (`conv/` is
  theirs, `mem/` is mine alone).

**Units 11, 13 (tips == base, no commits) and unit 9 (no branch).** Nothing to simulate yet.
Predicted class when they land, per the map's "no active branch touches R35 or these envs"
(re-verified against 8/10's hunks): their regions miss R35 and my call sites; the shared surface
is the CMake `strata` link line (union) and the MOVED dict (append-vs-append, keep all) - the
benign class. Unit-8's report discloses the same shape against the six legacy branches.

**The `REVIEW-RESULT.md` conflict is structural** (every unit's review overwrites the shared
file - unit-8's section 6); not in this diff.

## 7. Open questions, deviations

1. **The map's env contradiction** (section 1): the unit-12 row says the 7 env reads move *and*
   that `kAutoLendPct` stays in main - but `SAGUARO_PREFILL_LEND_PCT`'s read lives inside the
   `kAutoLendPct` definition. Resolved in favour of the specific: 6 move, `SAGUARO_PREFILL_LEND_PCT`
   stays with `kAutoLendPct` (the map's own R37/R49/R82 note is the more specific statement, and
   the state carries `kAutoLendPct` by reference either way). The ledger reflects it: the
   `(generate.cpp, SAGUARO_PREFILL_LEND_PCT)` pair stays.
2. **The map's coordinates are stale** for this base ("current 10371-10712 (342 lines)" vs the
   located 11271-11591, 321 lines at `e4bfb933b6`). Located by symbol per the plan's instruction,
   the method units 3-8 used when the map's coordinates drifted. The 21-line difference is the
   region's drift between the first map and int-14f, not a contents difference (the contents list
   reconciles - 7.3).
3. **The map's contents list vs what moved.** The list's `old_rule`, `room_of`, `scan`, `add` are
   nested lambdas inside `plan_lend`'s and `host_plan_chunk`'s bodies - they ride along verbatim
   inside their parents, not as separate functions. `chunk_ceiling` is **this move's name** for
   the region's imperative ceiling statements (base extract 82-126) - the map's list predates the
   extraction into a named function; the statements are verbatim (47 lines, main's indent kept).
   `equal_chunks` (the lazy static) is not on the map's list separately (the list names
   `equal_chunk`); both moved, the static as an accessor function (section 2, rewrite 4). The
   map's 2-member state-struct sketch grew to 21 members - every other `[&]` capture had to
   become one; both sketch members are present with the map's exact types.
4. **The plan's "call sites unchanged"** is read as the unit-5/6/7 practice the plan itself names
   ("Do it the unit-5/6/7 way"): same statement, same position, same condition - only the callee
   qualified and the struct added as the new argument (unit-5: "arguments and positions
   unchanged"; unit-6/7: "rewritten to the qualified call"). Verified hunk by hunk (section 2,
   rewrite 6; section 4, arm 2).
5. **`strata_mem` is not CPU-only** (sections 1, 3): the `prefill.hpp -> session.hpp ->
   <cuda_runtime.h>` coupling (REPORT-p4-unit-1.md section 2) puts the library in the GPU gate -
   no CPU test seat, the Metal host list joins it. A future unit that moves Prefill's host-side
   slice out would make `mem/` CPU-eligible; noted for the map's M14 successors, not acted on
   (the plan: moves only).
6. **Two files beyond "your unit's region and its new files" are in the move commit**:
   `config/env_reads_allow.txt` and `tools/gen_region_map.py`. Both are move-ledger files with
   committed precedent on this very base - unit-10 updated the ledger in its move commit, unit-8
   the MOVED dict - and without them this branch fails the two house lints (`check_env_ban` rc 1,
   `gen_region_map --check` rc 1, both verified before the updates). The ledger update followed
   unit-10's precedent (the house tool `--write`, minimal diff); the int-14d precedent (the
   integrator regenerates) lands the same pairs. Disclosed here and in section 5's item 5.
7. **Unit-10's tip moved during this unit** (`73cf6b502` -> `f7b4a6023`, their MOVED-dict commit
   landing after the early survey) - the simulations were re-run at the current tip (section 6),
   the review-N5 pattern unit-7/8's reports carry. Units 11/13/9 had nothing to simulate at
   survey time (section 6).
8. **EOF newlines**: both new files lack the trailing newline (section 2) - matching the tree's
   pattern and unit-7's section 7.9 / unit-8's section 3 stance; a dedicated pass is the right
   vehicle. A next-cleanup nit.
9. **The split-map branch is still not in this history** - the copies live in `scratch/p4/`
   (`P4-SPLIT-MAP.md`, the base region extract, the surgery and verbatim scripts), as with
   units 1-8.
10. **The `gen_region_map.py` MOVED-entry comment** says `slots_from_bytes` (the file's first
    function) where unit-8/10's entries name the MANIFEST anchor (`mem_sample`, `drive_read_gbps`,
    `CheckpointPool`); R35's anchor is `plan_lend`. Cosmetic only - the tool's lookup uses the
    MANIFEST anchor, `--check` is rc 0 either way; noted so the next unit's entry follows the
    anchor convention. Left as-is rather than spend a commit on one comment word (the plan: moves
    only, separate from any cleanup).

## 8. Rules checked

- **No GPU work**: no GPU test binaries, no engine run, no `nvidia-smi` (the CUDA sm_75 build is
  compile-only, the plan's named check); the card-side owes are listed in section 5, not run.
- **Worktree containment**: relative paths only; `scratch/` for the base extract, the surgery
  script, the verbatim checker, the merge simulations, the resolved blob, the logs and the three
  build trees (`build-p4u12-base`, `build-p4u12-new`, `build-p4u12-cuda`).
- **Named-path adds only** (never `git add -A`): the move commit `d55d9edda` carries exactly the
  7 files of section 2; this report commit carries exactly this file - force-added past the
  shared `info/exclude` that names `REPORT-p4-unit-12.md` (line 1911, `git check-ignore -v`
  verifies), the unit-7's-report-commit precedent.
- **No stash, no `pkill`/`pgrep -f`, no sub-agents, no questions asked, no attribution lines,
  no push.**
- **The plan's named checks, one at a time**: CPU build + ctest (baseline, post-move incremental,
  post-move fresh), the launch-order substitute arms (section 4 - the named test does not exist,
  re-verified), the CUDA sm_75 build with the plan's absolute nvcc path, the HIP syntax check
  (`check_hip_compat` rc 0 with the scope note; the real hipcc arm owed).
- **No test weakened**: the suite's count is unchanged at 143; nothing was answered -> refused;
  the 2 known host-env failures + the #58 load-flake are documented one-for-one against the
  baseline and the sibling units' records.
- **`serve/qfn_engine.py` untouched** (it does not exist in this tree - the generator path is not
  applicable, the int-14d record's shape); 0-line `serve/` diff; no generated file in the diff.
- **Unattended**: every judgement call is disclosed in section 7; nothing was asked.