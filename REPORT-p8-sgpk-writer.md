# REPORT-p8-sgpk-writer.md - P8 item 4: the SGPK writer for NEW packs (setup side); no forced repack (S-21)

Branch `saguaro/q1-p8-sgpk-writer`, base int-14b. PLAN-p8-sgpk-writer.md's two steps, two commits, plus this report.
CPU only: no GPU, no engine, no network, no nvidia-smi; no path outside the worktree (fixture GGUFs and packs under
scratch/, the repo's temp folder, per tools/test_layering.py's pattern); named-path commits, no `git add -A`; no
attribution lines; `serve/qfn_engine.py` untouched (0-line diff); no test weakened; unattended, no questions.

## Plan steps -> commits

1. **The writer** - `cba891e7b8`: `tools/strata/sgpk_pack.py` (new). SGPK v1: Strata's v1.x layout generalised -
   the same 4 KiB header (magic `SGPK` + u32 LE version 1, flags, profile, nsec=7, the same 64 B section entries)
   and section order as `.strata`, plus what ref/ARCH-saguaro.md section 11 asks of a new pack:
   - **S0** manifest - a zstd frame of JSON (trunk tensors with name/format/gguf_type/shape/offset/bytes/elements/
     source_offset, dspark_tensors, the expert layout, the source record with the shard's sha256). The writer emits
     single-pass **raw-block frames in pure Python**: no libzstd, no zstd program, byte-identical rebuilds, and every
     zstd decoder reads it (checked: the `zstd` CLI decodes the written S0; the reader's raw-frame path needs no
     `zstd` program at all).
   - **S1** trunk planes, 64 B aligned; **S2** empty (engram reserved); **S3** directory - 32 B entries
     (`<HBBHHQIIII`) locating each expert part via the entry's `dn_off`/`aux[0]`, no side table; **S4** expert
     bodies - every body on a 4 KiB boundary for O_DIRECT (S4 page-aligned itself, parts 64 B aligned inside,
     gate | up | down, body ends exactly at the last part's end - no trailing pad).
   - **S5** checksum - SHA-256 of the file prefix `[0, S5_off)` (header + S0..S4); **S6** identity - the model
     identity hash (SHA-256 over canonical JSON of architecture + sorted tensor name/type/shape; layout-independent,
     so the same model packs to the same identity whatever the file layout - the identity a save records comes from
     the Manifest, PERS-2, so every container agrees).
   - Tensor data is stored **exactly as the GGUF holds it**: `format` = the ggml type name when an existing decoder
     reads those bytes directly (F32/F16/BF16), else `GGUF_RAW` (codec 20, the id `tools/strata/strata_pack.py`
     already knows) + the GGUF type id. The writer moves data, it does not re-quantise - the round trip is
     byte-exact and the writer stays model-independent; canonicalising into Strata's S_K planes remains the
     converter's job (`tools/strata_pack.py`).
   - **S-21 honoured**: the writer only ever writes NEW files; nothing here touches or re-checks an existing pack,
     so existing packs keep loading through their own readers with no repack and no format-check failure.
   - **THE ONE RULE** kept from `tools/strata_pack.py`: `verify` re-reads the written pack from disk and compares
     every tensor and expert part against the source shard bit for bit (plus the S5 checksum, the identity, the
     directory's alignments, the recorded source hash) - a pack that has not passed verify does not exist.
   - CLI in the `tools/strata_pack.py` shape: `build` / `verify [--limit N]` / `info`.
2. **Round-trip tests** - `c249317a3c`: the plan's fallback clause ("p8-artifact-source's, if present; else the
   current reader") applies - `saguaro/q1-p8-artifact-source` is not an ancestor of this tree and carries only the
   `artifact::Source` skeleton, no Strata adapter - so the round trip uses **the current reader**,
   `tools/strata/strata_pack.py`'s `Pack`, extended additively to open SGPK v1 packs:
   - both magics accepted; `.strata`'s rules stay **byte-identical** (nsec must be 6, no S5 check, compressed-frame
     path untouched); SGPK nsec 7..9, S5's SHA-256 verified for SGPK only;
   - S0 decoded by a module-level pure-Python raw-frame decoder (the reader imports nothing from the writer; the
     `zstd -dc` subprocess fallback for `.strata`'s compressed frames is kept as-is);
   - S6 exposed as `Pack.identity`.
   - `tools/test_sgpk_pack.py` (new, 15 tests, all pass): the fixture GGUF is written by the test itself
     (`tools/gguf_reader.py`'s conventions: 4 trunk tensors F32/F16/BF16/Q8_0 + 2 experts x gate/up/down, 1 layer),
     packed with `sgpk_pack.build`, read back with `Pack`, and **every trunk tensor and every expert part compared
     bit for bit against the source bytes**. Also: verify+info PASS; a flipped byte caught by S5; identity stable
     across rebuilds and sensitive to the model; alignment (S4 on a 4 KiB boundary, parts 64 B); the raw-frame
     decoder refuses a genuinely compressed frame (the `zstd` program's own output); the `zstd` CLI decodes the
     written S0; the reader needs no `zstd` program; and the existing-pack side - a synthetic `.strata` pack reads
     exactly as before, `.strata` still insists on 6 sections, SGPK still insists on its own shape, a non-pack is
     still a non-pack. Test modules are loaded by path (importlib) under unique names because `tools/strata_pack.py`
     (the old builder) and `tools/strata/strata_pack.py` (the reader) collide by filename in one discovery run.
   - Disclosed inside that commit: `sgpk_pack.parse` now returns the file handle alongside the mmap so callers close
     both (a mapping needs its handle on Windows; the leak surfaced as a ResourceWarning in the test run) - a touch
     on the step-1 file, made while proving step 2.
3. **This report** - committed with `git add -f` past the shared `.git/info/exclude` that names
   `REPORT-p8-sgpk-writer.md` (the house way - `REPORT-int-14b.md` and `REVIEW-RESULT.md` are tracked the same
   way). The plan's line "REPORT-p8-sgpk-writer.md untracked" is superseded by the run instructions, which ask for
   the report to be committed; disclosed here rather than silently.
   Disclosed alongside it: a parallel task line's tidy commit `7234767350` (2026-12-17; **not** in this history - it
   sits on `saguaro/q1-int-140b2/4/5`, `q1-ci-stock-configure`, `q1-review-hand-1217`) records a manager position
   there that force-added task reports were flagged (REVIEW-RESULT's B2) and undone: `git rm REPORT-int-14b.md`
   (kept untracked on disk - "the supervisor reads the file, not git"), and `docs/REVIEW-LINT.md` renamed to
   `docs/LINTS.md` so `test_repo_tidy` passes. This run's instructions explicitly say to write **and commit** this
   report, so it is committed; if the manager's current position is that task reports stay untracked, the remedy is
   one line at the merge - `git rm --cached REPORT-p8-sgpk-writer.md` (the file stays on disk to read), exactly as
   `7234767350` did for `REPORT-int-14b.md`. This branch does **not** adopt that commit's other tidy steps (the
   `docs/LINTS.md` rename, dropping `REPORT-int-14b.md`/`REVIEW-RESULT.md`): they belong to that line's
   MERGE-STATUS notes, which are not in this tree, and are outside P8 item 4's scope - hence the disclosed
   pre-existing `test_repo_tidy` failure below stands as-is.

## Files

- `tools/strata/sgpk_pack.py` - new: the SGPK v1 writer, verifier, inspector (`build`/`verify`/`info`, pure-Python
  raw-block zstd frames, CLI).
- `tools/strata/strata_pack.py` - the current reader, extended additively for SGPK (above); `.strata` behaviour
  unchanged.
- `tools/test_sgpk_pack.py` - new: the round-trip and no-regression module (15 tests).

## Tests run (results)

- Step 1 smoke (scratch fixture): `build` -> `verify` PASS (4 tensors, 6 parts, 0 bad); `info` OK; deterministic
  rebuild (`cmp` identical); `--limit 2` OK; a flipped byte caught by S5; the `zstd` CLI decodes the written S0;
  `py_compile` clean.
- Step 2: `python -m unittest tools.test_sgpk_pack` - **Ran 15 tests, OK** (CPU only, ~0.05 s; fixture and packs
  under `scratch/`, removed on teardown). `py_compile` clean on all three files.
- `tools/test_repo_tidy` fails on 3 tracked task files (`REPORT-int-14b.md`, `REVIEW-RESULT.md`,
  `docs/REVIEW-LINT.md`) - **pre-existing at the base** (verified via `git ls-tree` at the base commit), not of this
  change; the house pattern is to drop task files at the merge. This report joins that list at the merge's discretion.
- `tools/ik2_fit.py`'s reader use is guarded by the `.strata` magic and is unaffected.

## Open questions / disclosures

- **O1 - the C++ runtime does not read SGPK yet.** `src/strata_fmt/strata_pack.cpp` still sniffs `STRATA\x00\x01`
  and insists on nsec 6; no C++ change was in scope ("no C++ changes" per the run's reading of the plan). SGPK
  loading in the runtime belongs to P8 item 3's StrataSource; until then an SGPK pack loads through the Python
  reader only.
- **O2 - no setup call site builds container packs today.** `sgpk_pack.build()` (or the CLI) is the entry point for
  when setup grows its pack-build step; nothing in this change wires it in, because wiring a builder into setup
  would exceed P8 item 4's "a writer ... used by setup when it builds a NEW pack" (the writer exists; the call site
  is future setup work).
- **O3 - single-shard input only.** A split GGUF is not handled; the source record carries `shard1`/`shard1_sha256`.
- **O4 - S7/S8 reserved, not written.** The reader accepts nsec 7..9 (ARCH section 11 reserves S7/S8 for
  drafter/vision); the writer emits 7.
- **O5 - S0 is uncompressed.** Raw-block frames mean the manifest JSON is stored as-is (small; keeps the no-libzstd,
  no-CLI property and byte-identical rebuilds).
- **O6 - GPU work owed to the manager: none.** This item is pure Python/CPU; the merged tree's card-side checks are
  unaffected by it.

## Rules checked

CPU only (no GPU, no engine, no network, no nvidia-smi); worktree containment (everything written under
`scratch/`, gitignored; the final test module never touches the system temp dir unless `scratch/` cannot be made -
test_layering.py's pattern); relative paths only; named-path commits, no `git add -A`; no attribution lines; no
`git stash`; no sub-agents; unattended, no questions; `serve/qfn_engine.py` 0-line diff; no test weakened (the two
reader-side assertions on `.strata` behaviour are new tests, and the pre-existing `test_repo_tidy` failure is
disclosed with its base-commit evidence, not edited away).