# FIX-REPORT.md - int-p8a review fixes (REVIEW-RESULT.md, FIX-FIRST verdict)

What this run did: fixed the one blocking finding (B1) and the five nits (N1-N5) of `REVIEW-RESULT.md`
against `079a4e5191`, committing each fix separately, then this report. Every finding is answered below:
what changed (with the commit), or why not. The observations O1-O6 ride for the manager unchanged - the
review itself says "nothing to fix in this tree" for them.

Run rules, as the brief sets them: no GPU anything - no engine build, no CUDA/HIP test binary, no
`nvidia-smi`; every test invocation with `CUDA_VISIBLE_DEVICES=` empty and `TMPDIR=$PWD/scratch`; the
only native binaries run were the CPU build (`ninja -C scratch/build`, `ctest`), the Python suites and
the zstd CLI 1.5.7 (probes, CPU). Worktree containment: relative paths only (the one absolute path
typed: `/opt/llm/saguaro/.venv/bin/python`, the brief's exception); temp files and command output under
`scratch/` (`scratch/build-fixreport.log`, `scratch/ctest-fixreport.log`, `scratch/serve-fixreport.log`,
`scratch/tools-fixreport.log`, `scratch/n2/`, `scratch/n3/`). The plan's test modules, one at a time:
build, ctest, serve suite, tools suite - plus the individual triage runs named below. No sub-agents, no
questions asked, no `cd`/`cd ..`, no `git stash`, no `git add -A`, no `pkill -f`/`pgrep -f`, no hand-edit
of `serve/qfn_engine.py` (the diff touches no serve/ file, no `engines/` file, no
`tools/saguaro/extract_qfn_engine.py` - verified `git diff --stat 079a4e5191..HEAD` over those paths is
empty). No test weakened: the diff adds tests only (one new test method, one new fixture block); it
changes no existing check.

Commits, in order (each after its numbered step; this report's commit follows it):

| finding | commit | what |
|---|---|---|
| B1 | `baee0e5df1` | `REPORT-int-p8a.md` untracked |
| N1 | `a1fbe5e5f0` | `zstd_raw_decode` comment corrected (code kept - it is the correct copy) |
| N2 | (none) | verified the byte is correct; the review's premise is refuted empirically - see below |
| N3 | `64f38e1a99` | `verify` maps bodies through the manifest's layers list + pinning test |
| N4 | `2bd29703bf` | `files_identity` folds the whole 28-byte tag |
| N5 | `2c9571c915` | `QfnSource` refuses every shape-only row the engine refuses + pinning fixture |

## B1 (blocking) - REPORT-int-p8a.md tracked at HEAD; the plan requires it untracked

**Fixed, one line, as the review's remedy.** `git rm --cached REPORT-int-p8a.md` (`baee0e5df1`): the
file stays on disk for the supervisor (18901 B, verified after the rm), the shared `info/exclude` names
it (re-verified via `git check-ignore --no-index REPORT-int-p8a.md`, rc 0), `git status` stays clean
(the only untracked entry is the pre-existing `MERGE-STATUS.md`). `tools.test_repo_tidy` alone: **OK** -
the blocking failure is gone and the tree now matches PLAN-int-p8a's "Remove task files from the tree"
and "REPORT-int-p8a.md untracked" lines. `REVIEW-RESULT.md` itself is left uncommitted, as the review
deliberately left it (a committed `REVIEW-*.md` would re-create B1 a second time).

## N1 - sgpk_pack.py's zstd_raw_decode single-segment branch "contradicts its own comment and the reader's copy"

**Fixed - but the code is the copy that is right, so the comment changed, not the line** (`a1fbe5e5f0`).

The finding: `pos += 1 if single else 0` "adds a window-descriptor byte for a single-segment frame"
while the line's comment says single-segment frames carry none, and the reader's copy
(`tools/strata/strata_pack.py:51`) does `pos += 0 if single else 1`.

The zstd frame format: a single-segment frame carries **a 1-byte content size in place of the window
descriptor**; a non-single-segment frame carries the window descriptor (which the next line,
`if not single: pos += 1`, skips) and no content size (with descriptor flag 0). So the `+1` on the
single line skips the single-segment content size - the code is spec-correct, and the old comment
(describing the window descriptor on the content-size line) is what contradicted it. The comment now
says what the line does.

The reader's copy is the divergent one, and it is the copy that would misparse: on a foreign
single-segment raw frame it lands on the content-size byte and reads it as the first block header, one
byte early. The review's suggested direction (`pos += 0 if single else 1` in sgpk) would have made
sgpk's decoder wrong to match. Both decoders are dead for every frame either tool writes -
`zstd_raw_frame`'s descriptor byte is always `0x00`, never single-segment (sgpk_pack.py:86) - and
`test_raw_frame_round_trip` pins writer frames through both decoders (re-run green, below).

`strata_pack.py` is left as-is: the finding names `sgpk_pack.py`, the reader's decoder is a deliberate
independent copy (its own comment: "it must not depend on the writer being present"), and the divergence
is unreachable for written frames. The one-line alignment (`pos += 1 if single else 0` plus the window
line, as in sgpk) is the manager's call if strict agreement between the copies is wanted.

## N2 - "the window-descriptor byte does not match its docstring" (0x38 vs "exponent 7 -> 2**17")

**No change - the byte is correct; the review's reading is refuted empirically.** The finding: `0x38`
"encodes exponent 1 / mantissa 24, i.e. an 8 KiB window", looks like `7 << 3` where `7 << 5 = 0xE0` was
meant, and the declared window (8 KiB) would be smaller than the 64 KiB blocks.

The zstd window descriptor is 5-bit exponent + 5-bit mantissa, exponent in the high bits (bits 7-3):
`windowLog = 10 + exponent`, `windowSize = 2**windowLog * (1 + mantissa/8)`. `0x38 = 0b00111000` ->
exponent `0x38 >> 3 = 7`, mantissa `0` -> `windowLog 17` -> a `2**17` = 128 KiB window - exactly the
docstring's "exponent 7 -> a 2**17 window; a chunk stays under it" (chunk = 64 KiB < 128 KiB). The
review's "exponent 1 / mantissa 24" comes from shifting by 5 (`0x38 >> 5 = 1`), i.e. a 3-bit exponent
field - which cannot encode zstd's own windows: `--long=27` needs exponent 17.

Probes run here (zstd CLI 1.5.7, CPU only, `scratch/n2/`), on the writer's exact frame shape (magic,
descriptor `0x00`, chosen window byte, raw 64 KiB blocks):

- `0x38` (the byte as written): **accepted, round-trips byte-exactly** (rc 0).
- `0xE0` (the review's "meant" byte): **rejected** - `Window log larger than
  ZSTD_WINDOWLOG_MAX=31; not supported`. `0xE0 = 28 << 3` -> windowLog 38 > 31. Under the review's
  reading (`0xE0 >> 5 = 7` -> windowLog 17) it would have been accepted; the CLI's rejection proves the
  exponent sits in bits 7-3 and that applying the review's fix would have broken every frame the writer
  emits.
- `0x00` (minimum window, 1 KiB): rejected on the same frame shape - the declared window must cover the
  blocks it carries, which is why the writer's comment says "a chunk stays under it": `0x38` is not just
  docstring-consistent, it is the smallest power-of-two window that carries a 64 KiB chunk.

The byte, the comment and the docstring agree; there is nothing to fix before the C++ libzstd reader
(StrataSource) depends on SGPK's S0 - `0x38` is what libzstd wants. (The review's empirical note that
raw blocks "do not reference the window" is true but incomplete - libzstd still checks the declared
window against the frame, as the `0x00` probe shows.)

## N3 - verify's (layer, rank) mapping assumes contiguous layer ids

**Fixed** (`64f38e1a99`). `verify` now maps each directory body through the manifest's own
`experts.layers` list (the source's real, sorted layer ids, written at build's
`sorted(layers)`), not `idx // per`: `l = man_layers[idx // per]`, with the old contiguous mapping kept
only as a fallback for a manifest without the list (a guard so a malformed manifest fails the pack
instead of crashing verify). The directory is in build's order - layers sorted, ranks within - so the
mapping is exact for contiguous and non-contiguous sources alike.

Probed before and after (blk.0 + blk.2 expert layers, `scratch/n3/`): before - build rc 0, verify
**FAIL** rc 1 ("layer 1 expert 0/1 gate/up/down: not in the source" x6, the false FAIL the review
described); after - verify **PASS** rc 0, rebuild and `info` green. New
`test_verify_handles_noncontiguous_expert_layers` in `tools/test_sgpk_pack.py` pins it (it fails on the
old mapping, passes on the new); the module re-run: 16 tests OK.

Not changed, noted for the manager: `build`'s slot-mode directory ids (`l * n_exp + e`, sgpk_pack.py:299)
and its `slot` overflow check (`(len(layers) - 1) * n_exp + n_exp - 1`, :213) carry the same contiguous
assumption - for a pathological source (expert layers numbered in the tens of thousands) the check
underestimates and `struct.pack`'s `<H` raises at build time (a crash, safe direction, no wrong pack).
The finding names `verify` only; `verify` never reads the id field, so the fix above is complete for it.

## N4 - files_identity folds 26 bytes of a 28-byte tag

**Fixed** (`2bd29703bf`). `runtime/artifact/src/source.cpp:74`: `26` -> `28`, the literal
`saguaro-artifact-identity-v1`'s full length (counted: 7+1+8+1+8+1+2 = 28). The review's own character
holds: the identity is deterministic, domain-separated and compared only against itself - the tag occurs
once in the tree (grep-verified), and no golden identity value is pinned anywhere (the tests check
stability, determinism and sensitivity to content, not a constant: `source_test.cpp`'s
`test_files_identity`, `qfn_source_test.cpp`'s identity checks). `artifact_source_test` and
`artifact_qfn_source_test` re-run green with the change (below).

## N5 - the shape-only refusal diverges for src_bytes > 0 rows

**Fixed** (`2c9571c915`). The engine's `WeightTable::load` refuses the whole pack on a row with
`code_bits != 0 && dst_bytes == 0` (weights.cpp:307-312) regardless of `src_bytes`; QfnSource refused a
read only when `src_bytes == 0`, so a row with `code_bits != 0 && dst_bytes == 0 && src_bytes > 0` was
listed with bytes > 0 and served where the engine would never load the pack.

`QfnSource::Impl` now keeps the parsed rows (parallel to `refs`), and `payload()` refuses a row whose
`code_bits != 0 && dst_bytes == 0` - before any file is opened - with a message naming it shape-only
and pointing at the GGUF, the engine's phrasing. The pinned `src_bytes == 0` case is untouched: it still
hits the original `t.bytes == 0` refusal first (create succeeds, the row is listed with bytes == 0, the
read and map refuse - the disclosed timing difference `test_refusal_timing` fixture (a) pins). Both
readers now refuse every shape-only row; only the refusal timing differs, as disclosed.

New fixture (c) in `test_refusal_timing`: a shape-only row with `src_bytes = 16` - the engine refuses it
at load ("only in its GGUF form"), QfnSource creates and lists it (bytes == 16) and refuses the read and
the map. 9 new checks; `artifact_qfn_source_test`: **146 checks OK** (137 + 9). This resolves the review's
"resolve before a StrataSource/QfnSource consumer lands" ahead of any consumer (P8 item 3 switches no
engine).

## Observations O1-O6

Ride for the manager unchanged, per the review ("nothing to fix in this tree"): O1 (three branches'
inherited reviews, disclosed), O2 (the engine-side alias's first real compile check is the manager's GPU
build), O3 (the report's numbers reproduce), O4 (the layering lint's coverage gap - follow-up), O5 (the
GPU work owed, listed below), O6 (duplicate index rows, unreachable). None of my fixes touches any of
their subjects.

## Verification runs (the plan's modules, one at a time; all CPU-only)

- **Build**: `ninja -C scratch/build` rc 0 (6 targets rebuilt - the artifact library and its two test
  seats; no warnings; log `scratch/build-fixreport.log`).
- **ctest**: `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest --test-dir scratch/build
  --output-on-failure`: **93/93 passed** (21.5 s; log `scratch/ctest-fixreport.log`), including
  `artifact_source_test` (N4's identity change) and `artifact_qfn_source_test` (**146 checks OK**, N5's
  fixture). The documented `ik2_convs_test` ZFS flake did not recur.
- **Serve suite**: `unittest discover -s serve -p "test_*.py" -t .`: **Ran 2158, OK, skipped=24** -
  identical to the report and to the review's re-run (the diff changes no serve/ file; log
  `scratch/serve-fixreport.log`).
- **Tools suite**: `unittest discover -s tools -p "test_*.py"`: **Ran 3377** (3376 + the new N3 test),
  **failures=4, errors=2, skipped=33** (log `scratch/tools-fixreport.log`). Triage, module by module:
  - `test_repo_tidy`: **OK** - B1 resolved; the blocking failure the review found is gone.
  - `test_api_doc.test_no_unmapped_route_families` (F): the documented pre-existing `POST /slots/`
    route failure (the assertion names `('POST', '/slots/', 10503)` - serve/server.py, untouched by
    this run's diff).
  - `test_rename_upstream` x2 (F): documented pre-existing (int-14c's item 4, the manager's design call).
  - `test_glm_oracle` + `test_shards` (E x2): the documented `ModuleNotFoundError` environmental pair.
  - `test_setup_hy4.Steps.test_files_in_place_are_checked_not_downloaded` (F): **not in the review's
    set - triaged as the documented ZFS-mtime flake class, not a regression.** The test corrupts a
    verified file in place and expects `hy4_model_step` to re-hash and fail ("SystemExit not raised" =
    the `(size, mtime_ns)` VERIFIED book missed the corruption). Same mechanism as the report's item 5
    (`test_setup_ling`'s flake: "the `(size, mtime_ns)` book missed the corruption on ZFS" -
    `sha256_checked`, saguaro.py:4906, which `hy4_model_step` calls at saguaro.py:13581); the worktree
    is on ZFS (verified `stat -f`); `saguaro.py`, `tools/test_setup_hy4.py` and `tools/test_setup_ling.py`
    are byte-identical to the base (`git diff 3e8b7b5176..HEAD` over them: empty); this run's diff
    touches no setup-path file; and the module re-run alone: **3/3 OK** (0.011 s each). The review's own
    tools run passed this module - intermittent, exactly the documented flake's shape. int-14c left the
    `(size, mtime_ns)` book on ZFS as the product design call (REPORT-int-p8a note 2); it stands.
  - `test_setup_ling`: passed in this run (as in the review's).
  - The leading `FAIL: the on arm's mean KL ...` log line is `test_ds4_w4a8_kl`'s own arm diagnostic -
    that test passes (the report's note; a FAIL arm "leaves the switch off, which is what ships").
  - `tools.test_sgpk_pack` re-run alone: **16 tests OK** (15 + the N3 pin).
- **Not re-run**: the five generated-file checks (the review's O3). This run's diff touches no
  generated-file input and no generator-covered file (env switch table, env-ban scan inputs, wire gen,
  settings doc, tuning table - none of the changed files is an input), and they are not among the plan's
  named modules; the review's rc-0 run stands for the tree they cover.

## GPU work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

The review's O5 list rides unchanged, and **none of this run's fixes adds GPU work**: every fix is
CPU-tree tooling or artifact-leaf code; no `engines/` file changed (diff-verified above), so the
engine-side alias (O2) still waits on the manager's first real CUDA + HIP compile:

- the merged tree's full CUDA + HIP gfx906 engine builds (carrying the sampler.hpp alias, `types.hpp`'s
  `SAGUARO_SAMPLE_HD`, `sampler_parity.cpp`'s delegated twins and `engines/qfn/CMakeLists.txt:43-49`);
- `sampler_parity` / `verify_parity` / `spec_verify_parity` / `decode_cluster_parity` on a card;
- the card-side confirmation of QFN's greedy + seeded output including DS4's `sample_verify` path;
- `check_hip_compat.py`'s scan roots (`engines/qfn` + `runtime/` are outside its scan - the branch's
  caveat);
- p8-artifact-source's four (per-engine switch-over jobs, `map()`'s device path, the card-side parity,
  large-shard timing);
- int-14c's standing owed items and p8-one-sampler's flagged P7 decision (top_k cap 64 vs IK2's 1024).

## Notes for the manager

1. **FIX-REPORT.md's own tracking.** This report is committed because this run's brief says to. The
   house task-file regex (`tools/test_repo_tidy.py:12` - `REPORT-|REVIEW-|PLAN-|FIX-REPORT|CARD-`)
   matches `FIX-REPORT.md`, so `test_repo_tidy` will flag this file as the one tracked task file - B1's
   shape under a new name. The one-line remedy is the manager's call: `git rm --cached FIX-REPORT.md`
   (the file stays on disk; it would need a force-add to stay committed, the `079a4e5191` way - the same
   conflict the previous run disclosed for REPORT-int-p8a.md, whose resolution B1 then reversed). The
   suite run above was taken before this report's commit, so its numbers show `test_repo_tidy` green.
2. **The `test_setup_hy4` ZFS-mtime sighting** (above) is the second module the flake class has touched
   (`test_setup_ling` first). If it recurs in the manager's runs, the `(size, mtime_ns)` book in
   `sha256_checked` is the place int-14c left the design call.
3. **The reader's decoder copy** (`tools/strata/strata_pack.py:51`) diverges from sgpk's on foreign
   single-segment frames (N1 above); unreachable for written frames; the one-line alignment is offered,
   not made.
4. **`build`'s slot-mode ids** carry N3's contiguous assumption in the writer (noted under N3 above);
   `verify` no longer does.
5. `REVIEW-RESULT.md` stays uncommitted (its own note; committing it would re-create B1). The
   untracked `REPORT-*.md` five and `MERGE-STATUS.md` stay on disk at the root as int-14c left them.

## Rules checked

No GPU, no engine build, no `nvidia-smi`, no CUDA/HIP test binary (the native binaries run: the CPU
build's ninja/ctest and the zstd CLI, both CPU). Worktree containment: no path outside it read, listed
or written (the shared git metadata only through `git check-ignore`'s own output, as the review did);
relative paths only, the one exception the brief names (`/opt/llm/saguaro/.venv/bin/python`). Temp files
and logs under `scratch/`. The plan's modules one at a time: build, ctest, serve suite, tools suite,
then the triage modules named above - no other test run. No sub-agents, no questions asked, no `cd`/`cd
..`, no `git stash`, no `git add -A` (every commit names its files), no `pkill -f`/`pgrep -f`.
`serve/qfn_engine.py`, `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py`: 0-line
diff over this run's range. No test weakened (tests added only). No Co-Authored-By / Claude-Session /
Assisted-by lines in any commit.