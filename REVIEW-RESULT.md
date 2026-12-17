VERDICT: FIX-FIRST

# REVIEW-RESULT - p3-conv-owned-kv: the conversation owns its K/V chunks; a row is a view bound at admission

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (4 commits: `a349e1ff7f` item 1
the registry, `c6111d14a8` item 3 the tests, `97be6ac70f` item 2 the override + verdict + adapter + start block,
`821a76b2df` the report) against PLAN-p3-conv-owned-kv.md and REPORT-p3-conv-owned-kv.md. The plan names no
PLAN-UPDATE or RCA as binding (none exists in the tree - searched). Two blocking findings: the plan's item 2
required wiring ("admission/resume call bind/unbind instead of the device copy") is deferred by the coder -
a FIX-FIRST trigger on the brief's own rule, whatever the reason (the reasons are real and verified below,
but the brief is binding) - and the change breaks the Metal engine build's link (the new generate.cpp calls
have no defining sources in metal/'s own source list). Everything else held up: the three new CPU modules
re-run green here with the report's exact counts (56/31/35), the two vmm_grow regressions green (59 + 11),
the feature's data path byte-identical (the registry has no caller anywhere in the tree), locks/threads/stdout
clean, the generated files honest, no test touched, no outside paths, no secrets.

## How this review ran

CPU-only, no GPU, no engine run, no nvidia-smi. Fresh configure + build of the plan's named modules under
scratch/review-build (cmake -S engines/qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, rc 0 - the report's
configure claim re-verified), then one module at a time: `conv_chunks_test` 56 checks OK, `overrides_test`
31 checks OK, `slot_binding_test` 35 checks OK, `vmm_grow_test` 59 checks OK, `vmm_grow_ownership_test`
11 checks passed - all rc 0, matching the report's counts. `vmm_test` is a GPU module (it includes
`<cuda_runtime.h>` and links `strata_engine` - engines/qfn/tests/core/vmm_test.cpp:6,
engines/qfn/CMakeLists.txt:1062-1063): not built, not run here, owed to the manager below (the report says
the same). `tools/gen_env_switch_table.py --check` rc 0 (re-verified). The coder's CUDA object build was
inspected, not re-run: scratch/build-qfn-cuda/.../generate.cpp.o (05:30) postdates the last edit of
generate.cpp (05:25) and the tree is clean, so the object matches the committed source; the full `strata`
link is unverified there too (no binary in that build dir) - as the report discloses.

## Blocking findings (FIX-FIRST triggers)

### B1 - item 2's required wiring is missing: admission/resume still copy; nothing binds

PLAN item 2: "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device copy."
ref/P3-BREAKDOWN.md's item-6 row is the same requirement: the slot sessions' VMM window "becomes a row window
bound to the conversation's chunks ... at admission/resume; `copy_to_slot` (G:18627) / `copy_from_slot`
(G:18680) remain only as the `copy` binding (Q11)". Neither landed:

- `copy_to_slot` / `copy_from_slot` (engines/qfn/src/program/generate.cpp:18657, :18710) are untouched - the
  diff to generate.cpp is the two includes and the start block only (16 added lines, 0 removed).
- `ConvChunks::bind`/`unbind` have no caller in the tree: the only references to the registry are its own
  files, its test, and vmm_window.hpp/slot_binding_test.cpp (the adapter and its static_assert). The arm is
  closed by construction; today every admission/resume still copies.

The coder discloses this plainly (REPORT §"The remaining seam") and gives two prerequisites that are not in
the tree. Both verified, and they are real:

1. No conversation identity at the call sites: generate.cpp carries no ConvId / conv_id / conversation hint
   anywhere (grep: zero hits); the server tracks slot_conv / main_conv for its own figures only
   (serve/qfn_engine.py:1369-1379) and sends no such hint to the engine. `bind(slot, conv)` has no `conv` to
   take at those sites.
