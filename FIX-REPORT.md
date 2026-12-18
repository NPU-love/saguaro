# FIX-REPORT.md - p9-comm-bench: re-review 4's response (REVIEW-RESULT.md 0c935462a8, verdict FIX-FIRST)

This report responds to re-review 4 (REVIEW-RESULT.md, commit 0c935462a8 - HEAD this run started from). Its
verdict is FIX-FIRST on exactly one standing ground, unchanged: the plan's required "compile check CUDA 13.1
sm_75" is still deferred by the coder. The re-review found **no new finding of any severity**, lists **no nits**,
re-verified N1 (e9efc04647) and F1-F4 as standing fixed, and states outright: "If the manager runs REPORT item
1's sm_75 command (or waives it in writing), this diff needs no further change from the coder." Its two new
items, O12 and O13, are labelled observations, "not findings", and were left by the reviewer's own judgement
under the cheap-nit bar (both read below).

**No code was changed this round, deliberately.** The sole FIX-FIRST finding cannot be closed from inside this
worktree - the review says so itself ("The coder cannot close this item from inside this worktree ... the
verdict routes it to the manager, which is where it has belonged since re-review 1") - and its premises were
re-verified below a fifth time. The review lists no nits, so there is nothing else the instruction's "the nits
that are cheap" reaches; the observations O1-O13 were each read against that instruction and are answered
finding-by-finding below. Everything run for this report was CPU-only: no GPU binary of any kind, no engine, no
`nvidia-smi`; temp output under `scratch/` (scratch/rv8-*). No path outside the worktree was read, listed or
written; relative paths only; the plan's test module run one at a time; no sub-agents;
`serve/qfn_engine.py`, `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` untouched
(0-line diff - no code was edited at all this round, so no extractor run is owed).

## The FIX-FIRST finding

### The required "compile check CUDA 13.1 sm_75" - NOT FIXABLE HERE, owed to the manager (unchanged)

What the review found (REVIEW-RESULT.md, the one FIX-FIRST ground): the plan's required compile check is still
deferred by the coder (REPORT deviation 1; the prior FIX-REPORTs' "NOT FIXABLE HERE, owed to the manager"), and
per the review's binding plan-conformance rule a required item deferred by the coder is FIX-FIRST whatever the
reason. The review re-verified the premises a fourth time and re-ran the disclosed stand-in itself.

Why it was not fixed here (premises re-verified in this run, CPU-only):

- `command -v nvcc` rc 1 and `command -v hipcc` rc 1 - no CUDA/HIP compiler on this box's PATH
  (scratch/rv8-toolchain-probe.log; corroborates deviation 1's premise a fifth time).
- No compiler or toolkit inside the worktree: a worktree-wide search for `nvcc*` / `hipcc*` (excluding .git/
  and scratch/) returns nothing; the only `cuda*` directories in the tree are source directories
  (`src/kernels/cuda`, `engines/qfn/src/kernels/cuda`, `engines/qfn/tests/cuda`) with no `bin/` anywhere;
  `third_party/` carries only beellama.cpp, exllamav3, ggml and `wheels/` - nine `py3-none-any` pure-Python
  wheels, no toolkit.
- The only toolkit path the tree names (`/usr/local/cuda-13.1/bin/nvcc`, REPORT item 1) is outside the
  worktree; invoking it would read paths outside the worktree, which this run's instruction forbids (the one
  allowed outside-path exception is the venv Python interpreter - not a compiler).
- A waiver is the manager's to grant in writing, not the coder's to self-issue; the review requires "the
  manager running REPORT item 1's command or waiving it in writing", and notes neither has happened in the
  tree.
- The check's result is not something this run can produce honestly; the disclosed stand-in is the worktree-side
  stub `-fsyntax-only -Werror` check, re-run below (rc 0 all four).

What was done instead - the maximum the worktree allows:

- Re-ran the disclosed stand-in: stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of
  `tools/bench/comm_bench/comm_bench.cpp`, all four configurations rc 0 with empty logs - CUDA+NCCL (the
  configuration that compiles the N1 path), HIP+RCCL, CUDA-only, HIP-only. Stub toolkit headers under
  `scratch/{cuda,hip,nccl}_stub` (compile-only, never linked or run). Logs: scratch/rv8-stub-cuda-nccl.log,
  scratch/rv8-stub-hip-nccl.log, scratch/rv8-stub-cuda.log, scratch/rv8-stub-hip.log (all 0 bytes = no
  warning, no error).
- Re-ran the other half of the plan's item 10: `tools/check_hip_compat.py` rc 0 (scratch/rv8-hip-compat.log;
  the `<string>:1` SyntaxWarning is pre-existing and the script is untouched by this branch).
- Re-ran the plan's CPU test module and the ctest entries (below): `comm_bench_fake_test` "557 checks OK" rc 0,
  `ctest -R comm_bench` 2/2 passed (17.63 s).
- The exact command for the manager is REPORT-p9-comm-bench.md "GPU work owed to the manager" item 1, quoted
  below under "GPU work owed to the manager". Until the manager runs it (or waives it in writing), the stub
  check above remains the disclosed stand-in.

## The findings - none new; the prior ones stand fixed, nothing owed

### No new finding

The review's findings section reads "None new" - a close re-read of the whole diff found nothing of any
severity, and the review states the diff is otherwise merge-quality. There is nothing new to fix.

### N1 (the re-review's prior high finding) - fixed before this round (e9efc04647), re-verified by the review, presence re-checked here

Re-checked in this run that the fix is present at HEAD: the two keep-alive vectors are heap-allocated with
`new` and never deleted - `auto* leaked_groups = new std::vector<std::unique_ptr<NcclGroup>>();` and the same
for `leaked_backends` (bench_core.hpp:732-733) - the pushes go through the dereferenced pointers
(bench_core.hpp:775-776), the comment at bench_core.hpp:722-731 states the process-lifetime contract, and the
review re-verified the whole contract again this round (the detached-worker paths 345-357 / 363-371, the cleanup
at 472-480, the bounded leak). No code change: the review found the fix complete and correct, and the O10 edge
it notes is inherent to NCCL having no abort and is safe under the keep-alive (the review: "no bench-side fix
available").

### F1-F4 - stand fixed (re-verified by the review), nothing owed

The review re-verified all four fixed: F1+F2's failure paths no longer free the group under its detached
workers and no longer join them unbounded (join_bounded at 60 s, bench_core.hpp:422-437); F3's row serializer
escapes every string field (568-604) - re-run here myself: the reproducer `--fake --iters 2 --warmup 1
--fake-cards 2 --size 'a"b=1024' --json` round-trips through python's `json.load` with the `a"b` ID intact
(36 results; scratch/rv8-f3.json, scratch/rv8-f3-run.log); F4's qfn-handoff chunk citation is verbatim at
generate.cpp:4161/4175. All 13 cited engine file:lines were re-checked line-exact by the review. Nothing in
this round's runs contradicts that; no code change.

## The nits - none listed, nothing owed

The review lists no nits: its findings section is "None new", and its two new items (O12, O13) are filed under
"Observations (not findings)" and left by the reviewer's own judgement ("both left (my judgement, per the
cheap-nit bar the FIX-REPORT applies to observations - neither blocks, neither changes the verdict)"). The
instruction's "the nits that are cheap" therefore reaches nothing this round; the observations below were each
read against that instruction anyway.

## The observations (O1-O13) - read against the "cheap nits" instruction; none is a nit to fix; none changed

O1-O11 were adjudicated in the prior FIX-REPORTs (ad1d66fb32, 7348e4d2cf) and re-confirmed unchanged by this
review (O1 the `pick` column's disclosed placeholder, O2 the disclosed addressing difference, O3 the tested CLI
refusals, O4 the pre-existing trace.py/SPEC absence, O5 the clean feature-OFF state, O6 the disclosed git-config
read, O7 the clean locks/stdout state, O8 the engine-linked row, O9 the never-executed NCCL failure paths, O10
the inherent timeout-path edge, O11 the harmless early-return leak the review calls "not worth a code change");
each was left there with a stated reason, and the review accepts each. The two new ones, answered here:

- O12 (`json_escape`, bench_core.hpp:534-548, escapes `"` `\` and `\n` only - a `--size` ID carrying another
  JSON control character, e.g. `\r`, writes JSON python's `json.load` rejects while the bench exits 0):
  **left, not fixed.** Reasons: the review itself left it under the cheap-nit bar ("neither is a finding and
  neither changes the verdict"); the input is pathological (the manager's IDs are plain ASCII, `hy4-tp=<bytes>`;
  the review verified the F3 class - quotes/backslashes, the realistic input - is fixed and pinned at
  fake_test.cpp:263-290, re-run here); the failure is loud at the consumer, not silent corruption; and the
  review's verdict is that the diff "needs no further change from the coder" - editing code now would invalidate
  the review's fresh re-verification at this HEAD and cost another review round for a non-defect. The fix, if
  the manager wants it in a later round, is small: escape every control character < 0x20 in `json_escape`
  (`\r`, `\t`, `\b`, `\f` named, the rest as `\u00XX`).
- O13 (`parse_long`, comm_bench.cpp:48-56, accepts a `long` and the CLI casts it to `int` at comm_bench.cpp:83-89
  - a value beyond int range wraps; the review verified `--iters 2147483648` aborts on an uncaught
  `std::length_error`): **left, not fixed.** Same reasons, stronger: the input is self-inflicted absurdity on a
  bench tool (the plan's runs never pass it - the ctest entry uses `--iters 5`, the defaults are 200/20); the
  failure is a loud abort, not silent corruption; the review left it under the cheap-nit bar; and the same
  diff-churn cost applies. The fix, if wanted later, is a range check against `INT_MAX`/`INT_MIN` where
  `parse_long`'s result is cast.

## Verifications run here (CPU-only, one at a time)

| What | Result |
|---|---|
| `command -v nvcc` / `command -v hipcc` | rc 1 / rc 1 - no compiler on this box's PATH (scratch/rv8-toolchain-probe.log; corroborates deviation 1's premise a fifth time) |
| Worktree search for a compiler/toolkit (`nvcc*`, `hipcc*` excluding .git/ and scratch/; `cuda*` dirs; `bin/` under them; `third_party/` + `third_party/wheels/` listing) | nothing - no CUDA/HIP toolkit inside the worktree; the cuda* dirs are source-only; the wheels are pure-Python |
| Stub `-fsyntax-only -std=c++20 -Wall -Wextra -Werror` of comm_bench.cpp, four configurations (CUDA+NCCL - the N1 path - HIP+RCCL, CUDA-only, HIP-only; stub headers under scratch/, compile-only, never linked or run) | rc 0 all four, logs all 0 bytes (scratch/rv8-stub-*.log) |
| `cmake --build scratch/build --target comm_bench_fake_test` | rc 0, target already built - the tree is current with HEAD, nothing to rebuild (scratch/rv8-build.log) |
| `comm_bench_fake_test` - the plan's CPU test module (Release, all toolkit flags OFF) | "557 checks OK", rc 0 (scratch/rv8-fake-test.log) |
| `ctest -R comm_bench` (the test + the `comm_bench --fake` entry) | 2/2 passed, 17.63 s (scratch/rv8-ctest.log) |
| `tools/check_hip_compat.py` | rc 0 (scratch/rv8-hip-compat.log; the SyntaxWarning is pre-existing, the script untouched by this branch) |
| F3 reproducer: `--fake --iters 2 --warmup 1 --fake-cards 2 --size 'a"b=1024' --json` + python `json.load` | rc 0, the size ID `a"b` intact, 36 results (scratch/rv8-f3.json, scratch/rv8-f3-run.log) - F3 verified fixed |
| N1 fix presence at HEAD | bench_core.hpp:732-733 (heap-allocated, never-deleted keep-alive vectors), 775-776 (pushes through the pointers), comment 722-731 - present, matching the review's description |
| Generated-file check | `serve/qfn_engine.py` / `engines/qfn/serve/server.py` / `tools/saguaro/extract_qfn_engine.py`: 0-line diff vs base 531dda67a9 - no generated file changed, no extractor run owed |
| Diff scope | name-only vs base 531dda67a9: CMakeLists.txt, spec.lock, the reports, 4 files under tools/bench/comm_bench/ - matches the review's listing; working tree clean before this report |
| Commit hygiene | 17 commits since the base, no Co-Authored-By / Claude-Session / Assisted-by trailers (git trailers grep clean) |

Not run, per this run's constraints: any GPU binary, the engine, `nvidia-smi`, the real toolkit's compile (the
manager's), the full-tree build and full ctest (only the plan's named module, per the brief). The review's own
fresh re-runs at this HEAD (trace.py --check rc 2 - pre-existing O4; the CLI refusals rc 2; `--list-sizes` at
both dims; the one-card no-op) stand and were not duplicated.

## GPU work owed to the manager (listed per the brief; none of it run here)

1. **The CUDA 13.1 sm_75 compile check** - the standing and only FIX-FIRST item; run REPORT item 1's command,
   or waive it in writing. Unchanged by anything in this round (no code changed):
   ```
   printf '#include "bench_core.hpp"\nint main() { return 0; }\n' > scratch/cb_cuda_check.cpp
   /usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -std=c++20 -DSAGUARO_EXEC_CUDA \
       -I runtime/exec/include -I tools/bench/comm_bench \
       -Xcompiler -Wall,-Wextra -c scratch/cb_cuda_check.cpp -o scratch/cb_cuda_check.o
   ```
   (with NCCL, add `-DSAGUARO_EXEC_NCCL -I <nccl's include dir>` - the N1 path compiles under that flag, as
   the stub CUDA+NCCL configuration above demonstrated with the host compiler.)
2. **mangonel (4 x T4), NCCL on** - REPORT item 2. The sequencing gate is cleared: N1 is fixed (e9efc04647)
   and the stub configurations re-run rc 0. This build is where the failure paths first really compile and run
   (O9); a pair NCCL will not form on a 4 x T4 box is the expected scenario, and the keep-alive holds for it
   (O10 for the run's awareness). Exact command in REPORT-p9-comm-bench.md item 2.
3. **mortar (single card, HIP no-op)** - REPORT item 3. No NCCL flag, so the N1 path is not compiled there;
   the one-card no-op is tested on the CPU flow (test_one_card_noop). Exact command in REPORT-p9-comm-bench.md
   item 3.
4. **Paul (P40 + 1080 host bounce)** - REPORT item 4. No NCCL flag; the N1 path not compiled. Exact command in
   REPORT-p9-comm-bench.md item 4.
5. **The pack-derived sizes** - REPORT item 5. F3 is fixed and re-verified, so IDs may carry `"` and `\`
   safely; add them with `--size hy4-tp=<bytes>` and the like on every run above (O12: keep the IDs to
   printable ASCII - a control character in one writes JSON python will reject).

## Commits

| Commit | What |
|---|---|
| (this one) | FIX-REPORT.md - re-review 4's finding-by-finding record. No code commit: the sole FIX-FIRST item (the plan's required CUDA 13.1 sm_75 compile check) cannot be closed from inside this worktree - nvcc/hipcc absent (rc 1, a fifth re-verification), no toolkit inside, outside-worktree invocation forbidden - and the review itself routes it to the manager to run or waive; the review lists no nits and its two new observations (O12, O13) are "not findings" the reviewer left under the cheap-nit bar, so nothing else is owed by the coder |

No test was weakened or changed; no existing behaviour changed; no code was edited this round. The PLAT-3 pin
(spec.lock:114) and fake_test.cpp:1's `@rule` tag are untouched. The diff against the reviewed base is
unchanged from 0c935462a8 apart from this report: no engine, no runtime code, no generated file - no extractor
run owed.

## Compliance

FIX-REPORT.md is the only file written and committed; no code edited; no GPU, no engine, no `nvidia-smi`; no
path outside the worktree read, listed or written; relative paths only; scratch under `scratch/`; the plan's
test module run one at a time; no sub-agents; no questions asked; no `cd ..`, no `git stash`, no `git add -A`;
no attribution lines. `serve/qfn_engine.py`, `engines/qfn/serve/server.py` and
`tools/saguaro/extract_qfn_engine.py` are untouched (0-line diff).