# FIX-REPORT.md - the fix pass over REVIEW-RESULT.md (port-spec-pipe, issue #17)

Every FIX-FIRST finding and every nit of REVIEW-RESULT.md, each fixed finding its own commit on top
of 77ecc57419 (the review). Working tree clean after the last commit; nothing else touched. No GPU,
no engine run, no nvidia-smi load - the build and every card item stay owed to the manager (listed at
the end). Relative paths only; no sub-agents; no questions asked; no attribution lines.

## The commits

| commit | finding | what changed |
|---|---|---|
| 9f511b5a46 | 1 (FIX-FIRST) | spec_pipe_exact.py: the cardrun. prefix dropped; a test pin added |
| 76de076471 | 2 (FIX-FIRST) | generate.cpp: three one-line spec_pipe gates on the stage-timing diagnostics |
| f1e873717e | 3 | generate.cpp: the verdict's rollback else-branch guarded on N.inflight |
| 58b8272ed8 | 4 | verify.cpp: the three spec buffers freed in ~Verifier; the alloc guard split per pointer |
| 724c976be3 | 6 | spec_pipe_exact.py: ACTIVE-but-no-summary now FAILS; docstring updated |
| 55cd1a1597 | 7 | generate.cpp: the dead sp_no_draft declaration dropped |

Nits 5 and 8 carry no commit - see their entries for why not.

## Finding by finding

### 1. FIX-FIRST - cardrun.max_context_of does not exist - FIXED (9f511b5a46)

The review's one-word fix, taken: tools/card_tests/spec_pipe_exact.py:144 now calls the tool's OWN
`max_context_of` (defined at :78) - the `cardrun.` prefix is gone, so `run_arm` no longer raises
AttributeError on both arms of every config and the plan's step-2 card check can run. The review also
named WHY the CPU test missed it (CardCheckShape only py_compiles and regex-pins; run_arm never
executes), so the commit closes that blind spot with a source-shape pin in
tools/test_spec_pipe_rollback.py (CardCheckShape.test_the_tool_calls_its_own_max_context_of): the
tool's source must not contain `cardrun.max_context_of`, must contain `mc = max_context_of(`, and the
imported tool module's `max_context_of` must be callable. A re-introduction of the prefix fails here,
off-card.

### 2. FIX-FIRST - the feature-off path was not byte-identical - FIXED (76de076471)

The review's own fix, all three lines, gated on the same `spec_pipe` const bool the surrounding spec
branches read (in scope at every site - :18722, :18927, :19471 read it the same way):

- generate.cpp:19331 the stage-loop accumulator block: `if (k < 2)` -> `if (spec_pipe && k < 2)`
  (st_ms/st_n are no longer accumulated when off);
- generate.cpp:19665 the st_t0 stamp at launch: `if (k < 2)` -> `if (spec_pipe && k < 2)`;
- generate.cpp:19699 the batch-idle summary's `for (int k = 0; k < 2; ++k)` loop (the two
  "saguaro batch: stage %d by rows:..." stderr lines and the counter reset): now
  `if (spec_pipe) for (...)`.

With SAGUARO_SPEC_PIPE off (the default) nothing is stamped, accumulated or printed: the off arm's
logs lose the two ungated lines per batch-idle summary (and the always-empty k=1 line on a one-GPU
config) and land back on the pre-port stderr shape - the brief's byte-identical off-path criterion is
met, and the review's watch item "the two lines will appear on the OFF arm" is resolved (they cannot).
Deviation 4 of REPORT-port-spec-pipe.md is hereby closed by the gate, not accepted by inheritance.
Conditions only: no braces added or removed, #if/#endif balance untouched (154/154, checked with
scratch/brace_check.py). The SPEC_PIPE summary line (:19695) was already gated and is untouched; the
strings tools/test_spec_pipe_rollback.py pins (ACTIVE / not taken / windows started ahead) are
unchanged - 19 OK.

### 3. The prefetch's decoding counter could go negative - FIXED (f1e873717e)

