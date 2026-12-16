# REPORT - setup-single-gpu-keep (1.3.11 hotfix: setup again on a single-card HIP install fails)

Plan: PLAN-setup-single-gpu-keep.md. No GPU touched: no CUDA/HIP test binary, no engine, no nvidia-smi; all tests
CPU-only Python. Five commits on `saguaro/q1-setup-single-gpu-keep` (steps 1-4, CHANGELOG), this report last.

## What changed, by plan item

**1. `--gpu 0` counts as given everywhere (`is not None`, not truthiness)** - commit `db338a05f1`.
`keep_config_gpus` (saguaro.py:2299) read `not getattr(a, "gpu", None)`: `--gpu 0` (a.gpu = 0, falsy) counted as
not given, so the config's kept set went over the user's own flag. Now `getattr(a, "gpu", None) is None`. Every
other `getattr(a, "gpu"...)` use grepped: `ik2_gpus_asked` (saguaro.py:2388) and `write_config_qwen4`'s
`named` (saguaro.py:11871) already test `is not None`; the bare `a.gpu` uses (check_hip_pc's
`a.gpu is not None` at :1843, check's `:2026`, choose_gpus' `:2319`, the start's `:7000-7009`, serve/server.py's
`is not None`) are all `is not None` or `or`-chains that read 0 as a card. No other change needed.

**2. keep_config_gpus keeps a single-card config as a.gpu (int), several as a.gpus** - commit `02f6b3c73c`.
`"gpu": [0]` kept as `a.gpus = "0"` reached `check_hip_pc`'s `--gpus` branch - the split's, `2 <= len(want)` -
which failed "Saguaro's HIP port runs on one GPU or splits the model across two or more: --gpu 0, or --gpus
0,1,2,3" (saguaro.py:1835). A one-card config now keeps as `a.gpu = int(...)` (the lone-card branch, :1843);
a several-card one as `a.gpus` (as before). The pinned test's shape followed (`test_the_rerun_keeps_the_install_gpu_set`).

