# REVIEW-RESULT.md - p1-layering-lint

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (3 commits, 3 new files, +877/-0:
`tools/lint/layering.py`, `tools/test_layering.py`, `REPORT-p1-layering-lint.md`; no existing file touched) against
PLAN-p1-layering-lint.md and REPORT-p1-layering-lint.md. Re-verified by running (CPU-only): `python3
tools/test_layering.py` -> "Ran 8 tests ... OK" (0.086s, fake trees under scratch/, removed after); `python3
tools/lint/layering.py --detail` -> exit 0, output matches the report's pasted counts exactly (full run in
`scratch/review-layering-run.txt`).

## Findings by severity

### MEDIUM / FIX-FIRST: none

### NIT-1 (latent coverage gap) - `tools/lint/layering.py:189-205`
`build_module_registry` registers top-level `*.py` (root), each `tools/*.py` and each `tools/*` package by its own
name, `serve` and `strata_control` - but never the name `tools` itself. So `import tools.x` / `from tools import x`
looks up `registry.get("tools")` -> None and is skipped as stdlib/third-party (`layering.py:306-308`). Harmless on
the current tree (verified by grep): the only non-test user is `saguaro.py:14953` (`from tools.saguaro_top import
main`, root layer, which may import tools anyway) and `serve/` has no `tools.`-prefixed imports at all, so no current
violation is missed - but a future `serve/` file doing `from tools import x` would be silently skipped instead of
flagged. One-line fix when convenient: `reg.setdefault("tools", "tools")` in `build_module_registry`.

### NIT-2 (hygiene, harmless output) - `tools/lint/layering.py:242-248`
A quoted include with a leading `/` (e.g. `#include "/abs/path.h"`) makes `cand` absolute; `(root / cand)` (pathlib,
`:243`, `:247`) then returns the absolute path, so `is_file()` stats a path outside the repo. Output is unaffected -
an absolute target matches no `CPP_DIR_RULES` prefix, `cpp_layer` returns None, and the edge is skipped without a
violation (`:283-285`) - but a warn-only lint should not stat outside the tree at all. Guard: skip any `cand`
starting with `/` (the `..` guard at `:243`/`:247` already covers the other outside-tree case).

### NIT-3 (under-count edge case) - `tools/lint/layering.py:129`
`PY_IMPORT_RE` captures only the first name of a comma list (`import a, b, c` -> `a` only). The comma form exists in
the tree (e.g. `serve/lifeline.py:97` `import os, signal, subprocess, sys, time`), all members currently stdlib, so
no in-tree import is missed today - but a comma list containing an in-tree module (e.g. `import json, tools.mymod`)
would be under-counted. Acceptable for a warn-only reporter; noted for completeness.

### NIT-4 (defensive only) - `tools/test_layering.py:122-127`
`setUp` falls back to `tempfile.mkdtemp()` without `dir=` (system temp) when `scratch/` cannot be created. In
practice `scratch/` exists and is gitignored (`.gitignore:22`), so the fake trees do live under `scratch/` as the
plan and brief require; the fallback is dead code in this repo. Noted only because it is a potential write outside
the worktree.

### Note (not a finding) - report §8's exclude claim
The report says it was "force-added past the shared `info/exclude` that names `REPORT-p1-layering-lint.md`". That
cannot be verified from inside this linked worktree (no `.git/info/`, `core.excludesFile` unset, and `git check-ignore`
says neither the report nor REVIEW-RESULT.md is ignored here - the shared exclude lives in the common git dir, outside
the worktree). Both files are committed and tracked, so this has no bearing on the verdict.

## Checks the brief lists - results

- **Correctness bugs**: none found that affect reported behaviour. The direction rule is right
  (`layering.py:286`: source layer index > target layer index = upward edge; order `tests > families > runtime >
  kernels > platform > artifact` at `:49`), the test-name rule applies to impl files only (`:169`, `:91-92`), the
  Python allow-table (`:96-102`) matches the report and ARCH sections 0/1/3/16 (verified against `ref/ARCH-saguaro.md`
  lines 55-56, 76, 332, 1070). I hand-recomputed the fake tree's expected 9 violations, 15 includes, 16 imports and
  14 in-tree imports from `tools/test_layering.py:45-102` - all match the pinned values.
