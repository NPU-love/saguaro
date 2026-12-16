# FIX-REPORT - the review's findings against this branch (REVIEW-RESULT.md, 1.3.11 hotfix)

What each finding got, what was verified, and the GPU tests left to the manager. Two commits: the code fix
(12fcab0a40, saguaro.py + CHANGELOG) and the tests (335d3a9997, three test modules), then this report. No GPU
touched anywhere in this run: no CUDA/HIP test binary, no engine, no nvidia-smi - every run below is CPU-only,
one module at a time, with /opt/llm/saguaro/.venv/bin/python.

## The one fix behind both misfires

The review's suggested guard, applied: `kept_reserve_says` (saguaro.py:1520) now takes what `keep_args` actually
kept (its return list) and the flag name among them, and says the line only when the reserve argument is in that
list. A value equal to what this setup writes itself is not kept (`keep_args` skips it, saguaro.py:6012-6014), and
a fresh setup keeps nothing - so neither can misfire as "the config before's N MiB stands" any more. The no-silent-
change half of item 4 is untouched: `keep_args` still keeps, the notice still never rewrites.

The contract change reaches all six wirings (GLM saguaro.py:5906, DeepSeek :9254, ERNIE :9620, MiniMax :10190,
Hy4 :13026, Ling :14230), not only the two misfiring sites - one contract, no half-guarded paths. The other four
behave identically before and after: their fresh setups write the rule's own figure and the old code read that
figure back as equal to the rule (silent), the new code sees nothing kept (silent); their kept-value cases are
genuine keeps and still say the line. The review's own INFO check and the existing notice tests
(tools/test_setup_ds4.py, tools/test_setup_mm3.py, tools/test_maya_prefill.py) pass unchanged on both counts.

## MAJOR - the Ling wiring misfires on every APU setup, and its advice is un-actionable

Changed (commit 12fcab0a40):

- The misfire (review point 1: fires on every Ling APU setup, fresh and again, claiming the config before's
  19149 MiB stands for the value this very setup wrote): the keep-list guard above. A fresh APU setup keeps
  nothing; a setup again on the same APU writes back the same RAM-based figure, which `keep_args` skips as equal -
  both silent now. Only a hand-set `--reserve-gb` the config before truly carried reaches the line.
