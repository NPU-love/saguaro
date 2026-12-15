# REVIEW-RESULT.md - kl-qwen4-fix (0232c3f0bb..HEAD, 3 commits, tools/qfn/kl.py + REPORT only)

MERGE-WITH-NITS

The diff is two code commits (71ca1fb561 the split pins, e30aac6ff9 the per-prompt resilience) plus the REPORT, both
touching tools/qfn/kl.py only. The diagnosis, the fix and every claim I could check offline hold up; the two nits
below are observability/robustness edges, not correctness bugs. No GPU was run for this review - all checks below
are source reads, the frozen ids, and CPU-only runs (py_compile, the --dry-run listing, the committed scratch/
evidence). GPU tests remain the manager's, as REPORT §4 lists them.

## What I verified independently (not just the report's word)

1. **The split diagnosis against the FROZEN ids** (tools/qfn/kl-set-qwen4.json, sha256 9006c31f...b9aa - unchanged,
   matches the report): agent-tools has an <|im_start|> at 12494, exactly 64 before its turn_at 12558 and >= 8192,
   so with SAGUARO_CACHE_MESSAGE_BOUNDARY=1 message_checkpoint_boundary (engines/qfn/include/strata/
   program/message_boundary.hpp:9-18, min_prefix 8192 / max_tail 1024) names 12494 and the 64-token segment
   [12494, 12558) is windowed too: 64 + 1028 = 1092 - Paul's number (ref/run2.out lines 6/13/20). No other prompt
   has any im_start within 1024 of its turn_at, so they score 1030 either way (ref/run2.out lines 4-5). The engine
   side matches: the cuts vector carries message_at (generate.cpp:27402), the message_checkpoint lambda is OFF by
   default (generate.cpp:27283-27286 - the pin therefore changes nothing for a config that does not set =1), and
   windows_ok gates on --short-read (generate.cpp:26209-26215).
2. **The root claim**: agent-tools' first boundary is 421 (verified over the ids) and leading_run_end
   (root_boundary.hpp:56-68, limit = turn_at) also names 421 - both < --prompt-cache-root's 2048 (generate.cpp:1045)
   -> root_at = -1, the same cuts() models; the doc prompts have no boundary before turn_at -> -1 in both scans.
   cuts()'s docstring claim (tools/qfn/kl.py:150-156) is accurate.
3. **The --batch 1 fix**: the generate.cpp:6883-6887 gate ("--serve needs --batch 1 or more", return 2) exists as
   quoted; --slots is the engine's alias for --batch taking a value (generate.cpp:3593-3594), so adding both to
   DROP_VALUE (tools/qfn/kl.py:44-45) is right - engine_cmd's drop loop skips option+value pairs (tools/qfn/kl.py:213-217).
   The dry-run listing I ran (scratch config carrying --batch 2, --short-read 999, --prompt-cache 3, env
   MESSAGE_BOUNDARY=1) shows --batch 2 dropped and --batch 1 pinned, --prompt-cache 6 and --short-read 1038 from
   FIXED/the set, SAGUARO_CACHE_MESSAGE_BOUNDARY=0 overriding the config's 1 (env order: config env -> FIXED_ENV ->
   --env, tools/qfn/kl.py:238-242, so --env still overrides - as the report says).
4. **The resilience path**: the scratch/ run dirs back the report's claims - run-m2's meta.json shows the middle
   prompt marked (71 scored, expected 7) and the next prompt's range 76:85 skipping the 71 orphan rows (p1 ends at
   line 5, + 71 = 76 - the arithmetic is right); run-m1 (last prompt) marked, the rest readable; run-die has
   p1 ok + p2 marked + "aborted". read_run skips marked entries (tools/qfn/kl.py:368-369) and compare skips names
   absent from a run (tools/qfn/kl.py:393-394). rc 1 propagates through main's SystemExit (tools/qfn/kl.py:353-358,
   576-580), and bench/card-138/run_batch.py:788-791 does stop at rc != 0 and print the output - the report's
   gate claim is accurate.
