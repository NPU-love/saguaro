# FIX-REPORT.md - p5-ranks fix round against REVIEW-RESULT.md (VERDICT: FIX-FIRST)

The one blocking finding (B1: PLAN item 2's decode slot share - SCHED-6 - had no consumer, SCHED-8's mid-decode
half was unwired, and the re-admitted rank-0 post-acquire recheck race) is fixed in four commits; the cheap nits
(N5, N6) are fixed in a fifth; the rest are carried with reasons. Every commit is a numbered step, named-path
(`git add` of the changed files, never `git add -A`), no attribution lines.

| step | commit | what |
|---|---|---|
| 1 | 853147f3c9 | the controller's rank share (SCHED-6): `rank_share_weight` + `split_by_rank` in `engines/qfn/include/strata/spec/controller.hpp` / `src/spec/controller.cpp`, pinned by `controller_test.cpp` |
| 2 | c2451fa13c | the decode windows follow the rank (SCHED-6/8): `Slot.rank`, the weighted split of the leftover rows, the rank-0 mid-decode pause in `engines/qfn/include/strata/program/window_plan.hpp`, pinned by `window_plan_test.cpp` |
| 3 | 82117225e7 | the rank transport: the engine reads the `rank=N` key the driver writes (`engines/qfn/src/program/generate.cpp`: the GEN/GENI key loop, `adm_parse` for BGEN/BGENI, `BSlot.rank`, every seat a slot goes active from, `plan_slot`) |
| 4 | 482978d901 | the narrow race: SCHED-8's recheck AFTER the acquire in `serve/qfn_engine.py`'s `_take_control`, not conditioned on `new` (first admission and re-admission alike) + the test |
| 5 | fc21043ce6 | the cheap nits: N5 (the tautological test replaced by one that runs the real gate), N6 (`serve/ranks.py`'s trailing newline) |

## Finding -> what changed or why not

### B1 (blocking) - the decode slot share (SCHED-6) had no consumer; SCHED-8's mid-decode half unwired; the re-admitted rank-0 race

Fixed, in the review's own fix direction ("rank transport to the engine + the controller's rank share, buildable
here; the card-side tests go to the manager"):

1. **The controller's rank share** (step 1). `controller.hpp` - the file DRAFT-2 names and the review found
   carries no rank - gains the ranks (`kRankMin/kRankMax/kRankDefault`, the same 0-9 and default 5 as
   `serve/ranks.py`), `rank_share_weight` (w(r) = 2^((r-5)/2) by BASE rank - 5 = 1, 9 = 4, 1 = 0.25, 0 =
   2^-2.5, out of range the default; the compiled policy's copy of `serve/ranks.share_weight`, pinned to the
   same numbers by `controller_test`) and `split_by_rank` (the leftover draft rows a window cannot serve at
   full width split by those weights, capped at each member's want, the caps' leftover going to the members
   that still want more). `split_by_rank`'s shape matters for the plan's neutrality clause: while every
   eligible member carries the SAME weight - every request at one rank - it gives the one-per-member-in-turn
   round-robin the window's plan always gave, row for row (the old loop verbatim on that path, so byte-identical
   by construction, not by argument); under differing ranks it is a smooth weighted round-robin (credit at the
   weight each step, the largest takes a row and pays the eligible weight sum) - rank 9 over rank 1 splits 16
   to 1, checked.
