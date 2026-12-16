# REPORT-p1-deletions-a - P1 item 1, batch A: dsv41 + engines/qfn/serve + the extract tool

Plan: PLAN-p1-deletions-a.md (ref/PLAN-migration.md P1 item 1; the A9 3.1 deletion list, batch A of S x4).
Base: 03991d8aa7 (int-1310e review, pass 2). Branch: saguaro/q1-p1-deletions-a. No GPU, no engine, no
nvidia-smi load (the scratch/bin stub, exit 1, was the only nvidia-smi in the run).

## 1. What the batch found: the deletions themselves are already in the tree's history

Both deletions this batch names were carried out by a9-deletions-2 (12-05), whose commits are ancestors of
HEAD - verified with `git merge-base --is-ancestor`:

- **c767158e3b** "engines/qfn: delete the never-shipped DeepSeek-V4.1 engine path (src/dsv41)" - removed
  engines/qfn's src/dsv41, include/strata/dsv41, tests/dsv41, third_party/project-maya, the SAGUARO_BUILD_DSV41
  option and its blocks, and the -DSAGUARO_BUILD_DSV41=ON the top CMakeLists.txt and tools/qfn/build_hip.sh passed
  (also .github/workflows/windows.yml). DeepSeek runs on saguaro-ds4 (src/ds4); the live "maya-ds4" name in
  saguaro.py / cmake/build_id.cmake / the workflows is that shipped engine's build target, not the deleted tree.
- **3b064de7d9** "QFN: serve/qfn_engine.py is the source; delete Strata's dead server" - removed
  engines/qfn/serve (Strata's own server, frontend, web UI, MCP, telemetry and ~1,150 tests),
  tools/saguaro/extract_qfn_engine.py (the generator) and tools/run_qfn_serve_tests.py; the tests covering
  still-running code moved to serve/test_qfn_*.py importing serve.qfn_engine; docs pointed at
  serve/qfn_engine.py.

So batch A's work was the residue: every reference still sending a reader or a build to the dead paths, and
the evidence the plan asks for.

## 2. Step 1 - dsv41 tree + build/setup references: verified gone, no change owed

Evidence (scratch/evidence/step1-*.txt, step3-import-evidence.txt):

- `git ls-files | grep -i "dsv41\|qfn/serve\|extract_qfn"` -> no tracked file (count 0).
- `grep -rni dsv41` over the build/setup surface - CMakeLists.txt, setup.py, setup.sh, saguaro.sh, saguaro.py,
  cmake/, engines/qfn/CMakeLists.txt, engines/qfn/cmake/, .github/, tools/qfn/ (incl. build_hip.sh),
  tools/build.py -> **zero matches** (rc=1). No SAGUARO_BUILD_DSV41 / strata-dsv41 hit anywhere in build or setup.
- Nothing imports the deleted tree: `grep -rn "engines.qfn.serve\|engines/qfn/serve\|extract_qfn_engine\|
  run_qfn_serve_tests"` over serve/, tests/, tools/, setup.py, saguaro.py, the CMake files and .github/ ->
  zero matches; the paths themselves do not exist (`ls engines/qfn/serve tools/saguaro/extract_qfn_engine.py
  tools/run_qfn_serve_tests.py` -> No such file).

References deliberately left (not build/setup; historical records, listed so the review sees them):

- ROADMAP-polystrata.md:60,216 - the historical roadmap that planned the (OFF-by-default) strata-dsv41 option.
- tools/saguaro/rename_rules.py:160 - one dead rule of the rename layer's table (the deleted engine's
  "--version" log-prefix rewrite); matches nothing in the tree, harmless, and the rename tools are kept as
  idempotent history (docs/DIVERGENCE.md intake section). One line to delete if the manager wants a stricter sweep.
- engines/qfn/src/kernels/cpu/tq_computed.hpp:8 - a comment citing the f-dsv41-cudalab study behind a kernel
  table; a study citation, not a reference to the engine tree.
- "ds41" hits in serve/ (ds41_encoding.py, test_ds41_conformance.py, qfn_engine.py's SAGUARO_DS4_SLOT_* env
  defaults, fixtures/deepseek_v41/) are the live DeepSeek-V4.1 support in the shared server, not the deleted
  engines/qfn tree.

