# REPORT-int-1310d.md - int-1310d: ds4-stock-config-parity onto int-1310c (the 1.3.10 beta.3 candidate)

Branch: `saguaro/q1-int-1310d`. The plan (PLAN-int-1310d.md, untracked) asked for one thing: merge
`saguaro/q1-ds4-stock-config-parity` onto int-1310c, resolve conflicts by reading both sides, build
saguaro-ds4 + saguaro-qfn for CUDA sm_75 in a new build dir, run tools/test_setup_ds4.py and the serve/
tests, do the dry-run/env-parity check against the plan's ref live-1017 config, keep agent working files
out of the tree, and report - with **no GPU run, no engine started, no nvidia-smi load** (the cards serve
other work). Everything below is compile-only and CPU-only; the GPU tests are listed for the manager in
§7. Relative paths only, nothing outside the worktree read/listed/written, no sub-agents, no `git add -A`,
no attribution lines.

## 1. What landed

- **The merge** (`d3a4ff4f39`): `git merge --no-ff saguaro/q1-ds4-stock-config-parity` onto int-1310c
  (`ed0c0fc615`). Two conflicts in `saguaro.py`, one delete/modify in `REVIEW-RESULT.md`; all resolved by
  reading both sides (§2). The branch's report kept out of the tree (§2).
- **The build** (`scratch/build-int-1310d`, new): saguaro-ds4 + saguaro-qfn + libsaguaro_kq(+_tab) for
  CUDA sm_75 under nvcc 13.1, rc 0, zero errors (§4).
- **The tests** (CPU only, one at a time, nvidia-smi stubbed): tools.test_setup_ds4 **126 OK** (the 11 new
  LiveBoxParity cases among them), serve.test_ds41_conformance **37 OK**, serve.test_legacy_env_warn
  **13 OK** (§5).
- **The env-parity check**: saguaro.sh has no `--dry-run`, so the plan's fallback - the write_config_ds4
  unit test for a 4x T4 2-socket host - was run and its env diffed against ref/live-1017-mangonel.json:
  **26 class keys + EP match the live values exactly**, the 11 documented exclusions + CUDA_DEVICE_ORDER
  absent, EP_PAIRS written, SLOT_DIR install-specific, `--parallel 4`, `--prefill-chunk` left to the
  engine (§6).
- No merge-fix commits were owed: the build linked clean and every named test passed first time, so the
  conflict resolutions (§2) stand as merged.

## 2. The merge log

