# REPORT-bench-gen-batch - `--bench` broken since the solo decode loop was removed (issue #18)

Base: `348a7b1025` (1.3.10-rc4), branch `saguaro/q1-bench-gen-batch`. Commits: `498c7bff85` (item 2, the fix),
`097906c8db` (item 3, the CPU test), `9ad05816f1` (item 2 follow-up, the BRA-0 terminal line), `707ba47569`
(follow-up fix: the fake's BRA-0 word for word). No GPU work of any
kind: nothing under `engines/` or `serve/` changed, no CUDA/HIP binary built, no engine run, no `nvidia-smi`.

## Item 1 - the benchmark's request path, and why it sent GEN n>1 directly

`./saguaro.sh --bench` -> `bench()` (saguaro.py:7878) -> `MB.run_session(...)` (saguaro.py:7987) ->
`Session.gen` (tools/maya_bench.py:770) -> `gen_line` (tools/maya_bench.py:77) writes one request line per
answer on the engine's stdin:

- the warm-up: `GEN 32 temperature=0 <ids>` (WARM_TOKENS = 32, tools/maya_bench.py:38; sent at :950),
- each decode answer: `GEN 256 temperature=0 <ids>` (DECODE_TOKENS = 256, :36; sent at :955),
- each prompt read: `GEN 1 temperature=0 <ids>` (:965, PROMPT_SIZES 2048 / 8192 at :34).

`Session.gen` had exactly one wire format - the old single-session protocol - because it was written before the
batch protocol existed.  A QFN engine always starts with `--batch 1`+ (`serve/qfn_engine.py parallel_args()`),
prints `INFO ... batch_slots=<n>` before `READY` (parsed at tools/maya_bench.py:750/:764), and refuses any `GEN`
of more than one token at engines/qfn/src/program/generate.cpp:25290-25299:

    ERR GEN: the solo decode loop is gone: a request of more than one token decodes in a batch slot; GEN 1 is the
    old way's admission's own ...

which `Session.gen` surfaced as "the engine refused a benchmark request: ..." and stopped the run - on the warm-up's
`GEN 32`, the first multi-token request of the session.  The slot protocol (BGEN) existed in the bench only in
`parallel_phase`, and only for rounds of more than one answer (`bool(s.batch) and n > 1`), so on a slot engine the
whole sequential phase - warm-up, every 256-token decode answer - and the several-at-once section's 1-answer round
all went down the refused plain-GEN path.  The server's own decode path, the one `--bench` should measure, is
`serve/qfn_engine.py generate_batched()` (:2386): every request goes to a slot from its first token, sending
`BGEN <slot> <n>` (:2505) and reading the answer off the slot's own lines.  The bench had no equivalent.

Also riding the same `Session.gen`: the CI lane's `tools/ci/t1.py:208` - fixed by the same change, no edit of its
own.

## Item 2 - the fix: `--bench` drives decode the way the server does (commit `498c7bff85`, follow-up `9ad05816f1`)

tools/maya_bench.py only:

- `Session.gen` (:770) now dispatches: when the engine said `batch_slots=<n>` at its start and the request is more
  than one token, it goes to the new `Session.gen_batch` (:801) as `BGEN 0 <n_new> temperature=0 <ids>` - slot 0,
  the server's own choice for a new prompt's first slot (`pick_slot`, serve/qfn_engine.py:2985); a 1-token request
  keeps the plain `GEN 1` line, the engine's own admission path, which it still answers.
- `gen_batch` reads the answer in both shapes the compiled engine answers in:
  - the old way's admission on the control lines - `T` / `DONE 1 ...` / `BADM <slot> 1`, then the slot's tokens on
    `BT <slot> <id>` and its end on `BDONE <slot> ...` (the BDONE format: generate.cpp:16704 `bdone_stats`,
    :18570);
  - SAGUARO_SLOT_ADMIT's read-beside-the-slots (the shipping default) - `BQ <slot> 1` (generate.cpp:20876), the
    read's own figures on `BRA <slot> 1 prompt= reused= read_ms= wait_ms=` (:19178/:22494), then `BT`... / `BDONE`.
  - A refusal raises with the engine's own words: an `ERR ...` line, `BRE <slot> <why>` (the slot died),
    `BRA 0 <why>` (the read ended without an answer), `BADM 0 ram|solo` (the engine would not hold the request in
    a slot).  Where the server waits for room and retries another slot (serve/qfn_engine.py:2391, #1994), the bench
    raises - a sequential bench has nothing to wait for, and a silent retry loop would hide a capacity problem in
    the numbers (open question 1).
- The output format is unchanged, as the plan requires: the new `batch_answer` helper (:137) assembles exactly the
  `parse_done`-shaped dict the old path produced - the admission's read figures (prompt, reused, prompt_ms) under
  the slot's `BDONE` figures (produced, decode_ms, finish, d_acc, d_off) - so `decode_speed`, saguaro-bench.txt,
  the console table and the turn records keep their shape; the numbers users paste into issues are the same numbers.
- `parallel_phase` (:1050): `slots = bool(s.batch)` (:1067) - every round of the several-at-once section rides BGEN
  on a slot engine, the 1-answer round included (before: only n>1 rounds did; the 1-answer round sent the refused
  `GEN 256`).
- Follow-up (`9ad05816f1`): `BRA <slot> 0 <why>` - the direct path's read ending without an answer (generate.cpp
  :21707 the admission read failed, its word for the cause "ram" / "solo"; :18566 the lane ended; the `cancel`
  variants at :21309 etc. are BSTOP's and a bench request never BSTOPs) - is now a slot's terminal line in
  `parallel_phase`, like `BRE`: that answer ends as "failed: <why>" (its turn record carries the why,
  finish "error"), the other answers are still measured, and the round completes.  Needed because every round rides
  BGEN now: without it, a failed admission would hang the round waiting for a BDONE that will not come (the test
  below hangs on the code before this commit - checked, `timeout 25`, exit 124).

`serve/qfn_engine.py` untouched; the generated-file rule is engaged nowhere (this tree has no
`engines/qfn/serve/server.py` nor `tools/saguaro/extract_qfn_engine.py`).  The engine itself is untouched.

## Item 3 - the CPU test: a fake engine that fails on today's code and passes after (commit `097906c8db`, + `9ad05816f1`)

tools/test_bench.py, class `BenchBatchRequests` - five tests, CPU-only, in the module's mock style.  The fake QFN
engine speaks the compiled engine's lines word for word, refusal included: `INFO ... batch_slots=2` before `READY`;
`GEN 1` answered on the plain lines; `GEN n>1` refused with generate.cpp:25295's own words; `BGEN` answered in
shape `old` (T / DONE 1 / BADM 1, BT ... / BDONE) or `direct` (BQ 1, BRA 1 with the read's figures, BT ..., BDONE);
every request line it gets is logged to requests.txt so the tests pin what went out, not just what came back.

- `test_a_refused_gen_becomes_a_bgen_into_a_slot` - the 256-token decode goes in as `BGEN 0 256 temperature=0` and
  comes back in parse_done's shape (256 produced; the slot's BDONE figures over the admission's read figures); a
  1-token request keeps `GEN 1 temperature=0`.
- `test_the_read_beside_the_slots_shape` - SAGUARO_SLOT_ADMIT's shape end to end (the reporter's config runs it:
  ref/issue-18.md, ref/issue18-report-137.txt).
- `test_run_session_over_an_engine_that_refuses_gen` - the whole standard round (warm-up, two 256-token answers,
  the 2K / 8K prompt reads) runs to the end against the refusing engine; requests.txt shows exactly 1x
  `BGEN 0 32`, 2x `BGEN 0 256`, 6x `GEN 1` - before the fix the warm-up's `GEN 32` came back as the refusal and
  the run stopped with it.
- `test_the_one_at_a_time_round_goes_in_as_bgen_too` - the several-at-once section's 1-answer round rides BGEN;
  the 2-at-once round still spreads its requests over slots 0 and 1.
- `test_a_slot_whose_read_ended_is_not_hung_on` (the follow-up) - shape `bra0`: slot 1's BGEN comes back as
  `BQ 1` then `BRA 1 0 ram` - the engine's word for a failed admission read (generate.cpp:21707), no BT / BDONE
  after; the 2-at-once round ends with slot 0 measured and slot 1 "failed: ram", its turn record carrying the why.

Fails-before / passes-after, both ways checked: on the code before item 2 (HEAD~1's tools/maya_bench.py, checked
out over the fix and restored clean) the four issue tests fail with the engine's refusal word for word - the
issue's exact string; on the code before the follow-up (HEAD's tools/maya_bench.py at `9ad05816f1`'s parent) the
bra0 test hangs (`timeout 25`, exit 124).  One existing expectation follows the fix, stated in its commit:
`test_run_session_and_slots_carry_turns`'s decode answer is now the mock's slot-0 admission-only one (1 token
where the plain GEN line said 8) - the mock's slot 0 ends at its admission, as in its several-at-once rounds.

Run: `TMPDIR=scratch/tmp /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_bench` - **85 OK** (the 80 that
were, plus these 5), 3.8s, CPU-only.  This is the one test module this task touches (the plan names none; this is
the bench's own module, and CI's full `unittest discover -s tools` runs it unchanged).

## Rules checked

- No GPU: no CUDA/HIP test binary built or run, no engine run, no `nvidia-smi`; the change is host-side Python
  only (tools/maya_bench.py, tools/test_bench.py); `serve/qfn_engine.py` and everything under `engines/` untouched.
- Worktree only: every path relative; temp files only under `./scratch/` (the fake engines, smoke scripts, and
  `TMPDIR=scratch/tmp` so every `tempfile.TemporaryDirectory()` stays inside; `scratch/` is gitignored,
  .gitignore:22).  Nothing outside the worktree was read, listed or written by me - the one disclosure: `git
  check-ignore -v` printed the shared exclude's own path (`/data/llm/maya/.git/info/exclude`) when verifying that
  PLAN/ref/REPORT are ignored; that is git's output, not a read of anything outside.
- One commit per numbered step, named paths only (`git add tools/maya_bench.py`, `tools/test_bench.py`), never
  `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines; no `git stash`; no `pkill -f` / `pgrep -f`;
  no `cd`; no sub-agents; unattended - no questions asked.
- One test module, one at a time: only `tools.test_bench`, run after each change; the fail-before proofs re-ran
  single tests against checked-out copies of `tools/maya_bench.py` (HEAD / HEAD~1), restored immediately and
  verified clean (`git diff --stat`, `git status --porcelain`).
- PLAN-bench-gen-batch.md, `ref/` and this report stay untracked per the shared info/exclude; this report is
  force-added past it, the house way, disclosed in its commit message.

## GPU tests left to the manager (none run here)

1. The reporter's repro: on the 2x T4 box with the reporter's config (SAGUARO_SLOT_ADMIT=1, the UD-Q4_K_XL Qwen4
   config): `./saguaro.sh --bench` - expect the bench to run past the warm-up (before: it stopped at the first
   `GEN 32` with "the engine refused a benchmark request"), write saguaro-bench.txt with real decode numbers (256
   tokens per answer, not 1), and the several-at-once section measured.
2. The issue's second setup (the QFN CYBER-FROST config) - the same check.
3. `--bench --compare <ref>` and `--bench-smoke` (both ride the same `run_session` path).
4. The CI lane's `tools/ci/t1.py` run - it rides the same `Session.gen`, so its QFN configs now exercise the BGEN
   path on the card.
5. Watch the engine log for the refusal shapes the bench now surfaces instead of hanging on: "the engine would not
   hold a benchmark request in a batch slot: ram/solo" (open question 1), "ERR BGEN: no such free slot" (open
   question 2), and any "failed: <why>" line in the several-at-once section (the new BRA-0 / BRE terminal paths).

## Open questions

1. `BADM 0 ram/solo` semantics: the server waits for room and retries another slot (serve/qfn_engine.py:2391,
   #1994, `BGEN_REFUSALS_MAX = 6` at :2251); the bench raises instead.  If the manager's card run hits that line,
   the bench may want the server's wait-and-retry - but a silent retry would hide a capacity problem in the
   numbers, so it should be a deliberate change.
2. Slot choice: sequential requests always go to slot 0; the server's `pick_slot` (:2985) picks a free slot and
   routes a prompt's next BGEN back to the slot that read it.  On a sequential bench slot 0 is free by
   construction (every answer ends at its BDONE before the next request), but if the engine's elastic state ever
   refuses one ("ERR BGEN: no such free slot") the bench raises where the server would try another slot.  The card
   run will confirm.
3. The issue's performance regression (decode/prefill ~half since 1.3.9, Monitor halved) is separate from the bench
   error - the issue itself notes the bench error persists on 1.3.7 too, so the two may be unrelated.  This plan
   covered the bench error only; the regression needs its own investigation.
4. `parallel_phase`'s old-way `BADM 0` (an admission ending) still records the answer as ending at its admission
   (produced = the admission's 1 token) - unchanged by this work; on the direct path the equivalent case is now the
   BRA-0 terminal ("failed: <why>").  Whether a `BADM 0 ram` answer should count its 1 produced token in the
   round's total is a pre-existing question, untouched here.