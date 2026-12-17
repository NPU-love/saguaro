VERDICT: FIX-FIRST

# REVIEW-RESULT (round 5) - p3-conv-owned-kv: the conversation owns its K/V chunks; a row is a view bound at admission

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (19 commits: the original three -
`a349e1ff7f` item 1 the registry, `c6111d14a8` item 3 the tests, `97be6ac70f` item 2 the override + verdict +
adapter + start block - the report `821a76b2df`, the round-1 review `2d9166ea31`, the six-commit fix pass
`fbb8f635b7`/`834ae6ce5c`/`016baf8d8f`/`824b91d77c`/`dc3ff1b739`/`a09912e337`, FIX-REPORT `548db4a15e`, the
round-2 review `36dae70196`, the round-2 FIX-REPORT `b0528b0f38`, the round-3 review `2fb8a719c7`, the N-R3-1
fix `b9c9badbce`, the round-3 FIX-REPORT `1f1d97d5df`, the round-4 review `8567a36a0c`, and the round-4
FIX-REPORT `4b422b50dd`) against PLAN-p3-conv-owned-kv.md (committed, with its AMENDMENT),
REPORT-p3-conv-owned-kv.md and FIX-REPORT.md. The plan names no PLAN-UPDATE or RCA as binding (none exists in
the tree).

The round-5 delta (`8567a36a0c..HEAD`) is one commit: `4b422b50dd`, the round-4 FIX-REPORT. It makes no code
change. The verdict is therefore FIX-FIRST again, for the same single reason as rounds 1-4 - **the plan's item 2
required wiring - "admission/resume call bind/unbind instead of the device copy" - is still missing and remains
deferred by the coder** (fifth verification). Per the brief's binding rule ("Any required item missing or
'deferred' by the coder is FIX-FIRST, whatever the reason given") and review_lint's VER-6, no merge verdict is
available. The coder's position is accepted as correct for the fifth time and re-verified here (both
prerequisites still absent; no route open inside the worktree), and the closing stays the manager's call:
ratify the split (the plan's AMENDMENT is the record), or land the prerequisites and open the arm. This review
does not ratify a scope change on the coder's behalf.

The second standing item, B2, **recurred for the fourth time**: the worktree's copy of the plan again carries
the AMENDMENT deleted, uncommitted (`git status`: `M PLAN-p3-conv-owned-kv.md`, the uncommitted diff removing
the whole 44-line amendment block). The round-4 FIX-REPORT (`4b422b50dd`) states the restore was done and
verified and that every in-tree cause was ruled out; I re-verified the in-tree causes are indeed absent (no
active hooks - only `*.sample`; no `core.hooksPath`, `core.fsmonitor`, `core.attributesFile`, no `filter.*`,
`git check-attr -a` on the plan shows no attributes, and nothing under `tools/`, `serve/` or the top-level
scripts references the plan), yet the deletion is back. That confirms the round-4 FIX-REPORT's conclusion:
whatever re-applies the deletion runs **outside the worktree** (the manager's harness or another process on the
branch) - from inside the tree it cannot be seen or stopped. Left exactly as found, per the
write-REVIEW-RESULT-only instruction.

## How this review ran

CPU-only, per the brief and the run constraints: no GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary.
Fresh configure + build of the CPU configuration under `scratch/review5-build` (cmake 3.31.6, g++ 14.2,
`-DCMAKE_BUILD_TYPE=Release -DSAGUARO_BUILD_CONVERSATION_TESTS=ON`, configure rc 0, build rc 0), the plan's
modules run one at a time, logs under `scratch/review5-*.log`. Relative paths only; nothing outside the
worktree read, listed or written; no sub-agents; no `cd`, `cd ..`, `git stash`, `git add -A`.

## Blocking findings

### B1 (FIX-FIRST trigger, fifth round) - item 2's admission/resume bind/unbind wiring is missing; deferred by the coder

The plan's item 2: "Where the probe chose `remap`: admission/resume call bind/unbind instead of the device
copy." Still not done, re-verified in source this round:

- `copy_to_slot` (engines/qfn/src/program/generate.cpp:18658) and `copy_from_slot` (:18711) are untouched -
  the whole generate.cpp diff for the branch is +17/-0, all of it the two includes and the start block
  (generate.cpp:3857-3871).
- `ConvChunks::bind` / `unbind` have zero callers in the tree: the only `.bind(` hits in generate.cpp are the
  unrelated `mtp.bind`/`dm.bind`/`df2.bind` draft-head calls (:7863, :12690, and the rest); `registry()` is
  referenced only at the start block (:3868).
- The two prerequisites the deferral rests on are still absent, re-verified: (1) no conversation identity -
  `grep -c "ConvId\|conv_id" engines/qfn/src/program/generate.cpp` = 0, and the serve side confirms it: the
  engine's GEN lines carry only the engine's own sampling keys (serve/qfn_engine.py:1051-1057) and `_conv_id`
  is read server-side for its own figures (serve/qfn_engine.py:2558/:2621/:3203), never forwarded to the
  engine; (2) conversation-owned chunks do not exist - the windows' chunks belong to the per-card slot budget
  (docs/design/kv-vram-elastic.md:208-211, §3.6), and the serve-protocol route, the self-test tool and the
  probe's report are not in this tree (`engines/qfn/serve/`, `tools/saguaro/extract_qfn_engine.py`,
  `tools/bench/vmm_remap_bench.cu`, REPORT-vmm-remap.md - all verified absent).

