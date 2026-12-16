# REVIEW-RESULT - p1-bld5-freshness (PLAN-migration P1 item 13, BLD-5)

MERGE-WITH-NITS

Reviewed `git diff e92ac95a97af5355bd5fc1f65e724b099a14895a..HEAD` (4 commits: 0cb25ec9b3, 7ee12283ec,
a8dbed684b, f23af8e6ce) against PLAN-p1-bld5-freshness.md and REPORT-p1-bld5-freshness.md. Re-ran the plan's
test module and the report's two regression modules, one at a time, CPU only: `tools.test_stamp` 22 OK,
`tools.test_update_cli` 54 OK, `tools.test_build_stamp` 26 OK - every count matches the report. No GPU of any
kind was used in this review (no CUDA/HIP binary, no engine, no nvidia-smi); the builds the tests run are the
host C++ compiler on throwaway projects under `scratch/`.

## Plan conformance

The PLAN names no PLAN-UPDATE or RCA as binding; ref/PLAN-migration.md P1.13 and ref/SPEC-saguaro.md BLD-5
(:274) are the references, both checked.

| plan item | status |
|---|---|
| 1. compiler launcher recording each TU's source+flags hash into a section/sidecar of the object; a link manifest of the object hashes | DONE, commit 0cb25ec9b3 (tools/stamp_cc.py, tools/stamp_link.py, tools/stamp.py; CMakeLists.txt:45-51 and engines/qfn/CMakeLists.txt:49-56 wiring, the ExternalProject hand-through at CMakeLists.txt:2847 and :2882) |
| 2. `tools/stamp.py verify` object by object, refusing a binary whose objects do not match the tree; `--update` calls it, rebuild clean on a mismatch like build-stamp | DONE, commit 7ee12283ec (verify at tools/stamp.py:388/:462; `--update`'s call at saguaro.py:4612-4619 sending a stale-object engine to `stamp_clean_rebuild(..., why=detail)`, the same clean rebuild a differing tree stamp takes) |
| 3. the stale-object test: build, change one source's content via a branch switch without its dependency edge, verify refuses it; CPU only | DONE, commit a8dbed684b (`StaleObjectTest` at tools/test_stamp.py:291 - a real CMake build with the launchers on, a wrapper TU `#include`ing the kernel source with the build system's depfile blind to it, a `git` branch switch changing the included file, the incremental build a no-op, verify refusing with the object and source named, touch-and-rebuild recovering; ran here, 22/22 OK, none skipped) |
| 4. REPORT mapping 1-3 + Plan conformance + Rules checked | DONE, commit f23af8e6ce |