2. Conversation-owned chunks do not exist yet: the windows' chunks belong to the per-card slot budget
   (docs/design/kv-vram-elastic.md:208-211, §3.6 - "the windows of one card draw on that card's ONE budget"),
   handed back on trim/park; making them the conversation's is the budget/give-path rewiring the report names.
   ARCH 5.5's per-device gates (VMM support, the 10-iteration load self-test) and their tool
   (tools/bench/vmm_remap_bench.cu) are also absent from this tree (verified; the tool exists only in other
   branches' history), and REPORT-vmm-remap.md - the verdict the table's one remap row stands on - is not
   here either (ref/ carries six files, none of them it).

Per the brief ("Any required item missing or 'deferred' by the coder is FIX-FIRST, whatever the reason
given"), this is FIX-FIRST. The manager's call is how to close it: land the two prerequisites (a plan of its
own - the report's open question 4 asks exactly this) and then open the arm at the two sites, or amend the
plan to split the seam. What must NOT happen is the arm being called done on the strength of the mechanism.

### B2 - the Metal engine build breaks at link: generate.cpp's new calls have no defining sources there

`engines/qfn/metal/CMakeLists.txt:149` builds the SAME shared host source - `add_executable(strata
${S}/program/generate.cpp)` - against `strata_metal_kernels` + `strata_metal_host`, in its own CMake project
("never part of the CUDA / HIP / SYCL builds", metal/CMakeLists.txt:1-2; macOS only). The diff's generate.cpp
start block calls, unconditionally (no #if around generate.cpp:3864-3870):

- `slot_binding::register_binding()` and `slot_binding::start_lines()` - defined in src/program/slot_binding.cpp;
- `overrides::load_from_env()`, `overrides::registry().start_lines()` - defined in src/program/overrides.cpp.

The CUDA/HIP tree compiles those into `strata_engine` (engines/qfn/CMakeLists.txt:1025-1027, which `strata`
links at :1300) - but the Metal project's source list `SAGUARO_METAL_HOST_SOURCES`
(engines/qfn/metal/CMakeLists.txt:111-131) contains no src/program/ source at all, and nothing under
engines/qfn/metal/ defines those symbols (grep: zero hits for register_binding / load_from_env across the
whole metal/ tree; strata_metal_kernels globs only metal/src/engine/*.cpp). The two headers themselves are
CUDA-free and the quoted includes resolve from generate.cpp's own directory, so it COMPILES on Metal and then
FAILS TO LINK: undefined symbols for every function the start block calls. Metal is a shipping target (the
build stamp saguaro.py computes is "for the Metal build of saguaro-qfn", metal/CMakeLists.txt:22-24), so the
next Mac engine build dies at link. Cannot be reproduced on this Linux box (metal/ is macOS-only and needs
metal-cpp), but the omission is provable from the source lists above; the report's verification covers only
generate.cpp's object under the CUDA toolkit, which does not exercise this.

Fix: add `${S}/program/overrides.cpp` and `${S}/program/slot_binding.cpp` to SAGUARO_METAL_HOST_SOURCES
(conv_chunks.cpp is not referenced by generate.cpp and need not join; vmm_window.hpp is header-only and
uninstantiated there). Then the manager's Mac build is the check (listed below).

## Non-blocking findings

- **N1** - The K/V binding load line prints unconditionally: every engine load - including a production
  `--settings-file` load - now gains one stderr line, `saguaro generate: K/V binding: remap - CUDA on Linux:
  ...` (generate.cpp:3869-3870), even though nothing binds yet and the copy path still moves every byte.
  ARCH 5.5 ("The load line names the choice per device") and the plan's "named at start" stand behind a load
  line, and the report discloses the block - but on CUDA-on-Linux the line announces "remap" while the remap
  arm is closed, which reads as a promise the build does not keep. Worth gating the line on the arm opening,
  or wording it pending, when B1 closes. (The data path itself is byte-identical - see "Feature OFF" below.)
- **N2** - Item 3's "on gpu::fake" is satisfied on engines/qfn's own fakes, not on gpu::fake: the plan names
  `gpu::fake` (the top-level fake device, src/gpu/fake/gpu_fake.hpp, `maya::gpu::fake`); the tests run on a
  purpose-built FakeWindow + FakeBackend (conv_chunks_test.cpp:56-123), the vmm_grow_test / ledger_test
  pattern, disclosed in the report ("a fake window and fake backend - no GPU, no CUDA, no engine"). The four
  required checks are all present, one block each, and re-ran green here; the registry never touches a cudaX
  name, so gpu::fake's surface is not the natural bed. Judgment call for the manager on the wording; the
  substance (four rules, CPU, fake, no card) is done. One related gap to carry to the wiring plan: the fake
  window's map_range skips already-mapped slots "as VmmRange::map_range does" (conv_chunks_test.cpp:75), and
  the real VmmRange::map_range does too (engines/qfn/include/strata/core/vmm.hpp:101-105) - but on a
  partially-mapped window bind()'s take() would then hand the conversation's handles to the UNMAPPED slots
  only, so the part-order layout can shift and pre-existing mappings stay; no CPU test covers the real
  range's behaviour under bind (vmm_test is the GPU module), and the wiring must bind into windows it owns.
- **N3** - The registry is not thread-safe and says nothing about threads: ConvChunks holds four std::map
  members with no mutex (conv_chunks.hpp:144-148 area - slots_, convs_, slot_conv_, conv_slot_), and the
  Ledger's note_alloc/note_free take the Ledger's own mutex internally (runtime/mem/include/saguaro/mem/
  ledger.hpp:5-8, :182, :198). No nested acquire exists today and none is possible (the registry holds no
  lock of its own; it has no caller at all - verified: zero engine references). When B1's arm opens, the
  admission/resume call sites must serialize against each other or the registry grows a lock; the wiring plan
  should say which.
- **N4** - `own()`'s old-handle handover is a leak trap: with `out_old == nullptr` the previous handles are
  overwritten without ever leaving the registry (conv_chunks.cpp:26-33 - the move happens only `if (out_old
  != nullptr)`), so the caller can never free those physical chunks. The header documents the handover
  (conv_chunks.hpp:249-253) and every caller today passes a vector, but a future caller passing nullptr loses
  handles silently. An assert or an always-local move would close it.
- **N5** - The production signal is verified real, and its consequence for CB1 is sharper than the report's
  open question 1 states: serve ALWAYS passes the flag - `qfn_settings_args` returns
  `["--settings-file", <abs path>]` unconditionally, "A config without the block is valid ... and still
  carries the flag" (serve/server.py:12735-12750, called at :12764 before every spawn) - so EVERY serve-spawned
  engine refuses SAGUARO_OVERRIDE (generate.cpp:3866 passes `!o.settings_file.empty()`). CB1's A/B must run
  the engine standalone, or CFG-3 needs a different production signal. The engine-side refusal itself is
  exactly what CFG-3 asks ("none in production configs"); this is a consequence to confirm, not a bug.
- **N6** - CFG-3's release-gate half is unimplemented, as the report's open question 2 says: neither
  tools/release_gate.py nor tools/config_names.py carries any override check (grep: zero hits for
  override/OVERRIDE in both). The engine-side gates are done and tested; the gate-side check (and whether
  `binding` joins the reviewed names CSV with its 1.5 expiry) is the manager's to assign.
- **N7** - Cosmetic: all nine new source files lack a trailing newline (conv_chunks.{hpp,cpp},
  conv_chunks_test.cpp, overrides.{hpp,cpp}, overrides_test.cpp, slot_binding.{hpp,cpp},
  slot_binding_test.cpp, vmm_window.hpp - each ends "\ No newline at end of file"); the house style ends
  files with a newline (checked against vmm.cpp, vmm_grow_test.cpp, generate.cpp, vmm.hpp).
- **N8** - The verdict table's one remap row (CUDA-on-Linux, slot_binding.cpp:44) stands on reports not in
  this tree (REPORT-vmm-remap.md, the binding probe's report - both external; ARCH 20's tool
  tools/bench/vmm_remap_bench.cu is absent too). Inert today - nothing consumes `slot_binding::choice`
  except the start line (N1) - so a wrong row is print-only until the arm opens; the table is conservative
  (copy) everywhere else, and the HIP-pending row is disclosed. No action beyond B1's prerequisites.

## The brief's checks, item by item

- **Correctness bugs**: the registry's bookkeeping is sound where it runs - `own()` un-charges the old count
  and charges the new (conv_chunks.cpp:26-41, Ledger clamps at 0, ledger.hpp:437); `release()` unbinds the
  holding slot before handing handles back and un-charges the moved-out count correctly (conv_chunks.cpp:43-56,
  the `out != nullptr ? out->size() : ...` ternary at :52 reads the right size); `bind()` refuses a second
  slot, no-ops the same slot, and never lets take() return 0 into the real VmmRange's new-chunk fallback
  (conv_chunks.cpp:76-94: n <= n_chunks is checked at :86 and take() is called at most n times for n handles);
  `unbind_locked` is idempotent and frees nothing (:98-112). Edge cases the arm must handle are listed at
  N2/N3/N4 (re-own while bound, window layout, threads). No bug found in what runs.
- **Feature OFF unchanged (byte-identical paths)**: the data path is untouched - copy_to_slot/copy_from_slot
  and the whole session/budget machinery are unchanged (generate.cpp's diff is 16 added lines, 0 removed);
  the registry has no caller (verified); the new CMake test seats sit behind SAGUARO_BUILD_CONVERSATION_TESTS
  (default OFF, engines/qfn/CMakeLists.txt:209) and the new engine sources are CUDA-free; a CPU-only
  engines/qfn configure builds neither strata_engine nor strata (verified: no such targets in
  scratch/review-build), so nothing new ships in a cardless build. The one unconditional change is the start
  block's two stderr lines at every load (N1) - disclosed, plan-mandated printing, but a startup-output delta
  on every run including production.
- **Locks / threads / stdout**: no locks added anywhere; no nested acquire of any non-reentrant lock
  (ConvChunks holds none; the Ledger's mutex is taken inside note_alloc/note_free and the registry calls them
  holding nothing - N3). The start lines are one fprintf(stderr) per line (generate.cpp:3867-3870), emitted
  before `protocol_init()`'s fd-1 swap (:3874), so no protocol line can interleave; nothing writes fd 1.
- **Generated files**: serve/qfn_engine.py - 0-line diff (untouched; the brief's generator route
  engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py does not exist in this tree - verified -
  qfn_engine.py is the source here, per the int-p3a review's note on 3b064de7d9). serve/env_switches.py is
  generated and its one added line ("SAGUARO_OVERRIDE", alphabetically placed) matches the tool's output:
  `tools/gen_env_switch_table.py --check` rc 0 re-run in this review.
- **Tests that really exercise the change**: three new modules for the three new units, re-run green here
  with the report's counts (conv_chunks 56 - the plan's four checks, one block each, plus conversation
  independence; overrides 31 - all six gate groups; slot_binding 35 - every table row, the registration
  through the registry's own gates, override-wins/expired-leaves-table, start lines, adapter forwarding).
  No existing test was changed (name-status across the range: only CMakeLists.txt, generate.cpp,
  env_switches.py modified; every test file is new) - nothing went from "answered" to "refused/fails", no
  assertion weakened. The gaps are disclosed: generate.cpp's start block has no CPU test (engine-level; the
  object compiles under CUDA 13.1, the link is unverified - B2's Mac check and the manager's load-line check
  below cover it), and the real VmmRange under bind is GPU-only (N2).
- **No paths outside the repo, no secrets**: the diff adds no absolute paths and no credentials (scanned the
  full added lines); the report's references are in-repo (ref/, docs/design/kv-vram-elastic.md:211 verified
  present and quoted correctly) or named external worktrees/reports it discloses as absent.
- **Report honesty**: the report's claims re-verified here - commit-to-item mapping (a349e1ff7f/c6111d14a8/
  97be6ac70f/821a76b2df), test counts, the one-getenv claim (overrides.cpp:143 is the tree's only
  getenv("SAGUARO_OVERRIDE") - grep verified), the CUDA object build, the "Rules checked" section with all
  five plan rules (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7) plus CFG-2/3/4, and every open question
  (questions 1, 2, 4 verified real above; question 3's missing report verified absent). The seam disclosure
  is the report's strongest point - and still not a plan-conformance pass (B1).

## GPU work owed to the manager (none run in this review - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (the plan's Run-ONLY list names it; it is GPU-only - cuda_runtime.h +
   strata_engine, engines/qfn/tests/core/vmm_test.cpp:6, CMakeLists.txt:1062-1063; it self-skips with a line
   where the card has no virtual memory - the run should say which).
2. **The full `strata` link + the start lines on a real load**: only generate.cpp's object was compiled under
   CUDA 13.1 (verified: scratch/build-qfn-cuda/.../generate.cpp.o postdates the source, tree clean; no
   binary). A CUDA/HIP load's stderr should carry the override lines and `saguaro generate: K/V binding: ...`
   (generate.cpp:3864-3870); a `--settings-file` load should print the refusals instead.
3. **The Metal engine build after B2's fix** (macOS, metal-cpp): add the two sources to
   SAGUARO_METAL_HOST_SOURCES and build - the link is the check; the load line should name Metal/copy
   (slot_binding.cpp:44-46, SAGUARO_GPU_METAL path :68-69).
4. **CB1's A/B** (admission/resume ms, G1/G3) - blocked by B1 (the arm must open first), and per N5 it must
   run the engine STANDALONE: every serve-spawned engine carries --settings-file and refuses overrides
   (serve/server.py:12750, generate.cpp:3866).
5. **ARCH 20's remap verdict per backend/OS** (REPORT-vmm-remap.md; the tool
   tools/bench/vmm_remap_bench.cu is not in this tree): fills the HIP-on-Linux row and confirms the
   CUDA-on-Linux one the table already prints (N8).

## Plan conformance

PLAN-p3-conv-owned-kv.md's numbered items, plus its Run/Speed/REPORT lines. No PLAN-UPDATE or RCA is named
by the plan (none exists in the tree). The plan's ref: lines point at arch-next/ paths this worktree carries
under ref/ (ref/SPEC-saguaro.md, ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md - all present and read; the two
reports it names from other worktrees are not in this tree, N8).

| # | Plan requirement | Status |
|---|------------------|--------|
| 1 | `engines/qfn/src/program/conv_chunks.{hpp,cpp}`: per conversation its chunk handles per card per state part, tagged in the Ledger; `bind(slot, conv)` maps them into the slot's window (VmmRange::map_range with a take() handing the conversation's chunks); `unbind(slot)` unmaps without freeing; binding only at admission/resume, never inside a step (SCHED-3) | done (`a349e1ff7f` - the registry with Owner::kv + conv-id tags charged once via note_alloc (conv_chunks.cpp:118-126), bind/unbind per the shape, one-row-at-a-time refused in bind (:79-83), no per-step entry point in the module at all. The window is an injected interface (conv_chunks.hpp:188-199) with the VmmRange reached through vmm_window.hpp's adapter (97be6ac70f) - the plan's map_range/take() mechanism, unit-tested against a recording fake (slot_binding_test.cpp:138-148); the real-range binding is the GPU-side check) |
| 2a | "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device copy" | **missing (deferred by the coder - B1)**: generate.cpp:18657/18710 untouched, zero callers of bind/unbind in the tree; the report discloses it as "the remaining seam" with two prerequisites verified absent (no ConvId at the sites; chunks belong to the per-card slot budget, docs/design/kv-vram-elastic.md:211). Per the brief this is FIX-FIRST whatever the reason |
| 2b | "Where it chose `copy` (Metal, Windows; Q11): today's copy stays" | done (the copy path is unchanged - the diff removes nothing from generate.cpp; the verdict table marks every non-CUDA-Linux row copy with its spec line, slot_binding.cpp:40-46, matching Q11's "Metal and Windows keep today's copy-into-slot binding ... named on the load line", ref/P3-BREAKDOWN.md:36) |
| 2c | "Paused conversations keep their slot (Q8)" | done by construction (no call sites exist, so nothing unbinds on any path today; the report's seam note fixes the future unbind sites at teardown and admission-to-another-conversation, never a pause - Q8, ref/P3-BREAKDOWN.md:33) |
| 2d | "Add one registered, expiring test override (CFG-3, read through SAGUARO_OVERRIDE only) `binding=copy` ... printed at start and refused in production configs" | done (`97be6ac70f` - overrides.{hpp,cpp} (the one getenv of the name, overrides.cpp:143), `binding` registered with values copy\|remap and expiry 1.5 (slot_binding.cpp:87-96), printed at start and refused on a `--settings-file` load (generate.cpp:3864-3870; overrides.cpp:91-96); overrides_test 31 + slot_binding_test 35 re-run green here. The registration admits `remap` too - the plan's A/B needs both directions in one load, so the superset serves the stated purpose) |
| 3 | "CPU tests on gpu::fake: bind/unbind keeps bytes charged once to the conversation, a second slot cannot bind a bound conversation, unbind frees nothing, a captured-pointer checksum survives remap (fake)" | done (`c6111d14a8` - conv_chunks_test.cpp, the four checks one block each, 56 checks re-run green here. Note N2: on engines/qfn's purpose-built FakeWindow/FakeBackend (the vmm_grow_test/ledger_test pattern), not on the top-level gpu::fake library the plan names - disclosed in the report; the four required checks are present and pass) |
| 4 | "Run ONLY: the new tests + vmm_test, vmm_grow tests" | done for the CPU five, re-run here one at a time (conv_chunks 56, overrides 31, slot_binding 35, vmm_grow 59, vmm_grow_ownership 11 - all rc 0, the report's counts matched); `vmm_test` is GPU-only and was NOT run by the coder or here - owed to the manager (GPU list 1), as the report states |
| 5 | "REPORT-p3-conv-owned-kv.md with 'Rules checked' (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7)" | done (`821a76b2df` - all five rules present with their evidence, plus CFG-2/3/4; the GPU-owed list and the four open questions included, the latter three verified real above - N5, N6, B1) |

The plan's "Speed: CB1 measures admission/resume ms and G1/G3" is a manager/CB1 instruction, not a coder
item - listed in the report's GPU-owed section and blocked by 2a (GPU list 4).

Rules checked: MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7 (the plan's five, read at ref/SPEC-saguaro.md:54,
:104-105, :124, :219), CFG-2, CFG-3, CFG-4 (ref/SPEC-saguaro.md:251-253), VER-6 (the review's own
conformance, tools/review_lint.py) - plans/arch-next/SPEC-saguaro.md is the plan's citation; this worktree
carries the spec at ref/SPEC-saguaro.md (no plans/ directory), as the int-p3a review noted.

## Review constraints

Read-only on code: REVIEW-RESULT.md is the only file written (this one), temp builds and logs under
scratch/ only. No GPU, no engine run, no nvidia-smi; the plan's named test modules run one at a time, CPU
only. Worktree-contained: relative paths only, nothing read or written outside it (the shared info/exclude
and the main repo's .git were not touched; the commit adds this tracked file by name, no git add -A). No
sub-agents, no questions asked, no cd .., no git stash, no pkill/pgrep -f. No attribution lines.