- The wrong rule for the family (review point 2: Ling's APU reserve is deliberately RAM-based, so "the rule would
  give 1024 MiB" is not what Ling wants): the Ling call site (saguaro.py:14226-14230) skips an APU entirely
  (`not any(hip_unified_memory(g) ...)`, the same predicate write_config_ling's own APU branch uses) - on an APU
  the display-state rule does not govern Ling's reserve, so there is nothing honest to say. This covers Windows
  too (the predicate, unlike gpu_reserve_mib's 1024 branch, is not WIN-gated, and write_config_ling writes the
  RAM-based figure on a Windows APU as well).
- The un-actionable advice (review point 3: Ling never reads a.vram_reserve_mib, set_vram_reserve has no ling
  case, the start path warns so): `kept_reserve_says` gained `apply_flag` (default "--vram-reserve-mib"); Ling
  passes `apply_flag=None`, and its line ends "- this engine takes no --vram-reserve-mib: edit the config's
  --reserve-gb to apply it" - the config's own flag, which is the one knob Ling has, named instead of a flag the
  engine would ignore. The plan's item-4 scenario (a genuinely kept reserve the display state now differs from,
  e.g. a discrete AMD card whose monitor moved) still says its line, through that flag.

Pinned by tools/test_setup_ling.py's new
`test_the_kept_reserve_notice_stays_off_the_apu_and_off_a_fresh_setup`: fresh APU setup silent (18.7 written),
setup again on the same APU silent, a discrete card's hand-set `--reserve-gb 1.0` kept and said - with
"edit the config's --reserve-gb" in the line and no "--vram-reserve-mib 3072" advice. The test fails on the
pre-fix tree (scratch/prefix_ling.txt: the old line "the config before's 19149 MiB stands ... --vram-reserve-mib
1024 applies it" on the fresh APU setup) and passes with the fix.

## MINOR - the Hy4 wiring misfires on the measured 4xT4 layout, unconditionally

Changed (commit 12fcab0a40): the same keep-list guard. The 4xT4 layout writes `--reserve-gb 0.5` itself
(tools/hy4_fit.py's T4_ARGS through lay["args"]), so a fresh setup keeps nothing and a setup again on the same
cards sees the layout's own equal figure - both silent now. The plan's "when the detected display state would
now give a different reserve" is what the line says again: a hand-set `--reserve-gb` on the same cards is kept
and said, and there the advice stays actionable as the review notes - Hy4 does consume `--vram-reserve-mib`
(set_vram_reserve's hy4 case, saguaro.py:5993-5994), so the line keeps recommending it (default `apply_flag`).
Different cards: `--reserve-gb` is not in Hy4's keep tuple (saguaro.py:13000-13001), nothing is kept, silence -
unchanged, and correct: the new layout writes its own figures.

Pinned by tools/test_setup_hy4.py's new
`test_the_kept_reserve_notice_only_when_a_setup_kept_it`: fresh 4xT4 silent (0.5 written), setup again silent,
hand-set 2.5 kept (no silent change) and said with "--vram-reserve-mib 3072". Fails on the pre-fix tree
(scratch/prefix_hy4.txt: the old line "the config before's 477 MiB stands ... --vram-reserve-mib 3072 applies
it" on the fresh 4xT4 setup), passes with the fix.

## LOW - no test asserts the notice for Hy4, Ling (or ERNIE)

Changed (commit 335d3a9997): the three tests above (Hy4, Ling) plus an ERNIE one in tools/test_setup_ds4.py,
`test_the_kept_reserve_notice_ernie` - a fresh ERNIE setup writes the rule's `--reserve-mib` and stays silent, a
kept `--reserve-mib 512` on the 4xT4 rule (3072) is said with "--vram-reserve-mib 3072". ERNIE had no misfire
(the review's INFO: its fresh setup writes the rule's figure, which the old code read back as equal), so that
test pins the behaviour rather than a fix - it passes before and after. `grep -l "MiB stands" tools/test_*.py`
now returns five modules: ds4, mm3, prefill (GLM), hy4, ling.

## INFO - checked, no action

Nothing to do (the review's own list); the one follow-through is the CHANGELOG bullet (CHANGELOG.md:42-53),
updated in the code commit: the notice is said only when a keep kept the reserve, Ling's APU stays silent, and
Ling's line names the config's own `--reserve-gb` - the bullet had promised the `--vram-reserve-mib` advice "in
every setup whose keep keeps a reserve (GLM, DeepSeek, ERNIE, MiniMax, Hy4-Flash, Ling)" without those
qualifications, and its test list now names the two new modules.

## Tests run (CPU-only, one module at a time, /opt/llm/saguaro/.venv/bin/python)

With the fix (scratch/run_*.txt): tools.test_setup_hy4 38 OK (was 37); tools.test_setup_ling 39 OK (was 38);
tools.test_setup_ds4 99 OK (was 98); tools.test_setup_mm3 38 OK; tools.test_maya_prefill 9 OK;
tools.test_maya_hip 67 OK; tools.test_setup_qwen4 111 OK. The pre-fix runs of the two misfire tests alone:
scratch/prefix_hy4.txt, scratch/prefix_ling.txt (both FAIL on the pre-fix tree, as the review's findings
describe). No GPU code built or run; no engine started.

## GPU tests left to the manager (none run here)

The report's list stands (REPORT-setup-single-gpu-keep.md), with item 3 updated for this fix:

1. mortar (RX 9070 XT + iGPU, HIP): `./saguaro.sh --setup --yes` again on the single-card install, with no flag
   and with `--gpu 0` - must reach the GPU pick and finish; then the engine start on the kept card.
2. A two-card HIP box's setup again (the split branch through the keep).
3. The display-state notice end to end (monitor moved to the iGPU) - and, per this fix, watch that a Ling-APU
   setup and a Hy4 4xT4 setup now say the line NEVER (they said it on every setup before 12fcab0a40), while a
   genuinely kept, now-differing reserve still says it (on Ling through the config's own `--reserve-gb`, never
   `--vram-reserve-mib`).
4. The CUDA regression on a real multi-GPU NVIDIA box (the 1.3.6-rc1 gate's keep rule).

## Commits

- 12fcab0a40 - the code fix (kept_reserve_says' keep-list guard, the six wirings, Ling's APU skip and its
  config-flag advice) + the CHANGELOG bullet.
- 335d3a9997 - the three tests (tools/test_setup_hy4.py, tools/test_setup_ling.py, tools/test_setup_ds4.py).
- (this report, force-added past the shared info/exclude the house way).