The mechanism is present and tested (registry, verdict table, override, adapter - rows 1, 2b-2d, 3 below),
and the plan's AMENDMENT (committed `834ae6ce5c`) records the split honestly: "2-mechanism (DONE)", "2-wiring
(NOT DONE - deferred to a follow-up plan of its own)", "2-wiring is outstanding work, not a closed item". The
coder has now exhausted every legitimate route open inside the worktree; a fabricated call site and an
unverified budget rewiring are both ruled out (the latter would break the feature-OFF byte-identical
guarantee). **To the manager: ratify the split or land the prerequisites; until one happens, 2-wiring stays
missing and this branch cannot take a merge verdict.**

### B2 (manager decision, record, fourth occurrence) - the worktree plan again differs from HEAD: AMENDMENT deleted, uncommitted

`git status` shows `M PLAN-p3-conv-owned-kv.md`; the uncommitted diff deletes the entire AMENDMENT block from
the committed text (the 2-mechanism/2-wiring split, the entry conditions, the arm-closed statement). HEAD
carries the amendment; the worktree does not. Rounds 2, 3 and 4 found the same deletion, three FIX-REPORTs
claim a restore, and the deletion is back every time. The round-4 FIX-REPORT's in-tree cause hunt is correct
and I re-verified it (no hooks, filters, fsmonitor, attributes, or in-tree references - see above), so the
re-application is external to the worktree. What matters: the plan text is the record of what the plan
required and of the deferral, B1's route "ratify the split" needs it, and a deletion that erases the record is
the strictly-worse branch round 2 named. The manager must find the external process that re-applies the
deletion, then restore the committed text or consciously commit the removal. Left as found per the
write-REVIEW-RESULT-only instruction.

## Non-blocking observation (new this round)

### N-R5-1 - the registry does not guard `own()` against a bound conversation (inert until the arm opens)

