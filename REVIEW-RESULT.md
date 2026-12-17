# REVIEW-RESULT-grow-or-wait-1311 - 1.3.11 hotfix: a running answer must never be ended for memory

**Verdict: MERGE-WITH-NITS.** No correctness bug found; every plan item is done (conformance table below); four
nits (a missing trailing newline, a sticky-error-check asymmetry in slot_yarn's wait, a stale retry timestamp
across slot reuse, the report's line-cite drift) and four infos, all listed with file:line. The report's 7-item
GPU list for the manager stands complete.

Reviewed `git diff 84a81a62e8..HEAD` (7 commits: 4123239f68 steps 1+2, 7fcf930dba step 3, 81818c2481 step 4,
325c688f05 CHANGELOG, 62fe4e4c75 the stopped-wait follow-up, d980c1964c the comment correction, b50c1f3bbb the
REPORT) read-only against PLAN-grow-or-wait-1311.md and REPORT-grow-or-wait-1311.md. 8 files, +616/-14.

## What the change does (verified against the source)

The 1.3.10 behaviour the plan cites was confirmed at the base: `slot_end(b, ram ? "ram" : vram ? "vram" : "length",
true)` in slot_grow_or_end and `slot_end(b, "vram", true)` in slot_yarn (base generate.cpp:18184/18430; the plan's
1.3.10-release-tree cites :18624/:18878 re-checked against the v1.3.10 tag - same two sites, and the report's
base-mismatch disclosure is accurate: this branch is 1.3.9 + the p40 work, every site re-found by symbol). The
diff replaces both grow-path ends with a wait decided by the new pure header `strata/program/grow_wait.hpp`:
`decide()` (grow_wait.hpp:43-52) - Ready runs, Busy waits, a VRAM short always waits, a RAM short waits while the
give-way ran/is running or others hold room, and ends `length` (budget) or `ram` (the one impossible case:
give-way exhausted + nothing else holding + produced == 0, the clear error before any output). Wiring:
slot_grow_or_end (generate.cpp:18182-18270) and slot_yarn's YaRN-row branch (generate.cpp:18517-18545) keep the
slot (return 2 = the caller at generate.cpp:19394-19398 holds it out of the window), run the settle give-way
`elastic_idle(k, true, b)` on quiet cards at the wait's pace (the admission's own call shape, generate.cpp:18104),
beat `progress_beat()` per retry (issue #29's watchdog, 60 s default, progress.hpp:5), name the wait in one stderr
line per episode refreshed every 30 s, and end a stopped wait at once as the window's verdict would
(`slot_end(b, "cancel", !sl.lane)` - the fl_verdict keep-precedent, generate.cpp:18806/18948). The serve loop
polls at 5 ms while a wait is active and nothing is in flight (generate.cpp:24269-24270).

## Findings

### Nits (no action owed before merge; the release owner may fold them in)

- **N1** `engines/qfn/include/strata/program/grow_wait.hpp:54` - the file ends without a trailing newline
  (last line `}  // namespace strata::program::grow_wait`). Cosmetic.
- **N2** `engines/qfn/src/program/generate.cpp:18517-18545` - slot_yarn's YaRN-row wait branch returns before
  `device_fatal_if_sticky("a slot's move to YaRN")` (:18547), while slot_grow_or_end checks the sticky error
  (:18220) BEFORE its wait. A dead GPU context with a YaRN-row VRAM short now waits instead of aborting at once;
  the abort lands at the next request's serve-loop guard (:24205) or the watchdog (60 s, issue #29) instead.
  Safety nets exist (verified: the serve-loop sticky guard and the watchdog both cover the shape), so this is a
  nit, not a bug - but hoisting the sticky check above the wait branch would make the two paths symmetric.
- **N3** `engines/qfn/src/program/generate.cpp:18122,18165,18216` - `GrowWait::next` (and `said`) are not reset
  when a wait ends: `slot_end` clears only `waiting` (:18165) and a successful refit only `waiting` (:18216). A
  slot reused within 500 ms of its previous wait's last retry carries a stale future `next`, so the new wait's
  first give-way run + progress beat is delayed up to `kRetryMs`. Pacing-only (the fit itself still runs - the
  throttle at :18201 is gated on `w.waiting`, which is false for a new episode); no correctness effect.
- **N4** REPORT-grow-or-wait-1311.md:52-59 - the step-2 enumeration's line cites are the step commits' (disclosed
  as such), but at HEAD every cited caller sits one line lower (d980c1964c grew the P124e comment by a line):
  end_slots_vram's end is generate.cpp:19190 (not :19189), slot_yarn's faults' end :18548 (not :18547),
  nonfinite :18796/:18934, cancel :18806, fin :18858/:18951, the second stopped-wait end :18521 (not :18520).
  Also "the final tree's numbers follow the tables below" (:53) has no table after it - the enumeration is prose.

### Infos (disclosed by the report; the manager/release owner should see them)

- **I1** `room_others_hold` (generate.cpp:18131-18141) is conservative by design (report open question 4): any
  active/reading/partial/admitted/slot_waits slot or any slot holding backed cells keeps a RAM short in Wait, so
  `EndMemory` effectively fires only when the waiting slot is the sole memory holder. The wait-over-refusal
  direction is Ken's rule; the manager's GPU item 4 exercises exactly the reachable single-conversation shape.
- **I2** A VRAM short never ends, even before output (`if (vram) return Verdict::Wait`, grow_wait.hpp:47) - the
  coder's stated ground: free VRAM can come back from outside the engine, so a VRAM short is never provably
  impossible. The plan's step 3 asks for "a clear error BEFORE any output where possible"; the RAM case
  implements it (produced == 0, generate.cpp:18234-18245) and the VRAM reading is a disclosed interpretation
  (report open questions 1-2). Flagged for the manager to confirm, not a conformance miss.
- **I3** A mid-answer wait (produced > 0) has no driver-side bound on this base: this branch's `_leave_slot`
  carries no `NO_ROOM_WAIT_S` (verified - v1.3.10's does, serve/qfn_engine.py:2797 there), and the sibling
  wait-forever-refusal work (d07d9fa2c3 + 18572c3e34, in this repo's history, release/1.3.x-based per its merge
  654ed1549e) owns it. Report open question 1 discloses this and leaves the 1.3.11 merge sequencing to the
  release owner. Verified accurate.
- **I4** generate.cpp cannot compile on this host (no CUDA/HIP; the report discloses it and leaves the build as
  GPU item 1). Structural sanity re-verified here: brace/paren deltas of generate.cpp identical at the base and
  at HEAD (+1 / -44 both - the edits are balanced); the header compiles `-std=c++20 -Wall -Wextra -Werror
  -fsyntax-only` clean; grow_wait_test builds warning-free under cmake/Ninja. Scope/visibility of every new name
  checked by hand (GrowWait/grow_waits declared before both lambdas, :18118-18122; room_others_hold's captures
  all declared before :18131; `slot_waits` null-checked; `bs` fixed-size, never resized, so grow_waits cannot go
  stale; single pump thread - all pump() call sites are the serve thread, so grow_waits needs no synchronisation,
  same as `bs`).

## Plan conformance

| PLAN item | Status |
|---|---|
| 1. Within --max-context, "ram"/"vram" ends become a wait: slot stays, give-way runs (admission's path), window retries; heartbeats/progress continue; a log line names the wait | **done** - 4123239f68 (the wait, generate.cpp:18247-18269; slot_yarn :18517-18545; the give-way `elastic_idle(k, true, b)` at the wait's pace; the wait line + 30 s refresh; `progress_beat()` per retry; the driver's 10 s None heartbeats unchanged - serve/qfn_engine.py:2039-2041, file untouched), plus 62fe4e4c75 (a stopped wait ends at once - Ken's rule, both paths) |
| 2. "length" keeps its end; name every caller of slot_end with ram/vram (file:line) | **done** - 4123239f68 (EndLength keeps 1.3.10's message and end, generate.cpp:18236-18245); the enumeration is in the REPORT (:52-59) - re-verified at HEAD: the ram/vram `slot_end` callers left are slot_yarn's faults (:18548), end_slots_vram (:19190, the documented exception - a window that found no VRAM on its stage, keep=false, untouched), plus the new pre-output "ram" end (:18244) and the two "cancel" ends (:18198, :18521); the rest are nonfinite/cancel/fin, not ram/vram. (Report line cites are the step commits'; at HEAD they sit +1 - N4 below) |
| 3. Only if NOTHING can ever free the room: a clear error BEFORE any output where possible, never mid-answer silently - coordinate with wait-forever-refusal (same release) | **done (disclosed)** - 7fcf930dba (EndMemory: give-way exhausted + others_hold false + produced == 0, generate.cpp:18234-18245, 1.3.10's own message; mid-answer the wait goes on, logged); coordination disclosed - report open question 1 names the sibling commits, the base mismatch (verified: no NO_ROOM_WAIT_S on this branch's `_leave_slot`) and leaves the merge order to the release owner; see I2/I3 |
| 4. Tests: CPU/fake-engine tests for the wait path; the existing refusal tests updated | **done (disclosed)** - 81818c2481 + 62fe4e4c75: `grow_wait_test` (the decision, real CPU execution, ctest #87) + `tools/test_grow_or_wait.py` (the wiring pinned from the source - the test_dense_f32_thresholds pattern; no fake-engine stand-in exists on this base, disclosed) + serve/test_qfn_vram_finish.py's docstring records the change. No assertion touched (docstring-only diff - VER-3 holds); nothing moved answered->refused; the new tests are additive and stronger |
| CHANGELOG bullet (1.3.11) | **done** - 325c688f05: under the existing `### Saguaro 1.3.11 (unreleased)` heading (CHANGELOG.md:22), after the p40 bullet, no names; VERSION 1.3.11-dev untouched (the heading/VERSION pin undisturbed - verified statically; test_update.py not run, not plan-named) |
| REPORT-grow-or-wait-1311.md, "Rules checked" | **done** - b50c1f3bbb; the REPORT carries both (its Rules checked section at :171-194) |
| No GPU | **done** - the run touched no GPU (no CUDA/HIP build, no engine, no nvidia-smi); this review likewise ran CPU-only |

No required item is missing or deferred; no test weakened; no PLAN-UPDATE or RCA names anything binding beyond
the plan. The commits are per-step, named-path only (git show --stat verified for all 7), no attribution lines.

## Tests run here (CPU only, one at a time; counts match the REPORT's table exactly)

| Test | Result |
|---|---|
| `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_grow_or_wait` | 9 OK |
| `... -m unittest serve.test_qfn_vram_finish` | 6 OK |
| `... -m unittest serve.test_vram_refusal` | 4 OK |
| `... -m unittest serve.test_batch_admit_fallback` (TMPDIR=scratch) | 12 OK |
| cmake configure (scratch/review/build-gw, Ninja, SAGUARO_BUILD_TESTS=ON) + build grow_wait_test + `ctest -R ^grow_wait_test$` | Test #87 Passed (1/1), warning-free |
| `g++ -std=c++20 -Wall -Wextra -Werror -fsyntax-only` over grow_wait.hpp (+ parse TU) | clean |
| brace/paren balance of generate.cpp vs the base | equal deltas (+1 / -44 both - I4) |
| negative control for the source-pin: the pre-change source run against the test's key expressions | the base FAILS `assertNotIn('slot_end(b, ram ? "ram"'`, `assertIn(decide(` and the wait-line pin - the test really exercises the change |

No GPU work added to the manager's list (the REPORT's 7 items stand; N2 would fold into item 6/the YaRN card
steps if the release owner wants the sticky-check symmetry first).

Rules checked: CTX-1 / Ken's binding rule (a conversation within --max-context is never refused for memory - the grow-short waits, the give-way runs, only `length`, the two slot_yarn faults and the provably-impossible pre-output RAM end remain; the running answer finishes on stop - the stopped wait ends at once, generate.cpp:18197-18200/18520-18523), VER-3 (no test weakened - the refusal test's diff is docstring-only), OBS-1 (no Monitor/web change - the new facts go to the engine's stderr only), the env-ban convention (no new SAGUARO_* env read; kRetryMs is a header constant), stdout lint (every new line is fprintf(stderr); no stdout protocol line changed). SPEC file absent from this worktree (plans/arch-next/SPEC-saguaro.md and ref/SPEC-saguaro.md both missing - the ids above are the plan/REPORT's own references).

No out-of-repo paths, no secrets in the diff. No GPU touched (no CUDA/HIP build or test binary, no engine, no
nvidia-smi). No sub-agents; no questions asked; relative paths only; no cd, no git stash, no git add -A; the temp
files (the base copy, the cmake build, the logs, the parse TU) are under scratch/review/; REVIEW-RESULT.md the
only file written outside scratch/ and the only thing committed.