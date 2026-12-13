# REPORT-turn3-reasoning-prefix

**Plan:** `PLAN-turn3-reasoning-prefix.md` (base `saguaro/q1-rel-137`, v1.3.7-rc10 lineage). 1.3.8, code-only, host q4.
**Branch:** `saguaro/q1-turn3-reasoning-prefix`.  **Commits:** `d450db11df` (step 1, the reproduction test), `efa3d86211` (step 2, the fix + its pin).

## The failure

Mac 12-13 (rc9): a conversation's 3rd turn re-reads from 0. The server renders turn 1's reasoning into turn 2's
prompt, but not into turn 3's, so turn 3's prompt diverges from the conversation the engine saved right where
turn 1's reply opens - below the only checkpoint the turn save keeps - and the whole prompt is read again. Same in
1.3.6 (not a regression).

## Cause

Three pieces, each as designed, meeting badly (all confirmed by reading, reproduced by the step-1 test):

- **The template drops the earlier reasoning.** `tools/qwen4/chat_template.jinja` (and `serve/qwen4_encoding.py`'s
  `normalize_messages`) keep `reasoning_content` only on and after the last user turn (`preserve_thinking` defaults
  true, but it only ever protects the LAST user turn's reasoning, and an agent client - opencode's shape - carries
  the replies back without it anyway). So turn 2's prompt carries turn 1's reasoning, and turn 3's does not.
- **The splice puts the engine's own tokens back only while the boundary holds.** `serve/qfn_engine.py`'s
  `TurnReuse` (KEEP = 8) remembers each answered turn; `serve/server.py`'s `prepare()` splices the engine's tokens
  (t1's prompt + its generated reasoning+answer) back where the client's spelling was. At t2 the record's history
  boundary sits before the carried-back reply, so the checks pass. At t3 the boundary extends THROUGH t1's
  engine-written reply, and the check `prompt[:hist] != ids[:hist]` compares the client's re-rendered t1 reply (no
  reasoning) against the engine's own tokens for it - "the history moved" - so t3 falls back to the rendered
  prompt. The rendered t3 prompt diverges from the saved conversation (ids2+gen2) at 156 tokens in the reproduction:
  the end of t1's prompt (144) plus the generation prompt's opening (the template's `<think>`) - exactly where
  t1's reply opens.
- **The only checkpoint kept sits below the divergence.** The turn checkpoint is the prompt's last `<|im_start|>`
  (`admit_turn_cut`, `engines/qfn/include/strata/program/batch_read.hpp:136`) - the end of that turn's prompt,
  before the reply/reasoning opens - and the turn save writes only the deepest (`deepest_checkpoint_only`,
  `engines/qfn/src/core/session_dir.cpp:529`/`:675`). The GDN recurrence cannot be rewound, only restored
  (`conversation_cache.hpp`). With both grid knobs off (the defaults: `SAGUARO_SLOT_GRID` 0, `SAGUARO_CKPT_SPREAD`
  0), `slot_grid_settle` dropped ALL old checkpoints at every admission (`ok` was gated on the knobs), so at t3 the
  slot held only t2's end-of-prompt checkpoint (253 in the reproduction) - below the divergence (156), not a prefix
  of t3's prompt - and the read started at 0. The t1 checkpoint (end of t1's prompt, 144) IS still a prefix of t3's
  prompt; it was simply gone.

## What changed

**Step 2 (`efa3d86211`), the fix - engine-side, the cheapest correct way the plan names:**

- `engines/qfn/include/strata/program/slot_grid.hpp`: new pure helper `slot_grid_settle_off(lens, fresh_from)` -
  the keep set of a settle with both knobs off: the fresh checkpoints plus the single deepest old candidate that
  the caller's token check passed (its ids a prefix of the new prompt, at or below the admission's resume, no
  images, complete stage parts).
- `engines/qfn/src/program/generate.cpp` `slot_grid_settle` (~20341): the old-checkpoint token condition is now
  computed regardless of the knobs; the keep set is three-way - `spread_keep` / `slot_grid_keep` exactly as before
  with the knobs on (byte-identical: the old gate `(ckpt_spread > 0 || slot_grid_buckets >= 2)` was true there, so
  `ok` and the thinning are unchanged), and `slot_grid_settle_off` with both off. The rest still go back to the
  checkpoint pool. All three settle callers gain consistently: the two admission paths (21636 reader thread,
  22478) and `keep_stopped_read` (20412).

With the fix, at t2's admission the slot keeps t1's end-of-prompt checkpoint beside the new ones; at t3's
admission `adm_prepare` matches it (`pre(ck1)`), the read resumes at its end (only the tokens after t1's prompt
boundary are read), and the GDN state is restored at a position where t3's prompt tokens match exactly - so the
read computes identically to one from 0. **Same tokens out**: what the model sees is byte-identical; only the
re-read length changes.

