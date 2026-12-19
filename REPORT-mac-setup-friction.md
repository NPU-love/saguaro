# REPORT-mac-setup-friction - the two setup bugs the Mac's beta.8 gate found (ref/mac-b8-gate-note.md)

Base rel-140b9 (ba4dc3f9b, 1.4.0-beta.9). Two commits, one per part of the plan; CPU only, no card touched.

## 1. The wired-memory limit of 0 (d1051da7a)

`tools/os_prep.py` - `mac_wired_limit_verdict` read only `None` as "the driver's default applies", so a Mac whose
`iogpu.wired_limit_mb` key answers 0 (the key's own "not raised": macOS's default) was judged as a limit really set at
0 MB and a stock `--setup --model ik2` was refused without `--ram-budget-gib` ("the wired-memory limit
(iogpu.wired_limit_mb) is 0 MB, under the 8 GB"). 0 now reads as unset: the same verdict as None - ok, with the
informational line and the sysctl fix if a Metal map ever fails. A limit really set under the need still warns
(shared) and still refuses (dedicated); `mac_wired_limit_state` is unchanged (it returns what `sysctl -n` says, 0
included) and its docstring now says the verdict reads 0 as unset.

`tools/test_os_prep.py` - two tests: 0 and None give the same verdict in both modes (the beta.8 case), and a real
small limit (1 MB) still warns / still refuses.

## 2. The default model folder looks for the model first (4153fba65)

`saguaro.py`:

* new `existing_model_folder(models, folders, files, whole=None)` beside `find_model_on_disk` - the one rule: the
  first folder under the models folder, in the order given, that already holds every file (a folder missing one file,
  or holding a copy `whole` refuses, is not taken; nothing holding them all means the download stands, as before).
* `ik2_dir` (saguaro.py:14505) looks for `<models>/Inkling-2-Mini-UD-Q4_K_XL` (the manifest's own name - the real
  name, model and quant) and then `<models>/Inkling-2-Mini`, before falling back to the download's folder. This is
  the reported case: the Mac's folder already holds the GGUF, so step 5 reads it there and offers no 18 GB download.
  `--model-dir` and the folder of the setup before still win first, unchanged.
* new `qfn_dir(a, models, quant)` (saguaro.py:12503), used by `set_up_qfn` and `set_up_qfn_metal`: the quant's
  `<model>-<quant>` folder (the download's own) or a folder here that already holds its shards, else the bare
  `<models>/Qwen3.8-Flash-Next`.
* new `qwen4_dir(a, models, m, q)` (saguaro.py:13264), used by `set_up_qwen4` and `set_up_qwen4_mac`:
  `<models>/<model name>-<quant folder>` (flat) or the bare `<models>/<model name>`, else the default
  `<models>/<model name>` with the quant's folder inside. `qwen4_files_step` (saguaro.py:12844) now also reads a
  quant's files **flat in the model folder** - through the same checked path (`file_incomplete` / `sha256_checked` /
  `qwen4_download`), not the "--gguf-dir, used in place" one, so a flat copy is checked like any other and a
  truncated one is still offered the download.
* `hy4_dir` (saguaro.py:14139) also looks at the bare `<models>/Hy4-Flash` laid out as the repo has it
  (`Maya-S/...`, `Maya-XS/...`), which `hy4_place` already reads; the size's own folder stays the default.
* new `ling_dir(a, models_root, prev, key)` (saguaro.py:15258), extracted from `set_up_ling` (same three branches,
  unchanged) with the size's real name (`<models>/Ling-3.2-air-Maya-S`) ahead of the bare `<models>/Ling-3.2-air`;
  `key is None` (a GGUF of the user's own) looks for nothing.

Not wired, and why: DeepSeek (`ds4_dir`), ERNIE (`ernie_dir`), MiniMax (`mm3_dir`) and GLM (`download_dir`). Their
default folder already carries the model and the quant (`DeepSeek-V4.1-Flash-1017-GGUF/UD-IQ2_XXS`,
`ERNIE-5.5-Flash-Maya-GGUF/Maya-XS`, `MiniMax-M3.1-Flash-Maya-XS`, `MiniMax-M3.1-Flash-EXL3-3.5bpw`), GLM's
`download_dir` already searches three folders for the shards, and `ds4_dir` is also called from the model listing
(saguaro.py:5406) where reading a manifest is not safe (its `tolerant` wrapper would have to grow). See "Open
questions" 1.

## Tests run (all CPU, `/opt/llm/saguaro/.venv/bin/python`, one module at a time)

| module | result |
| --- | --- |
| `tools.test_os_prep` (the plan's part-1 module) | 48 tests, OK |
| `tools.test_setup_model_folder` (new, the plan's part-2 module: temp dirs, no GPU, no network) | 35 tests, OK |
| `tools.test_setup_find_models` (covers `find_model_on_disk` / `config_model_dirs` / `qwen4_files_step`) | 19 tests, OK |
| `tools.test_setup_ik2` (`ik2_dir`, `ik2_model_step`, `set_up_ik2`) | 76 tests, OK |
| `tools.test_setup_qwen4` (`set_up_qwen4`, `qwen4_files_step`) | 119 tests, OK |
| `tools.test_setup_ling` (`set_up_ling`, now through `ling_dir`) | 39 tests, OK |
| `tools.test_setup_qfn` (`set_up_qfn`, `qfn_files_step`) | 225 tests, OK (1 skipped, as on the base) |
| `tools.test_setup_hy4` (`hy4_dir`, `hy4_model_step`) | 38 tests, OK |
| `tools.test_setup_plan` (the setup's plan paths) | 43 tests, OK |

The plan names no module paths ("tests in tools/", "test with temp dirs"), so the two above are the plan's own; the
rest are the modules covering the setup paths this change touches, run as a regression check - the plan's "no card
time" holds for all of them (no GPU, no engine, no download). `tools/test_setup_model_folder.py` is picked up by
`tools/run_tests.py`'s discovery (`tools/test_*.py`) with no registration.

## GPU / card checks left to the manager (none run here)

Nothing in the change touches GPU code, so no card test was needed for it; these are the ones that would confirm the
two fixes on the machines they were found on:

1. **The Mac, the gate's own setup step**: a stock `--setup --model ik2` with `iogpu.wired_limit_mb` at 0 (must no
   longer refuse without `--ram-budget-gib`, and must say the "not set" line) and with an existing
   `<models>/Inkling-2-Mini-UD-Q4_K_XL` folder (must use it - "model folder: .../Inkling-2-Mini-UD-Q4_K_XL" - and
   offer no download). The beta.8 gate's 01/05/10/12/13 sequence again afterwards, as usual.
2. **The Mac-only C++ tests that read the wired limit** (they need the Mac; on Linux they read 0 / absent):
   `runtime/platform/tests/lock_test.cpp`, `tests/mem_planner_test.cpp`, `runtime/mem/tests/mac_pressure_test.cpp`.
3. **A card box, if the other families wired here are wanted for real**: `./saguaro.py --setup --model qwen4` (and
   `qfn` / `hy4-flash-maya-s` / `ling-3.2-air`) into a models folder that already holds one of their files - the
   pick is covered by the tests above, the download/verify path only on a real box.

## Open questions

1. **DeepSeek / ERNIE / MiniMax / GLM are not wired** (reasons above). If the manager wants the rule everywhere, the
   missing piece is a file list at each `*_dir`'s call site - `ds4_dir`'s is the awkward one (the listing at
   saguaro.py:5406 calls it without a manifest).
2. **`qwen4_dir`'s flat candidate is a guess**: `<model name>-<quant folder>` (`Qwen4-35B-A3B-UD-IQ2_XXS`). If the
   folder people actually have is named differently, it is one string in `qwen4_dir`.
3. **Two `*_dir` functions now read their manifest** (`ik2_dir` -> `ik2_entry`, `hy4_dir` -> `hy4_entry`, which they
   did not before): an unpublished `--ik2-quant` / `--hy4-quant` now fails one line earlier - at the folder pick
   instead of at step 5 - with the same message. Nothing else changes.
4. **`hy4_dir`'s candidate list is the repo's own layout** (`Maya-S/...`), because `hy4_place` reads both; a flat
   `<models>/<size>` folder is the default already and needs no lookup.
5. **CHANGELOG**: neither fix is in it - the manager writes the "Fixed since" block at release. Suggested lines: the
   Mac's wired-memory limit of 0 read as macOS's default (a stock `--setup --model ik2` was refused without
   `--ram-budget-gib`), and the setup's default model folder looking for the model before offering a download.

## The shared GGUF reader is not named at load (the plan's note - no fix asked)

The shared reader is `maya::GgufFile` / `maya::GgufModel` in `include/maya/artifact/gguf_reader.hpp` (generated from
`src/artifact/gguf_reader.cpp`, the C++ twin of `tools/gguf_reader.py`), wrapped for the artifact engines by
`saguaro::artifact::GgufSource` (`runtime/artifact`), which wraps QFN's own `strata::GgufModel / GgufFile`
(`engines/qfn/include/strata/artifact/gguf_reader.hpp`). It is what these load through: saguaro-ik2
(`src/ik2/ik2_main.cu:179,207`), saguaro-ling (`src/ling/ling_model.cu:91`), saguaro-ds4, saguaro-glm
(`src/program/generate.cpp`) and - through `GgufSource` - ik2-metal (`src/ik2/metal/model_file.hpp:74`, "the one
load boundary").

No load line says so. The lines a clause would go on: `src/ik2/metal/ik2_metal_main.cpp:350` ("ik2-metal: %d layers
... loaded in %.1f s (...)"), `src/ik2/ik2_main.cu:2165`, `src/metal/main.cpp:117`,
`engines/qfn/src/core/load_main.cpp:73`, `src/ling/ling_main.cu:2984`, `src/mm3/mm3_main.cpp:400,2856`.

Suggested one line (a clause on the existing line, or one line after it - the manager's call):

```
ik2-metal: the GGUF read through the shared reader (maya::GgufFile via saguaro::artifact::GgufSource: mmap, 1 shard)
saguaro qfn: the model files read through the shared reader (strata::GgufModel: mmap, 4 shards)
```

Worth noting while it is raised: **maya-metal is not on the shared reader**. `src/metal` (GLM-5.3-Flash on ggml's
Metal backend - the Mac's `Maya-S-v2-IQ2_XXS` row in the gate note) reads its GGUF with llama.cpp's `gguf.h`
(`src/metal/glm_metal_impl.hpp:10,48`: `gguf_context*`, one per shard), not `GgufSource`. P8 item 5 ("the Metal GGUF
readers onto this one", `runtime/artifact/include/saguaro/artifact/gguf_source.hpp:12`) moved ik2-metal onto it;
whether maya-metal was left out on purpose (ggml's own reader is what the rest of that engine speaks) or simply not
reached is for the manager - a load line naming the reader would show the difference at a glance, which is the other
half of the suggestion above.