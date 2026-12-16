# REPORT-p1-bld5-freshness - PLAN-migration P1 item 13 (BLD-5): per-object freshness

Branch `saguaro/q1-p1-bld5-freshness`, three commits, one per plan step (step 4 is this report):

| step | commit | what landed |
|---|---|---|
| 1 | `0cb25ec9b3` | the mechanism: `tools/stamp_cc.py` (compiler launcher), `tools/stamp_link.py` (link launcher), `tools/stamp.py` (the one hash, the record formats, the shared parsing), the `SAGUARO_TU_STAMPS` wiring in `CMakeLists.txt` and `engines/qfn/CMakeLists.txt` |
| 2 | `7ee12283ec` | `tools/stamp.py verify` as the CLI, and `--update`'s glue: `saguaro.py`'s `engine_object_stamp_verdict` (saguaro.py:4110) + the `do_update` "current" branch (saguaro.py:4612) sending a stale-object engine to `stamp_clean_rebuild` (saguaro.py:4144) with `why=` |
| 3 | `a8dbed684b` | `tools/test_stamp.py` - the stale-object test end to end (CPU only), the mechanism's units, verify's verdicts, the CLI's exit codes, `--update`'s glue on `FakeInstall`; one fix it found in `tools/stamp.py` (`parse_dep_file`'s cwd) |
| 4 | (this) | the report |

No GPU was used anywhere in this run: no CUDA/HIP binary was run, no engine was started, `nvidia-smi` was never
invoked. Every build in the tests is the host C++ compiler on a throwaway project under the worktree's
`scratch/`. The GPU-side items are listed under "Left to the manager" below.

## What was built (the mechanism in one paragraph)

SPEC BLD-5 (ref/SPEC-saguaro.md:274, DECIDED Ken 12-15, S-19, D-039) and ref/PLAN-migration.md P1.13 ask for the
second freshness question the 12-15 stale-object incident exposed: the tree stamp (BLD-2, rc5) says WHICH TREE
built a binary; nothing proved that every OBJECT inside it is the one that tree compiles. Now:

- `CMAKE_<LANG>_COMPILER_LAUNCHER=tools/stamp_cc.py` wraps every compile (C, CXX, CUDA, HIP). After the compiler
  runs, it records - BESIDE the object it wrote, `<object>.sagstamp` - the hash of the translation unit: the TU's
  include CLOSURE as the compiler's own `-E -MMD` pass reports it (the source, the headers, the included `.cu` -
  NOT the build system's depfile, which is exactly what the 12-15 bug missed), plus every flag the command carried
  (response files expanded; source/output/dep-plumbing tokens out), the compiler as invoked and its id
  (`tools/stamp.py:74 tu_hash`).
- `CMAKE_<LANG>_LINKER_LAUNCHER=tools/stamp_link.py` wraps every link and, once the link WORKED, gathers every
  object's record - through static archives too (`ar t` lists the members, the build dir's object index finds them
  back; `tools/stamp.py:356`/`:372`) - into the binary's link manifest `<binary>.sagmanifest.json`. An object with
  no sidecar is listed "unstamped"; an archive no tool can open is listed "opaque". A manifest is written only
  after a successful link.
- `tools/stamp.py verify <binary> --root <tree>` (`tools/stamp.py:388`, CLI `:462`) recomputes every stamped
  object's hash from the tree - the record's own flags, compiler and working dir, the same closure pass, the same
  source-alone fallback - and refuses on a MISMATCH, naming each stale object and its source. Exit codes: 0 fresh,
  1 stale, 2 unproven/unreadable, 3 no manifest (a pre-BLD-5 binary).
- Both launchers are fail-open: a record that cannot be produced is a WARNING, never a build failure - the compile
  or link runs either way, and the gap is NAMED in the manifest instead of silent. verify refuses a mismatch only;
  unproven/unreadable are warned, never rebuilt, so a broken stamper can never trap `--update` in a rebuild loop.
