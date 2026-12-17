# REVIEW-RESULT.md - p8-artifact-source review (read-only; this file is the only one written)

MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch `saguaro/q1-p8-artifact-source`, HEAD
`b3a4be864d`, 5 commits: the four step commits `73e208ddde` / `f27941b692` / `f1000fcd97` / `02d928d14c` and the
report `b3a4be864d`) against `PLAN-p8-artifact-source.md` and `REPORT-p8-artifact-source.md`. Working tree clean.
All runs CPU-only: no GPU, no CUDA/HIP toolkit (`which nvcc hipcc` finds neither), no engine binary, no
`nvidia-smi`. The plan's two test modules run one at a time from the source root with `TMPDIR=scratch`:
`artifact_source_test` **68 checks OK**, `artifact_qfn_source_test` **118 checks OK** (both direct and via
`ctest -R artifact_`, 2/2); a clean rebuild of all five new translation units under `-Wall -Wextra`
(`maya_warnings`) produced **no warnings**; `tools/lint/raw_alloc.py` rc 0; `tools/lint/stdout_lint.py` OK (no new
writes); `tools/lint/layering.py` shows no new edge. No GPU test was run (none is required - the parity test runs
the engine's loader on the `gpu::fake` shim, every CUDA name landing on host memory).

## Verdict

**MERGE-WITH-NITS.** No correctness bug found; no required plan item skipped; no test weakened (the diff adds two
new test files and changes no existing test); the generated file untouched; the engines' own readers untouched;
locks/threads/stdout clean; nothing outside the repo, no secrets. The nits are a robustness asymmetry in
GgufSource's range check, a slightly-off layering-lint rationale in the report, and an untested refusal edge; the
observations ride for the manager (the plan's "wrap" wording read as "mirror + parity proof", and the report's
tracking per the house convention).

## Findings

### Blocking

None.

### Nits

- **N1 (robustness asymmetry, out of contract).** `GgufSource::read` range-checks against the caller's
  `TensorRef.bytes` (`runtime/artifact/src/gguf_source.cpp:96-104`) and `GgufSource::map` against it too
  (`:127-130`, `:141`), while `QfnSource` re-derives offset/bytes from its own index by name
  (`runtime/artifact/src/qfn_source.cpp:88-116`, `:225-232`) and is immune to a stale or forged ref. A
  caller-constructed `TensorRef` with a real name but an inflated `bytes` would pass GgufSource's range check and
  its `memcpy` (`gguf_source.cpp:110`) could read past the real payload - within the shard's mapping, or past the
  file end (SIGBUS). Out of contract (a `TensorRef` comes from `tensors()`/`find()`, which always carry the
  reader's own count), so not blocking; the cheap fix is to re-derive via `strata::tensor_payload_bytes(*ti)` for
  symmetry with QfnSource.

- **N2 (report accuracy, cosmetic).** `REPORT-p8-artifact-source.md:82-83` says the layering lint "shows no new
  edge from `runtime/artifact`" and attributes the one `artifact -> runtime` edge to the engine's
  `gguf_reader.hpp -> geometry.hpp`. The edge attribution is correct (verified:
  `engines/qfn/include/strata/artifact/gguf_reader.hpp:37` -> `strata/core/geometry.hpp`, pre-existing - the diff
  touches no `engines/` file), but the reason is different: `tools/lint/layering.py`'s `CPP_DIR_RULES` has no entry
  for `runtime/artifact/` (or `runtime/mem/`), so `cpp_layer()` returns None and those files are skipped entirely
  (`layering.py:268-269`) - the lint never sees the new library. The claim holds, but the lint's coverage gap (a
  follow-up could add a `runtime/artifact/` rule) is worth knowing.

- **N3 (rejection-timing differences, one untested path).** Two places where QfnSource's refusal timing differs
  from the engine's loader, both disclosed but neither exercised by the fixture: (a) a shape-only row
  (`code_bits != 0 && dst_bytes == 0`) - the engine refuses the whole pack at load
  (`engines/qfn/src/core/weights.cpp:307-312`), QfnSource lists it and refuses the read
  (`runtime/artifact/src/qfn_source.cpp:97-101`); (b) a missing payload file - the engine fails at load
  (`weights.cpp:313-318`), `QfnSource::create` succeeds and fails lazily on the first read/identity
  (`qfn_source.cpp:74-84`, `:107-108`). Both reject; the timing differs. The shape-only read-refusal path
  (`qfn_source.cpp:97-101`) is not exercised (the fixture's five rows are all `code_bits == 0`). Minor coverage
  gap.

### Observations (for the manager, not defects of this change)

- **O1 (the plan's "wrap" wording, read as "mirror + parity").** `PLAN-p8-artifact-source.md:6-7` says QfnSource
  should "wrap the existing reader, do not rewrite it." The implementation mirrors the 19-field row format
  (`qfn_source.cpp:168-174`) rather than calling `WeightTable::load`. Justified and disclosed
  (`qfn_source.hpp:11-18`, `REPORT-p8-artifact-source.md:62-65`): `WeightTable::load` uploads to a device arena
  (`cudaMalloc`/`cudaMemcpy`/`cudaHostAlloc`), which a CPU-only leaf has neither nor should, and the plan itself is
  CPU-only. The plan's binding proof - "prove with a test that QfnSource lists and reads the same bytes as the
  engine's current reader" - is delivered and passes (118 checks). The intent of "wrap, don't rewrite" (no drift)
  is met by the field-for-field mirror plus the parity proof. Not a violation of the plan's binding requirement;
  noted so the manager knows "wrap" was read as "read the same way, proven equivalent."

- **O2 (the report's tracking).** `PLAN-p8-artifact-source.md:9` says "REPORT-p8-artifact-source.md untracked"; the
  coder committed it force-added past the shared exclude, per the house convention (the base task's
  `REPORT-int-14b.md` is tracked the same route, `edc1808e66`, reviewed and passed at `8136ddd990`). Disclosed
  (`REPORT-p8-artifact-source.md:127-129`, commit `b3a4be864d`). Consistent with the reviewed house practice; the
  manager may want to confirm.

- **O3 (interface scope vs ARCH section 11).** ARCH's sketch (`ref/ARCH-saguaro.md:859-869`) also sketches
  `manifest()`, `tensor()` (mmap view), `expert(layer, expert, Part)`, `extra()`. The delivered interface is the
  dense-tensor + identity slice the plan itself specifies (`PLAN-p8-artifact-source.md:4-7`). The report discloses
  this (`REPORT-p8-artifact-source.md:108-112`) and the follow-up list is present and specific (StrataSource needs
  zstd + `Pack` adaptation; Ds4Source needs DSE1 parsing + `expert()` direct-I/O; Hy4Source needs HYE1 +
  StrataSource for the SQ packs; Mm3Source needs the Mm3 layout; SGPK v1 is P8 item 4's writer). The follow-ups
  extend the interface; this slice does not pretend to be the whole of it. The parity fixture also covers only the
  dense kinds (0/1/2/4), not kind 3 (f16_in_f32) or quantized rows (`codes_bytes != 0`) - those come with the
  expert-pack follow-ups, and QfnSource's read is kind-independent (it reads `src_off`/`src_bytes` regardless), so
  the parity relationship holds by construction.

## Verification detail (each item the brief names)

- **Correctness.** QfnSource's row parse is field-for-field the engine's (`qfn_source.cpp:168-174` vs
  `engines/qfn/src/core/weights.cpp:202-207` - same format string, same 19 fields, same order); the header parse is
  identical (`qfn_source.cpp:155` vs `weights.cpp:194`); the file-id mapping is identical
  (`qfn_source.cpp:31-39` vs `weights.cpp:70-78`); the refusals match (no header / no rows / unparseable row -
  `qfn_source.cpp:175-190` vs `weights.cpp:208-227`). The parity test proves byte equality against the engine's
  real `WeightTable::load` on the `gpu::fake`: for the copied kinds (0/2/4) the arena holds the pack's own bytes and
  QfnSource's read equals them byte for byte; for the converted kind (1) the two readers differ by design and the
  test pins both halves against the same source pattern (QfnSource's raw 4 B/elem source, the arena's high-16-bits
  narrowing - verified against `weights.cpp:418-433`'s `Bf16High`, value by value). 118 checks, re-run here (rc 0).
  GgufSource wraps `strata::GgufModel` (the engine's own reader) - the API usage verified against `gguf_reader.hpp`
  (the constructor, `find(name,&shard)`, `in_bounds`, `tensor_data`, `data_start`, `path`, `tensors`,
  `tensor_payload_bytes`, `ggml_type_name` all present). `files_identity`'s sampling follows the engine's
  `hash_sampled_file` shape (`expert_source.cpp:6182`); content-only (no name/path), domain-tagged, order-sensitive,
  a missing file is an error - all tested.
- **Feature OFF unchanged.** No feature flag; the library is new and unused by any engine (only the two test targets
  link it - `CMakeLists.txt:349`, `:365`); the diff touches no `engines/`, `src/`, `serve/`, or `tests/` file
  (verified: `git diff --stat` over those paths is empty). The engines' own readers are untouched; their paths are
  byte-identical.
- **Locks / threads / stdout.** No threads, no locks, no stdout writes in the library (grep-verified); `Source` is
  documented not thread-safe (`source.hpp:63`). `tools/lint/stdout_lint.py`: OK, no new writes. The added
  `std::printf`/`std::fprintf` lines are all test-harness result lines in the house style.
- **Generated file.** `serve/qfn_engine.py`: 0-line diff (verified). The generated `gguf_reader.hpp`
  (`scripts/split_artifact.py`) is unchanged (the diff touches no `engines/` file).
- **Tests really exercise the change.** `artifact_source_test` 68 OK, `artifact_qfn_source_test` 118 checks OK (both
  direct and via `ctest -R artifact_`, 2/2), re-run here after a clean rebuild; clean under `-Wall -Wextra`
  (rebuild verified, no warnings). The parity test compiles the engine's `weights.cpp` unmodified against the
  `gpu::fake` shim (the `gpu_fake_expert_cache` pattern, `CMakeLists.txt:355-370` mirrors `:2295-2308`). No test
  weakened: the diff adds two new test files and changes no existing test.
- **No paths outside the repo, no secrets.** Scanned every added line: no absolute paths outside the worktree (the
  tests resolve `$TMPDIR` relative to cwd, defaulting to cwd), no credential-like content.
- **Commit hygiene.** 5 commits, named-path adds, no `git add -A`, zero `Co-Authored-By`/`Claude-Session`/
  `Assisted-by` lines in the range (verified).

## Plan conformance

Every requirement of `PLAN-p8-artifact-source.md` (no PLAN-UPDATE or RCA names other binding plans; the plan names
`ref/PLAN-migration.md` P8 item 3 and `ref/ARCH-saguaro.md` section 11 as references - both read in-tree):

| # | plan item | status |
|---|-----------|--------|
| 1 | Add `runtime/artifact/` (header + lib + tests) | done - `73e208ddde`, `f27941b692`, `f1000fcd97`, `02d928d14c` |
| 2 | `artifact::Source` interface: open, list tensors with type/shape/offset, read a range into a caller buffer, map when the backend can, file identity for the session key | done - `73e208ddde`; `source.hpp:64-116` (kind/tensors/find/read/map/identity/error + `open()` + `files_identity()`) |
| 3 | `GgufSource` (plain GGUF, multi-shard), wrapping the engine's reader | done - `f27941b692`; wraps `strata::GgufModel` behind a pimpl (`gguf_source.cpp:33-65`), the engine's reader untouched |
| 4 | `QfnSource` - the QFN pack folder as the engine reads it today | done - `f1000fcd97`; mirrors the 19-field row format rather than calling `WeightTable::load` (impossible from a CPU-only leaf: it uploads to a device arena); disclosed, pinned by the parity test (O1) |
| 5 | Tests on small generated fixtures (no model files in the tree) | done - both tests write fixtures at runtime under `$TMPDIR=scratch`; no model files in the tree |
| 6 | Do NOT switch any engine to it yet | done - no engine file in the diff; only the two test targets link `saguaro_artifact` |
| 6 | Prove with a test that QfnSource lists and reads the same bytes as the engine's current reader on a tiny fixture pack | done - `02d928d14c`; `artifact_qfn_source_test`, 118 checks, re-run here (rc 0) |
| 7 | The other adapters (Strata, Ds4, Hy4, Mm3) are follow-ups - list what each needs | done - `REPORT-p8-artifact-source.md:131-158` |
| 8 | `REPORT-p8-artifact-source.md` | done - `b3a4be864d`; committed per the house convention rather than left untracked - disclosed (O2) |

No item is unmet, and no item was left by the coder as a design call the plan required it to decide.

Rules checked: VER-6, R24 (the review-lint contract this file is written under; `ref/PLAN-migration.md:378`); VER-3
(no pinned test result weakened - no existing test touched); MEM-1 (`tools/lint/raw_alloc.py` rc 0 - the new code
makes no raw allocation calls); OBS-2 (no new stdout writes - `tools/lint/stdout_lint.py` OK). The brief's
`plans/arch-next/SPEC-saguaro.md` is not in this worktree (`plans/` is absent); the ids are taken from the in-tree
`ref/SPEC-saguaro.md`.

## GPU-owed to the manager

Nothing in THIS diff requires a GPU - the adapters are CPU readers and the parity test runs the engine's loader on
the `gpu::fake` shim. The following are owed when the engines switch over to `artifact::Source` (separate jobs, not
this plan), per `REPORT-p8-artifact-source.md:160-174`:

1. The per-engine switch-over jobs (QFN, Ds4, Hy4, Mm3, Strata/Inkling) that load weights through
   `artifact::Source` onto the card. None done here, per the plan.
2. `map()`'s device path - the host file mapping is exercised on CPU only; whether a GPU backend maps device memory
   (or needs a staged/GPUDirect path) is untested on a card.
3. The card-side parity - that QfnSource's bytes feed the engine's GPU kernels identically.
4. Large-shard timing - `identity()`'s sampled hash and `map()`'s `mmap` over 34 GB shards are unmeasured on real
   hardware.

---

Review process: read-only apart from this file and `scratch/`; relative paths only; no `cd`, no `git stash`, no
`pkill -f`/`pgrep -f`; no sub-agents; no questions asked; the plan's test modules run one at a time; nothing GPU
touched; `git status` clean before and after; `REVIEW-RESULT.md` the only file written and committed.