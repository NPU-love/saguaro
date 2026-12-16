# REVIEW-RESULT - setup-single-gpu-keep (1.3.11 hotfix: single-card HIP setup again)

MERGE-WITH-NITS

Reviewed `git diff 16a8a61f50458c6861e52607ec862d51a2941977..HEAD` (9 commits, branch
`saguaro/q1-setup-single-gpu-keep`) against PLAN-setup-single-gpu-keep.md, REPORT-setup-single-gpu-keep.md
and FIX-REPORT.md (the mapping of the prior review's FIX-FIRST findings). Read-only review: no code edited,
this file the only one written.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py do not exist in this
tree; the diff touches no engine/spec rule - setup behaviour, tests and CHANGELOG only).

## Verdict basis

The prior review's FIX-FIRST rests on the two notice misfires (Ling MAJOR, Hy4 MINOR) and the missing tests
(LOW). All three are fixed and verified here: `kept_reserve_says` now takes what `keep_args` actually kept and
says the line only then (saguaro.py:1520-1552), Ling skips an APU entirely and its line names the config's own
flag (saguaro.py:14229-14230), and the three new tests pin exactly the misfire shapes - the Hy4 and Ling ones
fail on the pre-fix tree (scratch/prefix_hy4.txt, scratch/prefix_ling.txt both FAILED, as FIX-REPORT says).
Every plan item is done and committed, no test was weakened (the one pinned-test shape change follows the
plan's intended behaviour change and adds assertions), and I re-ran all eleven CPU-only modules green with
counts matching both reports. The core hotfix (items 1-3, the mortar bug) is sound and unchanged since the
prior review. What remains are two nits and informational checks, none blocking.

## The prior findings, verified fixed

- MAJOR (Ling APU misfire, wrong rule, un-actionable advice) - fixed in 12fcab0a40: the keep-list guard
  (a fresh APU setup keeps nothing; a setup again on the same APU writes the same RAM-based figure back, which
  keep_args skips as equal, saguaro.py:6027-6028 - both silent); the APU skip at the call site
  (saguaro.py:14229, `not any(hip_unified_memory(g) ...)`, the same predicate write_config_ling's APU branch
  uses at :14196-14198, so Windows APUs are covered too); and `apply_flag=None` making the line end "- this
  engine takes no --vram-reserve-mib: edit the config's --reserve-gb to apply it" (saguaro.py:1548-1551).
  Pinned by tools/test_setup_ling.py:627-660 (fresh APU silent at 18.7, setup again silent, a discrete card's
  hand-set `--reserve-gb 1.0` kept, said, and carrying no "--vram-reserve-mib 3072").
- MINOR (Hy4 4xT4 misfire) - fixed by the same guard: the layout's own `--reserve-gb 0.5` (tools/hy4_fit.py's
  T4_ARGS through lay["args"]) is written by the setup, not kept - fresh and again both silent; a hand-set
  value is kept and said with "--vram-reserve-mib 3072" (Hy4 does consume that flag - set_vram_reserve's hy4
  case, saguaro.py:6007-6008). Pinned by tools/test_setup_hy4.py:467-487.
- LOW (no notice tests for Hy4, Ling, ERNIE) - fixed in 335d3a9997: the two tests above plus
  test_the_kept_reserve_notice_ernie (tools/test_setup_ds4.py:552-564). `grep -l "MiB stands" tools/test_*.py`
  now returns five modules (ds4, mm3, prefill, hy4, ling), as FIX-REPORT says.
- The other four wirings (GLM :5906, DeepSeek :9254, ERNIE :9620, MiniMax :10190) keep their behaviour under
  the new contract - verified by reading each call site against keep_args and by their tests passing
  unchanged (tools/test_setup_ds4.py, tools/test_setup_mm3.py, tools/test_maya_prefill.py).

## Findings by severity (this round)

### NIT-1 - the REPORT's open question 2 overstates Qwen4: it does NOT say its reserve on the setup line

