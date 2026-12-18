# REPORT-p8-artifact-source.md

PLAN-migration P8 item 3: `artifact::Source` - the one artifact reader - and its first two adapters, on CPU only.
Base `int-14b`. Four commits, one per numbered step, each a named-path commit (no `git add -A`), no attribution
lines. This report is the only file outside `runtime/artifact/` and `CMakeLists.txt`; it is force-added past the
shared `info/exclude` (which names `REPORT-*.md` at line 28 and this report at line 1669) the house way - the base
task's `REPORT-int-14b.md` is tracked by the same route (commit `edc1808e66`). The plan's "REPORT ... untracked" is
read as "the file starts untracked"; the house convention for a task's report is to commit it, disclosed here.

No GPU, no CUDA toolkit, no engine binary, no `nvidia-smi`, no model files in the tree. Every test runs on a tiny
generated fixture; the one place engine code runs (the parity test) runs against the `gpu::fake` shim, every CUDA
name landing on host memory. No path outside the worktree; temp files only under `scratch/`; relative paths only.

## What this delivered

`runtime/artifact/` - a leaf library (`saguaro_artifact`, defined out of the `MAYA_BUILD_TESTS` guard so P3's load
links it without tests, like `runtime/mem`) holding:

- `artifact::Source`, the one interface over the model containers: `kind`, `tensors`, `find`, `read` (a byte range
  into a caller buffer), `map` (the file a tensor lives in, when the backend can), `identity` (the content identity
  of the files, for a session key), `error`; plus `open()` (the sniff) and `files_identity()` (the shared hasher).
- `GgufSource` - a plain GGUF, single or split (multi-shard), WRAPPING the engine's own multi-shard GGUF reader
  (`strata::GgufModel`/`strata::GgufFile`) behind a pimpl, so the library's PUBLIC include path stays free of
  `engines/qfn`. Not a rewrite: the engine's reader is untouched.
- `QfnSource` - the QFN pack folder (`index.txt` beside `dense.bin`/`embd.bin`/`experts.bin`/`extra.bin`) read the
  way the engine's `strata::core::WeightTable` reads it today: the same 19-field row format, the same file-id-to-name
  mapping, the same refusals. It hands back the pack's own bytes, unconverted.
- `open()` sniffs a GGUF (the `0x46554747` magic) or a QFN pack folder (a directory whose `index.txt` exists);
  anything else refuses with a message. The SGPK / `.strata` / DSE1 / HYE1 sniffs come with their adapters (below).

No engine is switched to it (P8 item 3 delivers the interface and the first two adapters and nothing else; the
per-engine switch-over is its own job). The engines' own readers stay exactly as they are.

## Changes

Ten files, +1733 lines, across the four step commits:

| step | commit | files |
|------|--------|-------|
| 1 | `73e208ddde` | `runtime/artifact/include/saguaro/artifact/source.hpp` (+118), `runtime/artifact/src/source.cpp` (+118), `runtime/artifact/src/file_map.hpp` (+133), `CMakeLists.txt` (the `saguaro_artifact` target) |
| 2 | `f27941b692` | `runtime/artifact/include/saguaro/artifact/gguf_source.hpp` (+46), `runtime/artifact/src/gguf_source.cpp` (+159), `runtime/artifact/tests/source_test.cpp` (+359), `open()`'s GGUF branch, `CMakeLists.txt` (the `artifact_source_test` target) |
| 3 | `f1000fcd97` | `runtime/artifact/include/saguaro/artifact/qfn_source.hpp` (+55), `runtime/artifact/src/qfn_source.cpp` (+262), `open()`'s pack-folder branch, `CMakeLists.txt` (`qfn_source.cpp` joins the lib) |
| 4 | `02d928d14c` | `runtime/artifact/tests/qfn_source_test.cpp` (+441), `CMakeLists.txt` (the `artifact_qfn_source_test` target) |

`file_map.hpp` is the internal RAII read-only whole-file mapper (POSIX `mmap` / Win32 `CreateFileMapping`) that
`read()` and `map()` share; it is not part of the public interface.

