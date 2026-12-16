# REPORT-p1-include-lint.md - 1.4 P1 item 11 (BLD-4; S-18)

Branch `saguaro/q1-p1-include-lint`, one commit per plan step plus the trailing-newline hygiene commit (this
report is the last):

| Step | Commit | What |
|---|---|---|
| 1 | `968fbd573e` | `tools/lint/no_include_source.py` - the lint with its expiring allowlist |
| 2 | `5fdab8a478` | the allowlist-only-shrinks check against git, in the same tool |
| 3 | `96b3f4551b` | `tools/test_no_include_source.py` - the CPU tests |
| - | `edb377c6a1` | hygiene: the trailing newline for the two new files (the 434c4229d8 rule) |
| 4 | (this report) | `REPORT-p1-include-lint.md` |

No GPU, no engine, no nvidia-smi: everything here reads source text and git history. Relative paths only, inside
the worktree; `scratch/scan_includes.py` (the pre-lint violation enumeration) is gitignored and uncommitted;
named-path commits; no attribution lines.

## 1. What changed

**`tools/lint/no_include_source.py`** (new, 260 lines) - BLD-4's lint (SPEC S-18, D-039, DECIDED 12-15):

- **Fails on any `#include` of a `.cu`/`.cpp`/`.c` file in the engine sources.** The scanned set is `engines/`,
  `src/`, `include/` and `tests/` - every hand-written source file among them (`.c .cc .cpp .cxx .cu .cuh .h .hh
  .hpp .hxx .inl .inc .mm .metal`; build / third_party / cache dirs skipped; configure_file templates (`.in`),
  scripts and data files are not engine sources). The banned include targets are the plan's `.cu`/`.cpp`/`.c`
  plus ARCH 13.1's `.cc`/`.mm` - all five are checked; the tree's offenders are the same set either way.
  Comments are dropped first (a commented-out include is no offender), string literals kept (the include's own
  target must survive the strip); an `#include` inside `#if 0` still fails - the rule is the source's shape, not
  one configuration's compile. `#include <system>` and header (`.h`/`.hpp`/`.cuh`) includes are untouched.
  Exit 1 with one `file:line:` line per offender; exit 0 with the summary line on a clean tree.
- **The expiring allowlist**: `ALLOWLIST`, file -> `(reason, expiry phase)` - the 19 cases below. An entry whose
  phase the current one has passed **fails the lint** until removed ("the tests expire at the P1 exit" in force):
  `PHASES` is PLAN-migration's `P0..P11`, `CURRENT_PHASE = "P1"`, and bumping it at a phase's exit is what makes
  the expiry bite. An entry whose file is gone or no longer includes a source is noted as dead weight to remove
  (the test refuses it outright).
- **The allowlist may only shrink, checked against git** (plan item 2): `baseline_allowlist()` reads the
  ALLOWLIST of the tool's first git commit (`git log --follow --reverse`, the old version exec'd under a
  non-`__main__` name; a version without a well-formed `(reason, phase)` ALLOWLIST fails loudly, so a format
  change is updated on purpose), and `growth_messages()` flags an entry **added** or an expiry moved **later** -
  removal and an earlier expiry are the shrink. `main()` enforces it (rc 1 on growth); a shallow clone, which has
  no history for the first commit, prints a note and skips (CI's fetch-depth-1 checkouts skip; full-history trees
  and the test module enforce).

**`tools/test_no_include_source.py`** (new, 177 lines) - 11 CPU tests, house style (`python -m unittest
tools.test_no_include_source`; CI's `unittest discover -s tools -p "test_*.py"` picks the module up too - verified
in both import modes).

## 2. The allowlist - the 19 cases (all expire at P1)

The 11 `*_qwen4.cu` geometry wrappers (each = its base `.cu` recompiled with `SAGUARO_KGEO_QWEN4=1`; referenced
from `engines/qfn/CMakeLists.txt:690-731, 878, 1103, 1113, 2429, 2706-2729, 3085` - P1 item 10's
`saguaro_kernel_variants()` deletes them):

- `engines/qfn/src/kernels/cuda/fused_gr_qwen4.cu`, `iq_kernels_qwen4.cu`, `native_ple_postops_qwen4.cu`,
  `qsa_decode_attn_qwen4.cu`, `qsa_pattn_qwen4.cu`, `qsa_prompt_attn_qwen4.cu`, `s2_expert_grouped_qwen4.cu`
