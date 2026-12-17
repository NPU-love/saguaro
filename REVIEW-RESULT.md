VERDICT: FIX-FIRST

# REVIEW-RESULT (round 3) - p3-conv-owned-kv: the conversation owns its K/V chunks; a row is a view bound at admission

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (13 commits: the original three -
`a349e1ff7f` item 1 the registry, `c6111d14a8` item 3 the tests, `97be6ac70f` item 2 the override + verdict +
adapter + start block - the report `821a76b2df`, the round-1 review `2d9166ea31`, the six-commit fix pass
`fbb8f635b7`/`834ae6ce5c`/`016baf8d8f`/`824b91d77c`/`dc3ff1b739`/`a09912e337`, FIX-REPORT `548db4a15e`, the
round-2 review `36dae70196`, and the round-2 FIX-REPORT `b0528b0f38`) against PLAN-p3-conv-owned-kv.md
(committed, with its AMENDMENT), REPORT-p3-conv-owned-kv.md and FIX-REPORT.md. The plan names no PLAN-UPDATE
or RCA as binding (none exists in the tree).

The round-3 delta (`36dae70196..b0528b0f38`) changes one file: FIX-REPORT.md. It makes no code change for
B1 and re-defers: "the manager closes it by ratifying the split or landing the prerequisites". The verdict is
therefore FIX-FIRST again, for the same single reason as rounds 1 and 2 - **the plan's item 2 required wiring -
"admission/resume call bind/unbind instead of the device copy" - is still missing and remains deferred by the
coder**. Per the brief's binding rule ("Any required item missing or 'deferred' by the coder is FIX-FIRST,
whatever the reason given") and review_lint's VER-6, no merge verdict is available. The coder's reasons are
real and were re-verified here (both prerequisites still absent; route 1 is not landable from this worktree -
no `engines/qfn/serve/`, no `tools/saguaro/extract_qfn_engine.py`, no `tools/bench/vmm_remap_bench.cu`, no
REPORT-vmm-remap.md, zero ConvId/conv_id in generate.cpp), and the coder has now exhausted every legitimate
route open inside the worktree: the plan's AMENDMENT is the coder's own record of the split, written in
response to the review, and the plan's own words keep the item open - "2-wiring is outstanding work, not a
closed item". What remains is not coder work but the **manager's call**: ratify the split (accept the
amendment as the plan of record and route 2-wiring to a follow-up plan that lands the prerequisites), or
land the prerequisites here and open the arm. This review does not ratify a scope change on the coder's
behalf - the brief's rule puts a deferred required item beyond the coder's and the reviewer's discretion.

A second item also stands for the manager, and this round it got worse: **the worktree's copy of the plan has
the AMENDMENT deleted again, uncommitted** (git status: `M PLAN-p3-conv-owned-kv.md`; the deletion removes the
whole AMENDMENT block from the committed text). The round-2 FIX-REPORT (`b0528b0f38`) claims "B2 ... restored
to the committed text (git restore) ... the restore makes the worktree match HEAD, so there is no diff and
nothing to commit" - the current tree contradicts that claim: either the restore did not happen or the
deletion was re-applied after the commit. Whoever or whatever re-deleted it, the branch's plan record is
inconsistent at HEAD-vs-worktree, and the FIX-REPORT's statement about it is not true of the tree as it
stands. Left exactly as found, per the write-REVIEW-RESULT-only instruction.

## How this review ran

CPU-only, per the brief and the run constraints: no GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary.
Fresh build under `scratch/review3-build` (cmake 3.31.6, g++ 14.2, `-DSAGUARO_BUILD_CONVERSATION_TESTS=ON`),
the plan's modules run one at a time, logs under `scratch/`. Relative paths only; nothing outside the
worktree read, listed or written; no sub-agents; no `cd`, `cd ..`, `git stash`, `git add -A`.

## Blocking findings

### B1 (FIX-FIRST trigger) - item 2's admission/resume bind/unbind wiring is missing; deferred by the coder, third time

The plan's item 2: "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device
copy." Still not done, re-verified in source this round:

- `copy_to_slot` (engines/qfn/src/program/generate.cpp:18658) and `copy_from_slot` (:18711) are untouched -
  the whole generate.cpp diff for the branch is +17/-0, all of it the two includes and the start block
  (generate.cpp:3857-3871).
- `ConvChunks::bind` / `unbind` have zero callers in the tree (grep: the only `.bind(` hits in generate.cpp
  are the unrelated `mtp.bind`/`dm.bind` draft-head calls; conv_chunks.hpp:145/149 are declarations and
  conv_chunks_test.cpp the test's own).
- The mechanism the wiring needs is present and tested (registry, verdict table, override, adapter - items
  below), and the plan's AMENDMENT (committed, `834ae6ce5c`) records the split honestly: "2-mechanism (DONE)",
  "2-wiring (NOT DONE - deferred to a follow-up plan of its own)", "until then this amendment is the record,
  and 2-wiring is outstanding work, not a closed item".
- The two prerequisites the deferral rests on are still absent, re-verified: (1) no conversation identity -
  `grep -c "ConvId\|conv_id" engines/qfn/src/program/generate.cpp` = 0; (2) conversation-owned chunks do not
  exist - the windows' chunks belong to the per-card slot budget (docs/design/kv-vram-elastic.md:208-211,
  §3.6), and the serve-protocol route, the self-test tool and the probe's report are not in this tree
  (`engines/qfn/serve/`, `tools/saguaro/extract_qfn_engine.py`, `tools/bench/vmm_remap_bench.cu`,
  REPORT-vmm-remap.md - all verified absent).

Per the brief's binding rule this is FIX-FIRST whatever the reason given; the round-1 review named the two
legitimate closings (land the prerequisites and open the arm, or amend the plan to split the seam) and both
rounds after it left the choice with the manager. The coder's round-3 position - that the closing is the
manager's plan-scope decision and that a fabricated call site or an unverified budget rewiring are ruled out -
is accepted as correct; it does not make the item done. **To the manager: ratify the split or land the
prerequisites; until one happens, 2-wiring stays missing and this branch cannot take a merge verdict.**

### B2 (manager decision, record) - the worktree plan again differs from HEAD: AMENDMENT deleted, uncommitted; and the FIX-REPORT's restore claim is false of the tree

`git status` shows `M PLAN-p3-conv-owned-kv.md`; the uncommitted diff deletes the entire AMENDMENT block
(the committed text lines 22-65: the 2-mechanism/2-wiring split, the entry conditions, the arm-closed
statement). HEAD carries the amendment; the worktree does not. Round 2 found the same deletion and
`b0528b0f38` claims it was restored - it is back, so either the claim was wrong when made or the deletion
was re-applied afterwards; from inside this review the two cannot be told apart, and the FIX-REPORT's
"there is no diff and nothing to commit for it" does not match the tree. The plan text is the record of what
the plan required and of the deferral; a deletion that erases the split's record is the strictly-worse
branch round 2 named. The manager must restore the committed text or consciously commit the removal - and
should know that B1's route 2 (ratify the split) has no text left to ratify in the worktree. Left as found
per the write-REVIEW-RESULT-only instruction.

## Non-blocking findings (nits)

### N-R3-1 - `release(conv, dev, part, out=nullptr)` silently destroys the handles: the same trap shape as own()'s fixed N4