## Design decisions

- **No exceptions cross the boundaries** (ARCH section 12): every failure is a `false` return plus a message in
  `error()`. `open()` and the adapters' `create()` return null plus a message.
- **Bytes are the container's own.** A `read()` hands back exactly what the file holds, with no conversion. What
  the pack's bytes MEAN - the engine's plane widening, the bf16 re-rounding, the fp16-scale widening - is the
  engine's business, not this interface's. This is why `QfnSource` is a thin reader of the documented format and
  not a call into `WeightTable::load` (which uploads to a device arena, converting some planes on the way, and
  which a CPU leaf has neither nor should). The parity test (below) is what makes that safe: the agreement between
  the two readers is pinned, not assumed.
- **`identity()` is content, not location.** The same bytes under another path keep the identity, which is what a
  session key needs. It is sampled, not whole-file - per file, its size and a 64 KiB sample of its head, middle
  and tail, folded into one FNV-1a 64 under a domain tag (`files_identity`, the shape of the engine's
  `hash_sampled_file`) - so a 34 GB shard costs the same as a 4 KB index. A missing file is an error, not a zero.
- **`GgufSource` wraps, `QfnSource` mirrors.** GgufSource wraps the engine's generated GGUF reader behind a pimpl
  (the only piece of the library that sees the engine's headers, and only in its `.cpp`). QfnSource mirrors the
  engine's pack reader field for field (the `sscanf` is `weights.cpp`'s, because a row that parsed differently here
  would name a different byte offset there) without including or calling it.
- **The leaf stays a leaf.** `saguaro_artifact`'s PUBLIC include path is `runtime/artifact/include` only;
  `engines/qfn/include` is PRIVATE (GgufSource's `.cpp`). A consumer never needs the engine's path.

## Tests run and results

CPU only; both test modules run one at a time, from the source root, with `TMPDIR=scratch` (fixtures stay inside
the worktree; the test's `TempDir` resolves `$TMPDIR` itself and never touches the system `/tmp`).

- `artifact_source_test` - **68 checks OK** (direct and via `ctest`). GgufSource over synthetic single- and
  multi-shard GGUF fixtures written in the test: kind, tensor list, type/shape/offset, sub-range reads, reads that
  refuse, `map`, identity stability; `open()`'s GGUF sniff and its refusals (bad magic, too short, a directory with
  no `index.txt`); `files_identity` (stable, content-tracked, a missing file is an error).
- `artifact_qfn_source_test` - **118 checks OK** (direct and via `ctest`). The parity proof plus QfnSource's own
  behaviour (below).
- `ctest -R artifact_` - **2/2 passed**.
- Clean under `-Wall -Wextra` (the `maya_warnings` target); no warnings.
- The layering lint (`tools/lint/layering.py`, warn-only) shows **no new edge** from `runtime/artifact` - with the
  branch review's N2 correction: the reason is not that the lint classifies the new library and finds it clean,
  but that it does not see it at all. Its `CPP_DIR_RULES` has no entry for `runtime/artifact/` (nor
  `runtime/mem/`), so `cpp_layer()` returns None and those files are skipped entirely (`layering.py:268-269`).
  The claim still holds - the one `artifact -> runtime` edge is the engine's pre-existing `gguf_reader.hpp` ->
  `geometry.hpp`, outside the new code - but the lint's coverage gap is worth knowing: a follow-up could add a
  `runtime/artifact/` rule.

The parity test (`artifact_qfn_source_test`) is the plan's required proof - "QfnSource lists and reads the same
bytes as the engine's current reader on a tiny fixture pack". It compiles the engine's own
`engines/qfn/src/core/weights.cpp` unmodified against the `gpu::fake` shim (the `gpu_fake_expert_cache` pattern:
`src/gpu/fake/compat` first on the include path), loads a five-tensor fixture pack with the engine's
`WeightTable::load` into a fake arena AND with `QfnSource`, and for each tensor proves:

- QfnSource's `offset`/`bytes` == the engine's `src_off`/`src_bytes`; QfnSource's shape == the engine's `ne0`/`ne1`;
  QfnSource's file == the engine's `file_id` run through the engine's own `file_name()` mapping; QfnSource's kind ==
  the pack's kind, with the engine's documented fold of native kinds 4/5 into 1/3 checked beside it.
- **The bytes, both halves.** For the four kinds the engine copies unchanged (0 verbatim, 2 f32, 4 raw bf16) the
  arena holds the pack's own bytes and QfnSource's read equals them byte for byte. For the one kind the engine
  CONVERTS (1, bf16 promoted to f32 in the pack - the common case in real packs) the two readers differ BY DESIGN,
  and the test pins both sides against the same source pattern: QfnSource hands back the raw 4 B/elem source, and
  the arena holds the engine's high-16-bits narrowing (2 B/elem), value by value.

It also checks QfnSource's own behaviour (find miss, sub-range read, reads that refuse at/past the end and set
`error()`, `map` handing out the payload at `base + file_offset`, identity stable and tracking the pack's bytes - a
flipped byte changes it, putting the byte back restores it) and the refusals the engine's loader also makes (missing
folder, an index with no header, a row that parses 18 of 19 fields, a file id that is not a pack file, `open()` on a
directory with no `index.txt`).

