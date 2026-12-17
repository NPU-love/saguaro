VERDICT: FIX-FIRST

# REVIEW-RESULT (round 2) - p3-conv-owned-kv: the conversation owns its K/V chunks; a row is a view bound at admission

Read-only re-review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (12 commits: the original
three - `a349e1ff7f` item 1 the registry, `c6111d14a8` item 3 the tests, `97be6ac70f` item 2 the override +
verdict + adapter + start block - the report `821a76b2df`, the round-1 review `2d9166ea31`, and the six-commit
fix pass for that review - `fbb8f635b7` (B2 Metal link), `834ae6ce5c` (B1 plan amendment), `016baf8d8f` (N1
load-line wording), `824b91d77c` (N4 own() refusal), `dc3ff1b739` (N3/N2-gap docs), `a09912e337` (N7
newlines) - plus `548db4a15e` FIX-REPORT.md) against PLAN-p3-conv-owned-kv.md (committed, with its AMENDMENT)
and REPORT-p3-conv-owned-kv.md + FIX-REPORT.md. The plan names no PLAN-UPDATE or RCA as binding (none exists
in the tree - searched).

The fix pass is honest and verified: every round-1 finding it set out to close is closed in source and in the
tests (B2's two sources join the Metal host list; N1's remap line is worded pending and pinned by three new
checks; N4's leak trap is a refusal before any mutation, pinned by six new checks; N3/N2's gaps are documented
at the class and at bind(); N7's ten files all end with a newline - re-checked with `tail -c 1`), and the five
CPU modules re-run green here with the FIX-REPORT's exact counts (62/31/38/59/11, all rc 0). The verdict is
still FIX-FIRST for one reason, and one reason only: **the plan's item 2 required wiring - "admission/resume
call bind/unbind instead of the device copy" - is still missing and was deferred by the coder** (the plan's own
AMENDMENT, written in `834ae6ce5c`, says so: "2-wiring (NOT DONE ...)"). Per the brief's binding rule - "Any
required item missing or 'deferred' by the coder is FIX-FIRST, whatever the reason given" - and per
tools/review_lint.py's VER-6 enforcement (a merge verdict with a missing/deferred conformance row fails the
lint), no merge verdict is available to this review. The reasons the reasons are real and re-verified below
(the two prerequisites are still absent from the tree); the rule does not ask for reasons. The closing is the
manager's call, by either of the two routes round 1 named. A second item needs the manager before any merge:
the worktree's copy of the plan has the AMENDMENT deleted, uncommitted (B2 below) - the branch's plan record
is currently inconsistent, and this review was told to write REVIEW-RESULT.md only, so it is left as found.

## How this review ran

CPU-only, no GPU, no engine run, no nvidia-smi. Fresh configure + build of the plan's named modules under
scratch/review2-build (cmake -S engines/qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, rc 0), then one module at a
time: `conv_chunks_test` 62 checks OK, `overrides_test` 31 checks OK, `slot_binding_test` 38 checks OK,
`vmm_grow_test` 59 checks OK, `vmm_grow_ownership_test` 11 checks passed - all rc 0, matching the FIX-REPORT's
counts exactly (was 56/31/35 before the fix pass; the +6 and +3 are N4's block 5 and N1's block-4 wording
checks, read in the diffs). `vmm_test` is a GPU module (it includes `<cuda_runtime.h>` and links
`strata_engine` - engines/qfn/tests/core/vmm_test.cpp:6, engines/qfn/CMakeLists.txt:1062-1063): not built, not
run here, owed to the manager below (the FIX-REPORT says the same). `tools/gen_env_switch_table.py --check`
rc 0 (re-run). The engine's translation units were not recompiled under the CUDA toolkit in this pass either -
generate.cpp's only change since round 1 is one comment line (016baf8d8f); the link and the start lines on a
real load remain the manager's check (GPU list 2).

## Blocking findings

### B1 - item 2's required wiring is still missing, and was deferred by the coder (the FIX-FIRST trigger)

PLAN item 2: "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device copy."
Nothing landed for it in the fix pass, and the plan's own AMENDMENT (committed in `834ae6ce5c`, the commit that
first put PLAN-p3-conv-owned-kv.md in the tree - it was force-added past the shared info/exclude, the house
way) records the deferral in as many words: "**2-wiring (NOT DONE - deferred to a follow-up plan of its
own)**" and "2-wiring is outstanding work, not a closed item". Verified at HEAD:

