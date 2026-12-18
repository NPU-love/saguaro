# REPORT-setup-gpu0-falsy - `--gpu 0` reads as "no GPU named" in setup: fixed, ported from the 1.3.11 hotfix

Base: int-p3d (16db01c3af). Plan: PLAN-setup-gpu0-falsy.md. Branch: saguaro/q1-setup-gpu0-falsy.
Commits: 9f55d7868d (the fix), f03a7b9b6f (the tests), this report.

## The bug (as the plan found it on mortar's 1.4 beta, HIP, one 9070 XT)

`./saguaro.sh --setup --rebuild --yes --backend hip --gpu 0 ...` stops with "Saguaro's HIP port runs on one GPU
or splits the model across two or more: --gpu 0, or --gpus 0,1,2,3". Cause: `keep_config_gpus` (saguaro.py)
tested `not getattr(a, "gpu", None)` - `--gpu` is an int and 0 is falsy - so on a re-run the old config's
`"gpu": [0]` was copied into `a.gpus = "0"`, and the HIP check's `--gpus` branch (saguaro.py:1841, the split's
branch: `2 <= len(want) <= MAX_GPUS`) rejected the one-card list. Every one-card GPU 0 install re-run with
`--yes` was broken on HIP - with or without `--gpu 0`, since the keep fired whenever neither flag was truthy.

Pre-fix transcript (reproduced here, CPU-only): the old predicate turns `{"gpu": [0]}` + nothing named into
`a.gpus = "0"`, and the HIP `--gpus` branch computes `want = [0]`, `2 <= 1` is False -> the reported fail.

## The fix (commit 9f55d7868d)

saguaro.py's `keep_config_gpus` (:2316), two changes, exactly the 1.3.11 hotfix's shape:

1. the "named" test is `getattr(a, "gpu", None) is None and getattr(a, "gpus", None) is None` - never
   truthiness; `--gpu 0` counts as given (0 is a card), so the config's set is no longer kept over it;
2. a kept single card goes to `a.gpu` (an int), several to `a.gpus` - the HIP check reads a lone card through
   `a.gpu`'s branch (check_hip_pc :1850), whose `--gpus` branch is the split's.

The plan's "every int option (--gpu and any like it)" audit: every other int option in saguaro.py already
tests `is not None` where 0 is a valid value - `--vision-gpu` (vision_entry :6316), `--vram-reserve-mib`
(all seven readers, e.g. :6496, :10135, :14005, :15973), and the `a.gpu` readers ik2_gpus_asked (:2402),
check_intel_pc (:2035), check_metal_pc (:2152), choose_gpus (:2329), write_config_qwen4's `named` (:12867),
the start paths (:7673, :7682, :7857). Left alone, matching release/1.3.x: `choose_context`'s `if a.context:`
(:2757 - 0 is not a context, CONTEXTS is positive) and the `a.port or 8080` default pattern (port 0 was never
a named port); `--parallel` cannot be 0 (choices=range(1, 33)); `--bench-rounds` is guarded by `max(1, ...)`.

## The CUDA path (the plan's "check the CUDA path at saguaro.py ~2342 too")

`choose_gpus`'s own check (:2348, `1 <= len(want) <= MAX_GPUS`) accepts one card, so a CUDA re-run of a
one-card config did not stop - but it was only correct by accident, and two real CUDA bugs rode the same
truthiness test, both fixed by the same change:

- `--gpu 0` named on a re-run of a MULTI-card config: the old keep overwrote the user's card with the
  config's whole set (`a.gpus = "0,1"`), silently running two cards; now the named card wins.
- `--gpu 0` named on a re-run of a one-card config on a DIFFERENT card (`"gpu": [1]`): the old keep replaced
  it with the config's card 1; now 0 stands.

A kept single card now flows through `choose_gpus`'s named-card branch (`want = [a.gpu]`, the same validation
against the found cards) instead of the `--gpus` string branch - same card, same checks.

## The 1.3.x line (the plan's question) - yes, same bug, already fixed there

The same `not getattr(a, "gpu", None)` keep was on release/1.3.x, and the same bug broke it: it was found and
hotfixed as the **1.3.11 hotfix** (the setup-single-gpu-keep branch, merged into release/1.3.x via int-1311a's
merge 9037982383): db338a05f1 (step 1, `is None`), 02f6b3c73c (step 2, single card -> a.gpu), 8c5e8a5354
(step 3, the tests), 6e67c78e70 (the CHANGELOG bullet under the unreleased 1.3.11 heading); reviewed
MERGE-WITH-NITS at adb00a77a9. Mortar's own 9070 XT + iGPU box is that hotfix's origin - the 1.4 beta hit the
same code because this line never took the fix. This run ports steps 1-3 to the q1 line; `keep_config_gpus`
and all three new/updated tests are byte-identical to release/1.3.x (diff-verified against
8c5e8a5354/02f6b3c73c). The branch's step 4 (c9083f2a0f, the kept-VRAM-reserve display-state notice) is a
separate feature, not part of this bug - not ported (see open questions).

