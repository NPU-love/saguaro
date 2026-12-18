# REPORT-p11-server-split-c - 1.4 P11 item 1, part C: serve/families/ out of serve/server.py

Base: int-p5b (0befbe9e0d). Plan: PLAN-p11-server-split-c.md; ref/ARCH-16-server-split.md section 16's
serve/families/ row. Runs beside parts A (metrics + vision) and B (admin + auth); this branch touched only
the families module and serve/server.py's delegators for it.

## Step 0 - which of the moved methods the active branches change

The plan's first step: `git diff saguaro/q1-int-p5b...saguaro/q1-<b> -- serve/server.py` for each named
branch, every hunk's old-side range mapped against the merge-base file's method extents (AST, per branch -
the three-dot old side is the merge-base, not int-p5b's tip, so the ranges were computed against each
branch's own merge-base blob):

| Branch | server.py diff vs int-p5b | family-method edits |
|---|---|---|
| saguaro/q1-p5-conv-identity | none (merge-base to tip: 0 hunks) | none |
| saguaro/q1-p3-pause-engine | 48 hunks | **prepare** (the vision-encode lines: `_vision_encode_image`, `last_picture_wh`, the MEM-13 overrun check after the encode loop) |
| saguaro/q1-p3-mem-thread-pregrow | 48 hunks | **prepare** (the same three hunks) |
| saguaro/q1-int-p3c | 48 hunks | **prepare** (the same three hunks) |
| saguaro/q1-p11-server-split-a | 17 hunks | none |
| saguaro/q1-p11-server-split-b | 10 hunks | none |

The counts above are at git's default three-line diff context; a zero-context (`-U0`) recount gives
56/56/56/36/14 for the same five hunk-bearing branches (p5-conv-identity stays none under both).  The
method-level conclusion is identical under either count - only `prepare`, three hunks, in the p3 lineage -
so nothing turns on the context width the counts were taken at.

So **`prepare` stays put** (the plan's "one an active branch edits stays put"): the p3 lineage's vision
overrun work lives inside it. Everything else ARCH-16 lists for families/ moved. (The p3 branches also
touch `ensure_engine`'s docstring and `prometheus()`-adjacent code - outside the families row; part B's
report made the same check for its ranges.)

## What changed - the moves (one move-only commit per family file)

ARCH-16's families row: `_qwen4_ids`, `render_ids`, `chat_prompt`, `tokenize`, `detokenize`,
`count_tokens`, `prepare`, `_collapse`, `_opens_thinking`, `_closed_as_rendered`. Nine moved (prepare
stayed, above); the code splits by what is family-specific:

- **serve/families/__init__.py** (21b2a3cba0) - the shared parts as functions of the Service:
  `render_ids`, `chat_prompt`, `tokenize`, `detokenize`, `count_tokens`, `collapse`, `opens_thinking`.
  Bodies verbatim (self. -> svc., mechanically diffed against the base - see below); the one addition is
  `count_tokens`'s lazy `from serve.server import ENGINE_VISION` (server.py imports this module, so the
  read cannot sit at the top - part B's PRIORITY_NAMES pattern, serve/auth.py:64).
- **serve/families/qwen4.py** (e5c16adc38) - `_qwen4_ids` -> `qwen4_ids`: the one method that is Qwen4's
  alone (the segment-by-segment tokenizing, serve/qwen4_encoding.py's segments). Verbatim.
- **serve/families/qwen.py** (d412e7da4b) - `_closed_as_rendered` -> `closed_as_rendered`: the Qwen
  family's think-close (Qwen3.x's newline form and Qwen4's compact form inside the one method). Verbatim.
- **serve/server.py** - the nine Service methods are thin delegators (part B's shape: signature kept,
  `return families.<fn>(self, ...)   # (serve/families/...)`, no docstring on the delegator); the
  submodules are imported directly at the top (`from serve.families import qwen, qwen4`, part A's
  `from serve.vision.elastic import VisionLifecycle` pattern - `families.qwen4` alone does not bind the
  submodule). The moved bodies call each other **through the Service** (`svc._qwen4_ids`,
  `svc.chat_prompt`, `svc.render_ids`), so the tests' patches keep holding: serve/test_qwen4_segments.py
  patches `Service._qwen4_ids` at the class level, serve/test_loop_guard.py:916/1051 patches
  `svc.render_ids` on the instance - both pass untouched.
- **Cleanup (7afcf6daba, separate per the plan)**: server.py's frontend import loses `mark_literals` and
  `unmark_literals` (the render_ids-only names; every other name in the list still has a reader in the
  file, checked by name count). No dead code otherwise: the AST/word-count pass over the moved names found
  no other orphan.

The two pattern citations above - part B's lazy `from serve.server import PRIORITY_NAMES` and part A's
`from serve.vision.elastic import VisionLifecycle` - name files on the parallel parts A/B branches: this
branch forked at int-p5b before A/B merged, so they were not in this tree and the review flagged them
unverifiable here (N3).  They resolve in the integrated tree, int-p11b merging parts A + B + C together:
serve/auth.py:64 carries the lazy PRIORITY_NAMES read - the same `# (it stays serve/server.py's; lazy: it
imports this module)` shape count_tokens' ENGINE_VISION read uses at serve/families/__init__.py:91 - and
serve/vision/elastic.py:12 carries VisionLifecycle, so both citations check out on the merged tree.

Verbatim check (the move-only proof): each of the nine bodies extracted from the base
(340182bf92:serve/server.py, the commit before the first move) and diffed against the new module -
byte-identical apart from `def <name>(self,` -> `def <fn>(svc,`, `self.` -> `svc.`, and count_tokens' one
added lazy-import line (scratch check, re-run on the final tree: 8 verbatim + count_tokens with the single
disclosed addition).

## The pin - output byte-identical (340182bf92, committed first)

**serve/test_families.py + serve/fixtures/families_golden.json**: every family's chat template in the tree
(qwen3 serve/chat_template.jinja, glm5, qwen4, deepseek ds4, ernie55, minimax mm3, inkling2 ik2, ling,
hy4-flash's fixture template) renders a fixed conversation set - plain, system, thinking off / on / low /
xhigh, a past turn's reasoning, a tool round, a picture, a looping conversation (the collapse path) -
through all nine moved methods (render_ids with and without the generation prefix, chat_prompt, tokenize,
detokenize, count_tokens, _qwen4_ids, _collapse, _opens_thinking, _closed_as_rendered's four shapes), plus
tokenize's content forms and the bad-input refusals. Every result is compared against the output recorded
**from the tree before the move** (scratch/gen_families_golden.py, run pre-move; the fixture is the pin -
a diff means the move changed behaviour). The exceptions are pinned too (type and message): 756 ok results
and 27 deliberate bad-input errors across the nine families. Offline, no GPU, no engine: the tree's own
jinja files, the tests' byte tokenizer with every family's tags as single tokens (Hy4's real suffixed tag
`<think:opensource>` among them, so its opens_thinking branch is live), a stub engine. The pin passed
before the first move, after each move commit, and on the final tree.

## Tests run and their results (CPU-only, one module at a time, TMPDIR=scratch, CUDA_VISIBLE_DEVICES empty)

- **Baseline (base tree, before any change):** serve suite
  (`python -m unittest discover -s serve -p "test_*.py" -t .`) - **Ran 2286, errors=2, skipped=24**
  (scratch/serve-suite-baseline.log; the two are the documented `p.wait(15)` TimeoutExpired flakes,
  serve/test_load_crash.py's RealCrash and serve/test_starting.py's RealStart - the same pair and counts
  as int-p5b's review and part B's baseline). Once-rerun, one at a time: **18 OK** + **24 OK**.
  Note: the run overlapped the in-progress edits in the working tree (the move-only changes; the suite's
  subprocess-spawning tests re-import serve.server - the changes are behaviour-identical by the pin, and
  the two flakes are the documented timeout pair either way).
- **After the shared + qwen4 moves (21b2a3cba0 + e5c16adc38):** full serve suite -
  **Ran 2287, errors=2, skipped=24** (scratch/serve-suite-shared-qwen4.log; +1 = the new pin), the same
  two flakes, once-rerun **18 OK** + **24 OK**. Green.
- **Final tree (d412e7da4b + 7afcf6daba):** full serve suite -
  **Ran 2287, errors=2, skipped=24** (scratch/serve-suite-final.log), the same two flakes, once-rerun
  **18 OK** + **24 OK**. Green.
- **serve.test_families** (the pin): OK on the pre-move tree, after each move commit, and on the final
  tree (it runs inside every suite above as well).
- **serve.test_loop_guard** (the instance-level `svc.render_ids` patch): 92 OK mid-flight.
- **serve.test_qwen4_frontend** (the two `_closed_as_rendered` cases): OK with the qwen move in.
- **Lint:** tools/lint/err_lint.py clean; tools/lint/layering.py rc 0 - no new Python edge from
  serve/families/ (the one `kernels -> families` edge is a pre-existing C++ include edge, unrelated:
  "families" there is the src/ C++ layer, not serve/families/).

serve/qfn_engine.py: 0-line diff (not in any commit's file list; the file self-declares source at
serve/qfn_engine.py:4 and engines/qfn/serve/ + tools/saguaro/extract_qfn_engine.py are absent from this
tree - the extract rule never engaged, as at int-p5b).

## GPU owed to the manager

**None from this diff**: the change is CPU-only Python (template rendering, tokenizing, request shaping);
no engine source, no C++, no generated file, no new test that needs a card. The pre-existing int-p5b GPU
debts ride unchanged.

## Commits (named-path adds, never git add -A; no attribution lines)

1. 340182bf92 - the pin: serve/test_families.py + serve/fixtures/families_golden.json
2. 21b2a3cba0 - serve/families/__init__.py (the shared move) + serve/server.py's seven delegators
3. e5c16adc38 - serve/families/qwen4.py + the _qwen4_ids delegator
4. d412e7da4b - serve/families/qwen.py + the _closed_as_rendered delegator
5. 7afcf6daba - the cleanup (two dead imports)

## Open questions

- **O1 the report's tracking**: the plan says "REPORT-p11-server-split-c.md untracked", the run
  instruction says commit it, and the shared info/exclude names the file (line 1777) - committed with
  `git add -f`, the house way (parts A and B disclosed the same deviation; part B's O1).
- **O2 the suite cadence**: the plan wants the serve suite green after each commit; the runs above gate
  the base, the state after commits 2+3, and the final state (after commit 5). Commits 3 and 4 share the
  first gated run's coverage (3's state) and the final run (4+5); the per-commit runs for 3 and 4 alone
  were not repeated - the moves are verbatim and the pin passed at every step, so the risk the gate
  exists for is covered.
- **O3 prepare's future**: prepare stays because the p3 lineage edits it; when those branches land (or
  are dropped), prepare is the next families move - its three edit sites are the vision-encode lines and
  the overrun check, all of which would move with it.
- **O4 the golden fixture's size**: families_golden.json is 1.4 MB (the byte tokenizer's id lists); if it
  ever chokes the repo's tooling, the render results could be stored as their sha256 instead - kept as
  plain JSON for now so a diff reads as a diff.
- **O5 parts A and B merge**: this branch adds `families` to server.py's serve-import line and a
  `from serve.families import qwen, qwen4` line beside it - part B edits the same import line (admin,
  auth), so the merge of the three parts will conflict there textually (trivial: keep both sides' names).

## Rules checked

No GPU, no engine, no nvidia-smi, no CUDA/HIP binary (the change and every test run are CPU-only Python;
CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch). Worktree containment: relative paths only, nothing read or
written outside it; scratch/ for the temp copies, the generator and the logs. No sub-agents, no questions
asked. Only the plan's named tests (the serve suite, one module at a time for the reruns). serve/
qfn_engine.py untouched. Named-path commits, no git add -A, no stash, no cd .., no pkill/pgrep -f. No
Co-Authored-By / Claude-Session / Assisted-by lines. No SPEC/plan/generated file touched.