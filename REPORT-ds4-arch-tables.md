# REPORT-ds4-arch-tables — PLAN-ds4-arch-tables.md carried out: DS4's per-architecture defaults tables (Brief 2 of ref/REPORT-ds4-qfn-ideas.md)

RUN (off-card): the plan's Brief 2 implemented, committed per part, CPU-only test run, no GPU, no engine, no
`nvidia-smi`. The study's own `ref/DESIGN-per-arch-kernels.md` and `ref/PERF-LEDGER.md` are not in this trimmed
worktree (ref/ carries the study report and the engine notes); the brief was carried as the plan and the study
quote it. QFN is the reference and its code is quoted in the new sources' comments.

## 1. What changed

**The mechanism** (`src/ds4/ds4_arch_defaults.hpp` + `.cpp`, new; pure host code — no CUDA, no HIP):
- `ds4_default_env(int major, int minor)` (CUDA) and `ds4_default_env(const char* gcn_arch)` (HIP) return
  `{switch, value}` pairs — the shape of `engines/qfn/src/core/nv_defaults.cpp:18-89` and
  `arch_defaults.cpp:12-77`. Rows for the archs the engine owns a box of: **sm_61** (Tesla P40), **sm_75**
  (Tesla T4, the EP box), **gfx12** (RDNA4, gfx1200/gfx1201 — the RX 9070 XT), matched by
  `gfx_arch_is`'s semantics (feature suffix out, `gfx12010` no over-match, null empty).
- `apply_ds4_defaults(...)` for both shapes: the user-wins rule (`nv_defaults.cpp:91-100` — a switch the user
  set is skipped whatever it is, `setenv(..., 0)` elsewhere), one `SAGUARO_DS4_<ARCH>_DEFAULTS=0` off-switch
  per arch (`SAGUARO_DS4_SM61_DEFAULTS`, `SAGUARO_DS4_SM75_DEFAULTS`, `SAGUARO_DS4_GFX12_DEFAULTS`), and
  QFN's startup log line (`saguaro ds4: <arch>: N exact speed switches on by default (...): ...`).
- **The tables ship EMPTY, by design.** The plan's header rule is "off by default unless the brief shows
  byte-identical output"; Brief 2 shows byte-identity for the mechanism ("Exact — it only sets environment
  defaults; the user's setting wins; no kernel or numerics change") but not for any candidate member: every
  DS4 switch in the tree is either **already the shipped default** (the indexer's int8 TC on gfx11,
  `SAGUARO_DS4_ATTN_V7` on 7.x, `SAGUARO_DS4_ATTN_WMMA` on gfx11/gfx12 — `ds4_kernels.cu:4758-4763,5428,5475`),
  **documented answer-changing in the last bits** (`SAGUARO_DS4_INDEX_TC`/`_SM75`/`_GFX12`: the indexer's sums
  differ from the CUDA cores', `ds4_kernels.cu:4752-4753`; KL 0.0151 accepted against the par5 bar,
  `docs/DIVERGENCE.md` #7 — a rounding class, not byte-identical; `SAGUARO_DS4_ATTN_V7_T4`: v7's tensor-core
  sums against the packed kernel's FP32 per row, `docs/DIVERGENCE.md` #9), or **byte-identical by its
  load-time check but unmeasured for speed per arch** (the launch-fusion family, `SAGUARO_DS4_ROUTE_FUSE` and
  neighbours, `docs/SETTINGS.md:1447-1455`: "the same bits, checked at load; a difference fails the start" —
  and `ROUTE_FUSE` refuses a wave64 build). The study's open question 3 routes exactly this member selection
  to the manager's per-arch card loads. QFN's own sm_61 table is the precedent: "That table is EMPTY for now -
  its key exists so the P40 sweep has one switch to measure into and one to turn the result off with"
  (`engines/qfn/include/strata/core/nv_defaults.hpp`). The brief's Expected gain agrees: "No direct speed
  change by itself (it is a mechanism)." Each row's comment carries the candidate audit (which switches, their
  class, where measured) — the audit value the brief promises. The admission rule for joining a row is QFN's,
  quoted in the header: measured exact (the same greedy tokens as the default's) AND faster on that arch;
  each member droppable with `NAME=0`.

**The call** (`src/ds4/ds4_main.cpp`, +47 lines): the plan names it "from `ds4_main.cpp` start (next to the
existing `env_default` block, `:5238`), after device detection". It sits after the argument-validation block
and before `maya::ds4::Model m;` / `m.load()` — the first point the run is known to be a GPU run (the
`--pack-info` / `--version` / `--help` returns above never touch a GPU, so the block cannot sit at the very
top of main) and the last point before the load reads the engine's switches. It is QFN's
`engines/qfn/src/program/generate.cpp:3879-3896` (CUDA: every visible card's compute capability read, the
table applied only when they are all the one CC — QFN's own rule, `nv_defaults.hpp`'s header) and
`generate.cpp:3837-3854` (HIP: `gcnArchName`) in shape. One disclosed tightening: QFN's HIP call applies with
device 0's name alone; DS4's requires every visible card the same arch (the mixed-box hazard the CUDA path's
rule exists for), noted in the code comment.