## Open questions and design notes

1. **Interface scope vs ARCH section 11.** ARCH's sketch (`ref/ARCH-saguaro.md:859-869`) also has `manifest()`,
   `tensor()` returning an mmap view, `expert(layer, expert, Part)` for direct-I/O expert reads, and `extra()`
   sections. The interface delivered here is the dense-tensor + identity slice. The expert-pack families (Ds4, Hy4,
   Mm3, and Strata's S3/S4) will need `expert()` and `manifest()`/`extra()` - so the follow-ups EXTEND the interface;
   this slice does not pretend to be the whole of it.
2. **Where `identity()` comes from.** Today it hashes the files' bytes (sampled). ARCH:881 wants the model identity
   hash (PERS-2's saves) to come from the `Manifest`, "so every container agrees". Once SGPK's identity section (and
   the `.strata` manifest) exist, `identity()` should read the manifest, not the bytes. Until then the bytes are the
   identity (noted in `source.hpp:91-96`).
3. **`map()`'s backend.** "Map when the backend can" is served today by a host file mapping (`mmap`). Whether a GPU
   backend maps device memory or needs a staged path is untested on a card (GPU-owed, below).
4. **QfnSource does not validate the header against the rows.** It parses `pool`/`align`/`tensors` and ignores them,
   exactly as the engine's loader does (`weights.cpp` does not check the row count against the header's `tensors`
   either); parity keeps that. A future hardening could refuse a header that disagrees with the rows - but that would
   be a change in BOTH readers, not here alone.
5. **QfnSource reports the pack's raw kind (0..5); the engine folds 4/5 into 1/3.** The parity test pins the
   relationship. A consumer that wants the engine's folded kind applies the fold itself; whether `QfnSource` should
   also expose the folded kind is open (it would be a convenience, not a correctness matter).
6. **Thread-safety.** `Source` is not thread-safe (one thread at a time), as today's readers (`source.hpp:63`).
7. **The report's own tracking.** The plan says "REPORT ... untracked"; the house convention (the base task's
   `REPORT-int-14b.md`) is to commit it force-added past the shared exclude. This report follows the house convention;
   the deviation from the plan's literal wording is disclosed here and in the commit message.

## Follow-up adapters: what each needs

The plan lists the other adapters (Strata, Ds4, Hy4, Mm3) as follow-ups. What each needs, from the readers already
in the tree and ARCH section 11:

