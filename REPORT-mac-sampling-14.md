# REPORT-mac-sampling-14: the Mac sampling fix forward-ported to the 1.4 line

Base: int-14f (e4bfb933b6), branch saguaro/q1-mac-sampling-14. Ported: saguaro/q1-mac-sampling's two commits on
v1.3.11 - cc3960906a (the shared host sampler, host_sampler.hpp) and 9af1ee5cd6 (Metal's sampled / penalised /
biased picks on the host) - per PLAN-mac-sampling-14.md and the branch's own record (ref/REPORT-mac-sampling.md,
reviewed MERGE-WITH-NITS in ref/mac-sampling-REVIEW-RESULT.md). CPU only: GPU code was BUILT (nvcc 13.1, sm_75),
no GPU test binary, engine or nvidia-smi was run; the Metal engine itself was not built (no Metal toolchain on
Linux - the Mac verifies later, as the plan says). No push. serve/qfn_engine.py untouched (not in the diff).

## 1. Commits (one per step, named-path adds, no attribution, no push)

| commit | what |
|---|---|
| fe848f977 | cherry-pick of cc3960906a + the two resolutions below (R1, R2): host_sampler.hpp, sampler_parity.cpp, host_sampler_test.cpp, both CMakeLists' test registrations |
| dbbaabd54 | cherry-pick of 9af1ee5cd6 + resolution R3: verify.hpp, verify.cpp, window.cpp, generate.cpp, metal/CMakeLists.txt's engine include |
| 41ffdcb5d | tools/check_non_linux.py's include list catches up with 1.4's header graph (R4) - without it the plan's named check is blind to verify.cpp |
| 362734765 | the two generated ledgers regenerated for the port's one new env read site (R5): serve/env_switches.py +1 name, config/env_reads_allow.txt +1 pair |

## 2. Resolutions against 1.4 (what the cherry-picks did NOT apply cleanly, and why)