- REPORT-setup-single-gpu-keep.md:89-92 ("The QFN / Qwen4 setups ... write the display rule's value every
  setup and say it on their line (saguaro.py:11155-11165), so there is no silent change") - the cited lines
  are QFN's (write_config_qfn, now saguaro.py:11169-11180, which does say it). Qwen4 does not:
  write_config_qwen4 computes the reserve (saguaro.py:11902-11904) and writes it into args (:11936) with no
  setup line announcing it - the "VRAM kept free" grep has no hit inside the function (:11866-12046). (The
  prior review's INFO repeated this with a citation at :11922, which is an args line, not an announcement.)
- Consequence: item 4's keep_args scenario still does not reach Qwen4 (there is no keep there - its args are
  rebuilt every setup, only --ple-io kept, saguaro.py:11958), so no plan item is unmet; but the "no silent
  change" comfort does not extend to Qwen4's line: on a Qwen4 install - the hotfix's own family - a display
  state change (the monitor moved to the iGPU) makes the next setup silently rewrite the reserve, with nothing
  said on the setup line. The REPORT's own framing ("a separate change") stands; the manager should weigh
  whether Ken's item-4 intent covers Qwen4 before merging, since mortar's box is exactly that family.

### NIT-2 - keep_config_gpus' int() turns a hand-edited bad "gpu" into a traceback

- saguaro.py:2324 `a.gpu = int(prev["gpu"][0])`: a config hand-edited to a non-integer entry ("gpu": ["x"])
  raises an uncaught ValueError. The code it replaces (`",".join(str(i) ...)`) degraded to the pickers' clean
  refusal ("--gpus takes GPU numbers ...", saguaro.py:1845-1848 and :2336-2338). Machine-written configs
  always carry ints (`[g["index"] for g in pc["gpus"]]`), so this needs a hand edit - narrow, out of the
  plan's scope, and a one-line try/except would close it if the manager cares.

### INFO - checked, no action

- Feature-OFF / unchanged paths: a fresh setup keeps nothing (keep_config_gpus no-ops on an empty prev,
  kept_reserve_says finds no kept reserve and says nothing); a several-card keep is byte-identical
  (a.gpus "0,1", the split's branch); a CUDA single-card keep selects the same card through a different
  attribute shape (a.gpu 0 -> choose_gpus want [0], saguaro.py:2333-2335, as a.gpus "0" did); --gpu 5 /
  --gpus named behave as before. The intended changes are exactly items 1-2.
- Item 1's grep is complete at the current tree: the three `getattr(a, "gpu"...)` uses are all
  `is None`/`is not None` (saguaro.py:2322, :2406, :11885); every bare `a.gpu` use is `is not None` or an
  `or`-chain reading 0 as a card (:1857, :2040, :2149, :2333-2335, :7014-7023).
- The single-card keep reaches the HIP check's lone-card branch (saguaro.py:1855-1861, `a.gpu is not None`)
  and the CUDA picker; the two-card keep still reaches the split's branch (:1841-1854, larger card first);
  the Metal warning covers both attributes (:2149). `--gpus 0` (single number) still fails the split branch
  (:1849) - pre-existing, untouched, the message points at `--gpu 0` (REPORT open question 1 stands).
- The notice's no-silent-change half is intact everywhere: keep_args still keeps (saguaro.py:6015-6032), the
  notice never rewrites, and the early return on a flag given now (saguaro.py:1533-1534) matches each family's
  user-facing flag. The unit conversions check out against set_vram_reserve (:5995-6011): GiB x1024, decimal
  GB x 1e9/1048576, MiB x1; the 2 MiB agreement tolerance (:1546) covers the one-decimal GiB rounding.
- No locks, threads or stdout-interleaving changes: kept_reserve_says is a pure read plus one ok() line,
  called synchronously in the setup flow; no new lock is acquired anywhere in the diff.
- Generated file: serve/qfn_engine.py and engines/qfn/serve/server.py are untouched (the diff's file list is
  CHANGELOG.md, saguaro.py, seven test modules and the three documents); VERSION untouched (1.3.11-dev).
- No paths outside the repo and no secrets in the diff (the test fixture's "/opt/rocm/lib" string in
  tools/test_setup_ling.py:637 is mock config data written under the temp root, never accessed).
- Commits are clean: one per plan step, then CHANGELOG, REPORT, and the two fix commits plus FIX-REPORT; no
  Co-Authored-By / Claude-Session / Assisted-by trailers (grep over the range's messages); working tree clean;
  scratch/ holds the run outputs, untracked but for one pre-existing file.
- Line-citation drift: REPORT and FIX-REPORT cite lines ~12-14 lower than the current tree in places (12fcab0a40
  grew kept_reserve_says after REPORT was written): REPORT's keep_config_gpus :2299 is now :2313, ik2_gpus_asked
  :2388 -> :2402, named :11871 -> :11885; FIX-REPORT's keep_args skip :6012-6014 -> :6027-6028, set_vram_reserve's
  hy4 case :5993-5994 -> :6007-6008, Hy4's keep tuple :13000-13001 -> :13013-13015. Every cited behaviour was
  verified at the current lines; the FIX-REPORT's six wiring citations (:5906, :9254, :9620, :10190, :13026,
  :14230) and kept_reserve_says :1520 are exact.

## Plan conformance (binding)

1. `--gpu 0` counts as given everywhere (`is not None`, not truthiness) - DONE, commit db338a05f1
   (saguaro.py:2322; the other getattr uses verified already correct, INFO above).
2. keep_config_gpus keeps a single-card config as a.gpu (int), several as a.gpus - DONE, commit 02f6b3c73c
   (saguaro.py:2323-2326).
3. Tests: setup again on a one-card HIP config with --yes (no flag, --gpu 0), a two-card one, the CUDA paths
   unchanged - DONE, commit 8c5e8a5354 (tools/test_maya_hip.py:148-160 one-card no flag and --gpu 0, :162-168
   two-card; tools/test_setup_qwen4.py:1105-1117 the CUDA paths, and the updated pin at :1073-1104). The
   pin's shape change (a.gpus "1" -> a.gpu 1, a.gpus None) is the plan's intended behaviour, not a weakened
   assertion: the choose_gpus-lands-on-the-install's-card check stands and assertions were added (:1082, :1086,
   :1091, :1103-1104).
4. The kept-reserve display-state notice (kept, no silent change; say the line when the state now gives
   another, and how to apply it) - DONE, commit c9083f2a0f (kept_reserve_says, six wirings, tests in
   tools/test_setup_ds4.py / test_setup_mm3.py / test_maya_prefill.py), with the prior review's misfires
   fixed in 12fcab0a40 (guard, Ling APU skip, Ling's config-flag advice, CHANGELOG bullet updated) and the
   missing tests in 335d3a9997. The item's keep_args premise holds exactly where keep_args keeps a reserve;
   QFN/Qwen4 have no such keep (NIT-1 above).
5. CHANGELOG bullet under the unreleased 1.3.11 heading - DONE, commit 6e67c78e70, updated in 12fcab0a40
   (CHANGELOG.md:35-53, under `### Saguaro 1.3.11 (unreleased)` at :23; the bullet now carries the fix's
   qualifications - only-when-kept, the Ling APU silence, the config-flag advice). VERSION untouched.
6. REPORT maps items 1-4 - DONE, commit 5fc1e170ed; FIX-REPORT maps the review fixes - DONE, commit 91d4db5ce6.

No required item is missing or deferred by the coder. The plan names no PLAN-UPDATE or RCA as binding.

## Tests run by the reviewer (CPU-only, one module at a time, /opt/llm/saguaro/.venv/bin/python)

All green, counts matching REPORT-setup-single-gpu-keep.md and FIX-REPORT.md: tools.test_maya_hip 67 OK;
tools.test_setup_qwen4 111 OK; tools.test_setup_ds4 99 OK (98 before the fix round, +1 ERNIE); tools.test_setup_mm3
38 OK; tools.test_maya_prefill 9 OK; tools.test_setup_hy4 38 OK (37 before, +1); tools.test_setup_ling 39 OK
(38 before, +1); tools.test_setup_amd 38 OK; tools.test_setup_qfn 219 OK 1 skipped; tools.test_setup_all_gpus
4 OK; tools.test_setup_quant_choices 8 OK. Outputs under scratch/review-*.txt. No GPU touched: no CUDA/HIP
test binary, no engine, no nvidia-smi.

## GPU tests left to the manager (none run here)

The REPORT's list stands (REPORT-setup-single-gpu-keep.md:73-81), with FIX-REPORT's item-3 update:
1. mortar (RX 9070 XT + iGPU, HIP): `./saguaro.sh --setup --yes` again on the single-card install, with no
   flag and with `--gpu 0` - must reach the GPU pick and finish; then the engine start on the kept card.
2. A two-card HIP box's setup again (the split branch through the keep).
3. The display-state notice end to end (monitor moved to the iGPU) - and watch that a Ling-APU setup and a
   Hy4 4xT4 setup now say the line NEVER (they said it on every setup before 12fcab0a40), while a genuinely
   kept, now-differing reserve still says it (on Ling through the config's own `--reserve-gb`, never
   `--vram-reserve-mib`). NIT-1 for this run: a Qwen4 setup on that box says nothing about its reserve either
   way - if the notice is expected there, that is the follow-up, not a regression of this diff.
4. The CUDA regression on a real multi-GPU NVIDIA box (the 1.3.6-rc1 gate's keep rule).