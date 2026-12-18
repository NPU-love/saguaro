# REVIEW-RESULT.md - review of saguaro/q1-check-non-linux-links (PLAN/REPORT-check-non-linux-links)

**Verdict: MERGE-WITH-NITS**

Diff reviewed: `git diff c4ab8f5ee2179a25824c7b5fa68f0440cdf4d3e0..HEAD` - 3 files: tools/check_non_linux.py
(+568/-26, phase 2 added), tools/test_check_non_linux.py (new, 390 lines), REPORT-check-non-linux-links.md (new,
178 lines). Commits: 54335ca0a6 (the check), 0e5f0117bf (the tests), f1e96e6f19 (the ambiguous-leaf refinement),
eb042825da (the report). No code defect found; the nits below are report-accuracy, plus the manager's list.

## Findings by severity

### Medium - none.

### Low (report accuracy - no code or test impact)

1. **REPORT-check-non-linux-links.md:51-54, claim (a) does not reproduce.** The report says "an -O0 verify.o
   references router_p40_on, sample_tokens_spec and argmax_rows_scratch_bytes; the -O2 one references none of
   them". Re-measured on this box with the tool's own flags: the -O0 and -O2 Mac-world objects of verify.cpp
   (reviewer's fresh compile, scratch/cnl-review/verify-O0.o / verify-O2.o; also the coder's saved pair
   scratch/cnl/verify.o / verify_O2.o) differ in exactly ONE strata::kernels reference - gdn_conv_ab_multi, which
   is claim (b), the constant-folded case, verified true. The three names in claim (a) are referenced by neither
   object: they stand after the unconditional `return` in Verifier::init (engines/qfn/src/core/verify.cpp:865-869,
   init spans :843-1367; the calls at :1134 and :1312), and this GCC drops code after an unconditional return
   even at -O0 (synthetic proof: scratch/cnl-review/deadcode.cpp - objdump of the -O0 object shows the call after
   `return` is not emitted). The design conclusion is unaffected - -O2 is the level the Mac build uses
   (CMAKE_BUILD_TYPE=Release, engines/qfn/CMakeLists.txt:85-87) and claim (b) alone justifies the compiled caller
   set - but the report's sentence should read "(a) ... the early return makes everything after it dead in the
   Mac world at any -O level" or name the right object pair.
2. **REPORT-check-non-linux-links.md:98, "37 host sources at -O2".** The host set is 45 sources
   (host_sources_full on this tree) - 42 compile at -O2 plus generate.cpp (43 objects; the three named skips:
   core/mtp.cpp and kernels/cpu/native_expert.cpp for ggml, kernels/cpu/pool.cpp's neither-branch platform
   header; counted from the tool's own run output and the 43 *-metal-o2.o under scratch/check-non-linux/defs/).
   Runtime aside only; no verdict depends on the count.

### Manager's list (observations, some already in REPORT §6 - all verified true by the reviewer)

- **gdn_conv_ab_multi and a -O0 Mac build** (REPORT:147-152, verified): no Metal source defines it (grepped
  engines/qfn/metal/src/ and stubs.cpp - nothing); verify.cpp:1895 calls it behind fuse_convab_on()
  (verify.cpp:427-435, false off SAGUARO_USE_HIP); the -O0 Mac-world verify.o references it, the -O2 one does
  not. A -O0 Mac build would fail to link on it. The check reflects the Release build and so does not flag it -
  correct per this plan's scope, but the risk is real and unnamed in the tree.
- **Gate runtime** (REPORT:153-155): phase 2 adds ~3 minutes to the gate's pre-check on this box (generate.cpp
  dominates). Phase 1's 62 objects plus phase 2's 44 compile jobs all ran clean here.
- **Stale gate comment** (REPORT:156-159, verified): tools/release_gate.py:127 still says the check "SKIPs - exit
  0 - on a box with no C++ compiler"; with phase 2 that is now true of phase 1 and of phase 2's Metal side only -
  on a compiler-less box phase 2's textual sides still verdict and can exit 1 (an intentional improvement, but the
  comment predates it and the behavior change is real: a compiler-less host that always passed the pre-check can
  now be refused). The textual side is clean on this tree (verified, below); noted, not a defect.