**The registration** (`serve/env_switches.py`, regenerated; `docs/SETTINGS.md`, one new section): the three
off-switches are read by their literal `getenv` names — `arch_defaults.cpp:23-24`'s shape, not
`nv_defaults.cpp`'s `off()` helper — because `tools/gen_env_switch_table.py`'s scan sees a literal only, and
the names must reach the switch set or the server's start warning would call a config carrying
`SAGUARO_DS4_SM61_DEFAULTS=0` an old name the engine ignores. (This is also why QFN's own
`SAGUARO_SM75_STACK` / `SAGUARO_SM61_DEFAULTS` / `SAGUARO_SM86_PERF` / `SAGUARO_SM60_PERF` are missing from
the set today — open question 4.) `serve/env_switches.py` regenerated: exactly the three new names added,
`--check` rc 0. `docs/SETTINGS.md` carries the mechanism's section (the tables, the user-wins rule, the
admission rule, the empty-today status with each candidate's class, the three off-switch rows) after "DeepSeek:
integrated GPUs".

**The build wiring** (`CMakeLists.txt`): `src/ds4/ds4_arch_defaults.cpp` into `maya-ds4`'s sources;
`ds4_arch_defaults_test` (`tests/ds4_arch_defaults_test.cpp` + the table source) beside `ds4_ep_test`, with
its `add_test`.

## 2. Files

- `src/ds4/ds4_arch_defaults.hpp` (new, 51 lines) — the tables' API + the empty-today story.
- `src/ds4/ds4_arch_defaults.cpp` (new, 114 lines) — the rows, the user-wins apply, the off-switches, the log line.
- `src/ds4/ds4_main.cpp` (+47) — the include + the device-detection-and-apply block before `Model m`.
- `tests/ds4_arch_defaults_test.cpp` (new, 93 lines) — the plan's named CPU-only test.
- `CMakeLists.txt` (+9/-1) — the maya-ds4 source + the test target.
- `serve/env_switches.py` (+3) — regenerated (the three off-switches).
- `docs/SETTINGS.md` (+20) — the mechanism's section and the three off-switch rows.
- `REPORT-ds4-arch-tables.md` (new) — this report.

Commits (one per part, named-path `git add`, no attribution lines): `7a7d447dbb` (the tables),
`55794a0f09` (the call), `9ca009f17d` (the test + wiring), `feb1710cc1` (the literal-getenv shape +
registration + docs), plus this report's commit.

## 3. Tests run and their results

Run rule honoured: ONLY the plan's named test module, one at a time. No GPU, no engine, no `nvidia-smi`, no
CUDA/HIP binary run; the test binary was built and run with g++ on the CPU (the house pattern for the
CPU-only tests; no nvcc/HIP toolchain exists in this worktree).

