# FIX-REPORT - p3-conv-owned-kv: the fixes for REVIEW-RESULT.md's findings

Base: `2d9166ea31` (the review). Six fix commits, one per finding, then this report. **No GPU anywhere:** no
CUDA/HIP test binary run, no engine run, no `nvidia-smi`; the plan's CPU test modules re-run one at a time in
a fresh `scratch/fix-build` (cmake -S engines/qfn -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, rc 0). The card work
is listed for the manager at the end.

| finding | commit | what changed |
|---|---|---|
| B1 (FIX-FIRST) | `834ae6ce5c` | the plan amended to split item 2's seam (below) |
| B2 (FIX-FIRST) | `fbb8f635b7` | `overrides.cpp` + `slot_binding.cpp` join the Metal host sources (below) |
| N1 | `016baf8d8f` | the remap load line is worded pending (below) |
| N4 | `824b91d77c` | `own()` refuses a re-own that would drop the old handles (below) |
| N3 (+ N2's gap) | `dc3ff1b739` | the threading contract and the window note documented (below) |
| N7 | `a09912e337` | trailing newlines on the ten new files (below) |

## B1 - the missing wiring: closed by the review's second named route (amend the plan), the arm stays CLOSED

The review names two legitimate closings: land the two prerequisites and open the arm at the two sites, or
amend the plan to split the seam - and forbids calling the arm done on the strength of the mechanism.

**Why not the first route here:** the two prerequisites are verified absent (the review verified them; this
fix pass re-read the sites and agrees). (1) A conversation identity: generate.cpp carries no ConvId/conv_id
anywhere and `copy_to_slot`/`copy_from_slot` (generate.cpp:18657/18710) have no `conv` to bind; the server's
slot_conv/main_conv never reach the engine, and the serve-protocol change that would carry one has no
generator route in this tree (engines/qfn/serve/server.py and
tools/saguaro/extract_qfn_engine.py do not exist here; serve/qfn_engine.py is the source and is not
hand-editable). (2) Conversation-owned chunks: the windows' chunks belong to the per-card slot budget
(docs/design/kv-vram-elastic.md:208-211 §3.6); rewiring the budget/give path plus ARCH 5.5's per-device gates
and `tools/bench/vmm_remap_bench.cu` is a plan of its own - REPORT-p3-conv-owned-kv.md's open question 4 asks
exactly which worktree carries it. A call site without them "could only be fabricated", and the review rules
that out.

**What was done:** `PLAN-p3-conv-owned-kv.md` gains an AMENDMENT section (force-added past the shared
info/exclude that names it, line 1608 - the house way REPORT-p3-conv-owned-kv.md was added):

- item 2 is split into **2-mechanism** (DONE, `97be6ac70f`: the verdict table, the `binding` override, the
  start lines, the VmmWindow adapter - tested on CPU, data path byte-identical) and **2-wiring** (NOT DONE:
  admission/resume call bind/unbind instead of the device copy; unbind at teardown and at a slot's admission
  to ANOTHER conversation, never on a pause - Q8).
- 2-wiring's entry conditions are carried so they are not lost: both prerequisites above; the report's open
  question 4 answered first; N3's threading answer; N2's partially-mapped-window gap; N5's production signal.
- The amendment states plainly: **the arm is NOT done**; it stays closed by construction until 2-wiring lands
  (every admission/resume copies, no pause unbinds), and the manager may still close B1 by the first route.

`bind`/`unbind` still have zero callers - that is the honest state, now recorded in the plan instead of only
in the report's seam note. **The manager's decision remains open**: keep this split, or land the prerequisites
and open the arm.

## B2 - the Metal link: the review's named fix, applied

`engines/qfn/metal/CMakeLists.txt`: `SAGUARO_METAL_HOST_SOURCES` gains `${S}/program/overrides.cpp` and
`${S}/program/slot_binding.cpp` (a `list(APPEND` with the reason beside it). Both are pure host logic (their
headers include only `<string>`, `<vector>`, `<cstdlib>` - no CUDA, no driver), `STRATA_VERSION` and
`SAGUARO_GPU_METAL` reach them through `strata_metal_host`'s PUBLIC definitions, and `host_backend()` then
reads `SAGUARO_GPU_METAL` -> the Metal/copy row, as the review's item 3 expects. `conv_chunks.cpp` stays out
(generate.cpp does not reference the registry) and `vmm_window.hpp` is header-only and uninstantiated there.
Cannot be verified on this Linux box (metal/ is macOS-only, needs metal-cpp) - **the Mac build is the link
check**, listed for the manager below.

## N1 - the load line: worded pending

`slot_binding.cpp`'s `start_lines()` now appends
`; the remap arm's bind sites are not wired yet (2-wiring): the device copy moves every byte`
whenever the load's choice is remap - from the verdict table OR from an active `binding=remap` override - and
a copy line carries no note (copy is what the build does). The header's contract and generate.cpp's
start-block comment say the same. The line still names the choice per device (ARCH 5.5) and still prints the
override and its reasons (CFG-3); it no longer promises a mover the build does not have. `slot_binding_test`
block 4 pins the new wording with three new checks: **35 -> 38 checks OK**.

## N4 - own()'s leak trap: closed by refusal, not by assert

The review named an assert or an always-local move; neither closes it in a release build (an assert compiles
out under NDEBUG, and a local that dies at scope end loses the handles just the same). `own()` now **refuses
before mutating anything**: when the part already holds handles and `out_old == nullptr`, it returns false -
the registry cannot free the handles, so a caller that takes no `out` cannot replace them. The header's
contract gains the new false case. `conv_chunks_test` gains block 5 (six checks: the refusal, the old handles
standing, the charge standing, the re-own going through with the old handles taken, the handles coming back,
the charge moving with them counted once): **56 -> 62 checks OK**. No current caller changes (the registry has
none; the test's own calls are first-registrations).

## N3 - threads: the contract is written down; N2's window gap: documented and carried

`conv_chunks.hpp`'s class doc now states: the registry holds **no lock of its own** (pure bookkeeping; the
Ledger's mutex is taken inside note_alloc/note_free and never nests), it has no caller today so no race
exists, and when the bind sites open the admission/resume call sites must serialize against each other OR the
class grows a lock - the wiring plan must say which. That question is carried in the plan's amendment as a
2-wiring entry condition. N2's related gap is documented at `bind()` too: the real `VmmRange::map_range` skips
already-mapped slots, so on a partially-mapped window a bind's `take()` would hand the conversation's handles
to the UNMAPPED slots only and the part-order layout can shift - the wiring must bind into windows it owns
(also a 2-wiring entry condition). Doc-only; both tests re-run green.

## N7 - trailing newlines: ten files, not nine

The review counted nine but its own list names ten, and all ten were missing the newline (re-checked with
`tail -c 1`): conv_chunks.{hpp,cpp}, conv_chunks_test.cpp, overrides.{hpp,cpp}, overrides_test.cpp,
slot_binding.{hpp,cpp}, slot_binding_test.cpp, vmm_window.hpp. All ten get one; no content change.

## Not changed, and why

- **N2 (the gpu::fake wording)** - no code change: the review leaves it a judgment call for the manager (the
  four required checks are present and green on engines/qfn's own FakeWindow/FakeBackend, the
  vmm_grow_test/ledger_test pattern; the registry never touches a cudaX name, so gpu::fake's surface is not
  the natural bed). The substance is done; the wording stays the manager's. The review's related gap (the real
  VmmRange under bind on a partially-mapped window) is carried to the wiring plan - see N3 above.
- **N5 (the production signal)** - no code change: the review itself says "a consequence to confirm, not a
  bug". The engine-side refusal is exactly what CFG-3 asks. The consequence is carried in the plan's
  amendment: CB1's A/B must run the engine STANDALONE (every serve-spawned engine carries --settings-file and
  refuses SAGUARO_OVERRIDE), or CFG-3 needs a different production signal.
- **N6 (CFG-3's release-gate half)** - not implemented: the review assigns it ("the manager's to assign" -
  who adds the check to tools/release_gate.py / tools/config_names.py, and whether `binding` joins the
  reviewed names CSV with its 1.5 expiry is the manager's question). The engine-side gates are done and
  tested (overrides_test 31); the gate-side check is left for the manager's assignment, not guessed here.
- **N8 (the table's one remap row stands on absent reports)** - no action beyond B1's prerequisites, per the
  review: inert today (nothing consumes `slot_binding::choice` except the start line, now worded pending),
  conservative (copy) everywhere else, the HIP-pending row disclosed. Carried in the amendment's entry
  conditions (REPORT-vmm-remap.md).

## Test results (CPU-only, the plan's "Run ONLY" list, one module at a time)

Fresh configure (`scratch/fix-build`, `-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, rc 0), then:

| module | result |
|---|---|
| `conv_chunks_test` | **62 checks OK** (was 56; +6 from N4's block 5) |
| `overrides_test` | **31 checks OK** (unchanged - no fix touched it) |
| `slot_binding_test` | **38 checks OK** (was 35; +3 from N1's wording checks) |
| `vmm_grow_test` | **59 checks OK** (regression, unchanged) |
| `vmm_grow_ownership_test` | **11 checks passed** (regression, unchanged) |

All rc 0. `vmm_test` is GPU-only (cuda_runtime.h + strata_engine) - NOT built, NOT run here; owed below.
The engine's translation units were not recompiled under the CUDA toolkit in this pass: generate.cpp's only
change is a comment, and the link is the manager's check below.

## GPU / Mac work owed to the manager (none run in this pass - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (the plan's Run-ONLY list names it; it self-skips with a line where
   the card has no virtual memory - the run should say which).
2. **The full `strata` link + the start lines on a real load** (CUDA/HIP): stderr should carry the override
   lines and `saguaro generate: K/V binding: remap - CUDA on Linux: ...; the remap arm's bind sites are not
   wired yet (2-wiring): the device copy moves every byte` (N1's wording); a `--settings-file` load should
   print the refusals instead.
3. **The Metal engine build after B2** (macOS, metal-cpp): the link is the check; the load line should name
   Metal/copy with no pending note (slot_binding.cpp's Metal row is copy).
4. **CB1's A/B** (admission/resume ms, G1/G3) - still blocked by B1's 2-wiring (the arm must open first), and
   per N5 it must run the engine STANDALONE: every serve-spawned engine carries --settings-file and refuses
   SAGUARO_OVERRIDE (serve/server.py:12750, generate.cpp:3867).
5. **ARCH 20's remap verdict per backend/OS** (REPORT-vmm-remap.md; the tool
   tools/bench/vmm_remap_bench.cu is not in this tree): fills the HIP-on-Linux row and confirms the
   CUDA-on-Linux one the table prints.
6. **The manager's B1 call**: keep the plan's amendment (2-wiring as a follow-up plan of its own), or land
   the two prerequisites and open the arm at the two sites. Until one happens, the arm is closed by
   construction and the copy stands - by design, not by oversight.

## Constraints kept

No GPU, no engine run, no nvidia-smi. The plan's named CPU test modules run one at a time; builds and logs
under `scratch/` only (fix-build, fix-configure.log, fix-build*.log). Relative paths only; nothing read,
listed or written outside the worktree. No sub-agents, no questions asked, no cd/cd .., no git stash, no
pkill/pgrep -f. serve/qfn_engine.py untouched (the generator route does not exist in this tree; no serve
change was needed or made). One commit per fix, named-path `git add` (the plan and this report force-added
past the shared info/exclude that names them - the house way), no `git add -A`, no attribution lines.