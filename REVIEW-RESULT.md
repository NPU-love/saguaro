VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - plan-check-block-count

Reviewed `git diff e4bfb933b6ebcb28fc51a88721599975aa987e8b..HEAD` (commits `4b90a0b110` fix+test, `81d863de50`
report) against PLAN-plan-check-block-count.md and REPORT-plan-check-block-count.md. The plan names no numbered
items, no PLAN-UPDATE and no binding RCA; its requirements are the three below plus "Base: int-14f. CPU only."

Rules checked: none touched

## Plan conformance

| PLAN requirement | Status |
|---|---|
| Find where `--plan` reads block_count | done (commit 4b90a0b110, REPORT §2): the `--plan` block (engines/qfn/src/program/generate.cpp:4141-4161) never ran `select_geometry_for_file` - the startup scan only fires for `--native`/`--print-path` on argv (generate.cpp:3534-3539) - so the guard `geometry_unsupported` (engines/qfn/include/strata/artifact/gguf_reader.hpp:792-836, `block_count` pinned at :799) compared the 40-layer file against Flash-Next's `kCompiledGeometry` (geometry.hpp:110-114). Verified by reading the code |
| Fix the check (or the table it compares with) | done (commit 4b90a0b110): generate.cpp:4142-4148 selects the compiled shape from the model file (`select_geometry_for_file(o.native_shards.front())`, geometry_table.hpp:185-197) before `geometry_from_gguf` reads it, mirroring the load's own startup scan |
| A test with a 40-layer fake | done (commit 4b90a0b110): engines/qfn/tests/core/qwen4_geometry_select_test.cpp, registered at engines/qfn/CMakeLists.txt:658-662. Rebuilt and run in this review (g++ 14.2.0, `-std=c++20 -Wall -Wextra -Werror` - the project's set, CMakeLists.txt:529-543, :149): all 4 checks pass, exit 0 |
| Base int-14f, CPU only | done: branch is from `e4bfb933b6` (int-14f); no GPU ran here or in the report; the GPU tests owed to the manager are listed in REPORT §6 (end-to-end `--plan` needs a card for the device facts, generate.cpp:4170-4184; the engine build needs nvcc, absent here) |

No required item was skipped by the coder; nothing was weakened: the diff adds a new test and touches no existing
test or header (gguf_geometry_test.cpp and every other suite is untouched).

## Findings by severity

### Correctness - no bugs found

- The fix is the load's own mechanism moved into `--plan`: `select_geometry_for_file` resets to Flash-Next, reads
  the file's geometry, selects Qwen4, and reverts a mismatch (geometry_table.hpp:185-197), so a Qwen4-35B-A3B file
  (256 experts, top-8, matching `qwen4_35b_a3b()`, geometry.hpp:86-106) selects Qwen4 and the guard passes; a
  Flash-Next file selects back (no-op); Qwen3.6 (`qwen35moe`) reverts through `compiled_geometry_mismatch`'s family
  check (family_layout.hpp:176-178) and its own guard never compared the compiled layer count - untouched, as the
  report claims.
- `o.native_shards.front()` at generate.cpp:4148 is safe: the shards are resolved at generate.cpp:4124-4132
  (error returns 2) and `gguf_split_paths` never returns an empty vector - it returns `{any}` or throws on a
  missing shard (gguf_split.hpp:23-50). `select_geometry_for_file` catches `std::exception` internally
  (geometry_table.hpp:195-196), so the new call cannot throw past the block. The existing line below it
  (generate.cpp:4150) already dereferenced `.front()` the same way.
- The test's expected refusal string matches the guard's format exactly (gguf_reader.hpp:825-826):
  `qwen4exp.block_count = 40, the kernels are compiled for 48` - the plan's quoted message. The fake's keys match
  `qwen4_35b_a3b()` key for key (block_count 40, embedding 2048, heads 16/2 x 256, experts 256 top-8, ff 512,
  ssm 128/16/32/4096, conv 4, interval 4, rope 64, hc 4 x 256, indexer 4 x 128, top_k 2048, compress_ratios on
  every 4th layer from 3, rms_eps 1e-6); the Flash-Next fake matches the `ModelGeometry` defaults
  (geometry.hpp:24-61).
- The update's call form the fix targets is real: saguaro.py:4349 runs
  `[exe, "--plan", "--settings-file", cfg, "--json"]` - no `--native` on argv, exactly the gap the report
  describes. The two `bench/.../update*.out` the plan cites are not in this worktree (confirmed; the report says
  so), so the log lines were not re-read - the reproduced guard message is the plan's own quote.

### Behaviour with the feature OFF - unchanged

- All 7 added lines in generate.cpp sit inside `if (o.plan_only)` (generate.cpp:4076-4241); a run without
  `--plan` takes byte-identical paths. Within `--plan`, a Flash-Next config nets to no change (selection reverts,
  test case 3), and a canonical-pack config (no `--native`) skips the block entirely, as before.

### Locks, threads, stdout

- No locks are involved. `select_geometry` mutates globals (`geo::kQwen4`, `kCompiledGeometry`,
  compiled_geo.hpp:52-71), but the `--plan` block runs single-threaded at startup before any worker exists - the
  same assumption the existing scan at generate.cpp:3534-3539 rests on. `select_geometry_for_file` prints nothing,
  so no stdout interleaving is added.

### Generated files

- `serve/qfn_engine.py` is not in the diff (4 files: the fix, the new test, CMake registration, the report).
  No generated file touched, so no generator run was owed.

### Tests that really exercise the change

- The new test exercises the fix's whole mechanism - refusal before selection (the bug, verbatim message),
  acceptance after `select_geometry_for_file`, the geometry read (40 layers, top-8), and the Flash-Next
  no-regression - and I rebuilt it clean under the project's warning set and ran it: all pass, exit 0. It cannot
  execute the one-line call site in `generate.cpp` itself; see nit N1. The CMake registration mirrors
  `gguf_geometry_test` (CMakeLists.txt:655-662) and links `strata_artifact`, the include-only INTERFACE lib
  (CMakeLists.txt:549-551) - CPU-safe, no GPU.

### Paths and secrets

- The test writes its synthetic GGUFs under `std::filesystem::temp_directory_path()` (test :33-45) - the
  established convention in this suite (gguf_geometry_test.cpp:32 and 10+ others do the same); no hard-coded
  absolute paths, no model files, no secrets anywhere in the diff.

## Nits

- **N1 (coverage, honest limitation):** no test in the repo runs the fixed call site itself - the `--plan` block
  of `generate.cpp`'s `main` - because `--plan` needs the device facts (generate.cpp:4170-4184, a card) and the
  full engine build (no nvcc here). The test covers the mechanism the one-line fix depends on; the manager's
  end-to-end `--plan` run (REPORT §6) is the true regression confirmation. Acceptable under the plan's
  "CPU only" scope; noted so the manager does not read the CPU test as covering the binary.
- **N2 (pre-existing, out of scope, not introduced here):** `select_geometry_for_file` reverts when the file
  mismatches the compiled shape on experts/top-k (geometry_table.hpp:194 via `compiled_geometry_mismatch`,
  family_layout.hpp:170-174), so a pruned Qwen4 variant (top-k != 8) still gets the
  "block_count = 40 ... compiled for 48" refusal from `--plan` - the same refusal the load path gives
  (generate.cpp:5241-5244), so the two stay consistent. The plan's file (256 experts, top-8) is unaffected;
  no action owed by this plan.

## GPU tests owed to the manager (as listed by the coder; confirmed necessary)

1. Full engine build (`generate.cpp` is only reachable through the CUDA/HIP build).
2. End-to-end `saguaro-qfn --plan --settings-file <saguaro-qwen4-35b-a3b-ud-q4_k_xl.json> --json` on a box with
   a card: expect a `{"valid": ...}` verdict (exit 0/1) instead of the block_count refusal; a Flash-Next config
   must still answer as before; then the update's CTX-8 check answers rather than going on.

## Verdict rationale

Every plan item is done and committed; no correctness bug, no weakened or flipped test, no OFF-path change, no
lock/thread/stdout hazard, no generated-file or path/secret issue. The two nits are an honest environment-limited
coverage gap (N1) and a pre-existing, consistent behaviour outside this plan's scope (N2). MERGE-WITH-NITS.