`git merge --no-ff saguaro/q1-ds4-stock-config-parity` - base int-1310c `ed0c0fc615`, branch tip
`07d95577e3`, merge-base `4c1ddb5c4c` (the int-ds4-1310 tip the branch forked from). The branch's five
commits: `f2d9c39939` (saguaro.py's three tuning classes + the --parallel default), `0c430d0e3d`
(test_setup_ds4.py's LiveBoxParity), `0b1f8df16f` (SAGUARO_DS4_READER the engine default + docs),
`97a0c968ea` (its REPORT), `07d95577e3` (its REVIEW). Merge commit `d3a4ff4f39`, parents `ed0c0fc615`
+ `07d95577e3`.

Three conflicts, each read on both sides:

1. **saguaro.py, the shared insertion point after `ds4_ep_pairs`** (content conflict). int-1310c had added
   `ds4_model_for` (the 1214/1017 model a setup runs, read from the config before's `installer.quant`);
   the branch had added the tuning block at the same spot - `DS4_T4_ENV` / `DS4_HOST_ENV` / `DS4_SPLIT_ENV`,
   `ds4_tuning_env`, `DS4_PAR_MAX`, `ds4_parallel_default`, `ds4_parallel`. The two are orthogonal (model
   selection vs hardware-class tuning), and the auto-merged `write_config_ds4` / `set_up_ds4` reference
   **both** (`ds4_model_for` at the model line; `ds4_tuning_env` / `ds4_parallel_default` / `DS4_PAR_MAX`
   at the tuning and --parallel lines), so **both were kept** - `ds4_model_for` first, then the branch's
   block. Verified: py_compile OK, an AST check shows no duplicate top-level defs and every referenced name
   defined exactly once.
2. **saguaro.py, `set_up_ds4`'s par/rec pair** (a true semantic conflict). int-1310c added the `model` arg
   to `ds4_memory_gb` (`ds4_memory_gb(quant, model)`); the branch switched `par` to
   `ds4_parallel(a, pc, prev_args, quant)` (given, kept, or the multi-GPU default). Taken **together**: the
   branch's `ds4_parallel` for `par`, plus int-1310c's model-carrying `rec`
   (`ds4_recommended_context(..., ds4_memory_gb(quant, model), ..., par)`). `ds4_memory_gb`'s `model` is
   optional (default `DS4`), so the branch's `ds4_parallel_default`'s bare `ds4_memory_gb(quant)` still
   resolves (see §8's observation on this).
3. **REVIEW-RESULT.md** (delete/modify: int-1310c deleted it, the branch modified it). Resolved to the
   plan's agent-file clause - `git rm`, not taken into the tree (its content lives on in the branch's
   `07d95577e3`).

The branch's **REPORT-ds4-stock-config-parity.md** (a clean add) was `git rm --cached` - kept out of the
tree per the integration rules (the sm75 merge's precedent, "not taken into the tree"), left on disk
untracked. Merged clean (no conflict): CHANGELOG.md, docs/DIVERGENCE.md, src/ds4/ds4_model.cu
(`reader_env` reads unset as on, `=0` off), src/ds4/ds4_model.hpp, tools/test_setup_ds4.py (LiveBoxParity
present, no markers, compiles). After the merge `git ls-files` showed **zero** tracked
REPORT*/REVIEW*/FIX-REPORT*/PLAN-*/scratch/ files (the house pattern: every int-1310c merge commit had
zero, and its sm75 merge's message says the branch's report "is not taken into the tree per the
integration rules").

## 3. Files changed (the merge's net diff, int-1310c -> d3a4ff4f39)

```
 CHANGELOG.md            |  12 ++
 docs/DIVERGENCE.md      |   6 +-
 saguaro.py              | 146 +++++++++++++++++-
 src/ds4/ds4_model.cu    |  10 +-
 src/ds4/ds4_model.hpp   |   3 +-
 tools/test_setup_ds4.py | 176 ++++++++++++++++-
 6 files changed, 343 insertions(+), 10 deletions(-)
```

The engine's only code change is `SAGUARO_DS4_READER` becoming the default (ds4_model.cu's `reader_env`:
`v == nullptr || std::atoi(v) != 0`, load-gated); serve/qfn_engine.py and serve/env_switches.py were
**not** touched by the branch (its REVIEW re-ran `gen_env_switch_table.py --check`, rc 0 - a name-only
table cannot stale on a default flip).

## 4. The build (CUDA sm_75, nvcc 13.1, a NEW build dir)

Configure (rc 0) - int-1310c's recipe, with the ggml checkout pointed local (§8's deviation):

```
cmake -S . -B scratch/build-int-1310d -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DMAYA_NATIVE_EXPERTS=ON -DMAYA_BUILD_TESTS=ON \
  -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCUDAToolkit_ROOT=/usr/local/cuda-13.1 \
  -DSAGUARO_QFN=ON -DMAYA_GGML_DIR=$PWD/scratch/llama.cpp -DSAGUARO_QFN_GGML_DIR=$PWD/scratch/llama.cpp
cmake --build scratch/build-int-1310d --target saguaro-qfn maya-ds4 -j 24
```

- **rc 0**, 316 steps (114 top-level + 202 in the qfn ExternalProject), **zero `error:`**.
- Products: `scratch/build-int-1310d/saguaro-ds4` (58 MB, the `maya-ds4` target's OUTPUT_NAME),
  `scratch/build-int-1310d/qfn/saguaro-qfn` (114 MB), `libsaguaro_kq.so` + `libsaguaro_kq_tab.so`. The
  configure logged "saguaro-qfn for sm_75 (this build's arch list)" and "ggml commit: 3cf0325".
- **323 warning lines, all pre-existing baseline** - dominated by the QFN engine's native_mmvq.cu (147),
  iq_kernels.cu (38), native_bf16.cu (32) and the DS4 kernels' exl3.cu (14) / weights.cpp (10) /
  glm_fast.cu (8) / ds4_kernels.cu (6); the merge touched none of those files. **Zero warnings in the
  merge-touched src/ds4/ds4_model.cu / ds4_model.hpp.**
- Compile and link only - no binary was run, no GPU touched. MAYA_BUILD_TESTS=ON configured the test
  targets but only the two engine targets were built (the plan names the Python tests, not ctest).

## 5. Tests run and their results (CPU only, one at a time)

nvidia-smi was stubbed for every run (`scratch/bin/nvidia-smi`, on PATH): the unpatched
`hardware_key -> S.gpus()` path in setup.py shells out to `nvidia-smi --query-gpu=...`, and the stub keeps
the cards untouched (the branch ran its module the same way). The serve/ modules use the venv's python
(`/opt/llm/saguaro/.venv/bin/python`, the house interpreter - system python3 lacks jinja2 for
serve/frontend.py).

| module | why | result |
|---|---|---|
| `tools.test_setup_ds4` (whole) | the plan's named module; tests the config gen the merge changed | **Ran 126 tests, OK** (int-1310c's cases + the branch's 11 LiveBoxParity; the 11 LiveBoxParity all pass - the 4x T4 2-socket parity, the gates, the --parallel/PIN_THREADS/READ_HELP rules) |
| `serve.test_ds41_conformance` | DS4.1 conformance, "without a GPU" - the merge's DS4 serve-side regression | **Ran 37 tests, OK** |
| `serve.test_legacy_env_warn` | the env_switches table + legacy-env warnings (references SAGUARO_DS4_READER) - the merge's env-switch feature area | **Ran 13 tests, OK** |

Scope note on "the serve/ tests": the merge touched no serve/ file, and the plan names no specific serve/
module, so the two CPU-only serve/ modules in this merge's DS4-config/env feature area were run (their
counts reproduce int-1310c's: 37 and 13). The full serve/ discovery is the CI's GPU-free job, not this
run's. A benign pre-existing ResourceWarning (setup.py:433, an unclosed /proc/cpuinfo) appears in one
LiveBoxParity case; it is not a failure and not from the merge.

## 6. The env diff (write_config_ds4 on the live 4x T4 2-socket host vs ref/live-1017-mangonel.json)

saguaro.sh has **no `--dry-run`** (saguaro.py has no dry-run option; saguaro.sh only makes a .venv and
execs `saguaro.py "$@"`), so the plan's fallback was used: the write_config_ds4 unit test for a 4x T4
2-socket host - i.e. LiveBoxParity's profile (4x Tesla T4 15 GB arch 75, 2 sockets 16 cores, 256 GB RAM,
gguf-iq2_xxs, DS4/1017), driven through `LiveBoxParity.write` (scratch/env_parity_int_1310d.py, log in
scratch/env_parity-int-1310d.log). The written env vs the live config's:

- **27 match** (live == written): the 26 class keys (12 the T4's, 7 the host's, 7 the split's) + EP=1.
- **1 value differs**: SAGUARO_DS4_SLOT_DIR - install-specific by design (the written one is the temp
  install's own slots folder; the live one is the live box's). The test treats it as present-but-own.
- **12 not written** (each with its reason in the branch's table): CUDA_DEVICE_ORDER (the server's
  child_env writes it) + the 11 the plan keeps out - SETTLE_MS, SLOT_KEEP, SLOT_GB, ELASTIC_CONV,
  DRAFT_VRAM, DRAFT_COST, RESTORE_POINTS, REWIND, PICK_MAX, READER (the engine's default since this
  merge's ds4_model.cu change, so a config need not carry it), PREFETCH.
- **1 written, not in live**: SAGUARO_DS4_EP_PAIRS=0:1,2:3 (the stock setup computes the card pairs; the
  live config did not carry the key).
- **args**: `--parallel 4` (matches the live box's own); `--prefill-chunk` **not written** - left to the
  engine's RAM/VRAM rule (the live config's 8192 is what the auto picks on this class; §8's open question 1).

This reproduces exactly what LiveBoxParity.test_the_live_box_gets_the_live_tuning asserts (26 + EP +
EP_PAIRS + SLOT_DIR, the 11 absent, --parallel 4, no --prefill-chunk) - recomputed here and confirmed
True. **The stock setup on the live box's hardware writes the live box's tuning.**

## 7. GPU owed to the manager (nothing was run here - the cards serve other work)

Carried from the branch's REPORT §5 (none run in this integration either):

1. **The parity load on the live box's hardware** (4x T4 EP, the stock setup): diff the written config
   against §6, start the engine, run 1/2/4-chat decode + a 32K read. The fusion/kernel-shape family and
   the flow trio are load-check-exact (greedy answers byte-identical vs the stock-before config);
   INDEX_TC_SM75 and ATTN_V7_T4 carry the live box's accepted answer class - judge by KL against the
   reference (the DIVERGENCE rows' figures), not byte-compare.
2. **The start-log lines that settle the open questions**: `prompt chunk 8192 (about N% ...)` (open
   question 1), `DS4_READER: on` vs `off (reason)` (the step-3 gate on a 1- vs multi-conversation start),
   the tuning class's one setup line, the ring's `prompt ring` line (RING_MB=400), the LEND_SHADOW / PIN /
   NUMA_STAGE lines with the HOST class written.
3. **The READER flip's card behaviour**: a multi-conversation box with the reader on vs
   `SAGUARO_DS4_READER=0` - greedy byte-compare, and the other-chat-during-a-read figure reproducing.
4. **`--parallel`'s default on real boxes**: a multi-GPU box now starts with --parallel min(cards, 4);
   confirm the engine's start and the context recommendation agree; a small-RAM box confirms the
   fit-lowering path.
5. **PIN_THREADS' cores rule on a real 2-socket host** (open question 6).
6. **The split class's wider measurement** (open question 7) on a non-T4 multi-GPU GGUF box.
7. **The HIP compile** if a ROCm box joins (no HIP-path code changed, but the shared TU did).
8. **The arch tables' member A/B** (the standing arch-tables card task).

Also standing from int-1310c (unchanged by this merge, which touched no sm_61 code): the sm_61-target
nvcc 12.x compile (CUDA 13 dropped Pascal; this run compiled the sm_6x .cuh for an sm_75 target only).

## 8. Open questions and deviations (for the manager)

The branch's own ten open questions are in REPORT-ds4-stock-config-parity.md §6 (on disk, untracked) -
the --prefill-chunk auto figure, PREFETCH/PICK_MAX's waivers, ELASTIC_CONV forcing, RESTORE_POINTS/REWIND,
READ_HELP's NUMA-aware pairing, PIN_THREADS' premise, the split class's cards'-not-box's gate, the T4
class on EXL3, the CHANGELOG's figures, the empty arch tables. This integration adds:

1. **ds4_parallel_default's memory figure is model-blind.** The merge kept int-1310c's `model` arg on
   `ds4_memory_gb` but the branch's new `ds4_parallel_default` calls `ds4_memory_gb(quant)` (default
   model `DS4`), and neither `ds4_parallel` nor `write_config_ds4` passes `model`. On the live box (1017 =
   DS4) this is exactly right; on a **1214** install the --parallel default would be fit-checked against
   1017's footprint. Latent and minor (the live class is 1017; the plan's dry-run example named 1214 but
   its fallback - and this parity check - is the 1017 profile). Left as merged (resolving conflicts, not
   refactoring the branch); flagging it so the manager can decide whether `ds4_parallel_default`/
   `ds4_parallel` should carry `model` through.
2. **The GGML checkout deviation (disclosed).** The worktree has no third_party/llama.cpp (the
   SAGUARO_QFN_GGML_DIR default), as in int-1310c. Instead of int-1310c's FetchContent + reconfigure, the
   pinned commit `3cf03257f` (== third_party/ggml/VERSION.txt) was shallow-cloned once into
   `scratch/llama.cpp` and both `MAYA_GGML_DIR` and `SAGUARO_QFN_GGML_DIR` pointed there - the same
   commit, no second clone, one configure. Production's saguaro.py passes a real llama.cpp checkout.
3. **"The serve/ tests" scope.** The merge touched no serve/ file; the two CPU-only serve/ modules in the
   merge's feature area were run (§5). If the manager wants the full serve/ discovery (the CI's GPU-free
   job) or a specific serve/ module, it is owed.
4. **VERSION / CHANGELOG.** VERSION is untouched (the release step's, per the house rule); the CHANGELOG
   bullets came in with the merge and carry the DIVERGENCE-cited figures (the ledger itself,
   ref/PERF-LEDGER.md, is not in this tree).

## 9. Agent-file handling (the plan's final-commit clause)

At the merge the branch's agent files were kept out of the tree (REVIEW-RESULT.md `git rm`;
REPORT-ds4-stock-config-parity.md `git rm --cached`, on disk untracked). This report
(REPORT-int-1310d.md) is committed then untracked in the final commit, the house way (the integration
commits its report, the final commit untracks it; the file stays on disk and lives on in git history).
PLAN-int-1310d.md and the plan's ref/ copies (ref/live-1017-mangonel.json, ref/stock-1214-mangonel.json)
were never tracked. scratch/ (the build tree, the llama.cpp checkout, the nvidia-smi stub, the test and
parity logs, this run's scripts) is gitignored and uncommitted. After the final commit `git ls-files`
shows zero tracked REPORT*/REVIEW*/FIX-REPORT*/PLAN-*/scratch/ files.

No GPU, no engine, no nvidia-smi load (stubbed); named-path commits; no attribution lines.