**3. Tests** - commit `8c5e8a5354`.
- `tools/test_maya_hip.py`: `test_a_one_card_config_keeps_its_card_through_the_hip_picker` (the bug's own shape:
  `{"gpu": [0]}` kept with no flag -> a.gpu 0, `check_pc` lands on GPU 0; and `--gpu 0` given -> counts as given,
  the config's set not kept over it) and `test_a_two_card_config_keeps_both_cards` (`{"gpu": [0, 1]}` -> a.gpus
  "0,1", the split's branch, the larger card first).
- `tools/test_setup_qwen4.py`: `test_gpu_zero_counts_as_given_on_the_cuda_paths_too` (the CUDA paths unchanged:
  `--gpu 0` named beats the keep; a kept 0 flows through `choose_gpus` as a card) plus the updated keep test.

**4. The display-state notice for a kept reserve** - commit `c9083f2a0f`.
A card that no longer drives the display (the monitor moved to the iGPU): a setup again with `--yes` keeps the old
reserve via `keep_args` - no silent change - and the new `kept_reserve_says` (saguaro.py, beside
`gpu_reserve_why`) says on the setup line when the detected display state would now give a different reserve
(3072 desktop vs 512 headless; `gpu_reserve_why`'s words) and how to apply it (`--vram-reserve-mib N`). Silent
when the rule agrees (within 2 MiB) or the flag is given now. Wired into every setup whose `keep_args` keeps a
reserve: GLM (`--vram-reserve-mib`, MiB; guarded off Metal), DeepSeek and ERNIE (`--reserve-mib`, MiB), MiniMax
(`--reserve-gb`, GiB), Hy4-Flash (`--reserve-gb`, decimal GB, 1e9/1048576 MiB per unit), Ling (`--reserve-gb`,
GiB). Tests: the notice and its silence in `tools/test_setup_ds4.py` (HIP and CUDA), `tools/test_setup_mm3.py`
(the GiB conversion), `tools/test_maya_prefill.py` (GLM's kept `--vram-reserve-mib`).

**CHANGELOG** - commit `6e67c78e70`: the bullet under the existing `### Saguaro 1.3.11 (unreleased)` heading.
VERSION untouched (1.3.11-dev); serve/test_update.py's heading pin still holds.

## Files changed

- `saguaro.py` - `keep_config_gpus` (:2278), `kept_reserve_says` (new, after `gpu_reserve_why`), six `write_config*`
  wirings (GLM, DeepSeek, ERNIE, MiniMax, Hy4, Ling).
- `tools/test_maya_hip.py`, `tools/test_setup_qwen4.py` - steps 2-3.
- `tools/test_setup_ds4.py`, `tools/test_setup_mm3.py`, `tools/test_maya_prefill.py` - step 4.
- `CHANGELOG.md` - the 1.3.11 bullet.

## Tests run (one module at a time, CPU only; all under /opt/llm/saguaro/.venv/bin/python)

| module | result |
|---|---|
| tools.test_setup_qwen4 | 111 OK (after steps 2, 3, 4) |
| tools.test_maya_hip | 67 OK (after steps 3, 4) |
| tools.test_setup_ds4 | 98 OK (step 4) |
| tools.test_setup_mm3 | 38 OK (step 4) |
| tools.test_maya_prefill | 9 OK (step 4) |
| tools.test_setup_hy4 | 37 OK (step 4) |
| tools.test_setup_ling | 38 OK (step 4) |
| tools.test_setup_amd | 38 OK (step 4) |
| tools.test_setup_qfn | 219 OK, 1 skipped (step 4) |
| tools.test_setup_all_gpus | 4 OK (step 4) |
| tools.test_setup_quant_choices | 8 OK (step 4) |

Command outputs are under scratch/ (hip-step3.txt, qwen4-step3.txt, ds4-step4.txt, mm3-step4.txt,
prefill-step4.txt, test_setup_*-step4.txt, quantchoices-step4.txt, qwen4-step2.txt).

## GPU tests left to the manager (none run here)

1. The bug's own box (mortar, RX 9070 XT + an iGPU, HIP): `./saguaro.sh --setup --yes` again on the existing
   single-card install, with no flag and with `--gpu 0` - the setup must reach the GPU pick and finish (before:
   "runs on one GPU or splits the model across two or more"); then the engine start on the kept card.
2. A two-card HIP box's setup again (the split branch through the keep), if one is at hand.
3. The display-state notice end to end: move the monitor to the iGPU, setup again with `--yes` - the line names
   the kept reserve, the rule's new figure and `--vram-reserve-mib N`; then with `--vram-reserve-mib <N>` the
   new figure is written.
4. The CUDA regression on a real box: a setup again on a multi-GPU NVIDIA install keeps its cards (the
   keep_config_gpus rule the 1.3.6-rc1 gate's Paul box pinned).

## Open questions

1. `--gpus 0` (a single number through `--gpus`) still fails the HIP picker's split branch with the same
   message. Pre-existing, and the message itself points at `--gpu 0`; the plan asked for the keep path and the
   `--gpu 0` truthiness only, so it stands. Should `--gpus` accept one number and route it to the lone-card
   branch? Out of the plan's letter.
2. The QFN / Qwen4 setups do not keep the config before's `--vram-reserve-mib` at all - they write the display
   rule's value every setup and say it on their line (saguaro.py:11155-11165), so there is no silent change and
   item 4's keep_args scenario does not reach them. If a user-set reserve should survive a QFN/Qwen4 setup again
   (kept, like the other families'), that is a separate change.
3. GLM's HIP reserve lives in the config's env (`SAGUARO_GLM_RESERVE_MB`), rewritten from the rule at every
   setup and announced on its line - also not a keep_args path, so the notice does not cover it.
4. The shared `info/exclude` line 1507 excludes this report's name; it is committed with `git add -f`, the house
   way (the p40-dense-f32-thresholds run did the same). If the sibling 1.3.10/1.3.11 branches also add bullets
   under the `### Saguaro 1.3.11 (unreleased)` heading, the CHANGELOG merge collides as usual - the release
   owner's call.