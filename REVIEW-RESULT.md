VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT (round 6) - p3-conv-owned-kv: the conversation owns its K/V chunks; a row is a view bound at admission

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (21 commits: the original three -
`a349e1ff7f` item 1 the registry, `c6111d14a8` item 3 the tests, `97be6ac70f` item 2 the override + verdict +
adapter + start block - the report `821a76b2df`, the five review rounds `2d9166ea31`/`36dae70196`/`2fb8a719c7`/
`8567a36a0c`/`cced68c74d`, the fix passes `fbb8f635b7`/`834ae6ce5c`/`016baf8d8f`/`824b91d77c`/`dc3ff1b739`/
`a09912e337`/`b9c9badbce`/`0d97e0b40b`, and the FIX-REPORTs `548db4a15e`/`b0528b0f38`/`1f1d97d5df`/`4b422b50dd`/
`2e43f2ea78`) against PLAN-p3-conv-owned-kv.md (with its AMENDMENT and the MANAGER RATIFICATION),
REPORT-p3-conv-owned-kv.md and FIX-REPORT.md. The round-6 delta (`cced68c74d..HEAD`) is two commits:
`0d97e0b40b` (the N-R5-1 fix) and `2e43f2ea78` (the round-5 FIX-REPORT); the worktree additionally carries one
uncommitted plan change - the MANAGER RATIFICATION (12-17), +8 lines appended, the AMENDMENT intact.

The verdict changes from FIX-FIRST because the one blocking item of rounds 1-5 - B1, item 2's admission/resume
bind/unbind wiring - is now **closed by the manager's own binding ratification**, the very decision rounds 1-5
reserved for the manager ("ratify the split or land the prerequisites"). The plan's MANAGER RATIFICATION
(12-17) states: "Item 2-wiring (admission/resume call bind/unbind) is NOT required here: it needs conversation
identity in the engine (PLAN-migration P5 item 5) and conversation-owned chunks, neither in this tree. It is
its own plan, plans/q1/p3-conv-owned-kv-wiring, queued after P5 item 5. **A review must not FIX-FIRST this
branch for 2-wiring.**" That is the plan's own record of what this branch requires, and it is binding on this
review. Every item the branch does require is done and tested (conformance table below); the arm stays CLOSED
by construction (bind/unbind zero callers, verified below - all eight `.bind(` hits in generate.cpp are the
unrelated draft-head calls; `copy_to_slot`/`copy_from_slot` at generate.cpp:18658/:18711 untouched), which is
exactly what the ratification and the amendment's arm-closed statement describe.

B2 (the plan record, five occurrences) is **resolved**: the ratification names the cause - "lagent.sh copied
plans/q1/<task>/PLAN.md over the worktree plan each round, erasing the committed AMENDMENT; the queue copy now
carries it" - and the fix is in place: the worktree plan's uncommitted diff is append-only (the ratification
block), the AMENDMENT is present in both HEAD and the worktree, and the file ends with a newline. The
mystery's "external process" was the harness's queue copy, now benign. The one residue is N-R6-1 below: the
ratification itself is uncommitted, so the manager's record should be committed by the manager/harness.

## How this review ran

