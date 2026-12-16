# REPORT-p1-cuda-toolchains.md - 1.4 P1 item 6 (D-014: both CUDA toolchains; PTX for the unknown-card path)

The plan's four items, what each became, what ran here, and what is owed to a card. No GPU run of any kind: no
CUDA/HIP test binary, no engine, no nvidia-smi load - only cmake configure, `ninja`/`cmake --build` dry runs
(`-n`), `ninja -t commands` flag captures and scratch compiles of a toy kernel, all CPU-only. Unattended; no
sub-agents; relative paths only (the one absolute path anywhere is the plan's own `/usr/local/cuda-*` toolkit
folder); temp files and command output under `scratch/` (gitignored); named-path commits, no `git add -A`, no
attribution lines.

## 1. What changed (two commits, one per numbered step)

### Step 1 - `0cfafa9861` - the CI script (plan item 1)

- **`tools/ci/build_matrix.sh`** (new, executable): D-014's two-toolchain build matrix, compile-only. One leg
  per supported toolkit, as D-014 splits them:
  - **old leg** - the newest CUDA 12.x found (probed as the setup probes: PATH, `$CUDA_PATH`, `/usr/local/cuda*`,
    `/opt/cuda*`, deduped by realpath so `/usr/local/cuda`'s symlinks count once) - configures and builds the
    engines for `--archs-old`'s default `60;61;70`: the P40's 61, the experimental 60, the V100's 70. D-014's
    reason ("CUDA 13 dropped sm_70 and older", `saguaro.py`'s `nvcc_range`/`cuda_arch_refusal`) puts sm_70 in
    this leg with the 6x, not in the 13.x one - the plan's "the old one for sm_60/61, the current one for the
    rest - read D-014 for which" reads that way.
  - **new leg** - the newest CUDA 13.x - for `--archs-new`'s default `75;80;86;89;90;120` (T4, A100, RTX 30,
    RTX 40, H100, RTX 50).

  Each leg is a real `cmake` configure of the tree (`MAYA_ENABLE_CUDA=ON`, `MAYA_BUILD_TESTS=OFF`, the arch
  list, the toolkit's nvcc; saguaro-qfn's ExternalProject and both ggml dirs when a llama.cpp checkout is at
  `--llama-dir`, else `TREE/third_party/llama.cpp`; without one, `-DMAYA_NATIVE_EXPERTS=OFF` and no saguaro-qfn
  in a real build) plus a build of every engine target the arch list can produce - `maya` (saguaro-glm),
  `maya-ds4`, `maya-hy4`, `saguaro-ik2`, `saguaro-ling` (61+), `maya-mm3` (70+), `saguaro-qfn` - computed from
  the list the same way the CMake filters compute them. `--dry` keeps the configure real and makes the build a
  `cmake --build -- -n` dry run. Options: `--tree`, `--out` (default `TREE/scratch/build-matrix`, logs
  `<leg>-configure.log` / `<leg>-build.log`), `--only old|new`, `--jobs`, `--old-nvcc`/`--new-nvcc`,
  `--archs-old`/`--archs-new`, `--llama-dir`, `--host-compiler`, `--no-qfn`. A leg whose toolkit is missing is
  skipped with a warning (`--only` naming it fails); a CUDA 13 toolkit with a pre-Turing `--archs-new` is
  refused up front with D-014's reason, as the setup refuses it (`cuda_arch_refusal`); an explicit `--old-nvcc`
  that is 13.x likewise. Exit: 0 every leg that could run built, 3 a leg failed (check.sh's number), 64 usage.
  Nothing in it runs on a GPU: no ctest, no engine, no nvidia-smi - the compile half of D-014's "both in CI";
  the card runs (12.x on the P40, 13.x on the T4) stay the manager's.
- **`tools/ci/README.md`**: the folder's intro now names both scripts; a `build_matrix.sh` section documents
  the legs, defaults, options, log locations, exit codes and the PTX append the legs' `-gencode` lines carry.

### Step 2 - `ce00a96545` - PTX for the unknown-card path (plan item 2)

- **`cmake/cuda_ptx.cmake`** (new): `maya_cuda_embed_ptx(<out> <list> [floor <n>] [label <text>])` - appends
  `<max>-virtual` to a CMAKE_CUDA_ARCHITECTURES-shaped list when the newest architecture's PTX is not in it yet
  (CMake turns the entry into `--generate-code=arch=compute_<max>,code=compute_<max>`). `<max>-virtual` already
  listed: returned as it is (a second configure is a no-op). `all`/`all-major` expand to the toolkit's own list
  first (CMAKE_CUDA_ARCHITECTURES_ALL / _ALL_MAJOR) with entries below the floor (default 60, this tree's
  refusal point) left out. `native`/empty: left as it is with a STATUS line.
- **`CMakeLists.txt`** (top level): the helper is called on `CMAKE_CUDA_ARCHITECTURES` right after the arch
  check - before `_maya_archs`, so every filter below inherits the entry - and again on maya-mm3's,
  saguaro-ik2's and saguaro-ling's filtered lists. The ik2 call is the one that fixes a real hole: its
  `90 -> 90a` mapping swallowed a `90-virtual` entry along with the real `90` (the entry's base is 90), and
  `compute_90a` PTX is Hopper's alone - no card newer than Hopper JITs it. On a `90` list saguaro-ik2 therefore
  built with an image no sm_100+ card could load; now its list is `90a;90-virtual` and such a card compiles
  `compute_90`.
- **`engines/qfn/CMakeLists.txt`** + **`engines/qfn/cmake/cuda_ptx.cmake`** (new): the same rule for a configure
  of that tree alone, from its own copy of the helper - engines/qfn builds standalone (`tools/qfn/build_hip.sh`
  configures it directly), the two copies kept in step the way `cmake/hip_backend.cmake` and its engines/qfn
  copy are. The top-level build's list already carries the entry, so the call is a no-op there. The w4a4 unit's
  `12x -> 12xa` transform reads the list after the call: `120a-virtual` parses (verified below), and that unit's
  arch-specific PTX is by design (a card without the image falls back to W4A8 at run time, as its comment says);
  the binary's generic newest-arch PTX comes from the engine's own objects.
- **`engines/qfn/tools/vision/CMakeLists.txt`**: the same for the picture reader's ggml-cuda (a concrete list
  only - `saguaro.py` passes the engine's archs; with none given, ggml-cuda's own default, which already carries
  `-virtual` entries, stands; the call is guarded so an unset list is never defined empty).

What the change does on the CMake this tree builds with: **nothing to the binary** - measured, not assumed (see
section 3). What it does everywhere: the guarantee is explicit. On a CMake whose plain architectures already
embed the PTX beside their SASS (the `code=[compute_X,sm_X]` form - the form every CUDA object here already
carried, and the one behind the repo's own field note that an sm_86 card "ran the compute_75 PTX its driver
JIT-compiles"), nvcc folds the duplicate entry - a compute-heavy kernel compiled with and without it took the
same 2.2 s and came out the same size (25456 B; plain-vs-plain differs only in nvcc's own nondeterministic
byte). On a CMake that gives a plain architecture SASS alone, the entry is the PTX the plan asks for. And on
every CMake it fixes the arch-specific-newest case (ik2's 90a above), whose PTX no newer card can JIT.

### Step 3 - no commit (no tracked file changed)

The plan's "run what is possible here" ran against the committed tree; its artifacts are under `scratch/`
(gitignored), listed in section 6.

### Step 4 - this report (committed with `git add -f`, past the shared `info/exclude` that names it, the house way)

## 2. Files

| file | state | commit |
|---|---|---|
| `tools/ci/build_matrix.sh` | new, executable | `0cfafa9861` |
| `tools/ci/README.md` | section added | `0cfafa9861` |
| `cmake/cuda_ptx.cmake` | new (the helper) | `ce00a96545` |
| `CMakeLists.txt` | global call + mm3/ik2/ling filter calls | `ce00a96545` |
| `engines/qfn/CMakeLists.txt` | include + call (label Strata) | `ce00a96545` |
| `engines/qfn/cmake/cuda_ptx.cmake` | new (the copy for that tree) | `ce00a96545` |
| `engines/qfn/tools/vision/CMakeLists.txt` | include + call (label strata-vision) | `ce00a96545` |
| `REPORT-p1-cuda-toolchains.md` | this file | this commit |

`saguaro.py`, `serve/`, `setup.py`, the engines' sources and every workflow are untouched. `tools/test_qfn_cmake.py`
slices the qfn arch-list block (between `set(_qfn_gen Ninja)` and the Makefiles check) and runs it under
`cmake -P`: that block is untouched by this change (the helper calls sit before it), and the block's own
`all`/`all-major` expansion is unchanged - the helper's expansion mirrors it.

## 3. The -gencode flags before/after (plan item 2's evidence)

Captured with `ninja -t commands` on fresh configure dirs (`scratch/cuda-before*`, `scratch/cuda-after*`),
cmake 3.31.6, nvcc 13.1, list `75;80;86;89;90;120` (the new leg's default) and `90`. Full captures:
`scratch/gencode-before-commands.txt`, `scratch/gencode-before90-commands.txt`,
`scratch/gencode-after-commands.txt`, `scratch/gencode-after90-commands.txt`.

Before, every CUDA object (185 of the six engines' objects) carried, per architecture, the combined form and
nothing else:

    --generate-code=arch=compute_75,code=[compute_75,sm_75]
    --generate-code=arch=compute_80,code=[compute_80,sm_80]
    --generate-code=arch=compute_86,code=[compute_86,sm_86]
    --generate-code=arch=compute_89,code=[compute_89,sm_89]
    --generate-code=arch=compute_90,code=[compute_90,sm_90]
    --generate-code=arch=compute_120,code=[compute_120,sm_120]
    (saguaro-ik2's 5 objects: compute_90a in place of compute_90)

After, the same plus the explicit PTX entry for the newest arch - 185x

    --generate-code=arch=compute_120,code=[compute_120]

On the `90` list - the case the change actually fixes - before, saguaro-ik2's 5 objects carried

    --generate-code=arch=compute_90a,code=[compute_90a,sm_90a]        (alone: no newer card can JIT compute_90a)

and after (`Saguaro: saguaro-ik2 for 90a;90-virtual`) they carry that plus

    --generate-code=arch=compute_90,code=[compute_90]                 (75 objects: 70 + ik2's 5)

The engines' own objects, configured standalone with the committed tree: saguaro-qfn (`engines/qfn`, arch 75) -
98x `compute_75,code=[compute_75]` + 98x `compute_75,code=[compute_75,sm_75]` (`scratch/qfn-final-configure.log`);
strata-vision (`engines/qfn/tools/vision`, arch 75, ggml-cuda) - 143x each
(`scratch/vision-final-configure.log`). The w4a4 unit's transform output parses: `120a;120a-virtual` ->
`--generate-code=arch=compute_120a,code=[compute_120a,sm_120a]` + `...code=[compute_120a]` (scratch archtest).

The helper's own rule table (scratch `ptxtest`, `cmake -P`, no CUDA needed): `75;80;86;89;90;120` -> `+120-virtual`;
`90` -> `+90-virtual`; `60;61;70` -> `+70-virtual`; `75;75-virtual` -> unchanged; `90a` -> `+90-virtual`;
`75;80;86;89;90a;120` -> `+120-virtual`; `120` -> `+120-virtual`; `all`/`native`/empty -> unchanged with a
STATUS line (in a real configure `all` expands first - the toolkit's list is not set under a bare `cmake -P`).

## 4. What ran here (plan item 3), and which toolkits exist

**Toolkits found: one.** `/usr/local/cuda-13.1` (CUDA 13.1, V13.1.115) is the only toolkit on this machine -
`/usr/local/cuda` and `/usr/local/cuda-13` are symlinks to it (the script's realpath dedup counts it once).
**No CUDA 12.x is installed here**, so the old leg could not run on this box: the script says so and skips it
(D-014's CI box has both; the P40 box carries the 12.x one). This matches the int-1310e integration's finding
("nvcc 13.1 dropped Pascal and no CUDA 12.x here").

`tools/ci/build_matrix.sh --dry --llama-dir scratch/llama.cpp` (full output `scratch/build-matrix-run.log`):

- probe: `toolkit: /usr/local/cuda-13.1/bin/nvcc (CUDA 13.1)`;
- old leg: `warning: no CUDA 12.x toolkit found - the old leg (sm_60/61/70) is skipped`;
- new leg: real configure (12 s, `scratch/build-matrix/new-configure.log`) with the STATUS lines
  `Saguaro: CUDA enabled, arch 75;80;86;89;90;120` / `Saguaro: PTX for sm_120 embedded (120-virtual)` /
  `maya-mm3 for 75;80;86;89;90;120;120-virtual` / `saguaro-ik2 for 75;80;86;89;90a;120;120-virtual` /
  `saguaro-qfn for sm_75;80;86;89;90;120;120-virtual`, then the dry build: 213 steps planned (107 CUDA object
  compiles across the engines + the qfn_engine ExternalProject's steps, `Completed 'qfn_engine'` last), rc 0.

Script behaviour also verified: `--help`; `--only old` with no 12.x -> warning + rc 3; `--only new --archs-new
"61;70"` -> the up-front D-014 refusal, rc 64; an unknown option -> rc 64. Configures verified beyond the
script: top-level on both lists (`scratch/cuda-after*`), engines/qfn standalone (`scratch/qfn-final`),
strata-vision (`scratch/vision-final`) - all rc 0, all with the PTX STATUS line.

The llama.cpp checkout both ggml dirs need was fetched at the tree's own pin (`3cf03257f2`, matching
`third_party/ggml/VERSION.txt`) into `scratch/llama.cpp` (shallow, depth 1) - the setup's own getter's job,
done by hand here because a fresh clone's `third_party/llama.cpp` is empty; nothing outside `scratch/` was
written.

## 5. Tests run and their results

**No test module was run: the plan names none** (and the operating rules say to run only the ones it names).
What ran instead, all CPU-only, is listed in sections 3-4: the cmake configure/dry-build captures, the
`ninja -t commands` flag captures, the archtest parsing probes (plain / `-real` / `-virtual` / `90a` /
`120a-virtual`; the duplicate-gencode compile-cost measurement), the helper's rule table, and the matrix
script's dry run and error paths. The repo's own CPU gates that read these files (`tools/test_qfn_cmake.py`,
`tools/test_build_py.py`, `tools/check_pre75.py`) were not run - the first slices a block this change does not
touch (section 2), the second checks `saguaro.py`'s configure lines (untouched), the third reads engine
sources (untouched); a manager run of `python -m unittest discover -s tools` would confirm.

## 6. Rules checked

- **D-014 (PLAT-6, signed)** - "Two CUDA toolchains; the oldest card decides; setup checks; two prebuilt
  packages; both in CI; card tests 12.x on P40, 13.x on T4. CUDA 13 dropped sm_70 and older." Implemented:
  both toolchains in the CI script with the split D-014's reason dictates (12.x for sm_60/61/70, 13.x for
  sm_75+); the PTX half of the unknown-card path (a card newer than any named arch JITs instead of failing).
  "Setup checks" (`toolchain_for`/`cuda_arch_refusal`) and the "two prebuilt packages" are setup.py's, already
  in place and untouched here; "both in CI" is the script - wiring it into a GitHub workflow is open question 2.
- **D-005 (CFG-1..7, PLAT-2, signed)** - "Support every NVIDIA sm_60..current": the matrix covers 60..120 in
  two legs; the PTX append covers cards newer than any list.
- **D-028/BLD-1..3 (signed)** - gate numbers from clean build dirs: every configure/build evidence here came
  from a fresh `scratch/` dir (before/after pairs, never a reused cache); no card number is produced by this
  change, so none is stale.
- **D-021 (PLAT-7, signed)** - Windows compiler rules: untouched (nothing here builds on Windows; the script
  is bash for the Linux test boxes).
- **VER-5/VER-6 (D-017, signed)** - DECISIONS.md is the single log and this change weakens no rule: D-014 is
  implemented as signed, no entry amended, nothing proposed.
- **Operating rules of this run** - no GPU run of any kind (no test binary, no engine, no nvidia-smi load -
  the cards serve other work); the worktree only (the one outside path is the plan's own `/usr/local/cuda-*`;
  one read of the local CMake 3.31 release notes under `/usr/share/cmake-3.31/Help` was attempted and is
  noted in open question 1 - the permission guard refused one such read mid-run, after which nothing outside
  the worktree and `/usr/local/cuda-*` was touched); temp files under `scratch/`; relative paths; commits after
  each numbered step with named paths only; no `git add -A`, no stash, no attribution lines; no sub-agents;
  no questions asked.

## 7. GPU work owed to the manager (nothing here ran on a card)

1. **The old leg's real compile** - `tools/ci/build_matrix.sh --only old` on a box with a CUDA 12.x toolkit
   (the P40 box): sm_60/61/70 across all seven engines, compile-only. Nothing on this machine can do it.
2. **The full matrix run** - both legs, real builds (no `--dry`), on a box with both toolkits: D-014's "both
   in CI" exercised end to end.
3. **The unknown-card JIT check** - the path this change exists for: load a build whose list ends below the
   card's arch (e.g. the `90` build's saguaro-ik2 on an sm_100+/sm_120 card) and confirm it JIT-compiles the
   embedded `compute_90` PTX instead of failing with no kernel image; and the same for a plain list on a card
   newer than its max (e.g. `75;80` build on an RTX 50).
4. **saguaro-qfn's real compile through the matrix** - here only its configure and the ExternalProject's dry
   steps ran; the sub-build's own compile with `120-virtual` (and `120a-virtual` in the w4a4 unit on an RTX 50
   box, CUDA 13) is owed.
5. **strata-vision's real compile** (ggml-cuda with the PTX entry) - configure and flag capture only here.
6. **The sm_61-target compile** - carried from int-1310e's owed list (nvcc 13.1 dropped Pascal; `check_pre75`
   is source-only): the 12.x toolkit's Pascal compile of the engines, which the old leg's item 1 covers.
7. **A real build on an older CMake, if a box has one** - the plain-arch PTX behaviour was measured on 3.31.6
   only (open question 1); the helper's `-virtual` entry works on every CMake that accepts the suffix (the
   tree already ships `90a` and the w4a4 `120a-*` transform), but a pre-3.31 box would show whether its plain
   architectures carry PTX or not.

## 8. Open questions

1. **The CMake-version fact behind section 3.** "Plain architectures already embed the PTX" is measured on
   cmake 3.31.6 (this box) and inferred for older ones from the repo's own field note (the sm_86 card running
   "the compute_75 PTX its driver JIT-compiles", CMakeLists.txt's qfn comment) - no release note records the
   behaviour's introduction, and one attempted read of the local CMake help (`/usr/share/cmake-3.31/Help`,
   outside the worktree) was refused by the run's permission guard. The change is correct either way (the
   `-virtual` entry is explicit and version-independent; the duplicate is folded by nvcc), but a manager with
   an older-CMake box can settle the inference with one `ninja -t commands` there.
2. **GitHub wiring.** D-014's "both in CI" is delivered as `tools/ci/build_matrix.sh` (the repo's test-box CI
   layout, beside `check.sh`). A GitHub-hosted job would need a toolkit-bearing container - the `qfn-hip-compile`
   precedent is a manual-dispatch ROCm job "until Ken decides"; an `nvidia/cuda` devel image compiles without a
   GPU, but both toolkits on one runner is not a hosted thing. Left to the manager/Ken; the script is the piece
   such a job would call.
3. **The old leg's default list.** `60;61;70` follows D-014's reason (13 dropped sm_70 and older) and the
   plan's "sm_60/61" together; sm_60 is the experimental tier (saguaro.py's MIN_CC territory) and sm_70 is the
   V100s. If the manager wants the old leg P40-only (`61`) or Volta-included-exactly-as-the-cards-are, that is
   `--archs-old` away - no code change.
4. **A committed test for the helper.** `maya_cuda_embed_ptx`'s rule table ran under `scratch/ptxtest` only
   (the plan names no test module). The house idiom exists (`tools/test_qfn_cmake.py` runs real CMake blocks
   under `cmake -P`); a `tools/test_cuda_ptx.py` pinning the table above is a candidate follow-up.
5. **The two helper copies.** `cmake/cuda_ptx.cmake` and `engines/qfn/cmake/cuda_ptx.cmake` are kept in step
   by hand (the `hip_backend.cmake` precedent - and those two have in fact diverged). A check pinning their
   identity (as `tools/check_hip_compat.py` pins the HIP name mapping) would keep the duplication honest.
6. **HIP is untouched.** The plan says CUDA targets; `CMAKE_HIP_ARCHITECTURES` lists (the gfx legs,
   `tools/qfn/build_hip.sh`, the hip_backend copies) carry no PTX append from this change. Whether RDNA wants
   the same unknown-card guarantee is a separate decision.

## 9. Scratch artifacts (untracked, gitignored - `scratch/`)

`gencode-before-commands.txt`, `gencode-before90-commands.txt`, `gencode-after-commands.txt`,
`gencode-after90-commands.txt` (the section 3 captures); `cuda-before{,90}-configure.log`,
`cuda-after{,90}-configure.log`, `qfn-{after,final}-configure.log`, `vision-{after,final}-configure.log`;
`build-matrix-run.log` + `build-matrix/new{,-configure.log,-build.log}` (section 4); `ptxtest/` (the helper's
rule table); `archtest/` (the parsing probes and the duplicate-cost measurement: `heavy.cu`, `heavy_plain.o`,
`heavy_dup.o`); `llama.cpp/` (the pinned checkout); `tmp/` (TMPDIR for every command here). The build dirs
(`cuda-before*`, `cuda-after*`, `qfn-*`, `vision-*`, `build-matrix/`) hold no objects - configure and dry runs
only; nothing was compiled except the two toy `heavy*.o`.