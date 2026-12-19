# REPORT-plan-check-block-count - `--plan`'s geometry check refused a Qwen4 config ("block_count = 40, the kernels are compiled for 48")

Branch `saguaro/q1-plan-check-block-count`, from int-14f (`e4bfb933b6`). Brief: `PLAN-plan-check-block-count.md`.
CPU only; no card ran. Fix committed as `4b90a0b110`.

## 1. The symptom

The stock update's CTX-8 check (`saguaro.py plan_verdict`: `saguaro-qfn --plan --settings-file <config> --json`)
could not answer for `saguaro-qwen4-35b-a3b-ud-q4_k_xl.json`: the engine died on the geometry guard with

    qwen4exp.block_count = 40, the kernels are compiled for 48

so `plan_verdict` got no verdict and the update went on without checking the Qwen4 config (fail-open). The served
load was fine (the gates passed) - only `--plan` failed. Seen on mangonel's beta install since int-p3d and again on
beta.5's fix branch (the two `bench/.../update*.out` the plan names; neither bench dir is in this worktree).

## 2. Root cause

One binary runs both compiled shapes and picks the sizes from the model file at load
(`strata::core::select_geometry_for_file`, called from `generate.cpp`'s startup scan for `--native` / `--print-path`
on argv). `--plan` is invoked with only `--settings-file` - the model file is named in the config's `args`, not on
argv - so the startup scan never fired and `kCompiledGeometry` stayed Flash-Next's (48 layers). `--plan` then read
the geometry with `geometry_from_gguf(..., compiled_guard = true)`, whose guard (`check_architecture` ->
`geometry_unsupported`, `engines/qfn/include/strata/artifact/gguf_reader.hpp`) pins `block_count` against
`kCompiledGeometry`: a Qwen4-35B-A3B file (40 layers) was compared against 48 and refused on its first pinned key.
A Flash-Next config was unaffected (48 vs 48), which is why only the Qwen4 config failed.

## 3. The fix

`engines/qfn/src/program/generate.cpp`, the `--plan` block: select the compiled shape from the model file before the
guard reads it - `strata::core::select_geometry_for_file(o.native_shards.front())`, the metadata shard the geometry
is read from on the line below. This mirrors what the load already does at startup. `select_geometry_for_file` reverts
a mismatch, so a Flash-Next file selects back to Flash-Next (a no-op) and Qwen3.6 (`qwen35moe`, a different guard that
never compared the compiled layer count) is untouched; only a Qwen4 file switches the compiled shape, which is the
point. The guard still refuses a genuinely wrong shape - the fix makes it compare against the shape the file's own
sizes select, not against Flash-Next's by default.

## 4. Files changed

| File | Change |
|---|---|
| `engines/qfn/src/program/generate.cpp` | the `--plan` block selects the compiled geometry from the model file before `geometry_from_gguf` (one call + comment) |
| `engines/qfn/tests/core/qwen4_geometry_select_test.cpp` | new: the 40-layer fake (below) |
| `engines/qfn/CMakeLists.txt` | registers `qwen4_geometry_select_test` beside `gguf_geometry_test` (in `SAGUARO_BUILD_TESTS`) |

## 5. Tests run and their results

`engines/qfn/tests/core/qwen4_geometry_select_test.cpp` - synthetic GGUFs, no model, no GPU (the geometry / selection
headers are header-only and CPU-safe; `strata_artifact` is an include-only INTERFACE lib). It builds a 40-layer
Qwen4-35B-A3B fake (every key the guard pins, matching `geometry.hpp`'s `qwen4_35b_a3b()`) and a Flash-Next fake, then:

1. before any selection the guard refuses the Qwen4 fake on `block_count` (reproduces the bug, verbatim message);
2. after `select_geometry_for_file` the guard accepts it, and `geometry_from_gguf` reads 40 layers, top-8;
3. a Flash-Next file still selects Flash-Next and is accepted (no regression for the common case).

Compiled standalone with the project's warning set (`g++ -std=c++20 -Wall -Wextra -Werror`, g++ 14.2.0), clean:

    qwen4_geometry_select_test
      before selection the guard refuses the Qwen4 file on block_count: qwen4exp.block_count = 40, the kernels are compiled for 48 ok
      after select_geometry_for_file the guard accepts the Qwen4 file                              ok
      geometry_from_gguf reads the Qwen4 file: 40 layers, top-8                                    ok
      a Flash-Next file still selects Flash-Next and is accepted                                   ok
    qwen4_geometry_select_test: all passed        (exit 0)

Run as `./scratch/qwen4_geometry_select_test` (binary under `scratch/`, gitignored). It is also registered as the CTest
`qwen4_geometry_select_test` for the tree's normal `SAGUARO_BUILD_TESTS` build. Only this module was run (the plan
names the 40-layer-fake test; no other suite was touched - no header or existing test was modified).

## 6. Owed to the manager (GPU)

- **End-to-end `--plan` on a Qwen4 config.** `--plan` prices the plan against the device facts (`cudaGetDeviceCount`
  / `probe_card_facts`, `generate.cpp`'s `o.plan_only` block), so it needs a card; the CPU test covers the geometry
  selection the fix touches, not the whole run. On a box with a card: rebuild `saguaro-qfn` and run
  `saguaro-qfn --plan --settings-file <saguaro-qwen4-35b-a3b-ud-q4_k_xl.json> --json` - expect a `{"valid": ...}`
  verdict (exit 0/1) instead of the `block_count = 40` refusal, and the update's CTX-8 check to answer rather than go
  on. A Flash-Next config should still answer as before.
- **Full engine build.** `generate.cpp` is only reachable through the CUDA/HIP build (no nvcc here); the change is one
  call to `strata::core::select_geometry_for_file`, already included and already called the same way at
  `generate.cpp:3537`, and `o.native_shards` is `std::vector<std::string>` (matches the `const std::string&`
  parameter) - but the build itself is the manager's.

## 7. Open questions

- None blocking. The fix is the load's own startup selection moved into `--plan`; if a future compiled shape is added
  beyond the two `select_geometry_for_file` knows (`geo::select`'s bool), the selection here follows it automatically.
- The two `bench/.../update*.out` the plan cites are not in this worktree, so the exact update log lines were not
  re-read here; the guard message the test reproduces is the one the plan quotes.