The mechanism the review traced, confirmed at the sites: the fetch_add (generate.cpp:19667) runs only
on a SUCCESSFUL stage-0 launch; the vram_short failure path deliberately skips its own fetch_sub at
k==0 (:19660, "stage 0 failing added nothing yet") but leaves N.inflight false (:19657); the verdict's
else-branch (:18950) then subtracted a count that was never added. Fix: the `else` becomes
`else if (N.inflight)` - N.inflight is false exactly when the stage-0 launch never succeeded, and true
while N is genuinely in flight and counted (at stage 1, or between stages), so the subtract now happens
iff the add did. Every other balance point is untouched and still pairs: the doomed path (:18949 ->
:19335-19338), the X2b last-stage subtract (:19361), the vram path's k>0 subtract (:19660), and the
sp_ok accept path (N keeps running, X2b subtracts at its last stage).

NOT fixed, deliberately: the review's "cosmetic neighbour" - `++sp_launched` (:19539) counts a window
whose launch later fails vram_short, inflating the summary's denominator. It is evidence-only (the
summary is not a gate), the review calls it cosmetic, and moving the increment to the launch site
needs a flag plumbed through the generic launch block (or a reverse lookup in the vram path) for zero
behaviour gain - left for the follow-up, as the review frames it. The review's tell still applies for
the counter path itself: a BDONE vram line on a guess window is its signature, now benign.

### 4. The spec buffers were never freed; a half-allocated save poisoned later rollbacks - FIXED (58b8272ed8)

Both shapes, both cheap:

- the leak: ~Verifier (verify.cpp:738) now frees spec_gdn_ / spec_tail_ / spec_hist_ beside the
  dsave_ frees (:769), after the destructor's cudaStreamSynchronize(cs_) at :749 - the state copies on
  cs_ are done by then, so the frees are safe. Teardown-only leak, gone; the buffers are still
  allocated only when the switch is on.
- the half-allocation: spec_commit's guard (:5113) was one `spec_gdn_ == nullptr &&` over BOTH mallocs
  - if the gdn malloc succeeded and the tail malloc failed, the block was skipped forever after and
  spec_tail_ stayed null, so a later spec_rollback (:5195-5196) would cudaMemcpyAsync from a null
  device pointer. The guard is now one malloc per pointer, each retried on its own next call. The
  null-pointer shape at rollback is unreachable: a failed spec_commit returns false and generate.cpp's
  pick path (:19514) ends the engine on it, so spec_rollback only ever runs after a COMPLETE
  allocation. spec_mark's single-pointer guard (:5147) was already per-pointer and is untouched.

The pinned strings are on untouched lines (spec_thw_.assign / the restore copy / cb_'s formula); the
commit_deferred slice test still sees no "2 + max_t_" inside commit_deferred - 19 OK.

### 5. Latent stale member slot on the guess group - NOT FIXED (deliberate)

Why not: the review itself scopes this to the future - "worth a DCHECK if the N-card work ever builds
this" - and this codebase has no DCHECK infrastructure (zero DCHECK matches in generate.cpp and
verify.cpp; an ad-hoc assert would be against convention). The state it guards against is excluded by
the current port's own gate: the sp_pick block requires `active_total() == 1` (:19471) - one
conversation decoding alone - and the port re-homes drafts to the slot's own group (:19090,
`DG = pg[grp_of[b]]` under spec_pipe), so the other group holds no drafts of b while the gate holds.
The invariant is already documented in the code's own comment at :19525. Carried to the N-card design
(DESIGN-spec-pipe-ncards.md §4's gating/lane changes are where N.slot could go stale for real) as a
follow-up item; no commit.

### 6. The card tool could PASS without evidence a window ever ran - FIXED (724c976be3)

The review's first option, taken: FAIL, not just shout. spec_pipe_exact.py's verdict gains an
`elif on["active"]:` - an ACTIVE on-run whose log has NO window-ahead summary line now fails with a
message naming the case (the batch never went idle, or the run ended before the summary - either way
nothing proves a window actually started ahead, and the ACTIVE line plus identical answers alone prove
nothing). The note-only path remains for a run that never logged ACTIVE (already a failure via the
start-line branch, so no double-count). The docstring's PASS list gains the bullet; the counters
paragraph now says the summary line's NUMBERS ride as evidence while the line's PRESENCE is the gate
on an ACTIVE run. The pinned regexes and arm_env are untouched, py_compile clean - 19 OK. The verdict
logic stays inline in main() the way the house card tools carry it; the off-card test pins the tool's
shapes, not its verdict assembly (a full verdict test would need the cardrun server mocked - not the
cheap kind, and the review did not ask for it).

### 7. Dead counter sp_no_draft - FIXED (55cd1a1597)

The review's cheap option, taken: dropped from generate.cpp:18719's declaration (as-is from the patch,
ref/issue-17.patch:341 carries it; a strict -Wunused build would flag it). grep confirms zero
remaining references - it was never incremented, printed or reset - so behaviour is identical.

### 8. The lone-slot rollback rides the open mechanism note - NOT FIXED (deliberate)

Why not: the review is explicit that this is "not a defect found - an unverified assumption, named so
the manager's copy-prompt arm carries weight", and that it is "settled only by the card run". The
exposure (verify.cpp:5166-5189 restores only the indexer tail and the PLE history on the no-drafts
path) rests on the unsettled mechanism question - whether N's compute writes live state on the cards
it runs on or only stages through the arena/handoff - which no off-card reading can settle (DESIGN
§3a made the design safe under either answer for the FULL path; the lone path is the exposure).
Changing the lone path to the full one now would be an unverified behavioural change to code that has
never compiled, against a review that found no defect. It stays exactly where the review puts it: a
watch item the copy prompt's arm of the card check carries (the copy prompt is the one kind that
reaches the path). No commit; the card plan's copy arm keeps its weight (REPORT §5).