`ConvChunks::release` (engines/qfn/src/program/conv_chunks.cpp:41-54) unbinds a holding slot, then moves the
handles out only `if (out != nullptr)` (:49), un-charges (:50) and erases (:51) - with `out == nullptr` the
physical chunk handles are destroyed with the map entry and nobody can ever free them. That is exactly the
leak-trap shape `824b91d77c` fixed for `own()` (the refusal at conv_chunks.cpp:29, "the registry cannot free
them, so a caller that takes no out cannot replace them"); the same argument applies verbatim here. Non-
blocking: the registry has zero callers (the arm is closed), so no path reaches it today. When 2-wiring
lands, `release` should refuse `out == nullptr` the way `own()` refuses, or the contract should make `out`
mandatory - carry it into the follow-up plan with the other entry conditions.

## Carried items for the manager (unchanged from rounds 1-2, re-verified where cheap)

- **N5 - production signal.** serve always passes `--settings-file` (serve/server.py:12750, called at
  :12764 before every spawn), so every serve-spawned engine refuses `SAGUARO_OVERRIDE` (overrides.cpp:85-90);
  CB1's A/B must run standalone, or CFG-3 needs a different production signal.
- **N6 - the release gate's half of CFG-3** ("the release gate checks"): `tools/release_gate.py` /
  `tools/config_names.py` still carry no override check; `binding` should join the reviewed-names CSV as an
  experiment row with its 1.5 expiry (slot_binding.cpp:10).
- **N8 - the table's one remap row** (CUDA-on-Linux, slot_binding.cpp:38) stands on REPORT-vmm-remap.md,
  which is not in this tree; inert until the arm opens, and the HIP-on-Linux row is copy pending the same
  report.
- The plan-text decision of B2 above, and B1's closing route.

## Brief's checks, re-verified this round

- **Feature OFF: byte-identical data path.** generate.cpp's whole branch diff is +17/-0: two includes and the
  start block (generate.cpp:3857-3871) - `register_binding()`, `load_from_env()`, the two `start_lines`
  loops - all stderr, one `fprintf` per line, before the fd-1 stdout swap; no existing line removed or
  changed; the registry has no caller, so no data path can reach it. Confirmed.
- **Locks / threads / stdout.** No lock added anywhere in the branch; the registry is lock-free with the
  contract documented (conv_chunks.hpp:88-92: no lock of its own, the Ledger's mutex taken inside
  note_alloc/note_free and never nested - conv_chunks.cpp:124/129 call them holding nothing). The start lines
  print single-threaded at startup, before the serve protocol's first act. Confirmed.
- **Generated files.** `serve/qfn_engine.py`: 0-line diff (verified with `git diff --stat` - absent from the
  change set); `serve/env_switches.py` regenerated by its tool - `python3 tools/gen_env_switch_table.py
  --check` rc 0 re-run here (scratch/review3-envcheck.log). Confirmed.
- **Tests that really exercise the change.** The three new modules test the three new units directly; no
  existing test was changed or weakened (`git diff --name-status`: every test file in the range is `A`, none
  `M`). Counts re-run here match the reports exactly: conv_chunks_test 62, overrides_test 31,
  slot_binding_test 38 (scratch/review3-*.log, all rc 0). Confirmed.
- **Paths / secrets.** grep for `/data`, `/tmp`, `/opt`, key/secret/password over all ten new sources and
  FIX-REPORT.md: no matches. Confirmed.
- **Report claims re-verified.** Commit map exact; the five CPU counts match to the digit; the one
  `getenv("SAGUARO_OVERRIDE")` lives at overrides.cpp:143 (single hit in the tree); all ten new files and
  FIX-REPORT.md end with a newline (`tail -c 1`); N4's refusal precedes any mutation (conv_chunks.cpp:29,
  before the moves at :32/:36); N1's pending wording at slot_binding.cpp:113-116 (remap lines carry
  "; the remap arm's bind sites are not wired yet (2-wiring) ...", copy lines bare); the Metal link fix at
  metal/CMakeLists.txt:126-128; the CUDA/HIP seat at engines/qfn/CMakeLists.txt:1024-1027. The one claim
  that does NOT hold is `b0528b0f38`'s about the plan worktree state - B2 above.

## Test results (this review, CPU-only, one module at a time, fresh scratch/review3-build)

| module | result |
|---|---|
| `conv_chunks_test` | **62 checks OK**, rc 0 |
| `overrides_test` | **31 checks OK**, rc 0 |
| `slot_binding_test` | **38 checks OK**, rc 0 |
| `vmm_grow_test` | **59 checks OK**, rc 0 |
| `vmm_grow_ownership_test` | **11 checks passed**, rc 0 |
| `tools/gen_env_switch_table.py --check` | rc 0 |

## GPU / Mac work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. **`vmm_test`** on a VMM-capable card (it includes `cuda_runtime.h` and links `strata_engine`; the plan
   names it, the run constraints forbid it here - it skips itself with a line where the card has no virtual
   memory).