- **`StrataSource`** (`.strata` v1.x container) - the thinnest. It wraps `strata_fmt::Pack`
  (`src/strata_fmt/strata_pack.{hpp,cpp}`), which already exists and is model-independent (Inkling and the Hy4 SQ
  packs use it): a 4 KiB header (magic, flags, profile, six 64 B section entries), S0 zstd JSON manifest, S1 trunk
  arena (`PackTensor` list), S2 seed cache, S3 expert directory (+ v1.1 VRAM load order), S4 expert bodies, S5
  self-check. `Pack` already has `sniff()` (magic), `open()`, `manifest()`, `trunk()`. Needs: the **zstd library**
  for the S0 manifest (`CMakeLists.txt:1508-1517` already has the `find_path`/`find_library` + `SF_HAVE_ZSTD`
  pattern; without zstd a pack is refused with a message), and adapting `Pack` to `Source` - which means the
  interface's `manifest()`/`expert()`/`extra()` additions (note 1), since S3/S4 are expert bodies.
- **`Ds4Source`** (DSE1 expert bodies) - `src/ds4/ds4_packinfo.cpp` (618 lines, `DSE1` magic at :460). Needs: DSE1
  header parsing, expert body offsets/lengths, and the `expert()` direct-I/O path (Ds4 reads experts with O_DIRECT;
  SGPK's 4 KiB body alignment is the model - ARCH:872).
- **`Hy4Source`** (HYE1 expert files) - `src/hy4/hy4_pack.hpp` (`HYE1` magic for `engram.bin` at :195-197: int32
  vocab, modules, ngram, heads_per_ngram, head_dim, pad, table_rows; int32 `token_map[vocab]`). Needs: HYE1 header
  parsing and the engram/expert layout. Note Hy4 ALSO uses `.strata` for its SQ packs (ARCH:850), so Hy4 needs
  `StrataSource` beside `Hy4Source`.
- **`Mm3Source`** - `src/mm3/mm3_pack.hpp`. Needs: the Mm3 pack layout parsed to `Source`.
- **`SGPK` v1** (the container for NEW packs) is P8 item 4's WRITER, not a Source adapter: Strata's v1.x layout
  generalised, plus a model-identity section, 4 KiB-aligned expert bodies for O_DIRECT, and optional drafter/vision
  sections (ARCH:871-874). Once it exists, an `SGPKSource` (or `StrataSource` extended for the new magic) reads it.
  ARCH:875-878: no forced repack in 1.4 - every existing pack keeps loading through its adapter.

The cross-cutting need for all of them: the interface's `expert()` (direct-I/O refs: file, offset, length,
alignment) and `manifest()`/`extra()` (note 1). The two adapters delivered here cover dense tensors only.

## GPU-owed to the manager

Nothing in THIS task requires a GPU - the adapters are CPU readers and the parity test runs the engine's loader on
the `gpu::fake` shim. The following are owed when the engines switch over to `artifact::Source` (separate jobs, not
this plan):

1. **The per-engine switch-over jobs** (QFN, Ds4, Hy4, Mm3, Strata/Inkling) that actually load weights through
   `artifact::Source` onto the card. None done here - the plan says "Do NOT switch any engine to it yet".
2. **`map()`'s device path.** The host file mapping is exercised on CPU only; whether a GPU backend maps device
   memory (or needs a staged/GPUDirect path) is untested on a card.
3. **The card-side parity.** The parity test proves QfnSource == the engine's CPU-side reader (`WeightTable::load`
   on the fake). That QfnSource's bytes feed the engine's GPU kernels identically is owed to a GPU run of the
   switch-over job.
4. **Large-shard timing.** `identity()`'s sampled hash and `map()`'s `mmap` over 34 GB shards are designed to be
   cheap but are unmeasured on real hardware.

## Rules checked

No GPU, no engine binary, no `nvidia-smi`; worktree containment (temp files only under `scratch/`, no path outside
the worktree); relative paths only; no `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; named-path commits,
no `git add -A`; no attribution lines (no Co-Authored-By / Claude-Session / Assisted-by); no sub-agents; no questions
asked; `serve/qfn_engine.py` untouched (0-line diff); the plan's test modules run one at a time; no test weakened;
the report is the only file committed force-added past the shared exclude, disclosed above.