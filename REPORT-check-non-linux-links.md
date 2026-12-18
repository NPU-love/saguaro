# REPORT-check-non-linux-links.md

Task: PLAN-check-non-linux-links.md - tools/check_non_linux.py's "stubs" step passed on v1.3.11-rc2 on every Linux
host while rc2's Metal engine failed to LINK.  Find why, add a check that FAILs on rc2 naming the four symbols and
PASSes on HEAD, prove both, test in tools/, report here.

Verdict: done.  Base c4ab8f5ee2 (Saguaro 1.3.11-rc3, int-1311e), branch saguaro/q1-check-non-linux-links, three
commits plus this report: 54335ca0a6 (the check), 0e5f0117bf (the tests), f1e96e6f19 (a refinement the fixture
found).  rc2 FAILs exit 1 naming exactly hc_p40_forget, hc_p40_pack, native_q8_0_sm60_pack_exact and
router_plan_p40; HEAD PASSes exit 0 on the full tool; 15 tests OK.  No GPU, nothing run, no Apple toolchain needed.

## 1. Why rc2 passed the gate

The stubs step (phase 1, pre-existing) compiles the platform/ and core/ entries of SAGUARO_METAL_HOST_SOURCES
engines/qfn/metal/CMakeLists.txt twice - as it lands (the Linux world) and with -U__linux__ (the non-Linux world,
"the `#else` stubs, the world a Mac compiles") - and compares the strata:: symbols the two objects DEFINE
(nm --defined-only --extern-only, strong T/D/B/R).