No file changed in step 1; nothing to commit.

## 3. Step 2 - the remaining live references to engines/qfn/serve + the extract tool: fixed (commit 5bbe28b62f)

Four files still sent the reader to the dead paths; all fixed in one named-path commit:

- **ROADMAP-q36.md:127-129** - the intake rule said "serve changes go into `engines/qfn/serve/server.py` and get
  re-extracted with `tools/saguaro/extract_qfn_engine.py` - never edit `serve/qfn_engine.py` by hand", the exact
  reverse of today's rule. Now: serve changes go into `serve/qfn_engine.py` itself, hand-maintained since
  a9-deletions-2 (3b064de7d9), per docs/DIVERGENCE.md serve + web item 1.
- **ROADMAP-q36.md:145** - the q36 serve-driver step named `engines/qfn/serve/test_q36_config.py`; now
  `serve/test_qfn_q36_config.py` (where the test lives after the move).
- **ROADMAP-q38-27b.md:32** - the parity row described `serve/qfn_engine.py` as "generated from
  `engines/qfn/serve/server.py`" and named `engines/qfn/serve/test_q36_config.py`; now "hand-maintained since
  a9-deletions-2; formerly generated from Strata's own server" and `serve/test_qfn_q36_config.py`.
- **ROADMAP-q38-27b.md:72-73 and ROADMAP-qwen38-27b.md:311-312** - both named
  `engines/qfn/serve/test_family_name.py` as a CPU check; that test was deleted with Strata's server (it tested
  the dead frontend) and has no replacement. The mentions now record the deletion and say a family-refusal test,
  if needed, belongs beside `serve/qfn_engine.py`. (The C++ `model_family_test` both steps also name still
  exists: engines/qfn/tests/core/model_family_test.cpp.)
- **serve/test_qfn_session_tmp_clean.py:1,9** - the docstring still carried the pre-rename module name and the
  deleted runner's command (`python tools/run_qfn_serve_tests.py test_session_tmp_clean`); now the module's own
  name and `python -m unittest serve.test_qfn_session_tmp_clean -v`, the house form (as in test_qfn_admit_order.py).