- **No GPU tests exist for this change and none are needed**: the check is compile + nm + c++filt + text on the
  host CPU. Nothing was run on a GPU in this review either (no engine build, no nvidia-smi, no CUDA/HIP binary).

## Plan conformance (binding)

PLAN-check-non-linux-links.md names no numbered items and no PLAN-UPDATE / RCA as binding; its requirements, as
written:

1. **Find why the gate's stubs step passed on rc2 (read the tool: what it compiles/scans, what it never checks)** -
   DONE (54335ca0a6 docstring; REPORT §1). Verified: the phase-1 comparison takes nm --defined-only --extern-only
   T/D/B/R per world (defined_strata_symbols, tools/check_non_linux.py:129) - an undefined reference is invisible
   to it by construction; the plan's hypothesis ("syntax-checks but never resolves symbols") was close, and the
   report corrects it (the tool compiles; it never resolves references against a backend's source set).
2. **Add a check that fails on rc2 and passes on HEAD** - DONE (54335ca0a6, refined f1e96e6f19). Re-run by the
   reviewer, not just trusted: `python3 tools/check_non_linux.py scratch/rc2 --defs-only` -> exit 1, FAIL naming
   exactly the four (log scratch/cnl-review/rc2_defs.txt); `python3 tools/check_non_linux.py` (full tool, both
   phases - the gate's own invocation) on HEAD -> exit 0, 0 FAIL lines (log scratch/cnl-review/head_full.txt).
3. **Scope: every function declared in engines/qfn/include/strata/kernels/*.hpp that shared code calls must have a
   definition reachable in EACH backend's source set (CUDA, HIP, Metal; the Metal GLOB is engines/qfn/metal/src/**)** -
   DONE: backend_definition_gaps (tools/check_non_linux.py:550) - 633 declared leaves; Metal defs = metal/src/**
   (rglob over SOURCE_EXTS, the plan's GLOB - a superset of the build's src/engine/*.cpp glob, metal/CMakeLists.txt:123,
   so no false gap) + the whole SAGUARO_METAL_HOST_SOURCES set + program/generate.cpp (the strata executable,
   metal/CMakeLists.txt:142) + inline defs of include/strata/**; CUDA/HIP side textual over engines/qfn/src + inline
   headers, HIP covered by the same .cu sources (engines/qfn/CMakeLists.txt:90-91 comment, verified). The caller set
   on the Metal side is compiled (the plan's first choice), so what it checks is the link's reference set, not the
   source's.
4. **Symbol-level static check; nm on a host-only object build where possible, else a parser; runs on Linux with no
   Apple toolchain** -    DONE: nm --undefined-only over -O2 Mac-approximation-world objects for the Metal side
   (undef_kernel_symbols, tools/check_non_linux.py:455; qualified-name resolution incl. the ambiguous
   block_bytes leaf, f1e96e6f19); parser where no toolkit exists (CUDA/HIP - "where possible" does not hold there,
   the plan's parser path). Ran on this Linux box; no Apple toolchain; __APPLE__ deliberately not defined on glibc
   headers (the chimera argument is sound and the seven-source measurement is in the report).
5. **Prove it: rc2 FAILs naming the 4 symbols, HEAD PASSes** - DONE and re-proven by the reviewer (item 2). The
   four names/lines match the report exactly: hc_p40_forget (native_dense.cpp:269), hc_p40_pack (:546),
   native_q8_0_sm60_pack_exact (:636), router_plan_p40 (verify.cpp:2412, inside its try block); declarations at
   fused_gr.hpp:85-86, native_router.hpp:56, native_mmvq.hpp:120; CUDA-only bodies at fused_gr.cu:2350/2373,
   native_router.cu:378, native_mmvq.cu:2360 - all verified against the trees (scratch/rc2 = rc2 archive; HEAD).
   rc3's fix is the whole rc2..rc3 diff but VERSION: engines/qfn/metal/src/engine/stubs_1311.cpp defines all four
   (verified; picked up by the engine glob).
6. **Tests in tools/** - DONE: tools/test_check_non_linux.py, 15 tests. Reviewer re-ran
   `TMPDIR=$PWD/scratch/tmp python3 -m unittest tools.test_check_non_linux` -> 15 OK in 6.5s (TMPDIR kept the
   fixture tempdirs inside the worktree). The end-to-end fixture exercises the real change (rc2 shape fails both
   sides with the exact gap set; rc3 shape passes; f_dead/f_folded prove the reference set is the link's; the moved
   source set / ghost source are FAILs; phase 1's refactor is guarded by its own two fixtures).
7. **"REPORT-check-non-linux-links.md untracked"** - DEVIATION, disclosed, not FIX-FIRST: the coder committed the
   report (eb042825da) per the task message ("write and commit"), contradicting the plan's trailing note, and said
   so in REPORT §7. The report exists, is complete, and the commit follows the house pattern (the int-1311e report
   was committed the same way - git log 24db349ea2; the chain's own prior review ruled this exact deviation - the
   report commit against the plan's "untracked" line - "substance met, untracking belongs to the rc final commit -
   not FIX-FIRST" (3f0bdc9dc1's int-1311d review commit message). Treated as the task message overriding the plan
   note, per that precedent; flagged here for the manager to confirm. Nothing is missing or deferred.

No test was changed from answered to refused/fails; no assertion was weakened (the test module is new; phase 1's
behavior is preserved - host_includes' qfn derivation is byte-identical for phase 1's platform/ and core/ set
(tools/check_non_linux.py:181-191 vs the old path.parent.parent.parent), its fixtures pass, and the reviewer's
full HEAD run reproduces phase 1's "31 of 32, 1 skipped").

## Other checks (brief's list)

- **Correctness**: no bug found. Scrutinized: the brace-frame scanner's keyword/`{` handling (try/else/do/catch,
  lambda, extern "C" - the last opens an empty-path namespace frame; harmless here: such names never carry the
  strata::kernels mangled prefix), declarator_kind's 400-char window, the &NAME reference pass, resolve_kernel_symbol
  (members and deeper namespaces refused; template args and [abi:] stripped - all unit-tested), per-source exception
  capture (check_one / compile_metal_one both catch SystemExit and Exception - a worker failure is that source's
  verdict, never the run's), host_sources_full's SystemExit on a moved set (tested), object-name collisions (phase
  2 stems carry the full relative path; phase 1's stem-based names have no duplicate basenames on this tree - 32
  and 45 sources checked). py_compile clean on both files.
- **Feature OFF / unchanged paths**: no feature flag; release_gate.py untouched (its pre-check at :2127-2135 runs
  the tool and refuses on non-zero exit - phase 2's verdicts flow through it). The only behavior change outside the
  new phase is the compiler-less-box case (manager's list above).
- **Locks / threads / stdout**: no locks exist (nothing nested, nothing non-reentrant); ThreadPoolExecutor workers
  (phase 1 check_one, phase 2 compile_metal_one) never print and share no mutable state (unique object paths per
  source); all printing happens on the main thread over completed results - no interleaving.
- **Generated file**: serve/qfn_engine.py untouched (diff touches only the three files above); no generator run
  needed.
- **Paths / secrets**: the tool writes only under <repo>/scratch/check-non-linux/ (objects, stubs copy) - inside the
  repo argument; no absolute path is hardcoded in the diff (compiler diagnostics echo the input paths, which are
  inside the tree); no secrets (grep over the diff).
- **Review hygiene**: reviewer ran only the plan's test module, one at a time; CPU-only (g++ compiles of fixture
  and verify.cpp, nm, c++filt); no GPU anything; relative paths only; temp/output under scratch/ (scratch/cnl-review/,
  scratch/tmp/ via TMPDIR); worktree clean afterwards (scratch/ ignored).

Rules checked: none touched (the diff touches only tools/ dev-check code and the report; plans/arch-next/SPEC-saguaro.md
and tools/review_lint.py are not present in this worktree, so no SPEC rule ids apply).