## Tests (the plan's list) - commit f03a7b9b6f

The plan names the scenarios; the modules carrying them (as on 1.3.x) are tools/test_setup_qwen4.py and
tools/test_maya_hip.py. Run one at a time, CPU-only, `CUDA_VISIBLE_DEVICES=` and `TMPDIR=$PWD/scratch`,
venv python, logs under scratch/:

| module | result | the plan's scenario it carries |
|---|---|---|
| `python -m unittest tools.test_setup_qwen4 -v` | Ran 111 tests, OK, rc 0 (scratch/test_setup_qwen4.log) | CUDA: `test_gpu_zero_counts_as_given_on_the_cuda_paths_too` (new - `--gpu 0` named is given, kept 0 read by choose_gpus as a card); `test_the_rerun_keeps_the_install_gpu_set` (updated shape - Paul's 1.3.6 GPU-1-alone case now pins `a.gpu 1` / `a.gpus None`, the picker still lands on [1]; the two-card keep `a.gpus "0,1"` as before) |
| `python -m unittest tools.test_maya_hip -v` | Ran 67 tests, OK, rc 0 (scratch/test_maya_hip.log) | HIP: `test_a_one_card_config_keeps_its_card_through_the_hip_picker` (new - the bug's own shape through the real check_pc: no flag, and `--gpu 0` given), `test_a_two_card_config_keeps_both_cards` (new - the split's branch, larger card first) |

The counts match the 1.3.x hotfix's own records to the digit (8c5e8a5354: "tools.test_maya_hip 67 OK,
tools.test_setup_qwen4 111 OK"). The new tests fail on the pre-fix code (the mechanism verified above; on
1.3.x the same pins were shown red pre-fix in the hotfix's FIX-REPORT). No other module was run (the plan
names these scenarios only); nothing built - no C/C++ change.

## GPU work owed to the manager (none run here - the cards serve other work)

1. Mortar's box (the report's own): `./saguaro.sh --setup --rebuild --yes --backend hip --gpu 0 ...` on the
   one-9070-XT install - the real HIP path end to end (the tests pin it with the fake AMD table).
2. The same re-run with no `--gpu` flag (the keep's other shape) on that box.
3. A CUDA one-card GPU 0 `--yes` re-run regression on an NVIDIA box (the accidental-pass path above).
4. A two-card HIP box re-run (the split's branch, the larger card first) - the 1.3.x review's open item,
   still owed on both lines.

## Open questions

1. The 1.3.x review's N2 (adb00a77a9), inherited by this port: `a.gpu = int(prev["gpu"][0])` tracebacks on a
   hand-edited non-integer entry in the config's "gpu" (e.g. `"gpu": ["x"]`), where the old join degraded to
   the picker's clean refusal. release/1.3.x left it a NIT, unfixed; this port matches. The manager's call
   whether to harden both lines.
2. CHANGELOG: the 1.3.x chain carried a bullet (6e67c78e70) under its unreleased 1.3.11 heading; this line's
   CHANGELOG tops out at the released 1.3.10 section with no unreleased heading, and the plan names no
   CHANGELOG entry - none added. The manager may want the bullet in the next release's notes.
3. The 1.3.x branch's step 4 (kept_reserve_says, c9083f2a0f: a kept `--vram-reserve-mib` says when the
   detected display state would now change it) is bundled with the hotfix on release/1.3.x but is a separate
   feature from the falsy bug; not ported. If the q1 line wants it, it is a standalone port.
4. Report tracking: the plan's line says "REPORT-setup-gpu0-falsy.md untracked"; the run brief says commit
   it. The brief was followed (the int-p3a/b/c/d precedent), the report force-added by named path past the
   shared exclude's `REPORT-*.md` line 28 - the disclosed deviation, the manager's call to overrule.

## Process

Committed after each step (the fix, then the tests, then this report); `git add` by named path only, never
`-A`. No GPU, no engine, no nvidia-smi, no CUDA/HIP binary built or run; the only commands were the two
plan-named unittest modules and read-only git/grep. Relative paths only (the one /opt/llm/saguaro/.venv/bin/
python is the documented venv python); temp files and logs under scratch/; no cd, no git stash, no
pkill -f/pgrep -f; no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.
serve/qfn_engine.py untouched (no engine change at all - the generator rule moot). PLAN-setup-gpu0-falsy.md
left untracked (the shared exclude's `PLAN-*.md` line 27).