Past-tense deletion records left untouched - they describe the deletion, they do not send anyone to it:
docs/SETTINGS.md:2665 (the former server's config keys do nothing in a Saguaro config), docs/DIVERGENCE.md:671
and :719 (the generator and server recorded as gone), INT-136-LIST.md:376 (the historical record of
a9-deletions-2).

After the commit, `grep -rn "engines/qfn/serve\|extract_qfn_engine\|run_qfn_serve_tests"` over the tree
(scratch/, .git/, ref/ excluded) returns only those past-tense records plus the two new "was deleted with
Strata's server" notes - no live instruction or import points at a deleted path.

Docstring-only + docs: no code path changed. serve.test_qfn_session_tmp_clean re-run anyway (stubbed
nvidia-smi, CPU-only): **8 tests OK** (scratch/evidence/).

## 4. Step 3 - the CPU test suites that touch setup, one at a time

Interpretation: the plan names "the CPU test suites that touch setup"; the tree's setup-test modules are the
22 `tools/test_setup_*.py`. All 22 run one at a time, CPU-only, `/opt/llm/saguaro/.venv/bin/python -m unittest`,
PATH with the scratch/bin/nvidia-smi stub (exit 1) so no GPU is touched, TMPDIR=scratch. Logs:
scratch/evidence/test_setup_*.log.

| Module | Result | Module | Result |
|---|---|---|---|
| test_setup_all_gpus | 4 OK | test_setup_ik2 | 76 OK |
| test_setup_amd | 38 OK | test_setup_intel | 14 OK |
| test_setup_buildlog | 6 OK | test_setup_ling | 38: **37 OK, 1 FAIL (pre-existing, see below)** |
| test_setup_clangcl | 29 OK | test_setup_memlock | 9 OK |
| test_setup_dash | 45 OK | test_setup_mm3 | 37 OK |
| test_setup_data_folder | 14 OK | test_setup_qfn | 219 OK (1 skipped) |
| test_setup_download | 5 OK | test_setup_quant_choices | 8 OK |
| test_setup_ds4 | 128 OK | test_setup_qwen4 | 110 OK |
| test_setup_engine_env | 16 OK | test_setup_server_settings | 11 OK |
| test_setup_find_models | 19 OK | test_setup_tui | 25 OK |
| test_setup_hy4 | 37 OK | test_setup_vswhere | 10 OK |

898 tests: 897 pass, 1 skip, 1 fail. test_setup_ds4's 128 matches the int-1310e count exactly.

**The one failure is pre-existing and unrelated to this batch.** `Steps.test_model_step_checks_the_sha256`
(tools/test_setup_ling.py:304) rewrites the same 256-byte file with different bytes and expects
`ling_model_step` to raise SystemExit on the sha256 mismatch. `sha256_checked` (saguaro.py:4585) remembers a
matched file by (size, mtime_ns) and skips the re-read until either changes; on this host's filesystem two
consecutive rewrites of the same path yield an **identical st_mtime_ns** (probed: True, both writes in one mtime
tick), so the remembered entry matches and the check is skipped. Deterministic here (fails on isolated re-run
twice), environmental elsewhere, and untouched by this batch: `git diff HEAD~1 -- tools/test_setup_ling.py
saguaro.py` is empty - the commit changed only the three ROADMAP files and the one serve docstring, none of
which the module imports. Reported to the manager (open question 1); fixing it means changing shipped setup code
or the test's filesystem assumption, which is outside a deletion batch and outside P1's "no behaviour change".

## 5. Step 4 - rules checked

- Unattended: no question asked, no permission sought; every plan step carried to the report.
- No GPU: no CUDA/HIP binary built or run, no engine started, no nvidia-smi load - the scratch/bin/nvidia-smi
  stub (exit 1) was the only nvidia-smi in the run. No GPU tests are owed by this batch (docs + docstring only);
  the section-4 runs are CPU-only by construction.
- Stayed inside the worktree: every path relative (the one sanctioned absolute path is the venv python);
  no /tmp, /opt/llm (beyond the venv python) or other /data/llm folder touched; temp files and logs under
  scratch/ only (git-ignored).
- Work alone: no sub-agents (no Task/Explore/General).
- Only the plan-named test modules run, one at a time (the 22 setup modules + the one edited serve module).
- serve/qfn_engine.py not edited (not touched at all); the extract tool does not exist anymore, so the
  "change engines/qfn/serve/server.py and re-extract" rule has nothing to act on - the references now state
  the current rule (hand-maintained qfn_engine.py).
- Commit after each step with named paths (never git add -A): step 1 - no change, no commit; step 2 - 5bbe28b62f
  (ROADMAP-q36.md, ROADMAP-q38-27b.md, ROADMAP-qwen38-27b.md, serve/test_qfn_session_tmp_clean.py); step 3 -
  evidence + tests, no file change; step 4 - this report. No git stash, no pkill -f / pgrep -f, no cd.
- No Co-Authored-By / Claude-Session / Assisted-by lines; PLAN-p1-deletions-a.md stays untracked (shared
  exclude, the house pattern); this report is force-added past the same exclude (the house way).

## 6. GPU list owed to the manager

None. The batch changed docs and one test docstring; nothing in the shipped build, setup, serve/ or tests
differs in a way a card could see.

## 7. Open questions (for the manager)

1. **tools.test_setup_ling.Steps.test_model_step_checks_the_sha256 fails on this host** - root cause in section
   4 (sha256_checked's mtime_ns memory vs. coarse filesystem mtime; identical st_mtime_ns on consecutive
   rewrites). Pre-existing, unrelated to the deletions, reproduced with a probe. A fix (key the memory on
   size + content hash, or have the test force a distinct mtime) touches shipped setup code or the test -
   out of scope here; the manager decides.
2. The three historical dsv41 mentions left in place (ROADMAP-polystrata.md, rename_rules.py:160's dead rule,
   tq_computed.hpp:8's study citation) - listed in section 2; a stricter sweep is a one-line deletion each if
   the review wants it.
3. Scope note: P1 item 1's other batches (setup_mac.py, duplicate dev utilities, ref/, the ggml duplicate,
   legacy env fallbacks) are not this job. setup_mac.py is already absent from this tree (0 tracked files),
   which the later batches can confirm or close.