**Rejected, per the plan's own constraint:** "render consistently" (force the previous turns' reasoning back into
the rendered prompt, or relax the splice to compare only up to the record's boundary). Both would put tokens the
client did not send into the prompt - changing what the model sees - and the template does not say so
(`preserve_thinking` protects only the last user turn's reasoning). The plan: "do NOT change what the model sees
vs today unless the template itself says so." The checkpoint fix preserves the input exactly.

**The session file / folder-index side is deliberately NOT extended** (disclosed below): a fresh slot after a
restart or a disk park still re-reads from 0 at t3, because the file holds only the deepest checkpoint and
`SessionPeek`'s fast match sees `live` + the file's deepest only (`session_dir.cpp:851-856`). Writing an earlier
point into the file would cost ~118 MB NVMe per conversation that the fast match could not see. The RAM-park path
IS covered: `ConversationCache` scans all checkpoints, and the parked copy now carries the kept point.

## Tests + results (off-card, one module at a time)

- `serve/test_turn3_reasoning_prefix.py` (step 1, **new**): **1 test OK** -
  `/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_turn3_reasoning_prefix -v`. The 3-turn reproduction
  through the real `Service.prepare()`, `TurnReuse` and the Qwen4 template: t2's splice hits ("the engine wrote",
  `ids2[:len(ids1)+len(gen1)] == ids1+gen1`), t3's falls back exactly once ("the history moved"), the divergence
  sits at 156 (past t1's checkpoint at 144, far below t2's at 253), the t1 checkpoint is still a prefix of t3's
  prompt and the t2 one is not; before the fix no checkpoint the slot holds is a prefix (the full re-read), after
  the fix the deepest held prefix ends at t1's prompt. CPU only: byte tokenizer + stub engine, as in
  `test_qfn_turn_reuse.py`.
- `slot_grid_test` (step 2, **+6 checks, 31 total**): **OK** -
  `g++ -std=c++17 -I engines/qfn/include -o scratch/slot_grid_test engines/qfn/src/program/slot_grid_test.cpp`.
  Pins the rule: the 3-turn case (`{144, 253}` with 1 old keeps both), the deepest-old choice among several,
  fresh-only / old-only / empty / equal-length ties. Registered in the CPU-only ctest block
  (`engines/qfn/CMakeLists.txt:1912-1914`), so the manager's CPU configure runs it.
- `generate.cpp` **syntax-check clean**: `g++ -fsyntax-only -std=c++20` with the CUDA 13.1 headers
  (`/usr/local/cuda-13.1/include`) and the tree's includes, `-DSTRATA_VERSION='"1.3.7-rc1"'
  -DSAGUARO_Q6K_EXPERTS=1 -DSAGUARO_HAVE_DFLASH2=1` - zero diagnostics, rc 0 (the house precedent's shape; the
  build's fetched ggml headers were not needed).

No GPU touched: no engine build or run, no CUDA/HIP test binary, no `nvidia-smi`.

## Cost of the extra point

- **RAM: +1 checkpoint (~118 MB, Qwen4 geometry - `slot_grid.hpp:18`, `conversation_file.hpp:203`) per active or
  parked slot conversation**, bounded: exactly one old point (the deepest the prompt still starts with), held from
  its turn's admission until the next admission where it stops being a prefix (then it goes back to the pool). It
  was already in memory at the moment of the decision - the fix keeps it instead of returning it to the pool - so
  the delta is the hold, not a new allocation. A slot whose conversation is compacted (the client drops the old
  messages) loses the point at the next admission like any other checkpoint: no leak.
- **NVMe: none.** The turn saves are untouched (`deepest_checkpoint_only` still writes one checkpoint per turn
  save; `deepest_pick` picks by depth, so the extra in-RAM point is never written).

## Card check (manager, GPU)

**3-turn conversation, t3 reuse before/after** - opencode shape (the client carries each reply back with no
`reasoning_content`), both knobs at defaults, on a batch slot:

1. t1, t2, t3 in one conversation. Expected at t3's admission:
   - **before the fix:** the RHB line (`generate.cpp:20315`) shows `reused=` at or near 0 (only the system-prompt
     checkpoint matches) and the read covers the whole prompt; the serve-side line `prompt N tokens = X reused +
     Y read` (`generate.cpp:28635`) shows `Y` near `N`; first-token latency at the full re-read.
   - **after the fix:** `reused=` at the end of t1's prompt (the kept point), the read covers only the tokens
     after it; `X` near t1's prompt end, `Y` the remainder; first-token latency down accordingly.
2. **Same tokens out:** t3's completion byte-identical before and after the fix (greedy decode).
3. Optionally the park variant: park the conversation between t2 and t3 (RAM), re-admit at t3 - the same resume
   (the parked copy carries the kept point; `ConversationCache` scans all checkpoints).

The engine build (nvcc, the .cu kernels, the link) was not run off-card; the card box must compile `generate.cpp`
(syntax-check clean here) and run `ctest -R slot_grid_test` (CPU-only block, green off-card).

## Open questions

- **The session file / folder-index side** (a fresh slot after a restart or a disk park still re-reads from 0 at
  t3): extending the fix there needs the earlier point visible to `SessionPeek`'s fast match (a file-format /
  index change) and costs ~118 MB NVMe per conversation - a separate plan if the disk-park path proves to matter
  in practice; the live-slot and RAM-park paths - the reported scenario - are covered.
- **The t3 splice miss remains** ("the history moved"): the engine still sees the client-rendered prompt without
  t1's reasoning - that is the input the client sent, and the fix does not change it. The hit/miss pattern at t4+
  is unchanged by this fix.
- **Stability across turns:** at each admission the slot keeps the deepest checkpoint the new prompt still starts
  with - t3's end-of-prompt point when the rendered prefix is stable, else t1's - so the re-read never grows worse
  than from 0, and a compaction correctly invalidates the kept point (the token check fails, the read restarts as
  today).
- `serve/qfn_engine.py` was not touched (no re-extraction owed; the fix is engine-side only).

## Notes

Off-card only. Stayed inside the worktree; scratch files (the repro's first copy, the compiled test) under
`scratch/`. Relative paths only; no `cd`, no `git stash`, no `git add -A`. The PLAN was not committed (it is
excluded by the shared `info/exclude`, as stated); this REPORT is the only file committed beyond the two code
commits, force-added past the shared `info/exclude` (`REPORT-*.md`) the house way. No GPU touched; no sub-agents;
no questions asked.