2. **The windows consume it** (step 2). `window_plan.hpp` (the decode windows' one decision, DRAFT-2) gains
   `Slot.rank` and `plan()` wires both SCHED rules: (a) SCHED-6 - the leftover rows split through
   `split_by_rank` instead of the plain round-robin (the equal-rank case is the old loop, pinned by the
   pre-existing "rows short: drafts shared out in turn" test and a new all-rank-5 pin); (b) SCHED-8's
   mid-decode half - a rank-0 member's DECODE is paused at the window a rank >= 1 member decodes beside it (no
   row, no window budget; it takes its rows back on a window where no rank >= 1 decodes beside it), the
   request that arrived being paused at the next step. A rank-0 PROMPT read is never paused: admission already
   gated it (the driver's idle rule), and the review's race concern about it is closed driver-side (4 below).
3. **The rank transport** (step 3). `generate.cpp` (the source in this tree - see deviations) now READS the
   `rank=N` key the driver writes on the GEN/GENI/BGEN/BGENI k=v tables instead of skipping it as unknown:
   `req_rank` in the GEN/GENI key loop (the old way's admission - a BGEN rewritten to GEN 1 - carries it into
   the slot at its seat), `AdmReq.rank` in `adm_parse` (the BGEN/BGENI slot-admit path), `BSlot.rank` (the
   default 5), set at every seat a slot goes active from (`adm_seat` - the concurrent reader and the held-read
   resume; the fast lane's setup; the serial admission's seat, which the takeover's landing keeps), and
   `plan_slot` hands it to `window_plan::Slot`. A value outside 0-9 reads as the default (the server refuses a
   bad rank with a 400 before the line is sent). Feature-neutral: the driver sends no rank key for rank 5 /
   None, so every slot keeps the default and the plan behaves exactly as before.
4. **The narrow race** (step 4). `_take_control`'s post-acquire recheck was `new`-only, so a RE-admitted
   (#656 give-way re-queues) rank-0 request got no recheck and a rank >= 1 starting in the gate-to-acquire
   window could find it on the lines. The rank-0 idle gate is now re-checked AFTER the acquire as well -
   `rank0_may_run` over the other waiters, the busy slots and the idle clock - for the first admission AND the
   re-admission alike: a rank >= 1 that started in the window holds the lines, the rank-0 one gives them back
   and waits for idle time again, never refused. The test (`Racing` ctl proxy that grabs a slot inside the
   acquire) runs both variants (subTest new=True/False). With this and the engine-side pause (2b), both halves
   of SCHED-8 are wired: held at admission (the driver's gate), paused mid-decode when a rank >= 1 arrives
   (the engine's window plan), and the gate-to-acquire window closed (the recheck).

`serve/ranks.py`'s `share_weight`/`shares` remain the Python-side statement of the policy (the review's "no
consumer outside the tests" held for the DRIVER: the driver makes no per-step width decision - the engine's
window plan does). The engine's compiled copy is `controller.hpp`'s `rank_share_weight`, pinned by
`controller_test` to the same formula and numbers `serve/test_qfn_rank_sched.py` pins on the Python side.

### N1 - the schema's `rank` field has no binary-codec producer

Not changed, with reason. PLAN item 1 required the field on the wire-3 request frame (schema + generated
codecs); dropping it would un-do item 1. The request path is the text line (the driver's `sampling_keys`),
and the engine now reads it (step 3); the binary codec's `rank` gains a producer only when the binary request
path lands - the review's own note ("wire it or drop it then") places that with whoever lands it, and the
structured field being absent today is consistent with the schema's note. Carried.

### N2 - `_rank_ordering()` evaluated on every ~0.5 s loop iteration with the feature off

Not changed: the review's own finding is "behaviour identical, cost negligible; a cached flag per waiter would
do it if it ever matters". Carried.

### N3 - rank ordering fully supersedes SAGUARO_ADMIT_SHORT_FIRST

Not changed: documented in the docstring, "fine as designed, noted" by the review; it only bites when an
explicit non-5 rank is present. Carried.

### N4 - aging restarts on re-admission (SCHED-10's bound stretched by repeated #656 give-ways)

Not changed: the review carries it for the manager ("Carried for the manager"). It is a policy question (a
give-way re-queue could carry its arrival age through), not a defect the review asks this round to fix.

### N5 - the tautological idle-gate test

Fixed (step 5). `test_a_rank_5_request_never_reaches_the_idle_gate` asserted `rank != ranks.RANK_MIN` for
(None, 5) without exercising any gate. Replaced by `test_a_rank_5_request_is_never_held_by_the_idle_gate`,
which runs the real `_take_control`: with a slot busy and no grace elapsed since the last rank >= 1 ended
(`idle_grace_s` mocked to 30 s), a rankless and a rank-5 request each go on and take the control lines - a
gate that fired for every rank would hold them and the test fails. No test weakened: the replacement is
stronger than the tautology it replaces, and the gate's held side stays covered by the real tests above it.

### N6 - `serve/ranks.py` no trailing newline

Fixed (step 5): the newline appended (missing since 521613a73f, kept through 2c3b519fe9).

### N7 - the fresh server's `_last_rank_end = 0.0` makes `idle_for_s` the whole monotonic clock

Not changed: disclosed as intended by the original report (a rank-0 request runs immediately on an idle box -
"nothing has ended yet, so the box counts as idle"), and the review only notes it "reads oddly". Carried.

## Deviations disclosed

- `serve/qfn_engine.py` and `engines/qfn/src/program/generate.cpp` edited DIRECTLY: the run instruction's
  generator route (`engines/qfn/serve/server.py` + `tools/saguaro/extract_qfn_engine.py`) does not exist in
  this tree - both were deleted at ancestor 3b064de7d9 (the review verified this and found the rule
  inapplicable; `serve/qfn_engine.py:3` and the four wave-A branches record the file as the source). The
  deviation is the route's absence, not a choice around the rule; nothing generated was hand-edited.
- SCHED-6's second clause - "prompt-read slices go to the higher rank first" - is NOT wired: B1's blocking
  finding is the DECODE slot share ("no request's decode share follows its rank"), and the prompt-read loop
  in `plan()` keeps its member order (stable under equal ranks, so still byte-identical at rank 5). Noted
  here so the next reviewer does not read SCHED-6 as fully landed; the decode share - the finding - is.
- SCHED-8's engine-side pause counts ACTIVE rank >= 1 members: a rank >= 1 request still reading its prompt
  does not pause a rank-0 decode until it becomes active. The arrival window is covered driver-side (the
  admission gate holds rank-0 while a rank >= 1 is queued; the post-acquire recheck closes the
  gate-to-acquire window), so the only uncovered stretch is a rank-0 decode continuing through another
  request's bounded prompt read - the read yields between chunks (#656) and the pause lands at the next
  window after the arrival goes active.
- The C++ side is verified by BUILD and CPU tests only, per the run's no-GPU clause: `generate.cpp` passes
  `g++ -std=c++20 -fsyntax-only` (the whole 31k-line translation unit, CUDA headers from the installed
  toolkit, nothing executed); no CUDA/HIP build, no engine run, no nvidia-smi. The card-side tests below are
  owed to the manager.

## Checks performed (CPU only; the plan's three modules one at a time)

- `controller_test` (built with plain g++ -std=c++17, no GPU): OK - the weights (w(5)=1, w(9)=4, w(1)=0.25,
  w(0)=2^-2.5, out-of-range the default), the equal-rank round-robin pins (the caps, the leftover, the want-0
  member, the past-the-want budget), the weighted splits (16 to 1 for rank 9 over rank 1; the caps holding;
  no members).
- `window_plan_test` (g++, strata_spec's sources): all passed - the PRE-EXISTING pins included (every member
  at the default rank gets the old round-robin row for row; the feature-neutral path unchanged), plus
  `rank_share` (the weights' split 4/2/2 for ranks 9/5/1 with rows short; the old round-robin at all rank 5;
  a rank-0 paused beside a rank 9) and `rank0_idle` (the pause, the run when idle again, two rank-0 both
  running, the prompt read not paused).
- `generate.cpp`: `g++ -std=c++20 -fsyntax-only` over the whole file, clean (before and after the edits).
- A brute force (scratch/, gitignored) compared a pure credit split against the old round-robin loop over
  every want/budget combination up to 5 members: it found 4165 mismatches with equal weights once a want cap
  binds mid-run - which is what drove `split_by_rank`'s shape (the old loop verbatim while every eligible
  weight is equal; the credit split only under differing ranks), so the equal-rank case is byte-identical by
  construction rather than by argument.
- The plan's three modules, one at a time, `/opt/llm/saguaro/.venv/bin/python`:
  - `serve.test_rank_server` 25 OK
  - `serve.test_qfn_rank_sched` 32 OK (31 + the new race test; N5's replacement keeps the count)
  - `serve.test_rank_serve` 1 OK
- No test weakened: no existing test removed or loosened; the one replacement (N5) is stronger than the
  tautology it replaces; the pre-existing window_plan pins all pass unchanged.

## GPU tests owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. The live engine's reading of the `rank=N` key on card (both GEN and BGEN paths, text and picture): the
   slot carries the rank, the windows' plan sees it (steps 2-3). Previously the engine skipped the key.
2. Card-side rank behaviour under real load: admission order, the rank-0 idle rule, the SCHED-6 decode share
   under contention (a rank-9 conversation's draft width against a rank-1's in a shared window), the SCHED-8
   mid-decode pause (a rank-0 decode pausing at the next window when a rank >= 1 arrives, resuming on idle)
   and its interaction with the takeover/landing and BYIELD paths, the per-rank expert counters on /metrics.
3. The migration's P5 exit items riding item 4 (L1 rank/displacement/grace/lowering tests incl.
   rank-8-vs-lifted-agents, the serve suite on saguaro-fake, G4 ranks).
4. The handshake engine CUDA+HIP builds owed since P5 item 2, and a full CUDA/HIP build of the engine with
   steps 1-3's C++ changes (syntax-checked here, never compiled against the real GPU toolchain).

Rules kept: no path outside the worktree (temp files and command output under scratch/, gitignored); relative
paths only; no cd, no git stash, no git add -A, no sub-agents, no questions asked; the plan's three test
modules run one at a time, CPU only; no GPU, no engine, no nvidia-smi; no attribution lines.