`ConvChunks::release` unbinds a holding slot first (conv_chunks.cpp:51-52), but `own()` (conv_chunks.cpp:19-39)
does not: re-owning a conversation that a slot currently shows would move the handles (the old ones handed
back for the caller to free) while the slot's window still maps the old physical chunks - a stale mapping.
Relatedly, `unbind_locked` unmaps by the conversation's **current** chunk count (conv_chunks.cpp:109-111), not
the count at bind time, so a re-own between bind and unbind would unmap a different number of window slots than
were mapped. Zero callers today, so no behavior change; the 2-wiring plan must define the ordering (it already
must answer N3's threading question and N2's window-ownership question - this is the same class of "what may
happen while bound" the follow-up has to pin down). Carried for the manager / the 2-wiring plan, not a blocker
here.

## Carried items for the manager (unchanged from rounds 1-4, re-verified where cheap)

- **N5 - production signal.** serve always passes `--settings-file` (serve/server.py:12750, called at :12764
  before every spawn - re-verified this round), so every serve-spawned engine refuses `SAGUARO_OVERRIDE`
  (overrides.cpp:85-90); CB1's A/B must run standalone, or CFG-3 needs a different production signal.
- **N6 - the release gate's half of CFG-3** ("the release gate checks"): `tools/release_gate.py` /
  `tools/config_names.py` still carry no override check; `binding` should join the reviewed-names CSV as an
  experiment row with its 1.5 expiry (slot_binding.cpp:10).
- **N8 - the table's one remap row** (CUDA-on-Linux, slot_binding.cpp:38) stands on REPORT-vmm-remap.md,
  which is not in this tree; inert until the arm opens, and the HIP-on-Linux row is copy pending the same
  report.
- The plan-text decision of B2 above (and finding the external process that keeps re-deleting it), and B1's
  closing route.

## Brief's checks, re-verified this round

- **Feature OFF: byte-identical data path.** generate.cpp's whole branch diff is +17/-0: two includes and the
  start block (generate.cpp:3857-3871) - `register_binding()`, `load_from_env()`, the two `start_lines` loops
  - all stderr, one `fprintf` per line, after the `--settings-file` read and before the fd-1 stdout swap
  (`protocol_init()` at :3875); `--version`/`--families` return before it; no existing line removed or
  changed; the registry has no caller (no ConvChunks reference in generate.cpp), so no data path can reach it.
  The round-5 delta touches only FIX-REPORT.md. Confirmed.
- **Locks / threads / stdout.** No lock added anywhere in the branch; the registry is lock-free with the
  contract documented (conv_chunks.hpp:88-92: no lock of its own, the Ledger's mutex taken inside
  note_alloc/note_free and never nested - conv_chunks.cpp:129/134 call them holding nothing, and `release`'s
  `unbind_locked` at :52 holds nothing). The start lines print single-threaded at startup, before the serve
  protocol's first act. Confirmed.
- **Generated files.** `serve/qfn_engine.py`: 0-line diff (absent from the change set - `git diff --name-status`
  shows only serve/env_switches.py, +1); `serve/env_switches.py` regenerated by its tool -
  `tools/gen_env_switch_table.py --check` rc 0 re-run here (scratch/review5-envcheck.log). Confirmed.
- **Tests that really exercise the change.** The three new modules test the three new units directly; no
  existing test was changed or weakened (`git diff --name-status` over the range: every test file is `A`, none
  `M`). Counts re-run here match the reports exactly: conv_chunks_test 75, overrides_test 31, slot_binding_test
  38, vmm_grow_test 59, vmm_grow_ownership_test 11 - all rc 0 (scratch/review5-*.log). Confirmed.
- **Paths / secrets.** grep for `/data`, `/tmp`, `/opt` and key/secret/password/token over the new sources: no
  matches. Confirmed.
- **House style.** All ten new source files end with a newline (`tail -c 1` re-checked); the Metal link fix
  stands (metal/CMakeLists.txt:126-128); the CUDA/HIP seat at engines/qfn/CMakeLists.txt:346-359.
- **Report claims re-verified.** Commit map exact; the five CPU counts match to the digit; the one
  `getenv("SAGUARO_OVERRIDE")` lives in overrides.cpp's `load_from_env` (overrides.cpp:143, single sanctioned
  read); N5's server.py lines re-verified; the round-4 FIX-REPORT's in-tree cause hunt re-verified (no hooks,
  filters, fsmonitor, attributes, or in-tree references to the plan).