CPU-only, per the brief and the run constraints: no GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary.
Fresh configure + build of the CPU configuration under `scratch/review6-build` (cmake, g++ 14.2,
`-DCMAKE_BUILD_TYPE=Release -DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, configure rc 0, build rc 0), the plan's
modules run one at a time, logs under `scratch/review6-*.log`. Relative paths only; nothing outside the
worktree read, listed or written; no sub-agents; no `cd`, `cd ..`, `git stash`, `git add -A`.

## The N-R5-1 fix (`0d97e0b40b`), verified in source

The fix is correct and the tests pin it:

- **Ordering.** `own()` now runs the N4 refusal (conv_chunks.cpp:29) first - a refused re-own changes nothing,
  not even the binding - then unbinds the conversation's holding slot (conv_chunks.cpp:36-37) BEFORE any handle
  moves (conv_chunks.cpp:38-41), then un-charges and moves the charge (:42-45). Because the unbind runs before
  the handles move, `unbind_locked`'s `chunks_on` count (conv_chunks.cpp:117-118) is necessarily the count bind
  mapped - the count mismatch round 5 named is closed by the ordering, the same way `release()` already ordered
  it (conv_chunks.cpp:59-60).
- **Iterator safety.** The `it` iterator into `parts` (conv_chunks.cpp:23) stays valid across
  `unbind_locked`, which touches only `slot_conv_`/`conv_slot_` and the window - never `convs_` - and holds no
  lock of its own (the registry is lock-free by contract, conv_chunks.hpp:88-92; the Ledger's mutex is taken
  inside `note_alloc`/`note_free` and never nested - no nested acquire added).
- **Contract.** The header gains the ordering sentence (conv_chunks.hpp:117-118), matching the code.
- **Tests.** conv_chunks_test block 7 pins the ordering directly: the refusal while bound leaves the slot bound
  and the window mapped (no unbind on refusal), the going-through re-own unbinds the slot first and unmaps
  exactly the 3 chunks bind mapped (`op_count("unmap") == 3`, not the new count of 4), the old handles come
  back, the conversation holds the new 4, the charge moves counted once (MEM-6), and the idempotent unbind
  unmapped nothing more. 75 -> 88 checks, re-run green here.
- One observation, not a finding: `own()` unbinds conv-wide regardless of which device the re-own targets;
  safe (unbind frees nothing, the conversation keeps its handles) and it matches the documented contract; the
  2-wiring plan may refine the scope if it wants.

## Findings by severity

### Blocking

None. The single FIX-FIRST trigger of rounds 1-5 (B1) is closed by the manager's binding ratification; no
other required item of the branch is outstanding, and no test was changed from "answered" to "refused/fails"
or weakened (every test file in the range is `A`, none `M`).

### N-R6-1 (nit, new) - the MANAGER RATIFICATION is uncommitted

The worktree's PLAN-p3-conv-owned-kv.md carries the ratification as an uncommitted +8-line append (`git
status`: `M PLAN-p3-conv-owned-kv.md`). The record of B1's closure - the split accepted, 2-wiring queued as
plans/q1/p3-conv-owned-kv-wiring after PLAN-migration P5 item 5 - should be committed so the branch's plan
text and its history agree; this review's instruction (write REVIEW-RESULT.md only) forbids committing it
here. Left exactly as found. The manager/harness should commit it (the queue copy that lagent.sh propagates
should carry it too, or the next round's copy will present it as a deletion again).

### Carried for the manager (unchanged, re-verified where cheap)

- **N5 - production signal.** serve always passes `--settings-file` (serve/server.py:12750, called at :12764
  before every spawn), so every serve-spawned engine refuses `SAGUARO_OVERRIDE` (overrides.cpp:85-90); CB1's
  A/B must run standalone (or live in the 2-wiring plan with a different production signal).
- **N6 - the release gate's half of CFG-3** ("the release gate checks"): `tools/release_gate.py` and
  `tools/config_names.py` exist but carry zero override mentions (re-verified), and the reviewed-names CSV
  exists nowhere in the tree - adding `binding` means inventing the mechanism, the manager's call.
- **N8 - the table's one remap row** (CUDA-on-Linux, slot_binding.cpp:38) and the copy HIP-on-Linux row stand
  on REPORT-vmm-remap.md, which is not in this tree; inert until the arm opens.

## Brief's checks, re-verified this round

- **Feature OFF: byte-identical data path.** generate.cpp's whole branch diff is +17/-0 (re-verified): two
  includes and the start block (generate.cpp:3857-3871) - `register_binding()`, `load_from_env()`, the two
  `start_lines` loops - all stderr, one `fprintf` per line, after the `--settings-file` read and before the
  fd-1 stdout swap; `--version`/`--families` return before it; no existing line removed or changed; the
  registry has no caller (no ConvChunks reference in generate.cpp; `registry()` at :3868 is the overrides
  registry). The round-6 code delta touches only conv_chunks.{hpp,cpp} (uncalled) and its test. Confirmed.
- **Locks / threads / stdout interleaving.** No lock added anywhere in the branch or the delta; the registry
  is lock-free with the contract documented (conv_chunks.hpp:88-92); `own()`'s new `unbind_locked` call holds
  nothing and the Ledger's mutex is never nested; the start lines print single-threaded at startup, before the
  serve protocol's first act. Confirmed.
- **Generated files.** `serve/qfn_engine.py`: 0-line diff (absent from the change set; the generator route
  `engines/qfn/serve/` + `tools/saguaro/extract_qfn_engine.py` is absent from this tree by design);
  `serve/env_switches.py` regenerated by its tool (+1, `SAGUARO_OVERRIDE`) -
  `tools/gen_env_switch_table.py --check` rc 0 re-run here. Confirmed.
- **Tests that really exercise the change.** The three new modules test the three new units directly; block 7
  pins the N-R5-1 ordering. No existing test changed or weakened (`git diff --name-status` over the range:
  every test file `A`, none `M`). Counts re-run here match the round-5 FIX-REPORT to the digit: conv_chunks_test
  88, overrides_test 31, slot_binding_test 38, vmm_grow_test 59, vmm_grow_ownership_test 11 - all rc 0.
- **Paths / secrets.** grep over the delta and the reports: no absolute paths, no secrets. Confirmed.
- **House style.** All ten new source files end with a newline; the Metal link fix stands
  (metal/CMakeLists.txt:126-128); the CUDA/HIP seat at engines/qfn/CMakeLists.txt:1024-1027 and the three test
  seats at :343-359. Confirmed.
- **Report claims re-verified.** The commit map is exact; the round-5 FIX-REPORT's five CPU counts match to
  the digit; its N6 tree facts confirmed (both tools exist, zero override mentions, no CSV); the
  prerequisites' absence re-confirmed (zero ConvId/conv_id in generate.cpp; `engines/qfn/serve`,
  `tools/saguaro/extract_qfn_engine.py`, `tools/bench/vmm_remap_bench.cu`, REPORT-vmm-remap.md all absent) -
  consistent with the ratification's own statement that they are not in this tree.

## Test results (this review, CPU-only, one module at a time, fresh scratch/review6-build)

| module | result |
|---|---|
| `conv_chunks_test` | **88 checks OK**, rc 0 |
| `overrides_test` | **31 checks OK**, rc 0 |
| `slot_binding_test` | **38 checks OK**, rc 0 |
| `vmm_grow_test` | **59 checks OK**, rc 0 |
| `vmm_grow_ownership_test` | **11 checks passed**, rc 0 |
| `tools/gen_env_switch_table.py --check` | rc 0 |

## GPU / Mac work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (it includes `cuda_runtime.h` and links `strata_engine`; the plan names
   it, the run constraints forbid it here - it skips itself with a line where the card has no virtual memory).
2. **The full `strata` link + the start lines on a real load**: stderr should carry the K/V binding line with
   the pending wording (N1: "the remap arm's bind sites are not wired yet (2-wiring): the device copy moves
   every byte") and the override lines when `SAGUARO_OVERRIDE` is set; a `--settings-file` load prints the
   refusals instead. Only objects were compiled in this worktree.
3. **The Metal build** after the round-1 B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - lives with the
   2-wiring plan (plans/q1/p3-conv-owned-kv-wiring), standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **Committing the MANAGER RATIFICATION** (N-R6-1) so the plan record and its history agree.

## Plan conformance

The plan's three numbered items, item 2's parts as split by the AMENDMENT (`834ae6ce5c`) and closed by the
MANAGER RATIFICATION (12-17), and its run/report lines. The plan names no further PLAN-UPDATE or RCA as
binding; the AMENDMENT and the ratification are the two plan-updates it carries.

| # | plan item | status |
|---|-----------|--------|
| 1 | `conv_chunks.{hpp,cpp}`: per-conversation chunk handles per card per state part, Ledger-tagged (Owner::kv + conv id), `bind(slot, conv)` via `map_range`'s take(), `unbind(slot)` unmaps without freeing, binding only at admission/resume, never inside a step | done - `a349e1ff7f` (+ docs `dc3ff1b739`, N4 refusal `824b91d77c`, N-R3-1 refusal `b9c9badbce`, N-R5-1 ordering `0d97e0b40b`); re-verified in source this round |
| 2 | item 2, split by the AMENDMENT into 2-mechanism (this branch) and 2-wiring (its own plan) - see the rows below | done as split |
| 2a | 2-wiring: admission/resume call bind/unbind instead of the device copy | not required on this branch - MANAGER RATIFICATION (12-17): "A review must not FIX-FIRST this branch for 2-wiring"; it is its own plan, plans/q1/p3-conv-owned-kv-wiring, queued after PLAN-migration P5 item 5; the arm stays CLOSED by construction (bind/unbind zero callers, verified), the load line worded pending (slot_binding.cpp:113-116) |
| 2b | item 2, copy half: where the probe chose copy (Metal, Windows; Q11) today's copy stays | done - `97be6ac70f` (slot_binding.cpp:34-40: copy on every row but CUDA-on-Linux; the copy path itself untouched, generate.cpp +0/-0 outside the start block) |
| 2c | paused conversations keep their slot (Q8) | done by construction - nothing unbinds on any path (zero callers); the arm-closed statement is pinned in the amendment, the ratification and the load line |
| 2d | one registered, expiring test override `binding=copy` read through SAGUARO_OVERRIDE only, printed at start, refused in production configs, A/B in ONE load (CFG-3, CB1) | done - `97be6ac70f` (overrides.{hpp,cpp} + slot_binding.cpp:81-96 + generate.cpp:3857-3871); pinned by overrides_test 31 + slot_binding_test 38; the production refusal is the `--settings-file` load (N5's consequence carried) |
| 3 | CPU tests on gpu::fake: charged once across bind/unbind (MEM-6), second slot cannot bind a bound conversation (SCHED-3), unbind frees nothing (LIFE-I2), captured-pointer checksum survives a remap | done - `c6111d14a8` (+ blocks for N4 `824b91d77c`, N-R3-1 `b9c9badbce`, N-R5-1 `0d97e0b40b`); conv_chunks_test 88 checks re-run green here. The plan's "gpu::fake" wording is satisfied on engines/qfn's own fakes (round-1 N2, carried as a manager judgment call; substance done) |
| 4 | Run ONLY: the new tests + vmm_test + vmm_grow tests | done for the CPU five (all re-run green here, exact counts); `vmm_test` is the GPU module - not run per the run constraints, listed above as owed to the manager |
| 5 | REPORT-p3-conv-owned-kv.md with "Rules checked" (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7) | done - `821a76b2df` (+ the five FIX-REPORTs `548db4a15e`/`b0528b0f38`/`1f1d97d5df`/`4b422b50dd`/`2e43f2ea78`); the section is present and the rule lines re-verified |
| PU-1 | the AMENDMENT (plan-update `834ae6ce5c`: the 2-mechanism/2-wiring split, entry conditions, arm closed) | done - committed, present in HEAD and in the worktree (the B2 deletion cause is fixed: the queue copy carries it) |
| PU-2 | the MANAGER RATIFICATION (12-17): the split accepted, B1 closed, 2-wiring queued as plans/q1/p3-conv-owned-kv-wiring | done in the worktree plan, uncommitted - the manager/harness should commit it (N-R6-1); binding on this review and applied |

No required item of this branch is outstanding; the verdict is a merge verdict on that basis.

Rules checked: MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7, CFG-2, CFG-3, CFG-4, VER-6 (spec at
ref/SPEC-saguaro.md; plans/arch-next/ absent from this worktree).

## Review constraints kept

REVIEW-RESULT.md the only file written and committed, named-path add, no `git add -A`; no code edited; the
worktree's uncommitted PLAN ratification left exactly as found; no GPU, no engine, no `nvidia-smi`; relative
paths only; nothing outside the worktree read, listed or written; `scratch/` for the build and logs; no
sub-agents; no questions asked; no `cd`, no `cd ..`, no `git stash`; no attribution lines.