- **`ds4_arch_defaults_test`** (the plan's named test; standalone
  `g++ -std=c++20 -Wall -Wextra -Werror tests/ds4_arch_defaults_test.cpp src/ds4/ds4_arch_defaults.cpp`):
  **OK, rc 0** — run three times (first build failed on a `nullptr` in a `const char*` initializer list —
  test-side, fixed by a separate null check; then OK; re-run OK after the off-switch shape change; final
  re-run OK). It pins: the per-arch dispatch (sm_61 / sm_75 / gfx1200 / gfx1201 rows answer as keys, the ten
  other compute capabilities and the nine other gcnArchNames — incl. `gfx12010`, `""`, null — answer empty,
  the feature suffix out), the off-switches (`=0` empties a row and never touches another's, `=1` / unset
  change nothing), and the user-wins contract (apply sets nothing on any card today — the shape the plan's
  greedy byte-compare vs off verifies on the cards — and never touches a switch the user set). With the tables
  empty the value checks are structural; the test's header comment says they grow a value check per member as
  the card loads fill the rows (QFN's `nv_defaults_test.cpp` shape).
- `src/ds4/ds4_arch_defaults.cpp` compiles clean under `g++ -std=c++20 -Wall -Wextra -Werror` (the project's
  standard and the `maya_warnings` flags).
- `python3 tools/gen_env_switch_table.py` (the generator — a build step, not a test module): 1889 switches
  written, exactly the three new names added (diff checked); `--check` rc 0.
- **Not run** (not named by the plan, per the run rule): `serve/test_legacy_env_warn.py` and
  `tools/test_settings_doc.py` — the regenerated file is current per the generator's own `--check`, which is
  what the former fails on; the latter checks serve//saguaro.py-read names and a fixed engine list, neither
  of which this change touches. The full `ctest` suite: not run (not named).
- `src/ds4/ds4_main.cpp` was **not compiled** here: no nvcc / no HIP toolchain in this worktree. The block is
  QFN's `generate.cpp` shapes over symbols the file already has (via `maya/core/vram_mark.hpp`'s
  `<cuda_runtime.h>`; the HIP shim `include/maya/hip_compat/cuda_runtime.h` maps every one used, incl.
  `cudaDevAttrComputeCapabilityMajor/Minor` and `cudaDeviceProp`); the compile is owed to the manager (list
  below).

## 4. Card load for the manager (nothing here ran a GPU)

Per the plan: one combined load per arch we own (sm_61 P40, sm_75 T4, gfx12 9070 XT) as a regression check,
and the 4x T4 EP config (1/2/4 chats decode, 32K read, greedy byte-compare vs off).

1. **Builds**: `maya-ds4` under CUDA (nvcc — none here) and under HIP; the full build with the new test
   target (`ctest -R ds4_arch_defaults_test` should reproduce the standalone result).
2. **Regression, per arch** (sm_61 P40, sm_75 T4, gfx12 9070 XT): the combined load — 4x T4 EP config: 1/2/4
   chats decode, 32K read — greedy byte-compare **table-on vs table-off** (`SAGUARO_DS4_SM75_DEFAULTS=0` /
   `..._SM61_DEFAULTS=0` / `..._GFX12_DEFAULTS=0`). Expected: byte-identical everywhere (the tables are empty
   today, so this load verifies the mechanism itself: the start path, the same-arch device detection, no
   behaviour change on any card).
3. **Mixed-arch box** (if one exists): the table must not apply (the all-same-arch rule) — one start log shows
   no defaults line.
