# REPORT-p1-layering-lint

PLAN-p1-layering-lint.md (1.4 P1 item 9, `./ref/ARCH-saguaro.md` layering, warn-only), carried out step by step.
Two commits, one per numbered step, plus this report: `13b4052734` (step 1, the lint) and `864585429e` (step 2, the
tests); this report is step 3. No GPU, no engine, no build, no nvidia-smi: the lint is text scanning and the tests run
on tiny fake trees under `scratch/`. Nothing outside the worktree was read, listed or written; relative paths only.

## 1. What changed, and the files

| File | Change | Commit |
|---|---|---|
| `tools/lint/layering.py` | new, 397 lines - the layering lint | `13b4052734` |
| `tools/test_layering.py` | new, 284 lines - the CPU tests (8) | `864585429e` |
| `REPORT-p1-layering-lint.md` | this report | (this commit) |

No existing file was touched. `serve/qfn_engine.py` was not edited (the no-hand-edit rule is moot here: the plan adds a
lint and its tests, it does not change engine or server code). No C++ was rebuilt; nothing was compiled.

## 2. What the lint does (PLAN items 1 and 2)

`tools/lint/layering.py` reads the layer map of `ref/ARCH-saguaro.md` as a small table in the script and reports any
`#include` (C++) or `import` (Python) that goes against it. Warn-only: the exit code is **0 always**, with or without
violations, and it prints the **counts per violated edge** (`from layer -> to layer: sites`). `--detail` lists every
site; `--rules` prints the table it checks against.

### The C++ layer map (ARCH section 0)

ARCH section 0: "Dependency direction is strictly downward; `config`, `obs`, `artifact` are leaves" and "No runtime
module includes `models/`". The target engine stack (app/serve/sched/... over gpu/ over platform/) is not split in this
tree yet, so the table maps the tree's own directories onto the ARCH layers, top to bottom:

```
tests > families > runtime > kernels > platform > artifact
```

- `families` - the `models/<family>` code: `src/{ds4,hy4,ik2,ling,mm3,metal}/`.
- `runtime` - the shared runtime and the engine's own runtime trees: `include/maya/`, `src/` (core, program, prefill,
  spec, strata_fmt, ...), `engines/qfn/` (its `src/` and `include/strata/` trees, `metal/`).
- `kernels` - `include/maya/kernels/`, `src/kernels/`, `engines/qfn/{include/strata,src}/kernels/`.
- `platform`, `artifact` - the same three directories each, in both trees (`artifact` is a leaf).
- `tests` - `tests/`, `bench/`, `engines/qfn/{tests,bench,tools}/`, `engines/qfn/metal/{tests,probe,tools}/`, `tools/`
  (C++ under tools/ is a dev utility), `cmake/`, and any implementation file whose name starts with `test_` or ends in
  `_test`, `_parity`, `_bench`, `_stress`. A test may include anything.

A file may include its own layer or one below; an edge that points up is a violated edge. The test-name suffix rule
applies to implementation files only (`.cpp .cc .cu .c .mm .m`), so a shipped header that happens to end in a test word
stays in its directory's layer - `src/ling/ling_parity.hpp` is the CPU parity lane, not a test, and is `families`.

### The Python layer map (ARCH sections 1, 3, 16)

ARCH section 16 keeps the server self-contained (`serve/http`, `serve/auth`, `serve/queue`, `serve/families`, ...,
`serve/driver`); section 3 deletes the fit models from under `serve/`; section 1 rejects in-process engine APIs ("An
in-process API was rejected"); section 4.2 moves calibration to setup. So `tools/` and `root` may import `serve/`, but
`serve/` imports nothing outside itself:

| layer | is | may import |
|---|---|---|
| `server` | `serve/` | `server` only |
| `tools` | `tools/` | tools, server, root, engine |
| `root` | top-level `*.py` | root, tools, server, engine |
| `engine` | `engines/qfn/strata_control/` | engine only |
| `tests` | `test_*.py` anywhere | anything |

The module registry maps an import's first component to a layer: `serve` -> server, `strata_control` -> engine,
`tools/*.py` and `tools/*` packages -> tools, top-level `*.py` -> root. Anything else (stdlib, third-party) is not
checked. Relative imports (`from . import x`) and angle-bracket C++ includes (`#include <...>`) are skipped.

### Include resolution

A quoted `#include` resolves relative to the includer, then against the include roots (`include/`,
`engines/qfn/include/`, `src/`, `engines/qfn/src/`, root), then by a unique-basename fallback that prefers the
includer's own tree. Ambiguous (several matches, none in the includer's tree) and unresolvable includes are skipped and
counted, so a vendored or generated header (`ggml.h`, `maya_build_id.h`) does not become a false edge. `ref/`,
`third_party/` and the data/doc dirs are pruned from the scan.

