# FIX-REPORT - prefill-pipe-stale (REVIEW-RESULT's findings, fixed or answered)

Run: fix pass over the branch `saguaro/q1-prefill-pipe-stale` after REVIEW-RESULT.md's FIX-FIRST verdict.
Commits made here: `03893b2ed3` (B1), `52f803c0e8` (N1), and this report's commit. No GPU touched: no CUDA/HIP
test binaries, no engine run, no nvidia-smi; the cards were left to the other work they serve.

## FIX-FIRST

### B1 - REPORT-prefill-pipe-stale.md tracked, plan says untracked, tools/test_repo_tidy.py fails

FIXED. `git rm --cached REPORT-prefill-pipe-stale.md` (file kept on disk for the supervisor), committed as
`03893b2ed3` - the same undo commit 7234767350 applied to an identical force-add. Verified with the review's own
command: `python3 tools/test_repo_tidy.py` -> OK, rc=0 (log `scratch/fix-test_repo_tidy.log`). This is the one
test run outside the plan's named module, made because B1's stated consequence IS that test's failure and the
review names the re-run as the fix's verification; it is CPU-only and trivial.

## Nits

### N1 - state key built before o.resident_budget is capped/adjusted (generate.cpp)

FIXED, commit `52f803c0e8`. The key recorded the REQUESTED resident budget and batch: the snprintf sat at
generate.cpp:6000-6004, but `--resident-budget`'s host cap (:7995), the arena's over-commit fallback (:8033) and
the batch sizing (:7069-7114, :7342, :7361 - the review's N1 named the budget; batch moves the same way and was
fixed with it) all run after that point and before the row loads at :11449. The state string is now built at the
load site, reading `o.resident_budget` / `o.batch` as the run actually executes with; the old gate
`!pipe_auto_state.empty()` became a bool `pipe_auto_stateful` set under the identical condition
(`o.prefill_pipe_auto && multi_gpu`), so feature-off and empty-path behavior are unchanged (with auto off the
block never ran before and never runs now; with auto on and an empty profile path, `load_pipe_auto` still takes
its empty-path early return, prefill.cpp:2865). Saves carry the effective key too: `load_pipe_auto` stores the
state it is handed (prefill.cpp:2864) and `pipe_auto_save` writes `pa.state` (prefill.cpp:2814-2815).

Verification on this host (no nvcc/hipcc, so generate.cpp cannot be compiled here - owed to the manager below):
- stub mirror of both edited hunks, `scratch/n1_syntax_check.cpp`: compiles clean under
  `g++ -std=c++17 -O1 -Wall -Wextra` and runs, printing the expected
  `parallel 4, resident budget 8.00 GiB, ...` state string (the expressions moved verbatim);
- the plan's named test module re-run at the new HEAD: `pipe_auto_test` built standalone as its CMake target
  does, OK rc=0, warnings-free build log (empty), `scratch/fix-pipe_auto_test.log` - the header it tests is
  untouched by this commit, so the run confirms no collateral breakage, not the hunk itself.

### N2 - a re-save re-stamps date/build/reads

NOT FIXED. The review itself rules it "disclosed; acceptable". The re-stamp is inherent to the feature's
semantics: the row is rewritten from THIS run's estimator on every save, so the date is the date the value in
the file was last written by a run on this box - "measured <date>" reads as "last saved by", which the review
accepts. Fixing it (keeping the earliest measurement date, or two dates) would add a stored field and a
carry-forward rule for a wording nuance the reviewer closed.

### N3 - VRAM-residency component buckets admitted-slot counts, keys on cache capacity

NOT FIXED. The review's own disposition: "revisit only if a real box shows two states colliding." No collision
has been observed, the bucketing is coarse by design (10 % buckets of all experts, generate.cpp:11449-11457 at
the time of the review), and keying on actually-claimed residency would need a residency query the load site
does not have. Changing it now would be speculative work against a state the review says is safe.

### N4 - the 2x replace notice prints on the record line, not the per-read plan line

NOT FIXED. The review rules this a "reasonable reading of the plan; noted" - the plan line does say the value
is not yet checked by this run until the first fit, and the moment the >2x replace fires, the record line
(prefill.cpp:2836-2843) logs "replaced the saved b/a N at once" and the plan line reflects the new value in
force thereafter (saved_text cleared on settled/moved, gated by est.from_saved() in log_plan - the review's
correctness section). Adding a third message state to satisfy a stricter reading would change log output the
review verified line by line, for no behavioral gain.

### N5 - 08ca14259a's commit message is one ~1.9k-word paragraph

NOT FIXED. Cosmetic only, and fixing it means rewriting the message of an existing commit - a history rewrite
this run does not perform for cosmetics (the branch's own commits 4cc4fce4e6 / bc098fcf74 show the house's
verbose style is not new here). The two commits made in this run are kept shorter than the branch's existing
norm. The manager may squash/reword at merge if desired.

## Plan conformance after these fixes

The plan's last line ("REPORT-prefill-pipe-stale.md untracked") is now satisfied (B1); every other plan item
was already DONE per the review's item-by-item section and is unchanged by this run. The only deviation from
the house pattern left on the branch is deliberate and manager-ordered: this FIX-REPORT.md is committed because
the run instruction says to commit it, while tools/test_repo_tidy.py's TASK regex (tools/test_repo_tidy.py:12)
covers FIX-REPORT*.md and so flags it while tracked - the same class B1 described. The house pattern (the test's
own docstring, commit 7234767350) is to drop task files at the merge; the manager may drop this one then or keep
it by order.

## Tests I ran (CPU only, one at a time)

- `python3 tools/test_repo_tidy.py -v` after B1 -> OK rc=0 (`scratch/fix-test_repo_tidy.log`). Not a plan-named
  module; run as B1's verification because the review names it as the check (its item 3 under "Left to the
  manager", CPU/trivial).
- `g++ -std=c++17 -O1 -Wall -Wextra -I engines/qfn/include engines/qfn/src/prefill/pipe_auto_test.cpp -o
  scratch/fix-pipe_auto_test && ./scratch/fix-pipe_auto_test` at post-N1 HEAD -> rc=0, "pipe_auto_test: OK"
  (`scratch/fix-pipe_auto_test.log`, empty build log). The plan's one named test module.
- `scratch/n1_syntax_check.cpp` stub mirror of the N1 hunks -> clean compile and run (see N1 above).

## Left to the manager (GPU / full build - NOT run here)

1. The plan's short T4 check (REVIEW-RESULT item 1): plant a stale old-format row (5 columns, b/a ~92) in
   prefill-pipe.txt beside the expert profile, start with `--prefill-pipe auto`, read a fresh 12K prompt: the
   start line shows the row's unknown age, the plan line "saved: not yet checked by this run", the first fit logs
   "replaced the saved b/a 92 at once: more than 2x off this run's first fit", and the next 12K read plans
   ~3072-token chunks at ~1.6K tok/s (REPORT-prefill-pipe-stale.md section 5.1).
2. Full CUDA engine build on a card host and `ctest -R pipe_auto_test` (REVIEW-RESULT item 2) - this now also
   compiles the N1 hunk of generate.cpp, which no host here could build (no nvcc/hipcc); the stub mirror and
   pipe_auto_test are the only verification it has had.
3. The merge-time drop of FIX-REPORT.md (and REPORT-prefill-pipe-stale.md is already off the index, on disk)
   per tools/test_repo_tidy.py's docstring, unless the manager keeps them by order.