- `copy_to_slot` / `copy_from_slot` (engines/qfn/src/program/generate.cpp:18658, :18711) are untouched - the
  diff to generate.cpp across the whole range is still 17 added lines, 0 removed (the two includes at :68-69
  and the start block at :3857-3871).
- `ConvChunks::bind`/`unbind` still have no caller in the tree: the only references to the registry are its own
  files, its test, vmm_window.hpp's adapter, and comments in overrides/slot_binding's tests (grep verified).
- The two prerequisites the coder names are still absent, re-verified: (1) no conversation identity -
  generate.cpp carries no ConvId / conv_id anywhere (grep: zero hits), and the server's slot_conv/main_conv
  never reach the engine; (2) conversation-owned chunks do not exist - the windows' chunks belong to the
  per-card slot budget (docs/design/kv-vram-elastic.md:208-211, §3.6: "the windows of one card draw on that
  card's ONE budget and ONE give path", re-read at HEAD), and ARCH 5.5's per-device gates, their self-test tool
  (tools/bench/vmm_remap_bench.cu) and REPORT-vmm-remap.md are not in this tree.

What the fix pass did with B1 is the honest part, and it deserves saying plainly: it took the round-1 review's
second named route (amend the plan to split the seam), split item 2 into 2-mechanism (done, `97be6ac70f`) and
2-wiring (outstanding), carried the follow-up's entry conditions (both prerequisites; the report's open
question 4; N3's threading answer; N2's partially-mapped-window gap; N5's production signal), stated that the
arm is NOT done and stays closed by construction, and left the manager's decision open (FIX-REPORT: "The
manager's decision remains open"). The worded-pending load line (N1's fix) makes the build promise nothing the
build does not keep. But round 1 named the closing as **the manager's call** ("The manager's call is how to
close it: land the two prerequisites ... or amend the plan to split the seam"), the coder took the second
route itself, and the brief's rule is binding on this review: a required item deferred by the coder is
FIX-FIRST whatever the reason given - a plan amendment that records the deferral is the deferral, not a
closure of it. review_lint.py enforces the same rule mechanically (a MERGE/MERGE-WITH-NITS verdict with a
missing/deferred conformance row exits 1). So: FIX-FIRST, and the resolution is the manager's, by either:

1. **Land the prerequisites and open the arm** - a conversation identity the serve protocol carries (the
   generator route - engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py - does not exist in this
   tree; serve/qfn_engine.py is the source and is not hand-editable), and the conversation-owned chunk
   allocation with the budget/give-path rewiring plus ARCH 5.5's gates; then bind at generate.cpp:18658/18711
   gated on `slot_binding::choice` == remap for the stage's card, unbind at slot teardown and at a slot's
   admission to ANOTHER conversation, never on a pause (Q8); or
2. **Ratify the plan's AMENDMENT** - the manager accepts the split, 2-wiring becomes a follow-up plan of its
   own with the carried entry conditions, and this branch merges with the arm closed by construction (every
   admission/resume copies, no pause unbinds, the load line worded pending). That is a plan-scope decision
   only the manager can make; this review cannot mark the row done on the coder's amendment alone.

### B2 - the worktree's plan has the AMENDMENT deleted, uncommitted: the branch's record is inconsistent