## 3. Run on the tree - the counts (PLAN item 3)

`python3 tools/lint/layering.py --detail` (exit 0; full output in `scratch/layering-final.txt`):

```
layering lint (warn-only, exit 0 always): 1560 C++ files (3355 quoted includes), 572 Python files (868 in-tree imports of 5548)
includes not resolvable in the tree: 195 (skipped), ambiguous basename: 6 (skipped)
violated edges (from -> to: sites):
  kernels -> runtime: 56
  server -> tools: 16
  server -> root: 11
  server -> engine: 10
  artifact -> runtime: 1
  kernels -> families: 1
  runtime -> tests: 1
total: 7 edge classes, 96 sites
```

(The 572 Python files / 5548 imports include `tools/test_layering.py` itself, added by step 2; its imports are all
stdlib, so the in-tree count of 868 is unchanged from the step-1 trial run.)

### Where the 96 sites are

- **`kernels -> runtime`: 56.** The QFN and maya kernel sources include geometry/series/feature headers that live in
  `core/` rather than in `kernels/`: `strata/core/kernel_geo.hpp` (18), `sm75_series.hpp` (7), `geometry.hpp` (7),
  `emulate.hpp` (6), `compiled_geo.hpp` (4), `sm120_series.hpp` (3), `image_arch.hpp` (2), and one each of
  `tc_sm75.hpp`, `spec_prob.hpp`, `coupled_draft.hpp`, `df2_pack_gate.hpp`, `gfx12_platform_defaults.hpp`,
  `progress.hpp` (x2, maya and strata), `glm_env.hpp`, `ngram/ple_reader.hpp`. By source: 50 in `engines/qfn/src`,
  4 in `engines/qfn/include`, 2 in `src/kernels/`. These are kernel-side constants and feature gates that the current
  tree keeps in `core/`; whether they move to `kernels/` or the layer map grows a `core` geometry allowance is an
  architecture call (open question 1), not a lint bug.
- **`server -> tools`: 16.** `serve/` imports tools modules: `strata_tokenizer` (3), `maya_quants` (3),
  `config_names` (3), `ik2_fit` (2), and one each of `ram_budget`, `ling_fit`, `hy4_fit`, `gguf_reader`,
  `data_folders` - concentrated in `serve/models.py`, `serve/model_pull.py`, `serve/server.py`, `serve/model_api.py`.
  This is the coupling ARCH sections 3 and 4.2 move out (the fit models and the setup-side helpers).
- **`server -> root`: 11.** `serve/` imports the top-level scripts: `setup` (4), `saguaro` (4), `saguaro_version` (3)
  - in `serve/model_pull.py`, `serve/update.py`, `serve/server.py`, `serve/models.py`, `serve/savings.py`.
- **`server -> engine`: 10.** `serve/qfn_engine.py` (9) and `serve/lifeline.py` (1) import `strata_control`
  (`engine_component`, `vision_reader`, `draft_layer`, `drafting`, `user_args`, `procs`). ARCH section 1 rejects
  in-process engine APIs and section 16 puts the driver in `serve/driver/`; these are the imports that move with the
  driver split (open question 2).
- **`artifact -> runtime`: 1.** `engines/qfn/include/strata/artifact/gguf_reader.hpp:37` includes
  `strata/core/geometry.hpp` - a leaf reaching up.
- **`kernels -> families`: 1.** `include/maya/kernels/logprobs.hpp:7` includes `../../../src/ds4/ds4_logprobs.hpp` -
  a kernel reaching into a family, the one reverse edge ARCH section 0's "no runtime module includes models/" names
  directly.
- **`runtime -> tests`: 1.** `engines/qfn/metal/src/engine/window.cpp:20` includes `../../tests/coop_probe.h` - a
  shipped engine file including a test header.

## 4. Rules checked (PLAN item 4)

The lint's `--rules` prints the table; the tests pin it. The rules checked:

1. C++ layer classification: every directory prefix in `CPP_DIR_RULES` (families / runtime / kernels / platform /
   artifact / tests), and the test-name rule for implementation files only (`test_*`, `*_test`, `*_parity`, `*_bench`,
   `*_stress`) so a shipped header with a test word stays in its directory's layer.
2. The C++ direction rule: a file may include its own layer or one below (`tests > families > runtime > kernels >
   platform > artifact`); an upward edge is a violation.
3. Include resolution: relative to the includer, then the include roots, then a unique-basename fallback with the
   includer's tree breaking ties; ambiguous and unresolvable skipped and counted; angle-bracket includes not scanned.
4. Python layer classification and the module registry: `serve` -> server, `engines/qfn/strata_control` -> engine,
   `tools/*.py` and `tools/*` packages -> tools, top-level `*.py` -> root, `test_*.py` -> tests.