- The wiring sits behind `option(SAGUARO_TU_STAMPS ... ON)` (CMakeLists.txt:45, engines/qfn/CMakeLists.txt:49),
  off on Windows (those builds keep the tree stamp's guard), and the engines/qfn ExternalProject hands the switch
  through its `CMAKE_ARGS` (CMakeLists.txt:2847 and the HIP block).

## Plan step 1 - launcher + per-TU hash + link manifest

Done, commit `0cb25ec9b3`. The plan asks for "a compiler launcher ... that records each TU's source+flags hash into
a section/sidecar of the object; a link manifest of the object hashes" - implemented as sidecars + a manifest
(`.sagstamp` / `.sagmanifest.json`); see "Plan conformance" for why not an object section.

Verified CPU-only on throwaway probe projects under `scratch/bld5/` (no GPU, no engine):

- a fresh build verifies fresh;
- a changed `#include`d file with the build system's depfile blind to it (the test compiler strips the dep-file
  flags - the 12-15 shape) is refused object by object, naming the object and the source;
- touching the wrapper and rebuilding recovers (verify fresh again, the binary now the new code);
- a static-archive member is gathered into the manifest through `ar t` + the object index;
- both `cmake -S .` and `cmake -S engines/qfn` configure cleanly with the launchers in the generated rules
  (CMake 3.31 invokes a launcher as `<launcher> <compiler> <args>` - no preamble; `split_launcher` takes both
  shapes, the documented preamble form included).

## Plan step 2 - `tools/stamp.py verify` + `--update` calls it