No item is missing or deferred. No test was changed from "answered" to "refused/fails" and no assertion was
weakened: `tools/test_update_cli.py` and `tools/test_build_stamp.py` are not in the diff at all, and the only
existing-code behavior change is additive (saguaro.py's "current" branch gains the object check behind a
manifest that pre-BLD-5 binaries do not have - the legacy path's output is byte-identical).

The report's two deviations from ref/ARCH-saguaro.md's sketch (~977-990) are within the PLAN's own wording and
are documented (REPORT:108-121): sidecars instead of an object section (the plan says "section/sidecar"), and
the closure's file contents + flags hashed instead of the `-E` output (the plan says "source+flags hash"). The
`__DATE__`/`__TIME__` rationale for not hashing `-E` output checks out - src/ds4/ds4_model.cu:19511 uses both,
so an `-E`-output hash would stale every record the next day. Not findings.

## Findings

### MEDIUM

None. No correctness bug found: the writer and the verifier share the one `tu_hash` (tools/stamp.py:74), the
one closure pass (tools/stamp.py:162) and the one source-alone fallback, so the two sides cannot drift; both
launchers are fail-open (a record that cannot be produced is a warning, never a build failure -
tools/stamp_cc.py:94-96, tools/stamp_link.py:112-113); a manifest is written only after a successful link
(tools/stamp_link.py:108-109); signal deaths are re-raised on the launcher (tools/stamp_cc.py:44-48);
`parse_dep_file` resolves relative entries against the cwd it is handed (tools/stamp.py:156 - the fix the
report describes, correct). No new locks, no threads; the launchers inherit the compiler/linker's stdio
(tools/stamp_cc.py:37, tools/stamp_link.py:34) and print their own warnings to stderr, so there is no stdout
line-interleaving concern. Feature OFF is unchanged: with `SAGUARO_TU_STAMPS=OFF` no launcher is set, no
sidecar/manifest exists, and `--update` takes the legacy path with the same "up to date" line as before
(saguaro.py:4612-4619) - pinned by `test_a_legacy_engine_builds_nothing` and the 54 unmodified
`test_update_cli` tests. `serve/qfn_engine.py` (generated) is untouched and not in the diff. No secrets, no
paths outside the repo (the tests' temp files are under the worktree's git-ignored `scratch/`,
.gitignore:22). No attribution lines in any of the four commits; each commit touches only named files.

### NITS

- N1 tools/stamp.py:55 - `import time` is unused in this module (only tools/stamp_cc.py:74 and
  tools/stamp_link.py:97 call `time.strftime`). Dead import.
- N2 tools/stamp_link.py:85-93 - the manifest gathers EVERY archive member `ar t` lists, though the linker
  pulls only some; a stale member that was never linked in would still make `verify` refuse the binary
  (tools/stamp.py:443), causing an unnecessary clean rebuild. The over-refusal is the safe direction (it can
  never ship a stale binary) and the engines' archives are small; noted, not blocking.
- N3 tools/stamp.py:176-177 - `dep_closure` captures the compiler's full `-E` output in memory
  (`capture_output=True`) per TU while needing only the dep file; on a large TU (src/ds4/ds4_model.cu) that is
  per-TU memory churn on every compile and every verify. `stdout=subprocess.DEVNULL` would avoid it.
- N4 tools/stamp_cc.py:60-61 - each source is read in full (`s.read_bytes()`) just to check it exists, then
  re-read by the closure pass moments later. Minor I/O.
- N5 (manager, cost) - `SAGUARO_TU_STAMPS` defaults ON (CMakeLists.txt:44), so every POSIX build now pays an
  extra preprocess pass per TU, and every `--update` on a stamp-current engine re-runs the closure pass per
  object (tools/stamp.py:427 via saguaro.py:4612) before answering "up to date". The report's GPU item 1
  covers the BUILD-side cost; the `--update`-side cost on a real engine (hundreds of TUs) is worth timing too
  before the card harness leans on it.

### Observations (not findings)

- Edge case: if the record's `cwd` (a build dir) no longer exists at verify time, the closure pass cannot write
  its temp dep file (tools/stamp.py:171) and falls back to source-alone - a mismatch against a closure-based
  record reads "stale" (rebuild) rather than "unproven" (warn). Near-unreachable via `--update` (a gone build
  dir means a gone tree stamp, which takes the rebuild branch anyway) and one-shot, not a loop. Noted only.
- `split_launcher` (tools/stamp.py:262) takes both CMake invocation shapes; the end-to-end test ran on CMake
  3.31.6 here, so the bare form is confirmed on this box, and the preamble form is handled and unit-tested.
- Windows: the launchers are off there by design (`NOT WIN32`, CMakeLists.txt:45 / engines/qfn/CMakeLists.txt:50);
  the plan does not ask for Windows, and the report lists the wrapper as a manager item.

## Rules checked

Rules checked: BLD-5 (implemented by this change; ref/SPEC-saguaro.md:274); BLD-2, BLD-3, PERF-8 consulted -
the tree stamp still answers first, the legacy (no-manifest) path's behavior is unchanged, and no gate rule was
weakened. (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this worktree; the spec is
ref/SPEC-saguaro.md.)

## GPU items left to the manager (none run here)

1. The report's four items stand (the nvcc/hipcc closure pass's cost on a real GPU build; a real
   `--setup --rebuild` + `--update` cycle on a GPU host; the Windows launcher wrapper if ever wanted; the GS
   gate integration in P1.14).
2. Added by this review: time `--update`'s per-object verify on a real engine (N5) alongside item 1.

## Review-run rules

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude that names
REVIEW-*.md/REVIEW-RESULT.md, the house way - 853922b1a1); no code edited; test modules run one at a time,
exactly the ones the plan/report name; no GPU, no CUDA/HIP binary, no engine, no nvidia-smi; nothing outside
the worktree (scratch/ only); relative paths only; no cd, no git stash, no pkill/pgrep; no sub-agents; no
questions asked; no git add -A; no attribution lines.