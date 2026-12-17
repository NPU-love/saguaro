# REPORT-p6-arch-rows.md

1.4 P6 item 6, started early: today's arch tables become data rows (no behaviour change) - done.
Branch `saguaro/q1-p6-arch-rows`, base `8136ddd990` (the int-14b review commit; the tree state before
the rows landed). PLAN-p6-arch-rows.md: the compiled per-arch defaults (arch_defaults.cpp,
nv_defaults.cpp and the HIP/RDNA equivalents) become rows of `runtime/tuning/<family>.toml` in the
p2-tuning-gen format, with a generated C++ table the existing lookups read instead of their
hand-written switches; the resolved value for EVERY (arch, key) pair identical before and after,
proved by `tools/tuning/arch_rows_equiv.py`; no value changed; no GPU.

Four commits, one per step (the plan is one paragraph, so the steps are the plan's own clauses):

| step | commit | what |
|---|---|---|
| 1 | `66a7c1e4df` | the rows: `runtime/tuning/qfn.toml` (10 rows) + `runtime/tuning/ds4.toml` (4 rows, empty today), the hand-written tables of `engines/qfn/src/core/nv_defaults.cpp` (sm_86/75/60/61), `arch_defaults.cpp` (gfx1200/1201, gfx1151, the integrated-GPU prompt set) and `src/ds4/ds4_arch_defaults.cpp` (sm_61/75, gfx1200/1201) moved value for value; the measurement evidence (148-nv, aurora_s23/s25/s26, issues #4/#14/#16, 9165, the 12-13 mortar crash, 021-minipc/153-igpu) carried over as the TOML's comments |
| 2 | `3cf2f925a5` | the generator: `tools/gen_tuning_table.py` reads and validates `runtime/tuning/*.toml` (an unknown or invalid entry stops the load - CFG-1's rule) and writes `include/saguaro/config/arch_rows_generated.hpp` (5 arrays, 14 rows); `--check` verifies both headers; `tools/test_gen_tuning_table.py` gains 10 tests |
| 3 | `4bbb0f7ac0` | the lookups read the table: `nv_default_env` / `arch_default_env` / `igpu_default_env` / `ds4_default_env` (both shapes) match the generated rows instead of their hand-written switches; the off switches, the apply functions, the startup lines and the signatures untouched; CMake include paths where the lookups compile |
| 4 | `933e25235b` | the proof: `tools/tuning/arch_rows_equiv.py` + `arch_rows_equiv_driver.cpp` - old (git at base) vs new (the tree), compiled and run over the plan's enumeration; mutation-checked |
| 5 | (this report) | `REPORT-p6-arch-rows.md`, force-added past the shared info/exclude that names REPORT-*.md (line 1581), the house way |

## What changed

**The rows (step 1).** One row per exact target, the format documented at the top of each TOML:
`lookup` (which engine function consumes it: qfn's `nv`/`arch`/`igpu`, ds4's `cuda`/`hip`),
`backend`, `targets` (the exact match - today's exact-cc / exact-gfx matching), `class` (the CFG-5
class the target sits in; recorded, resolution does not use it yet), `off_switch` (the row's =0
switch), `note` (one line, emitted into the header as a comment) and the ordered `values`. The
gfx12 table is two rows (gfx1200, gfx1201) with the same six values - one table in the old code,
explicit per target here, both pinned by the proof. The DS4 rows ship empty (the candidates and
their classes are `ds4_arch_defaults.hpp`'s and the TOML's comments); the rows are the keys.

**The generator + the compiled table (step 2).** `tools/gen_tuning_table.py` - p2-tuning-gen's
generator - now owns a second output. `load_rows()` validates every entry (row keys exactly the
seven above; lookup/backend per family against the `LOOKUPS` contract; cuda targets `sm_<digits>`,
hip targets `gfx*`; the class in CFG-5's set; off switches and value keys `SAGUARO_*`; values
strings; no duplicate target within a family's lookup; every lookup the engine reads must have its
rows). `render_arch_rows()` emits `include/saguaro/config/arch_rows_generated.hpp`: one group per
(family, lookup) - `kQfnNvRows`, `kQfnArchRows`, `kQfnIgpuRows`, `kDs4CudaRows`, `kDs4HipRows` -
each a values pool (one block per row, the row's note as its comment) plus the `ArchDefaultRow`
arrays the lookups reference. `--check` verifies both headers; `tuning_table_generated.hpp` itself
is a 0-line diff (the policy header still reads nothing - its `test_nothing_reads_the_header_yet`
pin is untouched; the engines read the rows header, a different file). The rows header is pure C++
(`<cstddef>` only), so it compiles in every build the lookups compile in.

**The lookups (step 3).** Each lookup keeps its signature, its matching semantics and its
off-switch read; only the (key, value) data moved:

- `nv_default_env` (engines/qfn/src/core/nv_defaults.cpp): the compute capability (through
  `cc_major_of`/`cc_minor_of`, as today) formats `sm_<major><minor>` and matches `kQfnNvRows`
  exactly; the row's off switch goes through the existing `off()` helper by name - the shape the
  table's own switches had, so the four QFN NV names stay out of `serve/env_switches.py`'s literal
  scan exactly as today (they were never in it; open question 2).
- `arch_default_env` (arch_defaults.cpp): the gcnArchName matches `kQfnArchRows` through
  `gfx_arch_is` (feature suffix out, no prefix match - "gfx12010" is not a match, as the test pins);
  the off switches keep their literal `getenv` reads (`SAGUARO_GFX12_DEFAULTS` /
  `SAGUARO_GFX1151_DEFAULTS`) - the scan in `tools/gen_env_switch_table.py` sees a literal getenv
  only and the names must reach `serve/env_switches.py` (`serve/test_legacy_env_warn.py` pins it).
- `igpu_default_env`: the five keys come from `kQfnIgpuRows` behind the unchanged gating (integrated
  + `igpu_prompt_defaults_arch` + `igpu_prompt_set_enabled`, whose literal reads stay).
- `ds4_default_env` (src/ds4/ds4_arch_defaults.cpp): both shapes match `kDs4CudaRows` /
  `kDs4HipRows` (raw major/minor, no emulation, as today; `gcn_is` for the name); the three DS4
  off switches keep their literal reads (the file's own note says why).
- The `apply*` functions, the user-wins rule, the startup lines and the `.hpp` headers are
  untouched. The CMake: the repo root's `include/` joins the search path where the lookups compile -
  `engines/qfn/CMakeLists.txt` directory scope beside the Ledger's (the engine, its tests and the
  benches), the top-level `ds4_arch_defaults_test` and `maya-ds4`, and the Metal build's
  `strata_metal_host` (which compiles `arch_defaults.cpp`; macOS-only, verified by reading - the
  manager's Mac lane builds it).

**The proof (step 4).** `tools/tuning/arch_rows_equiv.py` extracts the three pre-change lookups from
git at the pinned base (`8136ddd990`), verifies the headers they compile against are unchanged since
base (or stops), compiles `tools/tuning/arch_rows_equiv_driver.cpp` over each side, runs both over
the plan's enumeration and compares the dumps byte for byte; every row's resolved pairs must also
equal its TOML row's values (the generated table carries the TOML, the TOML carries the old tables).
The driver calls only the `*_default_env` lookups - never the `apply*` functions, never a GPU.

**Scoping note (disclosed).** ref/PLAN-migration.md P6 item 6 also says "the exact-cc matching
(nv_defaults.cpp:18-21) goes" - that is the class tree, P6 item 2's work (the plan's own reference
names it: "rows by class, exact-cc matching replaced by the class tree"). This plan's hard
constraints are "no behaviour change" and "Do not change any value", so the rows keep today's exact
matching (the plan enumerates "every cc / gfx target the old tables match"); each row records its
CFG-5 class so item 2's resolver re-keys them without re-measuring anything. The plan's
"sm_60..sm_120, gfx906..gfx1201, Metal" enumeration is covered as a superset (cc 6.0..12.9,
gfx900..gfx1201 + suffixed forms + traps, the Metal-ish inputs).

## Files

| file | change |
|---|---|
| `runtime/tuning/qfn.toml` | new (295 lines): 10 rows + the format's documentation + the evidence comments |
| `runtime/tuning/ds4.toml` | new (87 lines): 4 empty rows + the candidates' classes |
| `tools/gen_tuning_table.py` | +228/-22: `load_rows()` (validated), `render_arch_rows()`, `--check`/write both headers |
| `include/saguaro/config/arch_rows_generated.hpp` | new (183 lines, GENERATED): the 5 arrays, 14 rows |
| `tools/test_gen_tuning_table.py` | +159: 10 tests (the rows' shape carried by the test, no Apple target, the invalid-row bites, the header carries every row, the group names) |
| `engines/qfn/src/core/nv_defaults.cpp` | `nv_default_env` reads `kQfnNvRows` (+21/-87) |
| `engines/qfn/src/core/arch_defaults.cpp` | `arch_default_env` reads `kQfnArchRows`, `igpu_default_env` reads `kQfnIgpuRows` |
| `src/ds4/ds4_arch_defaults.cpp` | both `ds4_default_env` shapes read `kDs4CudaRows` / `kDs4HipRows` |
| `engines/qfn/CMakeLists.txt` | directory-scope `include_directories` for the repo root's `include/` (beside the Ledger's) |
| `engines/qfn/metal/CMakeLists.txt` | `strata_metal_host` gains the repo root's `include/` |
| `CMakeLists.txt` | `ds4_arch_defaults_test` + `maya-ds4` gain `include` |
| `tools/tuning/arch_rows_equiv.py` | new (220 lines): the old-vs-new proof |
| `tools/tuning/arch_rows_equiv_driver.cpp` | new (123 lines): the proof's harness |

0-line diffs worth naming: `include/saguaro/config/tuning_table_generated.hpp` (the policy header -
its pins untouched), `serve/env_switches.py` (the literal reads kept; `gen_env_switch_table --check`
rc 0), `config/env_reads_allow.txt` (`check_env_ban` rc 0, 3115 reads / 2262 pairs - the int-14b
counts), the four test files (`nv_defaults_test.cpp`, `arch_defaults_test.cpp`,
`arch_kernel_map_test.cpp`, `ds4_arch_defaults_test.cpp` - all pass unedited), the lookups' `.hpp`
headers, `serve/qfn_engine.py`, `engines/qfn/serve/server.py`.

## The equivalence table

`python3 tools/tuning/arch_rows_equiv.py` (rc 0), old = git `8136ddd990`, new = the tree:

```
lookup target   class       off switch                   keys  old==new  new==TOML
cuda   sm_61    nv.c61      SAGUARO_DS4_SM61_DEFAULTS       0  yes       yes
cuda   sm_75    nv.c75      SAGUARO_DS4_SM75_DEFAULTS       0  yes       yes
hip    gfx1200  amd.rdna4   SAGUARO_DS4_GFX12_DEFAULTS      0  yes       yes
hip    gfx1201  amd.rdna4   SAGUARO_DS4_GFX12_DEFAULTS      0  yes       yes
nv     sm_86    nv.c80      SAGUARO_SM86_PERF               9  yes       yes
nv     sm_75    nv.c75      SAGUARO_SM75_STACK              9  yes       yes
nv     sm_60    nv.c60      SAGUARO_SM60_PERF               8  yes       yes
nv     sm_61    nv.c61      SAGUARO_SM61_DEFAULTS           6  yes       yes
arch   gfx1200  amd.rdna4   SAGUARO_GFX12_DEFAULTS          6  yes       yes
arch   gfx1201  amd.rdna4   SAGUARO_GFX12_DEFAULTS          6  yes       yes
arch   gfx1151  amd.rdna35  SAGUARO_GFX1151_DEFAULTS       19  yes       yes
igpu   gfx1103  amd.rdna3   SAGUARO_IGPU_DEFAULTS           5  yes       yes
igpu   gfx1150  amd.rdna35  SAGUARO_IGPU_DEFAULTS           5  yes       yes
igpu   gfx1151  amd.rdna35  SAGUARO_IGPU_DEFAULTS           5  yes       yes

passes compared: 25 (default, 22 off-switch passes (11 switches x2), 2 emulated-cc passes)
sections per pass: 344; key union: 42 keys
sections resolving non-empty (default pass): 14
every other enumerated target (the cc's and gcnArchNames without a row, the Metal-ish inputs)
resolves empty in both - as today
OK - every (arch, key) pair resolves the same before and after
```

The enumeration: every compute capability 6.0..12.9 (sm_60..sm_129, a superset of the plan's
sm_60..sm_120); every gcnArchName AMD ships from gfx900 to gfx1201 (gfx900/902/904/906/908/90a/90c,
gfx940/941/942, gfx1010-1013, gfx1021/1022, gfx1030-1036, gfx1100-1103, gfx1150-1152, gfx1200/1201)
plus the table targets' feature-suffixed forms (`:sramecc-:xnack-`, `:sramecc+:xnack-`) plus the
over-match traps (gfx11030, gfx11510, gfx12010, gfx9060); the Metal-ish inputs (apple7/8/9, M1..M4,
empty, null - a Metal device resolves no row, as today). The 25 passes: the default environment,
each of the tables' 11 off switches alone `=0` and alone `=1`, and `SAGUARO_EMULATE_CC=75/86` (the
emulated-cc path through the same table). The 14 non-empty default-pass sections: the four cc tables,
gfx1200/gfx1201/gfx1151 and their suffixed forms, and the 780M's set (gfx1103, including its
suffixed form). The 42-key union is printed by the script (every `SAGUARO_*` the tables resolve
anywhere).

Mutation-checked: one value changed in the TOML (gfx1151's `SAGUARO_GDN_PP` 2 -> 3) makes the script
fail with the exact differing line (old `= 2`, new `= 3`), rc 1; restored, the header regenerated
(`--check` rc 0) and the script green again.

## Tests run and their results

The plan names no test modules; the modules run are the ones covering the change, one at a time,
CPU only (`CUDA_VISIBLE_DEVICES=` / `TMPDIR=scratch`, python3 3.13.5, cmake 3.31.6, ninja, g++ 14.2):

| check | result |
|---|---|
| top-level configure (`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF`, the int-14b flags) | rc 0 |
| `ds4_arch_defaults_test` build + run (top-level) | build rc 0; **OK** |
| engines/qfn standalone configure (`-DSAGUARO_BUILD_TESTS=ON`, no CUDA) | rc 0 |
| `nv_defaults_test` build + run | build rc 0; **OK** |
| `arch_defaults_test` build + run | build rc 0; **OK** |
| `arch_kernel_map_test` build + run | build rc 0; **OK** |
| `python3 -m unittest tools.test_gen_tuning_table` | **27/27 OK** (17 existing + 10 new) |
| `python3 tools/gen_tuning_table.py --check` | rc 0 (both headers in sync) |
| `python3 tools/gen_env_switch_table.py --check` | rc 0 (`serve/env_switches.py` 0-line diff) |
| `python3 tools/check_env_ban.py` | rc 0 (3115 reads / 2262 pairs - the int-14b counts; allowlist untouched) |
| `python3 tools/tuning/arch_rows_equiv.py` | rc 0 (the table above); mutation-checked |

A scratch driver (not committed; `scratch/`) over the pre-change and post-change lookups dumped
identical tables in both the default environment and the prompt-set-on state during step 3 - the
first half of what the committed proof does properly.

The full top-level ctest (87 at int-14b) and the full tools/serve suites were not run here: the plan
names no modules, and the change's surface is covered by the runs above (the top-level CMake edits
touch only `ds4_arch_defaults_test` - built and run - and `maya-ds4`, a CUDA-only target). The
manager's integration run covers the rest.

## GPU work owed to the manager

Nothing here ran a GPU, an engine or `nvidia-smi`. Owed:

1. **The CUDA engine builds** (`tools/ci/build_matrix.sh`'s lanes, CUDA 12.x + 13.x):
   `strata_engine` compiles `nv_defaults.cpp` / `arch_defaults.cpp` under the GPU guard
   (`if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)`), and the engine binary `strata` links it - the
   sources compile clean at C++20 with `-Wall -Wextra` in the standalone CPU build's test targets,
   but the GPU-tree build is the manager's.
2. **The HIP gfx906 engine build**: the same sources through the HIP backend (the directory-scope
   include applies there too; the generated header is pure C++).
3. **The Mac Metal build** (`engines/qfn/metal`): `strata_metal_host` compiles `arch_defaults.cpp`
   with the new include path - the edit is verified by reading only (macOS-only project; the header
   is pure C++ and the path resolves to the repo root's `include/`).
4. **The parent build with `SAGUARO_QFN=ON`**: the engine joins the top-level CMake only with a GPU
   toolkit; the `engines/qfn/CMakeLists.txt` edit is verified in the standalone configure + build.
5. **Card-side start-up**: the `apply*` startup lines (the "N exact speed switches on by default"
   lines) are derived from the lookups' output, which the proof shows identical - a card run on the
   production hosts (mangonel/mortar/Paul's T4 box, the Strix Halo, an RDNA4 box) confirming the
   same lines is cheap and closes the loop.

## Open questions

1. **P6 item 2 re-keys the rows.** The rows record their CFG-5 class; item 2's resolver turns the
   class link into resolution (override > machine profile > exact arch row > class > tuning_parent
   > backend generic > generic, CFG-4) - the `LOOKUPS` contract in `tools/gen_tuning_table.py` is
   what gets reworked then. The equivalence script's base pin (`8136ddd990`) stays meaningful only
   while the old sources stay in git history.
2. **The four QFN NV off-switch names are not in `serve/env_switches.py`** (`SAGUARO_SM86_PERF`,
   `SAGUARO_SM60_PERF`, `SAGUARO_SM75_STACK`, `SAGUARO_SM61_DEFAULTS`): `nv_defaults.cpp`'s `off()`
   helper shape predates the literal-getenv scan, so the server's start warning calls a config
   carrying one an old name the engine ignores. Preserved as-is (no behaviour change is this plan's
   mandate); the DS4 rows' comment names the contract. P6 item 5's names.csv classification is where
   they belong.
3. **The gfx12 duplication.** One table in the old code, two rows here (gfx1200, gfx1201, same six
   values) - explicit per target, both pinned by the proof. Item 2's class tree collapses them to one
   `amd.rdna4` row.
4. **The Metal half of the proof is behavioural + data-level**: the Metal-ish inputs resolve empty
   through every gcnArchName lookup (the driver), and no row targets an Apple part (pinned by
   `test_no_row_targets_an_apple_part`). The Metal engine reads no per-arch env table today, so
   there is nothing further to prove there until it grows one.
5. **`tuning_table_generated.hpp`'s "Nothing reads it yet" banner** stays true (the engines read the
   rows header); when P3 wires the policy header, the banner and `test_nothing_reads_the_header_yet`
   are updated together, as that plan says.

## Rules checked

- **CFG-1** (an unknown or invalid key stops the load): the generator's `load_rows()` applies it to
  the TOML - every field validated, the bites tested (`test_invalid_rows_stop_the_load`).
- **CFG-2** (no new env reads; the names classified once): `check_env_ban.py` rc 0, 3115 reads /
  2262 pairs - no new read, no moved read, allowlist 0-line diff.
- **CFG-4** (resolution order): the rows are the compiled exact-arch row layer; today's exact
  matching preserved (the class link recorded for item 2).
- **CFG-5** (capability classes): every row's class is in CFG-5's set (validated + pinned); no
  capability inheritance implied; no row targets an Apple part.
- **ARCH 4 / 4.1** (compiled tuning tables `tuning/<backend>.toml` -> generated struct; the row
  keys): `runtime/tuning/<family>.toml` -> `arch_rows_generated.hpp`, the generator's shape.
- **BLD-1** (generated files tracked with their inputs): the rows header's inputs are the generator +
  the TOMLs; `--check` + the generator test pin it (the p2-tuning-gen committed-header precedent,
  not a build-time command - as that plan landed it).
- **D-005** (compiled tuning tables; support every NVIDIA sm_60..current and other AMD/Apple parts):
  the rows are the compiled tables' first data; the enumeration covers the supported range.
- **D-024** (the machine profile wins over the compiled exact-arch row): the rows are that row - the
  profile layer above it is CFG-6's, later.
- The plan's own constraints: no behaviour change (the proof), no value changed (the proof), the
  equivalence table above, no GPU (nothing ran one).

No GPU, no engine, no nvidia-smi; no path outside the worktree; relative paths only; scratch files
under `scratch/`; named-path commits, no `git add -A`; no `git stash`; no sub-agents; no questions
asked; `serve/qfn_engine.py` untouched; the test modules run one at a time; no test weakened (the
four arch tests pass unedited; the generator test is additive); no attribution lines.