4. **Members (the study's open question 3)**: the per-arch A/B that fills the rows — each candidate
   (`SAGUARO_DS4_INDEX_TC_SM75` `=1`/`=2`, `SAGUARO_DS4_ATTN_V7_T4`, `SAGUARO_DS4_INDEX_TC_GFX12`, the
   fusion family `ROUTE_FUSE` / `HC_FUSE` / `HC_MSN` / `ROUTE_WARP` / `X_EARLY` / `PUB_FOLD` / `KV_ONE` /
   `FIN_FOLD` / `GRAPHS`) per arch: greedy byte-compare vs the default (the exactness gate) AND speed; a
   member joins its row only when measured exact AND faster on that arch (QFN's admission rule, quoted in the
   header), then `ds4_arch_defaults_test` grows its value check and the start-up log line becomes observable.
5. **The start-up line**: once a row has a member, one start per arch shows
   `saguaro ds4: <arch>: N exact speed switches on by default (...): ...` and `NAME=0` drops one member.

## 5. Open questions (for the manager)

1. **The rows' members** (the study's open question 3): which DS4 switches are measured-exact per arch is a
   card-measurement task; the candidates and their exactness classes are audited in each row's comment
   (§1 above). The mechanism, the off-switches and the log are ready for them.
2. **sm_70 (V100)**: DS4 runs on V100s (the sm_61 tier note in `CMakeLists.txt` names them) but the plan's
   owned-arch list is sm_61 / sm_75 / gfx12, so no row ships. Confirm whether a V100 box is owned; if yes,
   the row is a one-line addition (the candidates there: `SAGUARO_DS4_ATTN_V7` — already on by default for
   7.x, so nothing to set — and the fusion family).
3. **gfx11 / gfx1151 rows**: DS4's switches there are already on by default in code (the indexer's TC,
   `SAGUARO_DS4_ATTN_WMMA`), so no row ships; QFN owns the gfx1151/gfx12 prompt tables in its own tree.
   Confirm no DS4 gfx11 box needs a row of its own.
4. **QFN's off-switches are missing from `serve/env_switches.py`** (`SAGUARO_SM75_STACK`,
   `SAGUARO_SM61_DEFAULTS`, `SAGUARO_SM86_PERF`, `SAGUARO_SM60_PERF`): `nv_defaults.cpp` reads them through
   its `off()` helper, and the generator's scan sees literal `getenv` names only — so a QFN config carrying
   one gets the server's "old name the engine ignores" start warning. Out of scope here (the `engines/qfn`
   tree); disclosed. DS4's three are registered (this run's literal-getenv shape).
5. **`ROUTE_FUSE` on a wave64 build**: the fusion family refuses a wave64 build (`ds4_model.cu:4703-4710`) —
   none of the three shipped rows (sm_61 / sm_75 / gfx12) is wave64, so no row candidate is affected today;
   if a future row ever targets a wave64 arch, the fusion family must stay out of it (or the refusal
   becomes a start failure). Noted in the sm_61 row's comment.

## 6. Run notes

- **What changed**: the mechanism, its call, the test, the registration and the docs (§1-2). No kernel, no
  numerics, no behaviour change on any card today (the tables are empty): the exactness the brief claims
  holds by construction — apply sets nothing, the user's setting always wins, and the off-switches are inert
  while a row is empty ("while it is empty SAGUARO_SM61_DEFAULTS changes nothing either way" — QFN's
  `nv_defaults.hpp`, the same story).
- **Tests**: §3. GPU tests owed: §4.
- **Constraints honoured**: stayed inside the worktree (relative paths only, no `cd`, no `git stash`, no
  `git add -A`, no sub-agents, no questions asked); no GPU, no engine, no `nvidia-smi`, no CUDA/HIP binary
  run; the plan's named test module run alone; `serve/qfn_engine.py` untouched (not read, not written);
  `CHANGELOG.md` / `VERSION` untouched (the plan names neither; the repo's release step carries them);
  scratch under `scratch/` (the test binary; gitignored); committed per part with named-path `git add` and
  no attribution lines. One hygiene fix rides with this report's commit: `ds4_arch_defaults.cpp` was missing
  its trailing newline (the test re-run after it: OK, rc 0).