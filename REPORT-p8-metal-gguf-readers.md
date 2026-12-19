# REPORT-p8-metal-gguf-readers.md

PLAN-migration P8 item 5: the Metal tree's own GGUF parsers - QM's `gguf_lite.*` and IK2's `gguf_ik2.hpp` - replaced
by the shared `artifact::Source` / `GgufSource` reader. Base `int-14d`, with `saguaro/q1-p8-artifact-source` merged
in first per the plan's ancestor check (merge `2d60d79ca1`; `git merge-base --is-ancestor saguaro/q1-p8-artifact-source
HEAD` confirms it). Two parts, one commit series each, on a shared step 1 (GgufSource's metadata + shard accessors):
QM is steps 1b-1d, IK2 is steps 2a-2c. Eight step commits, each a named-path commit (no `git add -A`), plain
messages, no attribution lines, no push.

This report is force-added past the shared `info/exclude` (which names `REPORT-*.md` and this report by name) the
house way - the base task's `REPORT-int-14d.md` and `ref/REPORT-p8-artifact-source.md` are tracked by the same
route. This worktree's `.git` is a pointer; `git check-ignore` resolved the rule to `/data/llm/maya/.git/info/exclude`,
which is outside the worktree and was never edited - only read through `git check-ignore`. The plan lists the report
as a deliverable; the house convention for a task's report is to commit it, disclosed here and in open question 1.

No GPU, no Metal, no engine binary, no `nvidia-smi`, no model files in the tree. Both Metal projects
(`engines/qfn/metal`, `src/ik2/metal`) are macOS-only (`if(NOT APPLE) FATAL_ERROR`) and cannot be configured or
built here; their call sites were kept mechanical (a model-type rename + a container), the host-buildable parts were
verified on Linux, and what the Mac build must check is listed below. CPU host build + tests, run one at a time from
the source root with `TMPDIR=scratch` (fixtures stay inside the worktree). No path outside the worktree; temp files
only under `scratch/`; relative paths only.

## What this delivered

Both Metal engines now read their GGUF through `saguaro::artifact::GgufSource` (the strata GGUF reader wrapped behind
`artifact::Source`, delivered by P8 item 3). Neither engine's parsing was rewritten: each gained a small model-file
container that mirrors the old parser's view field for field, populated from `GgufSource` at `open()`, so every call
site is a mechanical type rename.

- **QM (`engines/qfn/metal`)** - `src/engine/model_file.hpp`'s `strata::metal_engine::ModelFile` / `ModelTensor`,
  over `GgufSource`. It preserves `gguf_lite`'s view: FILE-relative tensor offsets (`data_start + TensorRef.offset`),
  the page-rounded `map_bytes`, `meta_str` / `meta_num` (arrays dropped, as `gguf_lite` dropped them), and the
  single-shard view. The engine's `window.cpp` / `stream` / `prompt_chain` and the four Metal test programs now take
  `ModelFile` / `ModelTensor`.
- **IK2 (`src/ik2/metal`)** - `model_file.hpp`'s `ik2::metal::ModelFile` / `ModelValue` / `ModelTensor` +
  `kF32` / `kF16` / `kBF16`, over `GgufSource`. It preserves `gguf_ik2`'s view: DATA-relative tensor offsets
  (`TensorRef.offset`, as `gguf_ik2`'s `Tensor.off` was), the exact `mapped_bytes()`, a full `ModelValue`
  (`.num` / `.str` / `.items` / `.is_array()` - the config's `sliding_window_pattern` is an array), and the
  single-shard view. The engine (`parse_config`, `host_f32`, `map_tensor`, `Engine::load`), the DSpark drafter and
  `main` now take these. (`kQ8_0` / `kNVFP4` are deliberately not redefined here - they come from `mref` via the
  engine's `using mref::...`, and redefining them would collide.)
- **GgufSource's extension (step 1)** - `MetaValue` (every GGUF value kind the wrapped reader parses, sign-aware
  `num()`, an exact array `count` beside a 64-item sample), `ShardMapping` (a shard's whole mapping + its data-section
  start), `metadata()` / `meta()`, and `shard_count()` / `shard_path()` / `map_shard()` - the three things a backend
  that wraps one buffer per file and addresses tensors by file offset needs and `Source` does not carry. No new
  parsing: each relists what the wrapped reader already holds.
- **Two parity proofs** (the plan's requirement): `tests/metal_gguf_lite_parity_test.cpp` and
  `tests/ik2_gguf_parity_test.cpp` each open one small synthetic GGUF through the old parser (compiled on Linux -
  both are plain C++) and the new reader, and compare every field.
- **Two frozen parsers**: `tests/ref/gguf_lite.{h,cpp}` and `tests/ref/gguf_ik2.hpp`, banner-commented FROZEN
  REFERENCE, kept unmodified, part of no production build - nothing under `engines/` or `src/` includes them. Their
  consumers are the parity tests (and, for `gguf_ik2`, the synthetic-model writer `tests/gguf_synth.hpp` + the
  reader's own behaviour test).

## Changes

Eight step commits (plus the base merge), each a named-path commit:

| step | commit | what |
|------|--------|------|
| 1 | `a01ed4f3fb` | `runtime/artifact/include/saguaro/artifact/gguf_source.hpp` (+72: `MetaValue`, `ShardMapping`, the accessors), `runtime/artifact/src/gguf_source.cpp` (+59), `runtime/artifact/tests/source_test.cpp` (68 -> 114 checks) |
| 1b | `33ef7b845a` | `tests/metal_gguf_lite_parity_test.cpp` (new), `CMakeLists.txt` (its target) |
| 1c-i | `c33aa9b8da` | `engines/qfn/metal/src/engine/model_file.hpp` (new), the parity test's `ModelFile` section (98 -> 148 checks) |
| 1c-ii | `2fee216218` | the QM call sites (`window.cpp`, `stream.{h,cpp}`, `prompt_chain.inc`, the four Metal tests `expert_parity` / `gemv_parity` / `prompt_chain` / `token_chain`), `engines/qfn/metal/CMakeLists.txt` (`mtl_artifact`) |
| 1d | `ea01bf8b78` | `gguf_lite.{h,cpp}` -> `tests/ref/` (frozen + banner), the parity target compiles the frozen copy |
| 2a | `ea0e108161` | `tests/ik2_gguf_parity_test.cpp` (new), `CMakeLists.txt` (its target) |
| 2b | `128d487ffe` | `src/ik2/metal/model_file.hpp` (new); the engine / drafter / `main` + the two macOS tests + `tests/ik2_metal_engine_test.cpp` switched; `src/ik2/metal/CMakeLists.txt` (`ik2_artifact`); `CMakeLists.txt` (the engine test links `saguaro_artifact`) |
| 2c | `12d5eaebae` | `gguf_ik2.hpp` -> `tests/ref/` (frozen + banner); `gguf_synth.hpp` / `ik2_gguf_ik2_test.cpp` / `ik2_gguf_parity_test.cpp` repointed |

## Design decisions

- **A container per engine, not `artifact::TensorRef` directly.** Each Metal engine needs its own view: QM's window
  needs a mutable working set and addresses every tensor at a FILE-relative offset inside one wrapped whole-file
  MTLBuffer; IK2's engine + drafter address tensors DATA-relative and read metadata `Value`s with arrays
  (`sliding_window_pattern`). The containers mirror the old parsers field for field, so the switch is a mechanical
  rename and the parity test can pin it.
- **Offsets keep each old parser's convention.** QM's `ModelTensor.offset` is file-relative (as `gguf_lite`'s was);
  IK2's `ModelTensor.off` is data-relative (as `gguf_ik2`'s was). Neither engine's byte addressing changed.
- **Single-shard view.** Both parsers mapped the one file they were given; both containers keep that view (the
  opened shard's tensors) even when the path belongs to a split model, which is all a one-buffer wrap can address.
- **"Delete the old parser" read as "freeze it".** The parity ctest is the plan's proof and it compiles the old
  parser, so the parser cannot vanish. Each is `git mv`'d to `tests/ref/`, banner-commented FROZEN REFERENCE, kept
  unmodified, and out of every production build. (Disclosed, open question 2.)
- **The leaf stays a leaf, per project.** Both Metal projects are standalone CMake projects; the top-level
  `saguaro_artifact` target is not visible to them, so each compiles the artifact sources into its own library
  (`mtl_artifact`, `ik2_artifact`): the same three sources, PUBLIC `runtime/artifact/include`, PRIVATE
  `engines/qfn/include` (for `gguf_source.cpp`'s pimpl over `strata/artifact/gguf_reader.hpp`). On Linux the engine
  test links the top-level `saguaro_artifact` directly (its PUBLIC `maya_warnings` brings `-Wall -Wextra`).
- **No exceptions cross the boundaries** (ARCH section 12): `GgufSource::create` and `ModelFile::open` return
  false / null plus a message.

## Tests run and results

CPU only; each module run one at a time from the source root with `TMPDIR=scratch` (the mmap-based tests resolve
`$TMPDIR` themselves; fixtures stay inside the worktree). All on the committed tree (HEAD `12d5eaebae`):

- `artifact_source_test` - **114 checks OK**. GgufSource's metadata + shard accessors (step 1's extension): every
  value kind, sign-aware scalars, an array's exact count beside its sample, `map_shard`, `shard_path`.
- `artifact_qfn_source_test` - **118 checks OK**. (Unchanged by this plan; re-run to confirm the shared library is
  healthy after the accessors landed.)
- `metal_gguf_lite_parity_test` - **148 checks OK**. The QM parity proof: `gguf_lite` (frozen) vs `GgufSource` vs
  `ModelFile` on a synthetic GGUF - the same tensor names / shapes / types / byte counts / file offsets, the same
  `meta_str` / `meta_num`, the same page-rounded `map_bytes`, and `ModelFile` reproducing the old parser's view.
- `ik2_gguf_parity_test` - **150 checks OK**. The IK2 parity proof: `gguf_ik2` (frozen) vs `GgufSource` on a fixture
  spanning all eight types `gguf_ik2` decodes (F32 / F16 / BF16 / Q8_0 / Q4_K / Q5_K / Q6_K / NVFP4) and every
  metadata kind its `rd_val` reads (value types 0..9) - the same tensor set / names / shapes / types / data-relative
  offsets / byte counts / payload bytes, the same metadata (strings, sign-aware scalars, i32 + string arrays), the
  same file size and data-section start.
- `ik2_gguf_ik2_test` - **12 checks, 0 failed**. The frozen parser's own behaviour (arrays, the aligned data start,
  the byte counts, the refusals) - the reference the parity proof rests on.
- `ik2_metal_engine_test` - **8 checks, 0 failed**. The IK2 engine end to end on the CPU ops: a synthetic
  `inkling2_loop` GGUF (sliding + full layers, the looped core with its passes and gates, NVFP4 + Q8_0 experts)
  loaded through `ModelFile` / `GgufSource`, prompted and decoded - determinism, finite values, in-range tokens.
  This is the Linux seat that verifies the engine's switch-over.
- The IK2 drafter + spec chain (`ik2_metal_draft.hpp`, `ik2_metal_spec.hpp`) - `-fsyntax-only` clean under
  `-Wall -Wextra` on Linux (host C++ the Metal build compiles; no Metal headers in either).
- Clean under `-Wall -Wextra` (`maya_warnings`, which `saguaro_artifact` links PUBLIC); no warnings on any new or
  switched file.

## Disclosed deltas (old parser vs the shared reader)

The parity proofs pin where the two agree; these are where they do not, each harmless for the engines' actual use:

**QM (`gguf_lite` -> `GgufSource`):**

1. A split model's LATER shard handed to `open()` now sees shard 0's metadata (the reader's model-level `metadata()`
   is shard 0's; the engine passes the first shard). `gguf_lite` saw the given file's own metadata.
2. A tensor of an unknown block geometry lists with `bytes = 0` instead of `ref::block_bytes` exiting the process.

**IK2 (`gguf_ik2` -> `GgufSource`):**

3. A metadata value of `u64` / `i64` / `f64` - which `gguf_ik2`'s `rd_val` cannot read at all (it stops at value
   type 9) - now lists: the reader's superset. The IK2 engine's config reads no such key.
4. An array longer than the reader's 64-item sample keeps its exact `count` but only the first 64 items (`gguf_ik2`
   capped at 2^20 and kept all). The engine's `sliding_window_pattern` is within 64.
5. A split model's LATER shard handed to `open()` now sees shard 0's metadata (as QM, 1).
6. A tensor of an unknown block geometry lists with `bytes = 0` instead of being refused at `open` (`gguf_ik2`
   refused such a type at open with the tensor's name; the engine checks `mref::row_bytes` and refuses such a type
   itself at load).

Preserved, not deltas: IK2's data-relative offsets + exact `mapped_bytes()`; QM's file-relative offsets +
page-rounded `map_bytes`; the `u64 > 2^53` precision loss via double (both old parsers had it).

## What the Mac build must check

Neither Metal project builds here (macOS-only). The switch kept their call sites mechanical, but the Mac build owes:

- **QM (`engines/qfn/metal`)**: `mtl_artifact` compiles + links (`source.cpp`, `gguf_source.cpp`, `qfn_source.cpp`,
  PRIVATE `engines/qfn/include` for the pimpl); `strata_metal_kernels` + `strata` link it; the engine loads a real
  GGUF (single + split) through `model_file.hpp` / `GgufSource`; the one-buffer wrap (`wrap_mapping`) addresses
  tensors at the file-relative offsets; `window.cpp` / `stream` / `prompt_chain` + the four Metal test programs run;
  the CPU-vs-Metal parity holds.
- **IK2 (`src/ik2/metal`)**: `ik2_artifact` compiles + links (the same three sources, the same two include seats);
  `saguaro-ik2-metal` (main), `ik2_metal_kernels_test`, `ik2_metal_draft_test` build + link it (via
  `ik2_metal_ops`); the engine loads a real `inkling2_loop` GGUF and the drafter a `dspark` GGUF through
  `model_file.hpp` / `GgufSource`; the Metal ops wrap the mapping; the CPU-vs-Metal parity
  (`ik2_metal_kernels_test`) holds.
- **Both**: the frozen parsers (`tests/ref/gguf_lite.cpp`, `tests/ref/gguf_ik2.hpp`) are test-only and must stay out
  of the Metal builds; `gguf_source.cpp`'s pimpl over `strata/artifact/gguf_reader.hpp` compiles on macOS with
  `engines/qfn/include`.

## Open questions and design notes

1. **The report's own tracking.** The plan lists `REPORT-p8-metal-gguf-readers.md` as a deliverable; the shared
   `info/exclude` names it (and `REPORT-*.md`), so it is committed force-added the house way
   (`REPORT-int-14d.md`, `ref/REPORT-p8-artifact-source.md` tracked by the same route). The exclude file is outside
   the worktree and was not touched. Disclosed here and in the commit.
2. **"Delete the old parser" read as "freeze it".** The parity ctest is the plan's proof and compiles the old
   parser, so it cannot vanish; each is frozen at `tests/ref/` (banner, unmodified, test-only). The plan's "delete"
   is met as "out of the engine, out of every production build".
3. **The IK2 drafter was in scope.** The plan says "replace the Metal tree's own GGUF parsers"; `ik2_metal_draft.hpp`
   is part of the Metal tree and reads `gguf_ik2`, so freezing `gguf_ik2` requires switching it (it calls the
   engine's `host_f32`, so its `File` member moves in lockstep). It is host C++ (no Metal headers) and is
   `-fsyntax-only`-clean on Linux; the Mac build verifies it end to end.
4. **The 64-item array sample.** `GgufSource` keeps an exact `count` and a 64-item sample; `gguf_ik2` kept all (to
   2^20). The engine's only array (`sliding_window_pattern`, at most ~48 entries) is within the sample, so
   `parse_config`'s `by_layer` detection (which compares `items.size()` to the layer count) is unaffected. A model
   with a longer array would need the count, not the items.
5. **The `u64` / `i64` / `f64` metadata superset.** `GgufSource` reads GGUF's full value-type range 0..12;
   `gguf_ik2`'s `rd_val` stopped at 9. The superset is harmless (the engine reads none of 10..12) and a strict
   widening.

## Rules checked

No GPU, no Metal, no engine binary, no `nvidia-smi`, no model files; worktree containment (temp files only under
`scratch/`; no path outside the worktree - the shared `info/exclude` at `/data/llm/maya/.git/info/exclude` was read
through `git check-ignore` only, never edited); relative paths only; no `cd` / `cd ..`, no `git stash`, no
`pkill -f` / `pgrep -f`; named-path commits, no `git add -A` (the one force-add is this report, disclosed); no
attribution lines (no Co-Authored-By / Claude-Session / Assisted-by); no sub-agents; no questions asked;
`serve/qfn_engine.py` untouched; the plan's test modules run one at a time; no test weakened; CPU host build + the
plan's tests.