## Tests run (the plan's modules, CPU only, one at a time - all after the fixes)

- `python3 -m unittest tools.test_spec_pipe_rollback` - 19 OK (18 shipped + the fix-1 pin; run after
  every commit that touched a pinned file: fixes 1, 2, 3, 4, 6, 7)
- `python3 -m unittest tools.test_repeatable_switches` - 5 OK
- `python3 tools/gen_env_switch_table.py --check` - rc 0
- `python3 tools/test_settings_doc.py` - 5 OK

Static checks on the two edited C++ files (no nvcc in this worktree, so no compile - same as the port
and both reports; `which nvcc` finds nothing and scratch/ holds no build tree):
scratch/brace_check.py - generate.cpp: #if 154 / #endif 154, parens 0, brace depth 1 with min 0 -
IDENTICAL to the pre-port file (checked against `git show aaf9e58:...`: the depth-1 is the naive
checker counting a brace inside a string literal, pre-existing, not from the port or this pass);
verify.cpp: #if 58 / #endif 58, parens 0, brace depth 0. The edits changed conditions only - no
braces added or removed anywhere in the pass.

## The GPU owed to the manager (none run here; no GPU, engine or nvidia-smi touched)

Carried from the review's list, updated for this pass:

1. **The build** - the ported engine code (generate.cpp, verify.cpp, the headers) has never been
   compiled (no nvcc in this worktree), and this pass added to it (fix 2's three gates, nit 3's
   guard, nit 4's frees and split mallocs, nit 7's drop). The static checks are not a compile.
2. **The start line on each box** - ACTIVE on mangonel's two-card arm; "not taken" with the right
   reason on Paul (one card), mangonel's four-card config (more than two groups) and mortar (one card).
3. **`tools/card_tests/spec_pipe_exact.py`** on mangonel's two-card arm - now able to pass (fix 1) and
   now stricter (nit 6: an ACTIVE run with no summary line fails).
4. **The tok/s A/B** - mangonel's two-card arm, 1 chat, the four prompt kinds, off/on; the 4-chat and
   four-card no-regression arms.
5. **Watch items, updated:** the two "stage %d by rows" lines must NOT appear on the OFF arm any more
   (fix 2 gates them - their presence would mean the gate regressed); nit 3's negative-counter path is
   fixed - a BDONE vram line on a guess window is still its tell, now benign; nit 8's lone path is
   carried by the copy prompt's arm (text exactness there is the settle-or-not).

## Constraints honoured

Stayed inside the worktree throughout (relative paths only; the one absolute-looking path involved was
git's own shared exclude, read BY git via `git check-ignore`, not by hand); no /tmp, no /opt/llm, no
other /data/llm folders; temp files under scratch/ (gen-pre-port.cpp, the brace-check runs); the plan's
test modules only, one at a time; serve/qfn_engine.py untouched; no GPU, no engine, no nvidia-smi; no
sub-agents; no git stash, no git add -A (the FIX-REPORT commit force-adds the one named path past the
shared exclude that names it, line 43 - the house way the branch's REPORT and REVIEW files were
committed); no attribution lines.