`git status` at review time: `PLAN-p3-conv-owned-kv.md` modified, unstaged - the working copy is the original
21-line plan with the AMENDMENT section (44 lines) deleted; the committed HEAD version carries it (added in
`834ae6ce5c`, which is also the commit that first added the file to the tree: 21 + 44 = 65 lines). The
deletion is not in `bcd95dd..HEAD` (this review's range is the committed state), so it changes no line of the
diff above - but it must be resolved before any merge either way, because the two states disagree on what the
plan requires:

- If the committed text (with the amendment) is what ships: the worktree copy is stale/wrong and should be
  restored (`git restore PLAN-p3-conv-owned-kv.md` - the manager's move; this review was told to write
  REVIEW-RESULT.md only and touched nothing else).
- If the deletion is committed instead: the record of the split disappears - the tree would then carry a plan
  whose item 2 requires the wiring with no document of the deferral or its entry conditions, which is strictly
  worse against the brief's rule (an unrecorded deferral is the exact thing the rule targets).

Either way the verdict is unchanged (the wiring is not done in both readings - against the committed plan it is
deferred-by-the-coder, against the working copy it is simply missing), but the manager should settle which
plan text is authoritative before this branch goes anywhere. Note also that the worktree copy now ends without
a trailing newline (the committed one ends with one) - cosmetic, part of the same discrepancy.

## Round-1 findings: re-verification of the fix pass

- **B2 (round 1) - Metal link: FIXED, verified in source.** `engines/qfn/metal/CMakeLists.txt:126-128` appends
  `${S}/program/overrides.cpp` and `${S}/program/slot_binding.cpp` to SAGUARO_METAL_HOST_SOURCES (S =
  ${SAGUARO_ROOT}/src, :110; SAGUARO_ROOT = engines/qfn, :42), compiled into `strata_metal_host` (:135) whose
  PUBLIC definitions carry STRATA_VERSION (:138) and whose link chain carries SAGUARO_GPU_METAL=1 (:80 via
  :140) - so `host_backend()` (slot_binding.cpp:61-69) reads the Metal row. Both files are pure host logic
  (includes: <string>, <vector>, <cstdlib> and each other's headers - no CUDA, no driver, verified by grep),
  so they join the host list unchanged; conv_chunks.cpp stays out (generate.cpp does not reference the
  registry) and vmm_window.hpp is header-only and uninstantiated there. The list/append syntax is valid CMake
  (the comment sits inside the command's argument list, the paren closes on the next line). Cannot be linked
  on this Linux box (metal/ is macOS-only) - **the Mac build is the check**, owed to the manager (GPU list 3).
- **N1 (round 1) - load line: FIXED.** `slot_binding.cpp:113-116`: whenever the load's choice is remap - from
  the verdict table OR an active `binding=remap` override (`m = choice(p, b, o)`, :99) - the line appends
  "; the remap arm's bind sites are not wired yet (2-wiring): the device copy moves every byte"; a copy line
  carries no note. The header's contract (slot_binding.hpp:52-55) and generate.cpp's start-block comment
  (:3863-3864) say the same. Pinned by three new checks in slot_binding_test block 4 (the remap line carries
  the note; a copy line does not; an override that moves a copy row to remap carries it too) - 35 -> 38, re-run
  green here.
- **N4 (round 1) - own()'s leak trap: FIXED, and better than the review's named options.** The review suggested
  an assert or an always-local move; the fix refuses BEFORE mutating (conv_chunks.cpp:26-29: `out_old ==
  nullptr` with handles already registered returns false, leaving the handles, their charge and the Ledger row
  untouched) - an assert would compile out under NDEBUG and a dying local loses the handles just the same, as
  the FIX-REPORT says. Checked the refusal's placement against the code above it: the `convs_[conv]` at :22
  cannot strand an empty entry through this path (the refusal requires an existing part, hence an existing
  conv, so :22 is a no-op there), so "refuses before mutating anything" holds. The header's contract gains the
  new false case (conv_chunks.hpp:111-113). Pinned by six new checks in conv_chunks_test block 5 (the refusal,
  the old handles standing, the charge standing, the re-own going through with the old handles taken, the
  handles coming back, the charge moving with them counted once) - 56 -> 62, re-run green here.
- **N3 + N2's gap (round 1): DOCUMENTED, carried.** conv_chunks.hpp's class doc now states the threading
  contract (no lock of its own, pure bookkeeping, the Ledger's mutex taken inside note_alloc/note_free and
  never nested, no caller today so no race; when the bind sites open the call sites must serialize against
  each other OR the class grows a lock - the wiring plan must say which, :87-92), and bind()'s doc carries the
  partially-mapped-window note (the real VmmRange::map_range skips already-mapped slots - re-verified at
  engines/qfn/include/strata/core/vmm.hpp:101-104 - so a bind's take() on a partially-mapped window would hand
  the conversation's handles to the UNMAPPED slots only; the wiring must bind into windows it owns, :141-145).
  Both are carried in the amendment's 2-wiring entry conditions. Doc-only, as claimed.
- **N7 (round 1): FIXED.** All ten new source files end with a newline now (re-checked every one with
  `tail -c 1`); the commit touches nothing else. The review's own list named ten while its prose counted nine -
  the fix took the ten.
- **N2's gpu::fake wording, N5, N6, N8 (round 1): unchanged, with reasons - all four accepted.** N2: the
  substance (the plan's four checks) is done on engines/qfn's own FakeWindow/FakeBackend (the
  vmm_grow_test/ledger_test pattern) and the wording is the manager's judgment call - the FIX-REPORT leaves it
  there, correct. N5: re-verified still real - serve ALWAYS passes the flag (serve/server.py:12735-12750,
  `qfn_settings_args` returns `["--settings-file", <abs path>]` unconditionally, called at :12764 before every
  spawn), so every serve-spawned engine refuses SAGUARO_OVERRIDE (generate.cpp:3866-3867 passes
  `!o.settings_file.empty()`) and CB1's A/B must run standalone - carried in the amendment's entry conditions.
  N6: CFG-3's release-gate half is still unimplemented (tools/release_gate.py / tools/config_names.py carry no
  override check - unchanged since round 1); the manager's to assign, not guessed here. N8: the table's one
  remap row still stands on reports absent from the tree - inert until the arm opens (nothing consumes
  `slot_binding::choice` except the start line, now worded pending), carried in the amendment.

## The brief's checks, item by item

- **Correctness bugs**: none found in what runs, including the fix pass's new code. own()'s refusal path
  (above); bind()/unbind_locked() unchanged from round 1's verification (the refusal is the only logic change,
  and it only fires on a path with no caller today); start_lines()'s note is print-only (slot_binding.cpp:113-
  116 - `m` is the post-override choice, so a verdict remap and an override remap both carry it, a copy never
  does); the Metal list-append is source-only and syntax-checked. The registry's bookkeeping was re-read whole
  (conv_chunks.cpp, 132 lines): set_slot() unbinds the replaced slot's conversation before overwriting the
  window pointer (:8-12 - the unbind still sees the OLD window, the right order); release() unbinds the holder
  first and un-charges the moved-out count (:41-54); the Ledger clamps at 0.
- **Feature OFF unchanged (byte-identical paths)**: the data path is untouched - copy_to_slot/copy_from_slot
  and the whole session/budget machinery are unchanged (generate.cpp's whole-range diff: 17 added lines, 0
  removed); the registry has no caller (verified); the new CMake test seats sit behind
  SAGUARO_BUILD_CONVERSATION_TESTS (default OFF) and the new engine sources are CUDA-free; the one
  unconditional change remains the start block's stderr lines at every load - now worded pending (N1's fix),
  plan-mandated printing (ARCH 5.5's "the load line names the choice"). A CPU-only engines/qfn configure
  builds neither strata_engine nor strata (the review2-build tree has no such targets), so nothing new ships in
  a cardless build.
- **Locks / threads / stdout**: no locks added anywhere in the fix pass; no nested acquire of any non-reentrant
  lock (ConvChunks holds none - now documented as the contract, N3; the Ledger's mutex is taken inside
  note_alloc/note_free and the registry calls them holding nothing). The start lines are one fprintf(stderr)
  per line (generate.cpp:3868-3871), emitted before the stdout swap's `protocol_init()` (:3872-3875), so no
  protocol line can interleave; nothing writes fd 1.
- **Generated files**: serve/qfn_engine.py - 0-line diff across the whole range (untouched; the brief's
  generator route engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py does not exist in this tree
  - qfn_engine.py is the source here, and no serve change was needed or made by the fix pass). serve/env_switches.py
  is generated and its one added line ("SAGUARO_OVERRIDE", alphabetically placed) matches the tool's output:
  `tools/gen_env_switch_table.py --check` rc 0 re-run in this review. engines/qfn/CMakeLists.txt and
  metal/CMakeLists.txt are hand-maintained build files, not generated.
- **Tests that really exercise the change**: the fix pass's two logic changes each carry their own new checks
  (N4: conv_chunks_test block 5, six checks; N1: slot_binding_test block 4, three checks), both read in the
  diffs and both green in the re-run (62 / 38). No existing test was changed or weakened anywhere in the range
  (name-status across bcd95dd..HEAD: every test file is new - "A"; modified files are CMakeLists.txt x2,
  generate.cpp, env_switches.py, and the docs/plan/report files). The disclosed gaps stand: generate.cpp's
  start block has no CPU test (engine-level; the object was compiled under CUDA 13.1 in round 1, the link is
  the manager's - GPU list 2), and the real VmmRange under bind is GPU-only (N2's carried gap).
- **No paths outside the repo, no secrets**: the whole-range added lines carry no absolute paths outside the
  repo and no credentials (scanned; the only hits are the reviews' own "no outside paths, no secrets" prose).
  The references the fix pass adds are in-repo (PLAN, serve/server.py:12735-12764, docs/design/kv-vram-elastic.md
  §3.6 - all read and verified at HEAD) or named external worktrees/reports disclosed as absent (REPORT-vmm-remap.md,
  tools/bench/vmm_remap_bench.cu).
- **Report honesty (REPORT + FIX-REPORT)**: the FIX-REPORT's claims re-verified here - the six-commit map
  (fbb8f635b7/834ae6ce5c/016baf8d8f/824b91d77c/dc3ff1b739/a09912e337, all present with the claimed content),
  the test counts (62/31/38/59/11 - matched exactly in the re-run), the "not changed with reasons" four
  (all four read as described), the GPU-owed list (real - see below), and the constraints-kept section (no
  GPU/engine/nvidia-smi artifacts in scratch/ beyond the CPU builds; named-path commits; no attribution lines -
  checked the commit messages, none carry Co-Authored-By/Claude-Session/Assisted-by). One nit: FIX-REPORT.md
  itself ends without a trailing newline (the only file the fix pass added that does; house style - and the
  N7 fix's own standard - ends files with one). Cosmetic.

## GPU / Mac work owed to the manager (none run in this review - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (the plan's Run-ONLY list names it; it is GPU-only - cuda_runtime.h +
   strata_engine, engines/qfn/tests/core/vmm_test.cpp:6, CMakeLists.txt:1062-1063; it self-skips with a line
   where the card has no virtual memory - the run should say which).
2. **The full `strata` link + the start lines on a real load** (CUDA/HIP): stderr should carry the override
   lines and `saguaro generate: K/V binding: remap - CUDA on Linux: ...; the remap arm's bind sites are not
   wired yet (2-wiring): the device copy moves every byte` (N1's wording); a `--settings-file` load should
   print the refusals instead of activating anything.
3. **The Metal engine build after B2's fix** (macOS, metal-cpp): the link is the check; the load line should
   name Metal/copy with no pending note (slot_binding.cpp's Metal row is copy).
4. **CB1's A/B** (admission/resume ms, G1/G3) - still blocked by B1's 2-wiring (the arm must open first), and
   per N5 it must run the engine STANDALONE: every serve-spawned engine carries --settings-file and refuses
   SAGUARO_OVERRIDE (serve/server.py:12750, generate.cpp:3866-3867).
5. **ARCH 20's remap verdict per backend/OS** (REPORT-vmm-remap.md; the tool tools/bench/vmm_remap_bench.cu is
   not in this tree): fills the HIP-on-Linux row and confirms the CUDA-on-Linux one the table prints (N8).
6. **The manager's B1 call and the plan-text decision**: close B1 by landing the prerequisites and opening the
   arm, or ratify the plan's AMENDMENT (2-wiring as a follow-up plan of its own); and settle the worktree's
   PLAN-p3-conv-owned-kv.md (B2: restore the committed text, or consciously commit the removal - the second
   erases the split's record).

## Plan conformance

PLAN-p3-conv-owned-kv.md's numbered items (the committed text at HEAD, which carries the AMENDMENT splitting
item 2 into 2-mechanism and 2-wiring; the worktree copy lacks the amendment - B2 - and against it the table
reads the same on every row except that 2-wiring is then missing outright rather than recorded as deferred).
No PLAN-UPDATE or RCA is named by the plan (none exists in the tree). The plan's ref: lines point at
arch-next/ paths this worktree carries under ref/ (ref/SPEC-saguaro.md, ref/ARCH-saguaro.md, ref/P3-BREAKDOWN.md
- all present; the two reports it names from other worktrees are not in this tree, N8).

| # | Plan requirement | Status |
|---|------------------|--------|
| 1 | `engines/qfn/src/program/conv_chunks.{hpp,cpp}`: per conversation its chunk handles per card per state part, tagged in the Ledger; `bind(slot, conv)` maps them into the slot's window (map_range with a take() handing the conversation's chunks); `unbind(slot)` unmaps without freeing; binding only at admission/resume, never inside a step (SCHED-3) | done (`a349e1ff7f`, hardened by `824b91d77c` + `dc3ff1b739` + `a09912e337` - the registry charges once via note_alloc (Owner::kv + conv id, conv_chunks.cpp:122-126), bind/unbind per the shape, one-row-at-a-time refused in bind (:77-81), the N4 refusal on a handle-dropping re-own (:26-29), the threading + window contracts documented, no per-step entry point in the module at all; the window is an injected interface with the VmmRange reached through vmm_window.hpp's adapter - the plan's map_range/take() mechanism, unit-tested against a recording fake) |
| 2a | "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device copy" | **missing - deferred by the coder (B1, the FIX-FIRST trigger)**: generate.cpp:18658/18711 untouched, zero callers of bind/unbind in the tree; the plan's AMENDMENT (`834ae6ce5c`) records the split and defers it as "2-wiring ... NOT DONE", with the follow-up's entry conditions carried (both prerequisites re-verified absent at HEAD; N3's threading answer; N2's window gap; N5's production signal). Per the brief - and review_lint's VER-6 - a required item deferred by the coder is FIX-FIRST whatever the reason given; the amendment records the deferral, it does not close the item. The manager closes it by route 1 (land the prerequisites, open the arm) or route 2 (ratify the split) - see B1 |
| 2b | "Where it chose `copy` (Metal, Windows; Q11): today's copy stays" | done (the copy path is unchanged - the whole-range diff removes nothing from generate.cpp; the verdict table marks every non-CUDA-Linux row copy with its spec line, slot_binding.cpp, matching Q11; the Metal build now links - B2's fix) |
| 2c | "Paused conversations keep their slot (Q8)" | done by construction (no call sites exist, so nothing unbinds on any path today; the amendment fixes the future unbind sites at teardown and admission-to-another-conversation, never a pause - Q8) |
| 2d | "Add one registered, expiring test override (CFG-3, read through SAGUARO_OVERRIDE only) `binding=copy` ... printed at start and refused in production configs" | done (`97be6ac70f` - overrides.{hpp,cpp} (the one getenv of the name, overrides.cpp:143, re-verified), `binding` registered with values copy\|remap and expiry 1.5 (slot_binding.cpp:81-90), printed at start and refused on a `--settings-file` load (generate.cpp:3865-3871; the production signal re-verified: serve/server.py:12735-12750, :12764); overrides_test 31 + slot_binding_test 38 re-run green here. The registration admits `remap` too - the plan's A/B needs both directions in one load, so the superset serves the stated purpose) |
| 3 | "CPU tests on gpu::fake: bind/unbind keeps bytes charged once to the conversation, a second slot cannot bind a bound conversation, unbind frees nothing, a captured-pointer checksum survives remap (fake)" | done (`c6111d14a8` + `824b91d77c` block 5 - the four checks one block each plus conversation independence plus the N4 block, 62 checks re-run green here. Note N2 (carried): on engines/qfn's purpose-built FakeWindow/FakeBackend (the vmm_grow_test/ledger_test pattern), not on the top-level gpu::fake library the plan names - disclosed; the substance (four rules, CPU, fake, no card) is done; the wording is the manager's judgment call) |
| 4 | "Run ONLY: the new tests + vmm_test, vmm_grow tests" | done for the CPU five, re-run here one at a time (conv_chunks 62, overrides 31, slot_binding 38, vmm_grow 59, vmm_grow_ownership 11 - all rc 0, the FIX-REPORT's counts matched); `vmm_test` is GPU-only and was NOT run by the coder or here - owed to the manager (GPU list 1), as both reports state |
| 5 | "REPORT-p3-conv-owned-kv.md with 'Rules checked' (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7)" | done (`821a76b2df` - all five rules present with their evidence, plus CFG-2/3/4; the GPU-owed list and the four open questions included, all verified real across the two rounds; the fix pass adds FIX-REPORT.md `548db4a15e` mapping every round-1 finding to its commit or its carried reason - re-verified above) |

The plan's "Speed: CB1 measures admission/resume ms and G1/G3" is a manager/CB1 instruction, not a coder item -
listed in both reports' GPU-owed sections and blocked by 2a (GPU list 4).

Rules checked: MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7 (the plan's five, read at ref/SPEC-saguaro.md:54,
:104-105, :124, :219), CFG-2, CFG-3, CFG-4 (ref/SPEC-saguaro.md:251-253 - the override's gates, re-verified
through the fix pass), VER-6 (this review's own conformance - the table above and the rules-checked line,
tools/review_lint.py) - plans/arch-next/SPEC-saguaro.md is the plan's citation; this worktree carries the spec
at ref/SPEC-saguaro.md (no plans/ directory), as both prior reviews noted.

## Review constraints

Read-only on code: REVIEW-RESULT.md is the only file written (this one), temp builds and logs under
scratch/ only (review2-build, review2-configure.log, review2-build.log). No GPU, no engine run, no
nvidia-smi; the plan's named test modules run one at a time, CPU only. Worktree-contained: relative paths
only, nothing read or written outside it (the shared info/exclude and the main repo's .git were not touched;
the commit adds this tracked file by name, no git add -A). The worktree's uncommitted PLAN-p3-conv-owned-kv.md
deletion was left exactly as found (B2) - not restored, not committed. No sub-agents, no questions asked, no
cd .., no git stash, no pkill/pgrep -f. No attribution lines.