- **Feature OFF unchanged (byte-identical paths)**: trivially satisfied - the diff adds three new files and wires the
  lint into nothing (no build, test-runner or runtime hook); no existing file is touched, so every existing path is
  byte-identical.
- **Locks / threads / stdout interleaving**: none - single-threaded scan, no `threading` import, no locks anywhere in
  the diff; output is printed sequentially from one process.
- **Generated file rule**: `serve/qfn_engine.py` not in the diff, not edited; the rule is moot (the plan adds a lint
  and tests only).
- **Tests really exercise the change**: yes. `tools/test_layering.py` loads the real lint by path
  (`test_layering.py:37-41`), pins the exact 9 violated edges + per-edge counts + scan stats of a dirty fake tree
  (`:241-254`), zero on a clean tree (`:256-260`), and exit 0 on dirty/clean/`--rules`/`--detail` (`:262-280`).
  Re-ran: 8/8 OK. No test changed from "answered" to "refused/fails"; no weakened assertion (all tests are new).
- **No paths outside the repo, no secrets**: the diff contains no absolute paths and no secrets; the lint's default
  root is the repo (`layering.py:382`) and `scratch/` is skipped by the scan (`:116-119`). The only outside-repo
  touches are the two latent ones above (NIT-2, NIT-4), neither exercised on the current tree.
- **Report counts re-verified**: my run reproduces `REPORT-p1-layering-lint.md` §3 exactly - 1560 C++ files / 3355
  quoted includes, 572 Python files / 868 in-tree imports of 5548, 195 unresolvable / 6 ambiguous skipped, 7 edge
  classes / 96 sites, per-edge counts identical (kernels->runtime 56, server->tools 16, server->root 11,
  server->engine 10, artifact->runtime 1, kernels->families 1, runtime->tests 1). Spot-checked detail sites:
  `kernel_geo.hpp` x18; `engines/qfn/metal/src/engine/window.cpp:20` includes `../../tests/coop_probe.h`;
  `include/maya/kernels/logprobs.hpp:7` includes `../../../src/ds4/ds4_logprobs.hpp`;
  `engines/qfn/include/strata/artifact/gguf_reader.hpp:37` includes `strata/core/geometry.hpp`; server->engine 10 =
  `serve/qfn_engine.py` 9 + `serve/lifeline.py:29` 1.
- **Commit hygiene**: one file per commit, named paths, no `git add -A`, no attribution lines (grep for
  Co-Authored-By/Claude-Session/Assisted-by over the three commit messages: zero hits).

## Plan conformance (binding)

PLAN-p1-layering-lint.md items (no PLAN-UPDATE or RCA is named as binding):

1. `tools/lint/layering.py`: reads the layer map from ARCH (runtime / kernels / families / server ...) as a small
   table in the script, and reports any `#include` or Python import that goes against it - **done** (`13b4052734`;
   table at `tools/lint/layering.py:49-130`, C++ scan `:261-288`, Python scan `:291-312`; docstring cites ARCH
   sections 0 and 16, verified against `ref/ARCH-saguaro.md:55-56,76,1070`).
2. Warn-only: exit 0 always, prints counts per violated edge - **done** (`13b4052734`; `layering.py:375-397` returns
   0 on every path including its own error handler `:390-397`; counts at `:354-367`). Verified: my dirty-tree run
   exited 0 and printed the per-edge counts.
3. Run it on the tree and paste the counts into REPORT-p1-layering-lint.md - **done** (`6e593e77bf`; report §3).
   Verified: re-ran the lint, output matches the report byte for byte (see above).
4. CPU tests with tiny fake trees. "Rules checked". No GPU - **done** (`864585429e`; `tools/test_layering.py`, 8
   tests on fake trees under `scratch/`, re-ran 8/8 OK; the report's §4 carries the "Rules checked" list; no GPU).

No required item is missing or deferred; nothing goes to the manager for a skipped plan item.

Rules checked: none touched

## GPU owed to the manager

**None.** The lint and its tests are CPU-only text scanning on fake trees; no CUDA/HIP binary was built or run, no
engine was started, no `nvidia-smi` was touched - by the coder (report §6) or by this review (my only commands: git
read-only, the two CPU runs above, greps/reads inside the worktree; the full lint run log is in
`scratch/review-layering-run.txt`).