2. **The full `strata` link + the start lines on a real load**: stderr should carry the K/V binding line with
   N1's pending wording (and the override lines when `SAGUARO_OVERRIDE` is set); a `--settings-file` load
   prints the refusals instead of activating anything. Only objects were compiled in this worktree.
3. **The Metal build** after the B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - blocked by
   2-wiring (B1), and standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **The manager's B1 call** (ratify the split / land the prerequisites) and the **B2 plan-text decision**
   (restore vs commit the removal).

## Plan conformance

The plan's three numbered items, item 2's four parts, and its run/report lines; the plan names no
PLAN-UPDATE or RCA as binding (none in the tree).

| # | plan item | status |
|---|-----------|--------|
| 1 | `conv_chunks.{hpp,cpp}`: per-conversation chunk handles per card per state part, Ledger-tagged (Owner::kv + conv id), `bind(slot, conv)` via `map_range`'s take(), `unbind(slot)` unmaps without freeing, binding only at admission/resume, never inside a step | done - `a349e1ff7f` (+ docs `dc3ff1b739`, N4 refusal `824b91d77c`); re-verified in source this round |
| 2a | item 2, remap half: admission/resume call bind/unbind instead of the device copy | missing - deferred by the coder (the plan's AMENDMENT: "2-wiring (NOT DONE)"); `copy_to_slot`/`copy_from_slot` generate.cpp:18658/18711 untouched, bind/unbind zero callers; FIX-FIRST per the brief's rule - the closing is the manager's call (B1) |
| 2b | item 2, copy half: where the probe chose copy (Metal, Windows; Q11) today's copy stays | done - `97be6ac70f` (slot_binding.cpp:34-40: copy on every row but CUDA-on-Linux; the copy path itself untouched, generate.cpp +0/-0 outside the start block) |
| 2c | paused conversations keep their slot (Q8) | done by construction - nothing unbinds on any path (zero callers); the arm-closed statement is pinned in the amendment and the load line (slot_binding.cpp:113-116) |
| 2d | one registered, expiring test override `binding=copy` read through SAGUARO_OVERRIDE only, printed at start, refused in production configs, A/B in ONE load (CFG-3, CB1) | done - `97be6ac70f` (overrides.{hpp,cpp} + slot_binding.cpp:81-96 + generate.cpp:3857-3871); pinned by overrides_test 31 + slot_binding_test 38; production refusal = the `--settings-file` load (N5's consequence carried for the manager) |
| 3 | CPU tests on gpu::fake: charged once across bind/unbind (MEM-6), second slot cannot bind a bound conversation (SCHED-3), unbind frees nothing (LIFE-I2), captured-pointer checksum survives a remap | done - `c6111d14a8` (+ N4's block `824b91d77c`); conv_chunks_test 62 checks re-run green here. The plan's "gpu::fake" wording is satisfied on engines/qfn's own fakes (round-1 N2, carried as a manager judgment call; substance done) |
| 4 | Run ONLY: the new tests + vmm_test + vmm_grow tests | done for the CPU five (all re-run green here, exact counts); `vmm_test` is the GPU module - not run per the run constraints, listed above as owed to the manager |
| 5 | REPORT-p3-conv-owned-kv.md with "Rules checked" (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7) | done - `821a76b2df` (+ FIX-REPORT `548db4a15e`, `b0528b0f38`); the section is present and the rule lines re-verified |

One required item (2a) is missing and deferred by the coder: FIX-FIRST, per the brief's binding rule and
review_lint's VER-6 - the amendment records the deferral, it does not close the item, and only the manager
can close it.

Rules checked: MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7, CFG-2, CFG-3, CFG-4, VER-6 (spec at
ref/SPEC-saguaro.md; plans/arch-next/ absent from this worktree).

## Review constraints kept

REVIEW-RESULT.md the only file written and committed, named-path add, no `git add -A`; no code edited; the
worktree's uncommitted PLAN deletion left exactly as found; no GPU, no engine, no `nvidia-smi`; relative
paths only; nothing outside the worktree read, listed or written; `scratch/` for the build and logs; no
sub-agents; no questions asked; no `cd`, no `cd ..`, no `git stash`; no attribution lines.