**R1 - the two RNG draws delegate to the runtime's one transcription (p8-one-sampler).** The branch's
host_sampler.hpp carried its own transcriptions of the kernels' `philox_uniform` / `gumbel_exp` (on v1.3.11
those were the only copies). Since int-p8a's p8-one-sampler, 1.4 has ONE home for them:
runtime/sample/include/saguaro/sample/rng.hpp (saguaro::sample), pinned bit-for-bit against the kernels' twins by
runtime/sample/tests/record_logits_gen.cpp, and strata/kernels/sampler.hpp ALIASES saguaro::sample (SamplerParams
IS saguaro::sample::Params). The ported header now forwards: host_philox_uniform / host_gumbel_exp
(engines/qfn/include/strata/kernels/host_sampler.hpp:44, :51) call saguaro::sample::philox_uniform / gumbel_exp
(include at :26); the two bodies are the same computation the header carried before (compared line by line - the
inline PhiloxRound loop vs rng.hpp's philox4x32_round with the same k0 = i, k1 = 0; gumbel_exp identical). One
transcription stays one.

**R2 - sampler_parity.cpp's conflict, and the ADL spelling.** The conflict: 1.4's sampler_parity.cpp delegated
its host twins to saguaro::sample (p8-one-sampler); the branch replaced its local copies with `using`
declarations from the shared header. Resolution: the branch side kept (sampler_parity.cpp:143-144 - the GPU parity
test now pins the DEVICE kernel against the shared sampler's mirror, the code the Metal engine samples with),
with the delegation chain recorded in the comment (:136-142); the now-redundant direct rng.hpp include dropped
(host_sampler.hpp:26 pulls it). The auto-merge kept 1.4's routed_cudaMalloc/free and mem_route include.
Second, found by -fsyntax-only: `SamplerParams` being saguaro::sample::Params makes ADL also find
saguaro::sample::apply_penalties (chain.hpp:70), so the header's two unqualified calls were ambiguous - written
`(apply_penalties)(...)` (host_sampler.hpp:84, :196), the int-14f fix's spelling for the same collision in
sampler.cu (44528be45e), with the reason at the definition (:55-59).

**R3 - the Metal engine's include path for the runtime's sampler headers.** verify.cpp (compiled into the Metal
engine) includes strata/kernels/sampler.hpp at :66 - which since p8-one-sampler includes saguaro/sample/chain.hpp
- and the port adds host_sampler.hpp at :110 (which reads saguaro/sample/rng.hpp at :26). engines/qfn/metal is a
separate CMake project and had NO runtime/sample include path (the CUDA tree gives it directory-wide,
engines/qfn/CMakeLists.txt:69; the Mac build never gained one when p8-one-sampler merged - REPORT-int-14f section
6 lists the Metal build as owed, and this gap is part of what that build would have hit first). Fixed in
engines/qfn/metal/CMakeLists.txt: strata_metal_host's PUBLIC includes gain runtime/sample/include (:158-163,
propagates to the `strata` executable that compiles generate.cpp) and the tree's host_sampler_test target gains
it beside engines/qfn/include (:89-94). Without this the Mac build fails at an include before any of the ported
code is reached.

**R4 - tools/check_non_linux.py's include list.** The plan names this tool as the CPU check; as 1.4 stood it
compiled 13 of the 32 Mac-build sources and SKIPped 19 (the control world could not find their headers:
saguaro/mem/backend.hpp via mem_route.hpp, saguaro/config/arch_rows_generated.hpp via the repo root's include/,
saguaro/sample/* via p8-one-sampler's alias) - verify.cpp among them, the very file this port edits. Its include
list now mirrors what engines/qfn/metal/CMakeLists.txt gives the same sources (repo include/, runtime/mem/include,
runtime/sample/include - tools/check_non_linux.py:157-169). After: 31 of 32 checked, 0 failed, mtp.cpp's
documented ggml skip; verify.cpp compiles in BOTH worlds under -DSAGUARO_GPU_METAL=1, so the ported Metal code in
it is compile-proven on this box.

**R5 - the two ledgers for the port's one new env read site.** host_sampler.hpp's gumbel_env (:150-156) reads
SAGUARO_SPEC_GUMBEL with a literal std::getenv - "read as sampler.cu's env_flag" (the branch's design; the
kernel's own launch wrapper does the same OR at sampler.cu:1247, `p.gumbel = p_in.gumbel || gumbel_env()`). The
1.4 literal-read scans (tools/gen_env_switch_table.py's READS, tools/check_env_ban.py on the same READS) had
never seen that read - sampler.cu reaches it through the env_flag wrapper, which neither tool matches - so the
port makes a read site visible that the ledgers predate:
- serve/test_legacy_env_warn's table pin failed (the scan gives SAGUARO_SPEC_GUMBEL, the table did not carry
  it): serve/env_switches.py regenerated (tools/gen_env_switch_table.py, +1 line, the name in its sorted place);
- tools/check_env_ban.py failed rc 1 on host_sampler.hpp:152: config/env_reads_allow.txt gained the one
  file<TAB>NAME pair via tools/check_env_ban.py --write (the diff is exactly that one line - no stale pair was
  dropped); rc 0 after. The int-14f precedent is 6a2572d852 (p4-priority-reads' SAGUARO_PRIORITY_READS meeting
  the 1.4 ban at port time). The switch itself is NOT new - settings.toml does not carry it and the settings
  conversion workstreams left it an env switch; whether to route it to settings.toml (the ban's CFG-2 direction)
  is the manager's call (section 8).

## 3. Semantic verification of the ported hunks against 1.4 (beyond the auto-merge)

Commit 2 applied with no textual conflict; every hunk was still re-read against 1.4's code:

- **run()'s Metal branch** (verify.cpp:3700-3713): the branch sits at the top of run() under
  `#if defined(SAGUARO_GPU_METAL)` with its early `return true` before the CUDA tail, as on the branch; the
  inserted spec_q_/spec_nq_ drop (:3705-3706) and `metal_sample` call (:3707) gate on head_sampling_ and run
  before the watchdog beat. The CUDA tail's own spec_q_ use (rejection sampling, :4082-4101) is unreachable on
  Metal, so dropping the q rows there is the SPEC_PROB fallback the branch documented (drafts judged by exact
  match - CUDA's rule without SAGUARO_SPEC_PROB).
- **metal_sample** (verify.cpp:4990-5008): inputs are 1.4's own - row t's logits via window_logits_row
  (unified memory, no copy), the penalty row at `hist + t * hist_len_` (set_history's buffer, hist_d_/hist_len_
  at verify.hpp:648/:652, host_view from strata/gpu/runtime.hpp:58 - metal/include, on the Metal engine's path
  through strata_gpu_metal's PUBLIC export), logit_bias_host_ (verify.hpp:663), Philox(seed, pos0 + t) via
  sp.counter = pos0 and pick's row t - sample_tokens' inputs, as run()'s CUDA tail. The greedy/penalty/bias gate
  (:4992) is the CUDA tail's own condition.
- **metal_sample_rows** (verify.cpp:5015-5049), called in batch_launch_rows' Metal branch at :5064, between
  window_run_rows and the commit ("the rows' picks are final"): S <= 8 there and b_out_ is int32_t[8]
  (verify.hpp:559); a greedy slot without penalties keeps the window's pick (:5027's `continue`); the slot's
  rows are consecutive (window.cpp's run_rows groups them and refuses otherwise, :1958-1977), so `first` is the
  group start; penalty_rows is 1.4's runtime copy (sampler.hpp:119's `using saguaro::sample::penalty_rows`,
  chain.hpp:279 - signature (tail, n_tail, window, T, h, out) matches the call); slot_hist_ entries are cleared
  after the call (:5047).
- **generate.cpp's hunk** (:21363-21370): BSlot (:17371) has `ids` and `bs` (:17441) is in scope at the hunk
  (same top-level function - the last top-level `}` before both is at :3424). The timing invariant the branch's
  review verified on 1.3.11 holds in 1.4's pump: the verdict lambda (pm_verdict, :20597) push_backs a window's
  tokens into ids (:20704) and is called from the landing section (:21066) which runs BEFORE the launch section
  (:21173's stage loop, batch_launch_rows at :21371) in each iteration - so at set_slot_history time a slot's
  ids hold earlier windows' tokens only, and penalty_rows(ids, tokens + first, n_win) counts the fed-back token
  and this window's rows up to t exactly once.
- **window.cpp**: the hunks landed at the branch's own lines (logits_row :152-155, head_rows_ :508, finish
  :1776, run_rows :2078, window_logits_row :3887, header comment :11-12) - 1.4's window.cpp is unchanged in
  those regions (MU's window.cpp work is int-14g's, not this base's). lm_ is sized 4 * MAXT * n_vocab_ (:795)
  and run_rows refuses S > MAXT (:1958), so logits_row's reads are in bounds.
- **verify.hpp**: <utility> :43, the set_slot_sampling doc line :325-327, set_slot_history :332-343, slot_hist_
  and the two declarations :656-661 - all under `#if defined(SAGUARO_GPU_METAL)` except the include (a no-op)
  and the comment.
- **Greedy byte-identical**: every new engine line is under SAGUARO_GPU_METAL; on Metal a greedy request without
  penalties or bias takes metal_sample's early return (:4992) and a greedy batch slot without penalties the
  `continue` (:5027) - the window's own pick, nothing read, nothing run. On CUDA/HIP the preprocessor output of
  verify.cpp/verify.hpp/generate.cpp is unchanged (the one unconditional edit is the <utility> include). The
  CPU tests pin the greedy semantics: host_sampler_test's 3309 greedy picks all match the mirror (which is
  sampler_greedy_kernel's biased+penalised argmax), and sampler_greedy_temp_test / logit_bias_test /
  window_plan_test / spec_prob_test / batch_rows_test / coupled_draft_test / the mtp_* and draft_* tests pass.
- **MTP / drafts**: the picks are replaced before anything reads them - solo: generate.cpp's exact-match judging
  reads the window's out (outv), batch: window_plan::accepted (generate.cpp:20624) against batch_out(), which
  metal_sample_rows fills before the commit; the drafter continues from the sampled token. SPEC_PROB's and
  SPEC_COUPLED's drafter stubs remain unported, as on the branch (opt-in env switches, not production).
- **The plan's p3-delete-solo-session note**: that branch (every request in a slot) lands in int-14g, not this
  base; the port carries BOTH paths as the branch did, and the batch-slot path (metal_sample_rows +
  set_slot_history) is the one that matters once solo goes - it is where the loop guard's escalation lands, the
  branch's reason for applying batch penalties on Metal where CUDA's sample_rows zeroes penalty_last_n.

## 4. Files changed (e4bfb933b6..HEAD, 12 files, +648/-102)

| file | what |
|---|---|
| engines/qfn/include/strata/kernels/host_sampler.hpp | new (265 lines): the mirror + RowSampler; R1's delegation, R2's ADL spelling |
| engines/qfn/tests/core/host_sampler_test.cpp | new (219 lines), verbatim from the branch |
| engines/qfn/src/kernels/sampler_parity.cpp | the mirror imports (R2); fixtures untouched |
| engines/qfn/CMakeLists.txt | +5: host_sampler_test's target + seat |
| engines/qfn/metal/CMakeLists.txt | +11: host_sampler_test's target + seat, and R3's engine include |
| engines/qfn/include/strata/core/verify.hpp | +21/-1: set_slot_history, slot_hist_, the two declarations, <utility>, the doc line |
| engines/qfn/src/core/verify.cpp | +80: the includes, run()'s Metal branch, metal_row_sampler, metal_sample, metal_sample_rows, the batch call |
| engines/qfn/metal/src/engine/window.cpp | +13: logits_row, head_rows_, window_logits_row, the header comment |
| engines/qfn/src/program/generate.cpp | +8: the set_slot_history loop before batch_launch_rows |
| tools/check_non_linux.py | +10/-1: R4's include list |
| serve/env_switches.py | +1: R5's regenerated name |
| config/env_reads_allow.txt | +1: R5's regenerated pair |

## 5. Tests run and their results (CPU only; the plan's modules, one at a time; logs under scratch/)

- **Build (GPU code built, never run)**: `cmake -S engines/qfn -B scratch/build-cuda -DCMAKE_BUILD_TYPE=Release
  -DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCMAKE_CUDA_ARCHITECTURES=75
  -DSAGUARO_BUILD_TESTS=ON` rc 0 (scratch/cmake_configure.log; experts.bin absent, the expert parity test not
  registered) + full build rc 0 (scratch/build_all.log, -j40, engine saguaro-qfn + every test target). 301
  warning lines, none touching the diff: the two host warnings grep'd to my files are at lines the diff does not
  touch and are pre-existing (verify.cpp:4174's unused `f` in raise_flag, generate.cpp:20239's string-literal
  comparison); sampler_parity.cpp and the engine compile clean.
- **host_sampler_test** (scratch/build-cuda/host_sampler_test): **PASS** rc 0 - "3000 rows, 9000 lists, 5691
  sampled picks (3854 not the raw argmax), 3309 greedy picks: all match the mirror" (the review's counts exactly -
  same libstdc++ host). **With SAGUARO_SPEC_GUMBEL=1: PASS** rc 0 (3855 not the argmax; the Gumbel arm's draws
  differ, as they must). Logs scratch/host_sampler_test{,_gumbel}.log. Also passes inside ctest (#104, 2.29 s).
- **ctest, CPU-only subset**: 276 registered entries classified by link (ldd): 162 CPU, 114 GPU-linked - the
  GPU count is exactly the review's 114 (scratch/ctest_cpu.txt, scratch/ctest_gpu.txt). The CPU subset
  (scratch/ctest_cpu_run.log, -j4): **152 passed, 5 skipped by design** (iq_parity_fixtures - caught by the
  unanchored exclude regex, re-run alone: Skipped by design, as on the review's list; expert_multi_test,
  native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2), **5 failed - all environment or pre-existing, none
  in this diff's code**:
  - platform_memory_test - mlock refuses, the container's ulimit -l is 8192 KiB (the failure line names it; the
    review's host, same);
  - platform_numa_test - this host's 2-node NUMA: node 1 binds 15 MiB of the 64 MiB mapping (numa_test.cpp:68);
  - pool_cores_test - the 2-node topology (2 + 1 threads) breaks the pool's layout assumptions (the review's);
  - pool_tasks_test - timeout, same NUMA-pool cause (the review's);
  - ggml_tq_overlay - cmake 3.31.6's script mode refuses `file(GLOB ... CONFIGURE_DEPENDS ...)` at
    engines/qfn/cmake/strata_ggml_tq_overlay.cmake:73; engines/qfn/cmake/ is 0-line in this diff and a minimal
    script-mode repro fails identically on this cmake (scratch/tq_probe) - the host's cmake vs unmodified tree
    code; the review's build did not register this test.
  The sampler/MTP-adjacent CPU seats all pass: logit_bias_test, sampler_greedy_temp_test, window_plan_test,
  spec_prob_test, batch_rows_test, coupled_draft_test, host_sampler_test, watchdog_test, the mtp_* and draft_*
  tests.
- **serve suite** (`/opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -p "test_*.py" -t .`): the
  system python3 lacks jinja2 (89 loader errors - environment; the brief names the venv python for Python).
  First venv run: 2428 tests, 2 failures - test_legacy_env_warn's table pin (MINE, via R5: fixed by the
  regeneration, the module re-run 13/13 OK) and test_priority's cancel-while-paused line (a load flake: the
  module re-run 101/101 OK, the test alone OK). **Final run after the fix commit: 2428 tests, OK (skipped=24),
  0 failures, 0 errors** (scratch/serve_suite_final.log, 1143 s).
- **tools/check_non_linux.py** (the plan's named check): before R4: 13 of 32 checked, 19 skipped, rc 0 - blind
  to verify.cpp (scratch/check_non_linux_head.txt). After R4: **31 of 32 checked, 0 failed, 1 skipped** (mtp.cpp's
  documented ggml skip), rc 0 (scratch/check_non_linux_head3.txt) - verify.cpp compiles in both worlds under
  -DSAGUARO_GPU_METAL=1 with the metal_compat stubs, so the ported Metal code in it is compile-proven.
- **generate.cpp -fsyntax-only** (the house recipe, both shapes; the tool's source set does not cover
  src/program/): the Metal world (-DSAGUARO_GPU_METAL=1, metal_compat stubs first, -DCUDART_VERSION=12060, a
  scratch sys/sysctl.h stub - scratch/gen-stub, the same stub MU-5's report used) **rc 0 zero output**
  (scratch/gen_syntax_metal.txt); the non-Metal world **rc 0 zero output** (scratch/gen_syntax_linux.txt). The
  set_slot_history hunk compiles where the Mac build will compile it.
- **tools/check_env_ban.py**: rc 1 before R5 (naming host_sampler.hpp:152), **rc 0** after --write (the one-pair
  diff, section 2 R5).
- Not run, by the no-GPU rule: every GPU-linked ctest entry (section 6), the engine itself, any serve live check.

## 6. GPU / Mac work owed to the manager (none ran here)

1. **The 114 GPU-linked ctest entries** (scratch/ctest_gpu.txt - exactly the review's list). The ones that bear
   on this change: sampler_parity (+ sampler_parity_one_block, sampler_parity_old) - the mirror pinned to the
   kernels on a card, the test that would catch a mirror/kernels drift (R1 makes it pin the shared sampler's
   mirror, which delegates to saguaro::sample); verify_parity, verify_batch_parity, spec_verify_parity,
   batch_rows_parity, decode_cluster_parity.
2. **The Metal engine build on the Mac** (never built here, on any line since p8-one-sampler - REPORT-int-14f
   section 6): configure + build of engines/qfn/metal, which R3's include is part of proving; then the branch's
   live-check table re-run on 1.4 (greedy identical to base, seed 7 replays, seed 8 / unseeded differ,
   repetition/frequency/presence and the loop guard's escalation change output, the batch server = production
   path), and the CLI solo-path checks.
3. **HIP**: nothing in the diff is HIP-specific (no HIP path changed; every new line is Metal-only or CPU), so
   the HIP build/tests are the standing list, unchanged by this port.

## 7. Review nits carried (faithful port - the branch shipped as reviewed, MERGE-WITH-NITS)

- ref/mac-sampling-REVIEW-RESULT.md nit 1: host_sampler_test.cpp:208's failure text "penalty_last_n 0 still
  penalises" says the opposite of what the assertion checks (it asserts penalty_last_n 0 DROPS the penalty); the
  test itself is right. Cosmetic; left as the branch had it.
- nit 2: verify.cpp:5039-5043 - metal_sample_rows builds all n_win penalty rows per t and keeps only the last
  (the `all` vector is reallocated per penalised row); harmless at these sizes (<= 8 x 4096 int32). Left as is.

## 8. Open questions for the manager

1. **SAGUARO_SPEC_GUMBEL's route**: the port adds a literal read site for an existing env switch (R5). The ban's
   direction is settings.toml for anything new; this switch predates the ban and the settings workstreams left
   it an env read (sampler.cu:1247 via env_flag). Whether it joins the settings conversion is the manager's call;
   the allow-list pair and the table name are the interim house shape (the 6a2572d852 precedent).
2. **CUDA's batch penalty_last_n = 0 gap** (the branch's design question, the review's answer): sample_rows
   forces penalty_last_n = 0 and serve puts every request in a batch slot, so on CUDA/HIP the loop guard's
   escalation never reaches a served request's pick - a real gap, but a long-standing deliberate simplification;
   Metal closing it here (set_slot_history + penalty_rows per row) is the right shape, and porting the same
   plumbing to CUDA/HIP is a separate task the plan keeps out of this port.
3. **int-14g merge notes**: p3-delete-solo-session (every request in a slot) makes the batch path the only path -
   this port carries it, verified in section 3. MU's work lands there too: MU-5 deduplicates the Mac memory
   samplers in window.cpp (W:3311-3340 region - a different region from this port's hunks, but window.cpp and
   metal/CMakeLists.txt are touched by both; expect small, resolvable conflicts) and re-points the Metal include
   entries; MU-11 moves the .cu host halves. The Metal path should be re-verified (R3/R4's shapes included) when
   those merge.
4. **ggml_tq_overlay on this host's cmake** (section 5): the test fails on cmake 3.31.6's script-mode rule in
   unmodified tree code - whether the tree pins an older cmake for the engines/qfn build, or the script drops
   CONFIGURE_DEPENDS in script mode, is outside this port.

## 9. Rules checked

No GPU used: GPU code built only (nvcc compile + link), no CUDA/HIP test binary, no engine run, no nvidia-smi;
the plan's modules run one at a time (host_sampler_test, ctest, serve suite, tools/check_non_linux.py), plus
targeted single-test re-runs to classify the five ctest failures and the two serve failures (named above).
Worktree-contained: every path relative, every log and stub under scratch/, nothing read or written outside it
(the one exception the brief names: /opt/llm/saguaro/.venv/bin/python for the serve suite). No cd, no git stash,
no pkill -f/pgrep -f, no sub-agents, no questions asked, no push. Commits: named-path adds only (never git add
-A), one per step, plain messages, no Co-Authored-By / Claude-Session / Assisted-by lines (grep over the range:
0). serve/qfn_engine.py and engines/qfn/serve untouched (0-line diff - the extract tool owes nothing). No test
weakened, nothing answered->refused; host_sampler_test and the sampler_parity fixtures are the branch's, verbatim
(except R1/R2's resolutions, which the review's two-layer parity argument covers: RowSampler == mirror bitwise on
CPU via host_sampler_test; mirror == kernels on GPU via sampler_parity, card-owed).