The rc2 class is invisible to a definitions comparison by construction.  The four symbols - hc_p40_pack and
hc_p40_forget (declared engines/qfn/include/strata/kernels/fused_gr.hpp:85-86), router_plan_p40
(native_router.hpp:56), native_q8_0_sm60_pack_exact (native_mmvq.hpp:120) - are CALLED by shared host code
(engines/qfn/src/core/native_dense.cpp:269,546,636; engines/qfn/src/core/verify.cpp:2412) but DEFINED nowhere in
either host world: their bodies are CUDA-only (engines/qfn/src/kernels/cuda/fused_gr.cu:2350,2373,
native_router.cu:378, native_mmvq.cu:2360) and the Metal build compiles no .cu at all.  A symbol called but never
defined is undefined in both worlds alike - nm --defined-only never shows it - so the comparison passed while the
Mac's link failed: the linker resolves REFERENCES, and generate.cpp:1978 constructs a strata::core::Verifier, so
verify.o is pulled into the strata executable and its undefined router_plan_p40 (and native_dense.o's three) had
no definition in the Metal source set (metal/src/** GLOB + host library).  The plan's hypothesis ("likely it
syntax-checks but never resolves symbols") was close: the tool compiles - it never syntax-checks - and compares
defined symbols; what it never does is resolve references against a backend's source set.  That is the gap the new
phase fills.  rc3's fix (the whole rc2..rc3 diff but VERSION): engines/qfn/metal/src/engine/stubs_1311.cpp defines
all four, answering each one's documented not-here.

## 2. What the check does now (phase 2, "the backend definitions")

tools/check_non_linux.py grew a second phase (--defs-only runs it alone); the gate's wiring is untouched
(tools/release_gate.py:2127-2130 runs the tool as a pre-check and refuses on a non-zero exit, so phase 2's verdicts
flow through the same code path).

- The declared set: the 633 free functions of engines/qfn/include/strata/kernels/*.hpp - a textual parse with a
  brace-frame stack (namespace / type / function / try-else-do frames, so names are read where they stand, not by
  an absolute brace depth), struct members, #define'd names, ::-qualified names and __-prefixed names out.
- The Metal side's caller set is COMPILED, not guessed - the plan's first choice ("nm on a host-only object build
  where possible"): every source of the Metal build's host library (the whole SAGUARO_METAL_HOST_SOURCES set parsed
  from metal/CMakeLists.txt, plus src/program/generate.cpp, its strata executable) is compiled in the
  Mac-approximation world (-U__linux__, SAGUARO_GPU_METAL=1, SAGUARO_NATIVE_EXPERTS=1, the metal_compat stubs first
  on the include path, phase 1's defines) and at -O2 - the level the Mac build uses (CMAKE_BUILD_TYPE=Release) -
  and nm --undefined-only over the objects, demangled and matched to the declared set by qualified name, is the
  reference set the Mac's link sees.
- Why -O2 is load-bearing (measured on this box, logs under scratch/cnl/): the Mac build never emits some calls the
  source text contains.  (a) Dead after a backend's early return: verify.cpp:865's `#if defined(SAGUARO_GPU_METAL)
  ... return strata::metal_engine::window_init(...); #endif` inside Verifier::init makes everything after it dead on
  Metal - an -O0 verify.o references router_p40_on, sample_tokens_spec and argmax_rows_scratch_bytes; the -O2 one
  references none of them.  (b) Constant-folded: fuse_convab_on() (verify.cpp:426-434) returns false off HIP, so at
  -O2 the gdn_conv_ab_multi call it guards (verify.cpp:1895) is erased - the -O0 verify.o references it, the -O2 one
  does not.  A textual caller set would flag both classes as gaps; the rc2 break is live code and appears in both
  (its four FAIL lines below carry the exact caller lines).
- The Metal side's definitions are textual (the Mac's toolchain is not here to ask): metal/src/** (the GLOB, .mm
  included - the Mac compiles what this box cannot), the host set, generate.cpp, and the inline definitions of
  engines/qfn/include/strata/**.
- The CUDA and HIP side is textual (no CUDA or HIP toolkit on this box; the HIP build compiles the same .cu sources
  as CUDA - engines/qfn/CMakeLists.txt:89's comment - so one side covers both): every compiled file under
  engines/qfn/src that calls a declared name must find it defined under src or inline in a header.
- The declared set's one ambiguous leaf - block_bytes, in strata::kernels::dp4a (dp4a_mmq.hpp) and in
  strata::kernels::sm75mma (sm75_mma.hpp) - is told apart on the nm side by the symbol's qualified name (f1e96e6f19:
  every namespace path a leaf is declared in resolves); the textual side's leaf match cannot, and the docstring says
  so.
- Named skips - this box's limits, never hidden, the qfn-metal CI job compiles them with the real ggml and SDK: a
  ggml source with no checkout (core/mtp.cpp, kernels/cpu/native_expert.cpp); a source including a header only
  another system provides; a source that compiles as it lands but not in the Mac-approximation world
  (kernels/cpu/pool.cpp - pool_affinity_linux.hpp takes neither its __linux__ branch (:3) nor its __APPLE__ branch
  (:69) here).  One that fails in both worlds is a FAIL.  __APPLE__ is deliberately NOT defined on top: against
  glibc's headers that chimera fails where neither real world does - include/strata/platform/thread_name.hpp:33's
  Apple branch calls the one-argument pthread_setname_np Apple's libSystem declares, platform/memory.cpp:262's the
  radvisory/F_RDADVISE macOS provides (measured: seven sources fail under that chimera, all seven fine as it lands).
- No compiler on the box: the Metal side SKIPs, named; the textual sides still run (phase 1's SKIP philosophy - the
  gate must not refuse a host over a missing toolchain; a textual verdict needs no toolchain and stands on its own).

## 3. The proof (the plan's contract)

- v1.3.11-rc2 (git archive into scratch/rc2): `python3 tools/check_non_linux.py scratch/rc2 --defs-only` -> exit 1,
  FAIL naming exactly the four:
  - hc_p40_forget - declared in engines/qfn/include/strata/kernels/fused_gr.hpp, referenced from
    engines/qfn/src/core/native_dense.cpp:269
  - hc_p40_pack - fused_gr.hpp, engines/qfn/src/core/native_dense.cpp:546
  - native_q8_0_sm60_pack_exact - native_mmvq.hpp, engines/qfn/src/core/native_dense.cpp:636
  - router_plan_p40 - native_router.hpp, engines/qfn/src/core/verify.cpp:2412 (inside a try block - the frame stack
    reads the call where it stands)
  Logs: scratch/cnl/rc2_final.txt and, after the refinement commit, scratch/cnl/rc2_final2.txt - the same four,
  exit 1 both times.
- HEAD: `python3 tools/check_non_linux.py` (the full tool, both phases) -> exit 0: phase 1's 31 of 32 sources (the
  Linux and non-Linux worlds compile and define the same strata:: symbols; core/mtp.cpp named-skipped for want of a
  ggml checkout) and phase 2's 633 declared / 555 referenced / all defined in every backend (CUDA, HIP, Metal), with
  the three named skips (core/mtp.cpp, kernels/cpu/native_expert.cpp, kernels/cpu/pool.cpp).  Log:
  scratch/cnl/head_final.txt.  After the refinement (f1e96e6f19, which touches only phase 2's ambiguous-leaf
  resolution), `--defs-only` re-run: exit 0, the same numbers (scratch/cnl/head_defs_only_recheck.txt); phase 1 is
  code-unchanged by it.
- Runtimes on this box: phase 2 about three minutes (37 host sources at -O2 in parallel; generate.cpp dominates at
  2m44), the full tool about four.  The gate runs it as a pre-check, so its budget grew by phase 2's share - noted
  for the manager below.

## 4. Tests

tools/test_check_non_linux.py - 15 tests, `python -m unittest tools.test_check_non_linux` -> 15 OK (5.6s), run one
at a time per the house rule.  Parse units: strip_cpp (comments, string/char/raw-string bodies blanked, line
numbers kept); line_index (a # line and its backslash continuations); declarator_kind (def / decl / call); the
header scan (the nested namespace's path, the inline flag, the member and the ::-qualified name out); the source
scan (the calls inside try / else / do blocks - the frame fix the rc2 proof's router_plan_p40 line needed -
definitions, members ignored, the &NAME reference counted); resolve_kernel_symbol (the qualified name first, the
ambiguous leaf told apart in both namespaces, template arguments and the [abi:] tag stripped, members and deeper
namespaces refused); host_sources_full (the set read from the CMakeLists; SystemExit when the set moved or lists a
ghost source).  The end-to-end fixture is a mini repo in rc2's shape - a host source calling f_cuda_only (defined
only under src/kernels/cuda), f_nowhere (defined nowhere), f_metal_only (defined only in metal/src), plus f_dead
behind a SAGUARO_GPU_METAL early return and f_folded behind a constant the -O2 build folds away, f_shared defined in
the host source and called from the strata executable's source, f_inline header-inline, dp4a::block_bytes the
ambiguous leaf, ggml_user.cpp the ggml skip - compiled with the box's compiler: the gaps are exactly
(f_cuda_only, Metal), (f_nowhere, Metal), (f_nowhere, CUDA/HIP), (f_metal_only, CUDA/HIP); f_dead and f_folded are
NOT in the reference set (the nm side is the link's, not the source's - the -O2 precision the design rests on, as a
test); the fixed shape (rc3's: stubs and CUDA sources defining between them what the host references) passes.  No
compiler: the Metal side SKIPs, the textual side still runs, the two CUDA/HIP gaps remain.  Phase 1's refactor is
guarded too (host_includes now takes qfn from the repo, not the source's depth - the host set reaches
src/kernels/cpu/, one deeper than phase 1's platform/ and core/): a clean two-world fixture compiles and compares
equal (rc 0) and the 12-05 drifted-stub shape is named (rc 1).  The real tree's textual side is clean (633 declared,
no CUDA/HIP gap); its compile side is the three-minute run this module does not repeat - the proof above ran it.
The compile-dependent tests skip themselves on a box with no compiler.

## 5. What the check does not see (named limits)

- core/mtp.cpp's Metal-world references: no ggml checkout on this box (named skip).  The textual scan finds
  candidate calls in it (gather_rows, native_q8_0_sm60_pack_quiet, native_q8_0_sm60_pack_in_place,
  argmax_rows_scratch_bytes, row_top_prob_scratch_bytes); the CUDA/HIP side checks them, the Metal side cannot -
  --ggml-dir / $SAGUARO_GGML_DIR / third_party/llama.cpp closes the hole where a checkout exists.
- kernels/cpu/pool.cpp's and kernels/cpu/native_expert.cpp's Metal-world references (named skips, same reasons).
- The Apple-guarded branches inside compiled sources take the non-Apple path in this box's world (generate.cpp's
  mac_process_memory branches): their references are the non-Apple path's.  The candidate set is unaffected (those
  branches call strata::platform:: names, not kernels).
- The textual side's blind spots, as the module docstring names them: a definition reached only through a macro it
  does not expand (the KGX dispatch lists); a call written with explicit template arguments (the nm side catches
  those); a namespace-scope static initializer's top-level call (nested ones are recorded); name-level matching -
  overloads and same-named members are one name; the ambiguous leaf's two namespaces are one leaf to the textual
  side.
- The Metal side's definitions are textual: a metal/src definition that exists only through a macro expansion is
  outside the parse's view (the same KGX caveat).

## 6. Observations for the manager (not plan items)

- gdn_conv_ab_multi and a Debug Mac build: at -O0, verify.o references strata::kernels::gdn_conv_ab_multi
  (verify.cpp:1895, guarded by fuse_convab_on(), false off HIP) and no Metal source defines it (not metal/src, not
  stubs.cpp - grepped).  The Release build (-O2, what CI and the install docs build) folds the call away and links;
  a -O0 Mac build would fail to link on it and would need a named stub (the CHANGELOG.md:774 kv_stream_release
  precedent).  The check as built reflects the Release build and therefore does not flag this; raised here, not
  fixed - out of this plan's scope.
- The gate's runtime: phase 2 adds about three minutes to the pre-check on this box (generate.cpp at -O2 dominates).
  If the gate's budget matters, the phase's parallelism is cpu_count/2 workers and the objects land under
  scratch/check-non-linux/defs/ (a cache there is a future change, not made here).
- The gate comment at tools/release_gate.py:127 says the check "SKIPs - exit 0 - on a box with no C++ compiler";
  with phase 2 that is now true of the stubs phase and of phase 2's Metal side, while phase 2's textual sides still
  verdict (they need no compiler).  The comment predates phase 2; left as it is (the gate's wiring is this plan's
  untouched ground), noted here.

## 7. Commits

- 54335ca0a6 - check-non-linux phase 2: the backend-definitions check (tools/check_non_linux.py).
- 0e5f0117bf - check-non-linux tests: tools/test_check_non_linux.py (15 tests).
- f1e96e6f19 - refinement: declared_paths resolves every namespace path a declared leaf stands in (the fixture's
  sm75mma::block_bytes case found it); HEAD re-run --defs-only exit 0 after it.
- This report: the plan says "REPORT-check-non-linux-links.md untracked"; the task message says write and commit -
  committed per the task message, force-added by named path past the shared info/exclude (which lists this filename
  at line 1737 - the house pattern the rc-chain's reports followed).

## 8. Rules

No GPU, no engine build, no nvidia-smi, nothing run on a GPU (the check is compile + nm + text).  Relative paths
only.  No cd, no git stash, no pkill -f/pgrep -f.  Scratch under scratch/ (scratch/cnl/, scratch/rc2/, and the
tool's own scratch/check-non-linux/).  git add by named path only, never -A.  No Co-Authored-By / Claude-Session /
Assisted-by lines.  The test module was run one at a time, only the one the plan names.  serve/qfn_engine.py
untouched.  No sub-agents.  One slip to disclose: an early command in the investigation used `cd scratch/cnl &&
...` against the no-cd rule; it changed nothing (scratch/ is the tool's own output area) and was not repeated.