## Test results (this review, CPU-only, one module at a time, fresh scratch/review5-build)

| module | result |
|---|---|
| `conv_chunks_test` | **75 checks OK**, rc 0 |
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
3. **The Metal build** after the round-1 B2 link fix (metal/CMakeLists.txt:126-128) - the Mac link is the check.
4. **CB1's A/B** (admission/resume ms, G1/G3): `binding=copy` against the verdict in one load - blocked by
   2-wiring (B1), and standalone per N5.
5. **ARCH 20's per-backend/OS verdicts** (REPORT-vmm-remap.md): fills the HIP-on-Linux row, confirms the
   CUDA-on-Linux one.
6. **The manager's B1 call** (ratify the split / land the prerequisites), the **B2 plan-text decision**
   (restore vs commit the removal) and finding **the external process that keeps re-deleting the amendment**
   (fourth occurrence).

## Plan conformance

The plan's three numbered items, item 2's parts, and its run/report lines; the plan names no PLAN-UPDATE or
RCA as binding (none in the tree).

| # | plan item | status |
|---|-----------|--------|
| 1 | `conv_chunks.{hpp,cpp}`: per-conversation chunk handles per card per state part, Ledger-tagged (Owner::kv + conv id), `bind(slot, conv)` via `map_range`'s take(), `unbind(slot)` unmaps without freeing, binding only at admission/resume, never inside a step | done - `a349e1ff7f` (+ docs `dc3ff1b739`, N4 refusal `824b91d77c`, N-R3-1 refusal `b9c9badbce`); re-verified in source this round |
| 2a | item 2, remap half: admission/resume call bind/unbind instead of the device copy | missing - deferred by the coder (the plan's AMENDMENT: "2-wiring (NOT DONE)"); `copy_to_slot`/`copy_from_slot` generate.cpp:18658/18711 untouched, bind/unbind zero callers; FIX-FIRST per the brief's rule - the closing is the manager's call (B1) |
| 2b | item 2, copy half: where the probe chose copy (Metal, Windows; Q11) today's copy stays | done - `97be6ac70f` (slot_binding.cpp:34-40: copy on every row but CUDA-on-Linux; the copy path itself untouched, generate.cpp +0/-0 outside the start block) |
| 2c | paused conversations keep their slot (Q8) | done by construction - nothing unbinds on any path (zero callers); the arm-closed statement is pinned in the amendment and the load line (slot_binding.cpp:113-116) |
| 2d | one registered, expiring test override `binding=copy` read through SAGUARO_OVERRIDE only, printed at start, refused in production configs, A/B in ONE load (CFG-3, CB1) | done - `97be6ac70f` (overrides.{hpp,cpp} + slot_binding.cpp:81-96 + generate.cpp:3857-3871); pinned by overrides_test 31 + slot_binding_test 38; production refusal = the `--settings-file` load (N5's consequence carried for the manager) |
| 3 | CPU tests on gpu::fake: charged once across bind/unbind (MEM-6), second slot cannot bind a bound conversation (SCHED-3), unbind frees nothing (LIFE-I2), captured-pointer checksum survives a remap | done - `c6111d14a8` (+ N4's block `824b91d77c`, N-R3-1's block `b9c9badbce`); conv_chunks_test 75 checks re-run green here. The plan's "gpu::fake" wording is satisfied on engines/qfn's own fakes (round-1 N2, carried as a manager judgment call; substance done) |
| 4 | Run ONLY: the new tests + vmm_test + vmm_grow tests | done for the CPU five (all re-run green here, exact counts); `vmm_test` is the GPU module - not run per the run constraints, listed above as owed to the manager |
| 5 | REPORT-p3-conv-owned-kv.md with "Rules checked" (MEM-6, LIFE-I1, LIFE-I2, SCHED-3, PERF-7) | done - `821a76b2df` (+ FIX-REPORT `548db4a15e`, `b0528b0f38`, `1f1d97d5df`, `4b422b50dd`); the section is present and the rule lines re-verified |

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