VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p8-metal-gguf-readers (1.4 P8 item 5: the Metal GGUF readers onto the artifact reader)

Read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (HEAD `a494b995d6`) against
PLAN-p8-metal-gguf-readers.md and REPORT-p8-metal-gguf-readers.md. Load-bearing claims re-verified by me, not taken on
the report's word: clean CPU configure + build of all six plan-named targets (rc 0, no warnings under `-Wall -Wextra`),
all six re-run one at a time (counts match the report exactly), the strata-vs-ref block-geometry agreement checked
programmatically for every type the old parser handled (0 mismatches), the switched IK2 drafter/spec chain
`-fsyntax-only` clean, the frozen parsers confirmed banner-only and out of every production build, and the base merge
confirmed clean. No blocking finding. One judgment call for the manager to confirm (J1), four nits, three observations.

## Scope

The range carries two bodies of work:

1. **The p8-artifact-source base**, merged in by `2d60d79ca1` per the plan's first item (the `runtime/artifact/` leaf -
   `artifact::Source`, `GgufSource`, `QfnSource`, `file_map.hpp`, their tests, and that task's report). That branch was
   reviewed and passed MERGE-WITH-NITS on its own (`d5717ca662`, nits N1/N2/N3 disclosed there). I did not re-litigate
   it; I re-verified here only that the merge is clean and its tests still pass. Its N1 (read/map range-check against the
   caller's `TensorRef.bytes`) does not reach the Metal path: neither Metal engine calls `GgufSource::read`/`map` - both
   wrap the whole-file mapping and address tensors by offset (QM `window.cpp:749` `cx_->wrap(f_.map, f_.map_bytes, span)`;
   IK2 `model_file.hpp:88` `data_of`), so the forged/stale-ref scenario N1 describes cannot arise from these call sites.
2. **This task's eight step commits + report** (`a01ed4f3fb` .. `12d5eaebae`, `a494b995d6`): the Metal GGUF readers moved
   onto the shared reader. This is what my conformance table and findings below are about.

The plan names no PLAN-UPDATE or RCA as binding; it points at `ref/PLAN-migration.md` P8 item 5 ("Metal GGUF readers onto
the artifact reader: QM's gguf_lite.* and IK2's gguf_ik2.hpp (S x2)"), `ref/REPORT-p8-artifact-source.md` and
`ref/ARCH-saguaro.md` as reading. The binding items are therefore the plan's own, itemised below.

## J1 - the one judgment call: "then delete the old parser" was carried out as "freeze it" (disclosed; forced by the plan)

The plan (PLAN-p8-metal-gguf-readers.md:8-9) requires, in sequence: "add a Linux ctest that loads a small GGUF fixture
through both the old parser (compiled on Linux - it is plain C++) and the new reader and compares every field, **then
delete the old parser**." The coder did not erase the old parsers; it `git mv`'d them to `tests/ref/` with a FROZEN
REFERENCE banner (`tests/ref/gguf_lite.{h,cpp}`, `tests/ref/gguf_ik2.hpp`), kept them unmodified, and put them in no
production build. This is disclosed (REPORT "Design decisions" + open question 2).

I judge the item **done**, not skipped, for a reason that is structural rather than a matter of the coder's discretion:
the two clauses of the plan cannot both hold literally. The required parity ctest **compiles the old parser** (that is the
whole point of a parity proof - `CMakeLists.txt:539` compiles `tests/ref/gguf_lite.cpp`; `tests/ik2_gguf_parity_test.cpp:27`
and `tests/ik2_gguf_ik2_test.cpp:7` include `ref/gguf_ik2.hpp`). Erasing the old parser outright would make the plan's own
required ctest unbuildable. The only reading that satisfies both clauses is "remove the old parser from the product, keep
a test-only copy for the proof" - which is exactly what was done. I verified the removal from the product is real:

- Nothing under `engines/` or `src/` (production) includes the frozen copies or the synth writer that pulls them in
  (grep over `src/ engines/ include/` for `gguf_lite` / `gguf_ik2` / `gguf_synth` as an `#include`: zero hits).
- No production CMake target compiles them: `mtl_rt` dropped `gguf_lite.cpp` (`engines/qfn/metal/CMakeLists.txt:46-48`),
  `ik2_metal_ops`/`ik2_artifact` never listed `gguf_ik2.hpp`; the only targets that compile the frozen copies are the three
  test targets (`metal_gguf_lite_parity_test`, `ik2_gguf_parity_test`, `ik2_gguf_ik2_test`).
- The frozen copies are banner-only additions - no code line changed (diff of old vs new path: zero deletion lines), so the
  proof runs against the genuine old parser, not a rewritten one.

So the plan's goal - the engines parse through the shared reader and the old parsing code is dead in the product - is met
and verified. A stricter manager who wants the literal "erase" would have to also retire the parity ctests (or have them
vendor their own copy of the old parser inline, which is the same thing `tests/ref/` already is); I do not read the plan as
asking for that, and a FIX-FIRST here would demand an outcome that contradicts the plan's own parity requirement. **Flagged
for confirmation, not a defect.**

## Plan conformance

| # | Plan requirement | Status | Evidence |
|---|---|---|---|
| 1 | Base int-14d with `saguaro/q1-p8-artifact-source` merged in; ancestor check; say so if merged | done | `git merge-base --is-ancestor saguaro/q1-p8-artifact-source HEAD` passes; merge `2d60d79ca1` (parents `dc22ce06` int-14d + `d5717ca662` branch tip); REPORT:4-6 says so |
| 2 | Read `ref/PLAN-migration.md` P8 item 5, `ref/REPORT-p8-artifact-source.md`, `ref/ARCH-saguaro.md` | done | reading task; the report and the change track P8 item 5's "QM's gguf_lite.* and IK2's gguf_ik2.hpp (S x2)" |
| 3 | Replace QM's `gguf_lite.*` with the shared `artifact::Source` / `GgufSource` | done | `engines/qfn/metal/src/engine/model_file.hpp` over `GgufSource`; call sites `window.cpp` / `stream.{h,cpp}` / `prompt_chain.inc` / four Metal tests switched (`2fee216218`); parser frozen (`ea01bf8b78`) |
| 4 | Replace IK2's `gguf_ik2.hpp` with the shared reader | done | `src/ik2/metal/model_file.hpp` over `GgufSource`; engine / drafter / `main` + two macOS tests + `ik2_metal_engine_test` switched (`128d487ffe`); parser frozen (`12d5eaebae`) |
| 5 | Two parts, one commit series each (S x2) | done | QM = steps 1 / 1b / 1c-i / 1c-ii / 1d; IK2 = steps 2a / 2b / 2c; eight step commits, each named-path |
| 6 | A Linux ctest: old parser (compiled on Linux) vs the new reader, comparing every field | done | `tests/metal_gguf_lite_parity_test.cpp` (148 checks) + `tests/ik2_gguf_parity_test.cpp` (150 checks); both ctest-registered (#17, #62); re-run by me, both OK |
| 7 | Then delete the old parser | done (freeze; see J1) | frozen at `tests/ref/`, banner-only, in no production build (verified above) |
| 8 | Keep the Metal call sites mechanical; list in the REPORT what the Mac build must check | done | call sites are a pure type rename (`gguf::File`->`ModelFile`, `gguf::Tensor`->`ModelTensor`); REPORT "What the Mac build must check" lists both engines |
| 9 | CPU host build + ctest; no card runs | done | I re-ran clean: configure rc 0, build rc 0, six targets, CPU only, no GPU/Metal/engine/nvidia-smi |
| 10 | REPORT-p8-metal-gguf-readers.md | done | `a494b995d6` (force-added past the shared `info/exclude`, disclosed REPORT:10-14) |
| 11 | Named paths, plain commit messages, no attribution lines, no push | done | nine commits each touch only their expected files; no `Co-Authored-By`/`Claude-Session`/`Assisted-by` in any; branch has no upstream tracking (consistent with no push; I contacted no remote) |

Nothing on the table is unaddressed; J1 is the single interpretive call and it is disclosed and forced.

## Findings

### Blocking (FIX-FIRST)

None. No correctness bug reaches a model the engines can actually load; no required plan item is unaddressed; no test is
weakened.

### Nits (non-blocking)

- **N1 - the IK2 parity test pins `GgufSource`, not the `ModelFile` container directly; the container comment overstates
  it.** `src/ik2/metal/model_file.hpp:17` says "tests/ik2_gguf_parity_test.cpp pins this [the container] against the frozen
  gguf_ik2". The test (`tests/ik2_gguf_parity_test.cpp`) opens `ik2::gguf::File` and `GgufSource` only - it never constructs
  `ik2::metal::ModelFile`. The QM side is tighter (`tests/metal_gguf_lite_parity_test.cpp:325-358` opens `ModelFile` and
  compares it field-for-field against `gguf_lite`). IK2's `ModelFile` is still covered - it is a mechanical relist of
  `GgufSource` (`t.off = r.offset`, `t.bytes = r.bytes`, `data_of`/`mapped_offset` are `data_start_ + off` arithmetic that
  the parity test's `mapped_offset == map().file_offset` check pins transitively), and `tests/ik2_metal_engine_test.cpp`
  exercises it end to end (open -> parse_config -> load -> forward -> decode, determinism/finiteness/in-range tokens, 8
  checks OK). So this is a comment-accuracy nit and a proof-strength asymmetry, not a coverage hole. Suggest rewording
  `model_file.hpp:17` to "pins the reader the container is fed by" or adding a `ModelFile` section to the IK2 parity test.
- **N2 - REPORT disclosed-delta #2's "bytes = 0" is imprecise for eight types.** REPORT:128 (QM) and REPORT:137 (IK2) say a
  tensor of an unknown block geometry "lists with `bytes = 0`". That is true only for types **neither** reader knows. For the
  eight types strata knows but `ref::` does not - {3 Q4_1, 9 Q8_1, 10 Q2_K, 24 I8, 29 IQ1_M, 39 MXFP4, 40 NVFP4, 143 PTQ1_0}
  - the new reader lists the **correct** byte count (my geometry check: strata `block_geometry` returns true with the right
  geometry for all eight), while the old QM parser `exit(2)`'d on them (`ref_quant.cpp:55-56`). No code impact (the old
  parser aborted on these, so no loadable model carried them; the IK2 engine reads NVFP4 and both parsers agree on it -
  `gguf_ik2.hpp:53` 64/36 == strata case 40), but the delta wording should say "correct geometry, or `bytes = 0` only for
  types neither reader knows".
- **N3 - two malformed-GGUF edge differences are not in the REPORT's disclosed-delta list.** (a) Duplicate metadata keys:
  strata keeps the **first** (`gguf_reader.hpp:472` `meta_.emplace`), both old parsers kept the **last**
  (`gguf_lite.cpp:83,91`; `gguf_ik2.hpp:117` `meta[key] =`). (b) `general.alignment` sanity: strata defaults 0 to 32 and
  accepts any non-zero value (`gguf_reader.hpp:491-493`), `gguf_ik2` refused 0 and anything over 2^20 (`gguf_ik2.hpp:149`).
  Both are malformed-file-only (llama.cpp writes unique keys and a sane alignment); real models are unaffected, and strata's
  handling is the one already in production for the QFN GGUF path. Informational - worth a line in the report's deltas.
- **N4 - the base merge's `REVIEW-RESULT.md` resolution is not disclosed in the merge message.** `2d60d79ca1`'s message says
  "No conflict expected: the branch touches only runtime/artifact/ and CMakeLists.txt". `CMakeLists.txt` was indeed the only
  combined-diff file, but `REVIEW-RESULT.md` was also changed on both sides (base int-14b -> int-14d on parent 1, ->
  p8-artifact-source on parent 2) and the merge kept parent 1's (int-14d) side. Harmless - that file is the current-review
  carrier, the p8-artifact-source review is preserved in history at `d5717ca662`, and this review overwrites it anyway -
  but the "no conflict expected" line undersells it. Cosmetic.

### Observations for the manager

- **O1 - GPU / Mac work is owed to the manager and was not run here (per the plan: "You cannot build Metal here").** Both
  Metal projects are `if(NOT APPLE) FATAL_ERROR`, so the QM/IK2 **call sites** (`window.cpp`, `stream`, `prompt_chain.inc`,
  the four QM Metal test programs; the IK2 engine / drafter / `main` and the two macOS tests) are not compiled on this box.
  What I could verify on Linux I did: the QM `ModelFile` container is pinned by the 148-check parity test; the IK2
  `ModelFile` + drafter + spec chain are `-fsyntax-only` clean under `-Wall -Wextra` (I re-ran: rc 0, no warnings); the
  byte-geometry agreement is programmatically verified. The report's "What the Mac build must check" section (REPORT:144-160)
  lists the rest (mtl_artifact/ik2_artifact compile+link, the one-buffer wrap addressing tensors at the file-relative
  offsets, the CPU-vs-Metal parity on card). No card was run; none was owed by this CPU-only task.
- **O2 - the IK2 engine's pre-existing host threads are untouched and safe with the new mapping.** `ik2_metal_engine.hpp`
  spawns threads in two places (a `parallel_for`-style helper at :206-210 and the per-slot K picks at :313-326); neither is
  in the diff (the engine change is a pure type rename). The new `ModelFile` mapping is read-only (`FileMap` mmaps
  `PROT_READ`, `file_map.hpp:85`), `open()` is single-threaded, and the artifact library adds no lock and no thread
  (grep over `runtime/artifact/src` + `include`: zero `mutex`/`thread`). Concurrent reads of a read-only mapping are safe,
  so the switch introduces no race and no stdout-interleaving surface.
- **O3 - the six plan-named tests are the full CPU seat for this change; I ran exactly those, one at a time.** Counts match
  the report: `artifact_source_test` 114, `artifact_qfn_source_test` 118, `metal_gguf_lite_parity_test` 148,
  `ik2_gguf_parity_test` 150, `ik2_gguf_ik2_test` 12/0, `ik2_metal_engine_test` 8/0 - all rc 0. I did not run the wider
  ctest suite (the brief limits me to the plan's named modules).

## What I verified (file:line)

- **Byte-geometry parity is not fixture-only.** The QM parity fixture spans six types
  (`tests/metal_gguf_lite_parity_test.cpp:223-230`), but the engines can load more. I compiled `ref::block_elems` /
  `ref::block_bytes` against strata's `block_geometry` (`gguf_reader.hpp:134`) for every type id and compared: **22 types
  the old parser handled, 0 mismatches**; the 8 strata-superset types are the ones the old parser `exit(2)`'d on (N2). So
  `ModelTensor.bytes` (strata) always equals the `ref::row_bytes` the engine also calls (e.g. `window.cpp:1435`), and the
  two never disagree on a loadable type.
- **Offsets keep each old parser's convention.** QM file-relative (`model_file.hpp:90` `t.offset = sm.data_start +
  r.offset`, as `gguf_lite.cpp:109`), IK2 data-relative (`src/ik2/metal/model_file.hpp:149` `t.off = r.offset`, as
  `gguf_ik2.hpp:72`). The parity tests pin both (`metal_gguf_lite_parity_test.cpp:277` `o->offset == sm.data_start +
  r->offset`; `ik2_gguf_parity_test.cpp:271,280` `o->off == r->offset` and `mapped_offset == map().file_offset`).
- **Mapping byte counts preserved.** QM `map_bytes` page-rounded (`model_file.hpp:82-83`, as `gguf_lite.cpp:70-71`), IK2
  `mapped_bytes()` exact file size (`src/ik2/metal/model_file.hpp:90`, as `gguf_ik2.hpp:170`). `FileMap` mmaps the exact
  size on POSIX (`file_map.hpp:85`); the kernel rounds the address space to pages, so the engine's wrap length
  (`window.cpp:749`) addresses the same region as before. (`gguf_lite` used `MAP_SHARED`, `FileMap` uses `MAP_PRIVATE`;
  for a read-only mapping of a file these are indistinguishable.)
- **Sign-aware metadata.** `MetaValue::num()` sign-extends the signed kinds (`gguf_source.hpp:53-62`), matching
  `gguf_lite`'s `scalar_num` (`gguf_lite.cpp:51-56`) and `gguf_ik2`'s `rd_val` (`gguf_ik2.hpp:212-219`); pinned with a
  negative i32/i8, a u64 and an f64 in both parity tests and in `source_test.cpp`'s `test_metadata_and_shards`.
- **No weakened test.** The only edits to existing tests are include retargets to the frozen copies
  (`tests/ik2_gguf_ik2_test.cpp:1-7`, `tests/gguf_synth.hpp:5`) and the `gguf::File`->`ModelFile` type in
  `tests/ik2_metal_engine_test.cpp:28`; no assertion changed. The new tests are additive. (VER-3: no spec-locked test
  weakened.)
- **Generated files untouched.** `serve/qfn_engine.py`, `engines/qfn/serve/server.py` and the codec/settings generators are
  not in the diff (no `serve/` or `.py` path in `git diff --name-only`).
- **No paths outside the repo, no secrets.** The test temp dirs resolve `$TMPDIR` against the cwd and never the system
  `/tmp` (`metal_gguf_lite_parity_test.cpp:64-89`, `ik2_gguf_parity_test.cpp:61-86`); no absolute-path literal in any new
  source (grep over the artifact + model_file + parity files: zero); no secret/token strings.
- **Clean merge, nothing dropped.** The merge's combined diff is `CMakeLists.txt` only (the both-sides file); every
  deletion in the whole range is an expected rename or comment (top-level CMakeLists: 1 comment line; the engine CMakeLists
  lines are the `mtl_rt`/link-list replacements). int-14d's targets (`saguaro_platform_lock`, `maya_exec_*`, `comm_bench`)
  are all still present and the tree configures.
- **Commits clean.** Nine commits, each named-path (each touches only the files its message names), no attribution lines,
  plain messages; the base-merge ancestor check passes.

## Rules checked

VER-6 (plan conformance table above + this line), VER-3 (no spec-locked / DECIDED-rule test weakened - existing tests keep
their assertions, only includes retargeted; new tests additive), R24 (no required plan item skipped - all eleven done; J1 is
a disclosed, plan-forced interpretation, not a skip). The brief's `plans/arch-next/SPEC-saguaro.md` is absent from this
worktree (as is `ref/SPEC-saguaro.md`); the ids are from the tree's SPEC-saguaro.md recovered from git history
(`dda06010ee`, read into `scratch/` only). Generated files untouched (BLD-1 not exercised - nothing generated is in the
diff). No DECIDED rule's runtime behaviour changes: the change is internal to two macOS-only engines' model loading plus a
new leaf library and tests.

## Process

REVIEW-RESULT.md is the only file written and committed (it is ignore-listed at the shared `info/exclude:42` but tracked at
HEAD, so a plain named-path add stages it; the prior int-14d content it replaces is preserved in history at `dc22ce06`). No
code edited; `serve/qfn_engine.py` untouched. No GPU, no Metal, no engine binary, no `nvidia-smi`, no model files; the six
plan-named test modules run one at a time, CPU only, `TMPDIR=scratch` (fixtures inside the worktree); my scratch artefacts
(`scratch/build-review/`, `scratch/review_geom_compare*`, `scratch/review_ik2_syntax*`, logs) are under `scratch/` (ignored)
and were not committed. No path outside the worktree; relative paths only; no `cd ..`, no `git stash`, no `git add -A`; no
sub-agents; no questions asked; no attribution lines.