5. **The brief's standing checks**: generated file - serve/qfn_engine.py untouched (diff name-only: kl.py + REPORT
   only); frozen set untouched (sha above). Threads/locks - no lock added; the reader thread still only feeds the
   queue (tools/qfn/kl.py:257-258) and fail() is called from the main thread only; no nested acquire anywhere.
   stdout - one printer, flush=True on the new lines. Feature OFF - for a config without --batch/--slots/
   MESSAGE_BOUNDARY keys the only delta is the appended --batch 1 (required since 1.3.7 anyway) and MESSAGE_BOUNDARY
   =0, which equals the engine's own default (item 1) - behaviour unchanged. Paths/secrets - no new paths (the
   /opt/llm default at tools/qfn/kl.py:24 is pre-existing, build-only), no secrets in the diff. Commit hygiene -
   no trailers/Co-Authored-By lines on any of the three commits; working tree clean; scratch/ gitignored.
6. **CPU tests**: the plan names no test modules and none exist for kl.py (tools/test_rename_upstream.py:200 is a
   path string). I ran py_compile over tools/qfn/kl.py (OK) and the dry-run of item 3; nothing else is runnable
   CPU-only here. The coder's fake-engine and split-model evidence lives in scratch/ (gitignored, not committed) -
   I checked its outputs (item 4) rather than re-running it.

## Findings

### Nits (merge anyway)

1. **compare never says a prompt was skipped** - tools/qfn/kl.py:389-394 / 482-508. A marked prompt simply does
   not appear in the table; only the run's own rc 1 and its summary line (tools/qfn/kl.py:353-356) carry the
   failure. An operator who runs compare by hand on an aborted/marked run sees fewer rows with no explanation -
   the positions column is the only hint. A one-liner printing meta.json's error entries (or a "skipped: ..."
   note per run) in cmd_compare would close the loop. The report does say "compare reads the rest", so this is
   known behaviour, just quiet.
2. **A narrow race after a live engine's ERR answer** - tools/qfn/kl.py:311-317. The old code failed the run on
   any ERR/nonfinite; the new code marks and continues, writing the next GEN to p.stdin without re-checking the
   process. If the engine dies in that window, the tool dies with an unhandled BrokenPipeError traceback instead
   of fail()'s clean message (engine.log is still there, and the next prompt's p.poll() check at line 313 catches
   the common case one iteration later). Rare, self-evident in the log; a try/except around the stdin write
   routing into the mark-and-continue path would make it tidy.

### Observations (pre-existing, disclosed, out of scope - no action owed here)

- **The conf=0 verdict quirk** (REPORT §5.1): a run with zero confident positions fails its verdict even when
  bit-identical (tools/qfn/kl.py:433, 447-448). Pre-existing, only reachable with synthetic data, disclosed -
  agreed, the lead's call.
- **The root-scan divergence** (REPORT §5.2): cuts() models the first-boundary scan while the engine's default is
  leading_run_end; they agree on all six frozen prompts (verified, item 2) and a future prompt where they diverge
  now fails loudly via the mark-and-continue path instead of mis-scoring silently. Acceptable.
- **No committed test exercises the new run-loop logic** - the doubles are gitignored scratch files. The plan names
  no test module and tools/qfn has no test convention, so this matches the house; noted only so the manager knows
  a future regression in cmd_run's loop would not be caught by anything in-tree.

## GPU tests owed to the manager (unchanged from REPORT §4 - I ran none)

- The two SAGUARO_SM61_EXPERT_GRP kl.py runs + compare on Paul's P40 (REPORT §3's commands): the witness is
  agent-tools scoring 1028 (not 1092) on both arms, rc 0, complete meta.json, the six-prompt compare table.
- Optional: one --env SAGUARO_CACHE_MESSAGE_BOUNDARY=1 run for the old failure mode on the record (agent-tools
  marked, run goes on, rc 1).
- The port branch's own owed list stands beside (sm_61/HIP compiles, sm61_expert_grp_parity, full build, load
  matrix - REPORT-kl-qwen4-set.md §5).

## Verdict

MERGE-WITH-NITS - the fix does what the plan asked (READY reachable again; the split pinned so the set's planned
tail is what scores; a per-prompt failure keeps the run's data), the diagnosis is correct against the engine's own
code and the frozen ids, and the two nits are polish. No code edited by this review; REVIEW-RESULT.md is the only
file written.