5. The Python rule: `serve/` imports nothing outside itself; `tools/` and `root/` may import it; relative imports and
   stdlib/third-party names skipped.
6. Warn-only: `main()` returns 0 on a dirty tree, on a clean tree, and with `--rules` and `--detail`.

## 5. Tests run and their results (PLAN item 4)

`python3 tools/test_layering.py` - **Ran 8 tests, OK** (CPU only, 0.08s; fake trees built under `scratch/`, removed
after each test):

| Test | What it pins |
|---|---|
| `test_cpp_layer_by_directory` | every directory prefix classifies to the expected layer |
| `test_cpp_test_names_are_impl_files_only` | the test-name rule fires for impl files, not for shipped headers (`src/ling/ling_parity.hpp` stays families) |
| `test_py_layer` | every Python directory prefix and the `test_*.py` rule |
| `test_module_registry` | serve/strata_control/tools/pkgmod/rootmap to the right layer |
| `test_relative_root_fallback_ambiguous_unresolved` | all five resolution outcomes |
| `test_fake_tree_violations` | the dirty fake tree's exact 9 violated edges and per-edge counts, and the scan stats |
| `test_clean_tree_has_no_violations` | the clean fake tree has none |
| `test_warn_only_exit_zero_and_flags` | `main()` returns 0 dirty, clean, `--rules`, `--detail` |

The lint module is loaded by path via `importlib` and registered in `sys.modules` before `exec_module`, so its
`@dataclass`es resolve (dataclasses looks the module up by name). No test imports a third-party package; the lint is
stdlib-only, so the tests run under the system python as well as the setup's `.venv`.

## 6. GPU owed to the manager

**None.** The lint is CPU-only text scanning; the tests run on fake trees under `scratch/`. No CUDA/HIP binary was
built or run, no engine was started, no `nvidia-smi` was touched. There is no card step for this item.

## 7. Open questions

1. **`kernels -> runtime` (56 sites) - move the headers or widen the map?** The bulk are kernel geometry/series/feature
   headers (`kernel_geo.hpp`, `sm75_series.hpp`, `geometry.hpp`, `emulate.hpp`, `compiled_geo.hpp`, ...) that the
   current tree keeps in `core/`. Either they move to `kernels/` (the ARCH target puts kernel choice in the kernel
   registry, 4.1) or the layer map grows an allowance for a `core` geometry sub-layer. This is Ken's call; the lint
   reports it as-is because the table maps directories, not intent.
2. **`server -> engine` (10 sites) - is `strata_control` shared or engine-private?** The table treats `serve/`'s
   `strata_control` imports as violations (ARCH section 1 rejects in-process engine APIs, section 16 puts the driver in
   `serve/driver/`). But `strata_control/__init__.py` calls itself "Local operator contracts shared by terminal and
   future Desktop clients" - if it is meant as a shared library rather than engine-private, it should move (to `tools/`
   or `serve/`) or the map should give it its own allowed-from row. Left as a violation pending that decision.
3. **The 195 unresolvable and 6 ambiguous includes.** Unresolvable are vendored/generated headers (`ggml.h`,
   `ggml-common.h`, `llama.h`, `maya_build_id.h`, `.inc` files); ambiguous are compat headers with the same basename in
   both trees (`intrinsics.hpp`, `hipblaslt_tuning.hpp`, `ds4_lt.hpp`, `ds4_par_exp.h`). Both are skipped and counted,
   by design. If the manager wants them resolved, the include paths would need the build's `-I` list; that is out of
   scope for a warn-only lint.
4. **`runtime -> tests` (1 site) and `artifact -> runtime` (1 site).** `window.cpp` including `tests/coop_probe.h` and
   `gguf_reader.hpp` including `core/geometry.hpp` are single-site reverse edges. They are real per the table; whether
   they are worth a fix or an allowlist entry is the manager's call. The lint has no allowlist (the plan asked for a
   warn-only reporter, not a gating one), so they stay visible until the code changes.

## 8. Run record

Unattended, no questions asked, no sub-agents. Relative paths only for every file read, written or committed; no path
outside the worktree was read, listed or written; no `cd`, no `git stash`, no `git add -A` (both commits named their
paths); `scratch/` stays out of every commit (gitignored). No GPU, no engine, no CUDA/HIP test binary, no build, no
`nvidia-smi`. `serve/qfn_engine.py` and `serve/server.py` were not edited. Commits: `13b4052734` (step 1,
`tools/lint/layering.py`), `864585429e` (step 2, `tools/test_layering.py`), this report (step 3, force-added past the
shared `info/exclude` that names `REPORT-p1-layering-lint.md`, the house way); no attribution lines.