Done, commit `7ee12283ec`. `verify` is object by object and refuses a binary whose objects do not match the tree
(exit 1, naming each object); `--update` calls it through `engine_object_stamp_verdict` on the "current" branch of
`do_update` (saguaro.py:4605-4623): a stamp-current engine whose manifest is stale takes the SAME clean rebuild a
differing tree stamp takes (`stamp_clean_rebuild(..., why=detail)` - the plan's "rebuild clean on a mismatch, like
build-stamp"). A binary with no manifest was built before BLD-5: `legacy`, the tree stamp's answer stands exactly
as it always has (all 54 `tools/test_update_cli.py` tests, unmodified, pass on that path). `unproven`/`unreadable`
are warned with the reason and the `--setup --rebuild` hint - never refused, never rebuilt.

Verified by hand on the probe projects and by the `FakeInstall` tests below; the full `--update` flow on a real
install with real engines is a GPU-host item (below).

## Plan step 3 - the stale-object test

Done, commit `a8dbed684b`: `tools/test_stamp.py`, 22 tests, CPU only (the plan: "CPU only (host compiler) is
enough"). The end-to-end test (`StaleObjectTest`) builds a fake engine with the launchers on - a static archive
plus an executable, the engines' own shape - whose wrapper TU `#include`s the kernel source (the 12-15 shape:
`kernels_qwen4.cu` including the model's `.cu`), with the build system's depfile blind to the included file (the
test compiler strips the dep-file flags; the launcher's own closure pass carries `-E` and goes through untouched).
Then: the kernel source's content changes via a `git` BRANCH SWITCH; the incremental build has nothing to do; the
object's sidecar hash is untouched; the old binary still runs the old code; `stamp.py verify` REFUSES (exit 1),
naming the object and its source ("compiled from different source or flags"); touching the wrapper and rebuilding
recovers - verify fresh again, the binary now the new code (its exit code proves it ran the new source).

Alongside it:

- the mechanism's units: `tu_hash` (moves with source content, flags or compiler; stable without them; paths are
  not in the hash by design - a file's content is the file, the record's fields say where the files are);
  `normalize_flags`; `split_launcher` (both invocation shapes); `parse_dep_file`; `find_output`/`find_sources`/
  `find_link_output`; the sidecar/manifest round-trip; `find_manifest`'s candidates; `dep_closure` (the compiler's
  own pass, and the shared source-alone fallback when the compiler will not);
- verify's verdicts on synthetic manifests: fresh; stale on a moved or a gone source; the source-alone fallback
  comparing like the launcher wrote; outside-the-tree objects counted, not refused; unproven (a manifest that
  stamps nothing) and unreadable (a broken manifest); the CLI's exit codes 0/1/2/3;
- `--update`'s glue on `test_update_cli`'s `FakeInstall`: a stamp-current engine whose manifest is stale takes the
  clean rebuild (only that engine; the legacy one is untouched); a legacy engine builds nothing;
  `engine_object_stamp_verdict` answers every shape (legacy/fresh/stale/unproven).

One fix the tests found in the mechanism (`tools/stamp.py`, in the same commit): `parse_dep_file` resolved a dep
file's relative entries against the PROCESS's cwd instead of the cwd it is handed. The compiler writes them
relative to ITS working dir, and verify recomputes the closure with the record's own cwd - a verify run from
elsewhere (e.g. `--update` from the repo root against a build dir) could misread relative entries. Fixed and
pinned by the test.

## Plan conformance

- Plan item 1 ("compiler launcher ... records each TU's source+flags hash into a section/sidecar of the object; a
  link manifest of the object hashes"): DONE as sidecars + a JSON manifest, the plan's own "section/sidecar"
  choice. Deviations from ref/ARCH-saguaro.md's sketch (~977-990), both deliberate:
  - ARCH sketches the hash in the object as a `.saguaro_stamp` ELF/COFF section or a weak symbol. Sidecars were
    chosen: a section write means patching the object after the compiler wrote it (a second write pass over every
    object, and cl/COFF differs), while a sidecar is one small file beside it - and the link manifest gathers
    sidecars exactly as it would sections. The object itself is never touched, so a stale record can never corrupt
    a good object.
  - ARCH sketches hashing "the preprocessed translation unit" (`-E` output; for nvcc, host-side `-E` plus the
    `.cu`'s include closure from `-M`). The record hashes the closure's file CONTENTS plus the flags instead of the
    `-E` output, because `-E` output embeds `__DATE__`/`__TIME__` expansions (src/ds4/ds4_model.cu:19511 uses
    both) - hashing it would make every record stale the next day, a rebuild loop. The closure - the set of files
    the TU is compiled from - comes from the compiler's own pass either way, which is the part BLD-5 exists for.
    The plan's own wording ("each TU's source+flags hash") is what is implemented.
- Plan item 2 ("`tools/stamp.py verify`: object by object, refuses a binary whose objects do not match the tree;
  `--update` calls it (rebuild clean on a mismatch, like build-stamp)"): DONE - verify recomputes each object's
  hash from the tree and refuses on mismatch (exit 1, naming objects); `do_update`'s "current" branch calls
  `engine_object_stamp_verdict` and sends a stale-object engine to `stamp_clean_rebuild`, the same clean rebuild a
  differing tree stamp takes. "Like build-stamp" holds in both directions: the tree stamp still answers first
  (a differing stamp rebuilds without ever reaching the manifest), and a legacy binary (no manifest) keeps the
  tree stamp's answer exactly as before.
- Plan item 3 ("build, touch-change one `.cu`'s content via a branch switch without its dependency edge, verify
  refuses it. CPU only (host compiler) is enough"): DONE as `StaleObjectTest` above - the `.cu`'s role is played
  by a C++ TU whose content changes via a branch switch, with the dependency edge removed the same way the 12-15
  bug removed it (the build system's depfile blind to the included file). The CPU-only substitute the plan allows.
- Plan item 4 (this report): DONE.
- SPEC BLD-5's own sentence ("Each object embeds the hash of its preprocessed translation unit + flags ... The
  link gathers them into the binary's manifest, and `stamp.py verify` recomputes them object by object. It proves
  no object is stale, and then allows incremental builds for card numbers again. The test introduces a stale
  object and checks that the verify refuses it.") is met by the mechanism above; the "allows incremental builds
  for card numbers again" payoff is for the card harness plan (the GS gate, ref/ARCH-saguaro.md:1059) to collect -
  `verify` is the check that gate will run.
- Out of scope, untouched: `serve/qfn_engine.py` (generated; never hand-edited), the card harness, the GS gate,
  BLD-4's `#include`-of-source lint (a separate P1 item), `tools/gate/run.py` (P1.14).

## Rules checked

- No GPU: no CUDA/HIP binary run, no engine started, no `nvidia-smi`; every build in this run is the host C++
  compiler. The GPU items are listed for the manager below, not run.
- Nothing outside the worktree: all scratch work under `./scratch/` (git-ignored); no `/tmp`, `/opt/llm` or other
  `/data/llm` path touched; no other worktree, no `cd`, no `git stash`, no `pkill`/`pgrep`.
- No sub-agents; no questions asked (unattended run); `serve/qfn_engine.py` not hand-edited.
- A commit after each numbered step; `git add` named files only; no Co-Authored-By / Claude-Session / Assisted-by
  lines in any commit message.
- Tests run one module at a time (`python3 -m unittest tools.test_stamp`, then `tools.test_update_cli` +
  `tools.test_build_stamp` together), all green before each commit.

## Tests run and results

| suite | result |
|---|---|
| `python3 -m unittest tools.test_stamp` (new, step 3) | 22 tests OK |
| `python3 -m unittest tools.test_update_cli tools.test_build_stamp` (regression) | 80 tests OK |
| manual probe builds, `scratch/bld5/` (step 1/2 verification, above) | as described per probe |

## Left to the manager (GPU side, not run here)

1. The closure pass under nvcc/hipcc on a real GPU build: `dep_closure` runs `<compiler> -E -MMD -MF <tmp>` per
   source - for nvcc that is the host-side preprocess ARCH describes (~983). Whether it is fast enough per TU on
   the real kernel set (ARCH's own note: "for nvcc `-E` per target is too slow") is unmeasured here; if the pass
   cannot run or a source will not preprocess, the record falls back to the source alone on BOTH sides (launcher
   and verify share the fallback, so they cannot drift) - the mechanism stays correct, the closure coverage drops
   to the named source. Worth one timed GPU build before the card harness starts trusting it.
2. A real `--setup --rebuild` + `--update` cycle on a GPU host: the stale-object path of `--update` is tested on
   `FakeInstall` and the probe projects, not against real engines (no engine was run here).
3. Windows: `SAGUARO_TU_STAMPS` is off there (the launchers are python scripts CMake execs directly on POSIX;
   Windows builds keep the tree stamp's guard, as before). If Windows per-object freshness is wanted, the
   launchers need a `.bat`/`.exe` wrapper - not attempted.
4. The GS gate integration (ref/ARCH-saguaro.md:1059: "tree stamp == binary stamp; clean-build marker present")
   is P1.14's `tools/gate/run.py` work; `tools/stamp.py verify <binary> --root <tree>` is the command that gate
   will call for the per-object half.

## Open questions / notes

- The manifest and sidecars are build-dir artifacts; a moved or copied binary keeps its manifest beside it only
  if the copy carries the file (`find_manifest` also checks two levels up and the build folder - an install's
  `build/qfn/saguaro-qfn` finds the top `build/`'s manifest, the dev-build shape). A binary copied WITHOUT its
  manifest is `legacy` - the tree stamp's answer stands, as it always has.
- `tu_hash` covers content, not paths: a file moved but unchanged keeps its hash; the record's `source`/`cwd`
  fields answer whether the files are where the compile found them (verify checks both - a gone source is "source
  gone", a gone include is "include gone").
- The 12-15 class is now covered twice over: the tree stamp (BLD-2/3, rc5) rebuilds on ANY tracked-file change,
  and the manifest proves each object even when the build system's dependency graph was wrong - the two answers
  are independent, and `--update` consults both.