- `engines/qfn/src/prefill/gdn_chunk_qwen4.cu`, `kernels_qwen4.cu`, `moe_f16_kq_qwen4.cu`, `moe_fused_iq_qwen4.cu`

The CPU-lane rows (SPEC BLD-4: "P1 fixes them like the wrappers") and the NVFP4 TU (SPEC BLD-4: P1):

- `src/kernels/cpu/iq2v_rows_z.cpp:5` (`#include "iq2v_rows.cpp"`, the MSVC `/arch:AVX512` second compile, #1235)
- `src/kernels/cpu/iq3v_rows_z.cpp:5` (the same for `iq3v_rows.cpp`)
- `engines/qfn/src/prefill/mmq_nvfp4_w4a4.cu:18` (`#include "quantize.cu"`; P1 makes it a shared header + one
  object)

The test files that compile an engine source directly - SPEC BLD-4's four, **plus a fifth**:

- `tests/ds4_attn_mma_test.cu:6` (`#include "../src/ds4/ds4_kernels.cu"`) - SPEC's
- `tests/metal/prefix_test.cpp:2` (`#include "serve.cpp"`) - SPEC's
- `engines/qfn/metal/tests/expert_parity.cpp:23` (`#include ../../src/kernels/cpu/hadamard.cpp`) - SPEC's
- `engines/qfn/src/kernels/cuda/qsa_scores_gfx1100_test.cu:3` (`#include "qsa_select.cu"`) - SPEC's
- `tests/ds4_attn_v7t4_test.cu:6` (`#include "../src/ds4/ds4_kernels.cu"`) - **the deviation**: the same case as
  `ds4_attn_mma_test.cu`, added upstream in #369 (`e9b5df45b5`, 2026-10-22) - before the 12-15 decision - and
  missed by SPEC's / ARCH's four-file list. Without it the lint would fail on a clean tree, so it is allowlisted
  with its own reason; see open question 1.

The pre-lint enumeration (`scratch/scan_includes.py`, every file under the four roots plus bench/tools/serve)
found exactly these 19 inside the scan roots, plus `tools/test_metal_alloc_free_blocks.c:7`
(`#include "ggml-alloc.c"`) - `tools/` is not engine source and stays out of the scan (open question 5).

## 3. Tests run and their results

All CPU-only, one module at a time, `/opt/llm/saguaro/.venv/bin/python` (3.13.5):

| Run | Result |
|---|---|
| `tools/lint/no_include_source.py` on this tree | rc 0: `1594 source file(s) under engines, src, include, tests - no #include of a .cu/.cpp/.c/.cc/.mm file outside the allowlist (19 entries, none expired at P1, the list has not grown since tools/lint/no_include_source.py's first commit)`; 2.7 s |
| `python -m unittest tools.test_no_include_source -v` | **11 tests, OK** (10.2 s): lint passes on this tree; tool exits 0 here / exits 1 on a fixture repo naming each `file:line`; allowlist is exactly the 19 known cases (pinned); every entry has a reason, a valid phase, not yet expired; every entry still live; a fixture offender under each scan root fails the lint 4 times while line/block-commented, `<system>`, `.cuh`, `.h` includes and the `tools/` file stay clear; allowlisting quiets exactly the listed file; `check(phase="P2")` expires and names all 19, `phase="P1"` expires none, an unknown phase raises; the git ratchet - baseline found, growth empty here, added entry and P1->P2 move caught, removal and P1->P0 move allowed (skipTest on a shallow clone); the 11 wrappers are each their base `.cu` with the define present |
| `python -m unittest discover -s tools -p "test_no_include_source.py"` (CI's import mode) | **11 tests, OK** (10.1 s) |
| ratchet sanity (ad hoc, not committed) | `baseline_allowlist` finds step 1's commit `968fbd573e` (19 entries); `allowlist_growth` empty; simulated growth caught, simulated shrink allowed |

No other test module was run (the plan names this one). No GPU anything: the lint reads source text; the tests
read sources, git history and two temp fixtures.

## 4. Rules checked

| Rule | What it says | How it is checked here | Result |
|---|---|---|---|
| PLAN item 1 | a lint fails any `#include` of a `.cu`/`.cpp`/`.c` file in engine sources, with an expiring allowlist (file, reason, expiry phase) listing the 11 wrappers, the two rows, `mmq_nvfp4_w4a4.cu` and the test files | `tools/lint/no_include_source.py`: scan + `ALLOWLIST` + expiry via `PHASES`/`CURRENT_PHASE`; fixture test proves an unlisted include fails and the tool exits 1 | done (the tree's offenders: 19 - the plan's 18 plus `ds4_attn_v7t4_test.cu`, open question 1) |
| PLAN item 2 | the allowlist may only shrink, checked against git | `baseline_allowlist` / `growth_messages` / `allowlist_growth` in the tool; `main()` enforces; the test covers both the git path and the rule on hand-built lists | done (skips with a note on a shallow clone - open question 2) |
| PLAN item 3 | CPU tests | `tools/test_no_include_source.py`, 11 tests, both import modes | 11 OK |
| PLAN item 4 | this report with "Rules checked"; no GPU | this file; no GPU used anywhere | done |
| SPEC BLD-4 (S-18, D-039) | "Per-model kernel instantiation never `#include`s a `.cu`/`.cpp` file ... A lint fails an `#include` of a source file. It starts with an expiring allowlist of today's other cases" (the two rows "P1 fixes them like the wrappers", `mmq_nvfp4_w4a4.cu:18` "(P1)", the four test files "which expire in P1") | the allowlist's 19 entries carry exactly those cases (plus the fifth test file), all expiring at P1; SPEC's four line numbers (`:5`, `:5`, `:18`, `:6`, `:2`, `:23`, `:3`) all match the tree today | done, with the one deviation recorded |
| ARCH 13.1 | "Lint `tools/lint/no_include_source.py` fails an `#include` of `*.cu|*.cpp|*.cc|*.mm`. It has an expiring allowlist: the four test files of SPEC BLD-4, which expire at the P1 exit" | the tool lives at that path; the banned set is the plan's three plus ARCH's `.cc`/`.mm`; the test-file entries expire at P1 (`CURRENT_PHASE = "P1"`, so the expiry bites when the phase advances to P2) | done, with the same deviation |

## 5. GPU work owed to the manager

None. This plan is source-text linting only; no card test, build or measurement is owed from it. (For the
record: the BLD-4 *replacement* work - `saguaro_kernel_variants()` deleting the 11 wrappers, the two rows and
`mmq_nvfp4_w4a4.cu` - is PLAN-migration P1 item 10's, with its own G0 gate on the cards; when that lands, the
allowlist entries go with it and `stale_entries`/the liveness test refuse to leave them behind.)

## 6. Open questions

1. **The fifth test file.** SPEC BLD-4 and ARCH 13.1 list four test files; the tree has five -
   `tests/ds4_attn_v7t4_test.cu:6`, the same `ds4_kernels.cu` include as `ds4_attn_mma_test.cu`, upstream #369
   (`e9b5df45b5`, 2026-10-22), before the 12-15 decision. It is allowlisted (expiry P1, own reason) so the lint
   passes on a clean tree. Should SPEC/ARCH's list be amended to five, or does the manager want it handled
   differently (e.g. fixed before P1 exit like the rest)?
2. **The ratchet on a shallow clone.** `baseline_allowlist` needs the tool's first commit in the local history;
   CI's default fetch-depth-1 checkout does not have it, so the shrink check prints a note and skips there. It is
   enforced wherever full history exists (this worktree, the manager's boxes, any local run). If CI must enforce
   it, the checkout would need `fetch-depth: 0` (or a recorded baseline) - the plan's "check against git" is met
   where git history reaches.
3. **No dedicated CI step or docs row was added** (the plan does not ask for one): CI's
   `python -m unittest discover -s tools -p "test_*.py"` job picks `tools/test_no_include_source.py` up
   automatically, and that test runs the lint against the tree and the git ratchet - so an unlisted include or a
   grown allowlist fails CI through the test either way. If the manager wants the lint as a visible line in the
   run log, it is one `run:` step next to `check_pre75` in `.github/workflows/tests.yml` (and optionally a row
   in `docs/RELEASE-CHECKS.md`).
4. **The `CURRENT_PHASE` bump.** It stays `"P1"` on this branch: the 19 entries are live until P1's exit. Whoever
   closes P1 bumps it to `"P2"` - at that moment every entry still listing P1 expires and fails the lint, which
   is the intended forcing function for "the wrappers/rows/TU/tests entries go at the P1 exit".
5. **`tools/test_metal_alloc_free_blocks.c:7`** (`#include "ggml-alloc.c"`) is the one other source-including
   `#include` in the tree; `tools/` is not engine source, so the scan roots leave it alone. Say the word if the
   manager wants `tools/` (or `bench/`) scanned too - it would need an allowlist entry or a fix.