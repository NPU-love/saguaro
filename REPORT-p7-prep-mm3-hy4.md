# REPORT-p7-prep-mm3-hy4 - 1.4 P7 prep: MM3, Hy4, IK2 and Ling onto the runtime (design only)

Base: `saguaro/q1-int-p5b` (`0befbe9e0d`). Run: unattended, design only - **no code changes, nothing built, no
GPU, no engine, no `nvidia-smi`**, no path outside the worktree, relative paths only, no `cd`, no sub-agents,
no questions asked. The brief's plan (`PLAN-p7-prep-mm3-hy4.md`) is design-only and names no test module, so
no test was run (see "Tests").

## What changed

One new file, `DESIGN-p7-mm3-hy4.md` (576 lines), committed in five steps. It turns the four P7 engine rows
of `ref/PLAN-migration.md:273-290` into concrete, dependency-ordered unit plans - one section per engine
(MM3, Hy4, IK2, Ling), each with the four items the brief names:

1. **Runtime-relevant pieces -> 1.4 owner, `file:line`** - allocations, K/V, TP/parallel, saves, CPU lane and
   caps mapped to the `ARCH-saguaro.md` section 0 owner that takes them, with today's source location.
2. **Units in dependency order** (the P7 row's L/M count), each with its gate (G2/G3/G4/GM/GS) and what it
   deletes.
3. **The `SAGUARO_<ENGINE>_*` switches** classified tuning row / capability / deleted (the seeding of P6 item
   5's `names.csv`).
4. **Risks** where a unit needs a runtime piece not built yet, with the P-phase item named.

Plus a header (the P7 rows, the 1.4-owner map of what exists today vs target), cross-engine notes, and the
GPU/card tests owed to the manager.

### Commits (newest first)

| Commit | What |
|---|---|
| `e5b9f9258b` | correct the switch counts (MM3 ~60 via the `mm3_env.hpp` `env()` helper, Hy4 ~190, IK2 ~231 the largest) and the largest-set claims |
| `1c3b5b49c4` | the Ling section (last port, the single L unit) + cross-engine notes + the GPU/card tests owed to the manager |
| `a7e358f275` | the IK2 section (`kParMax` gone -> scheduler rows; expert residency / TP-EP / K-V / saves; the L+M units; the ~231 `SAGUARO_IK2_*` groups; SYCL-already-gone + Metal-P10 notes) |
| `44d46f5e7c` | the Hy4 section (CPU-lane copy merge A9 2.3 across hy4/ling/ik2; AVX1 parity; the L+M units; the ~190 `SAGUARO_HY4_*` groups) |
| `84e17c9c11` | header + the MM3 section (runtime pieces -> 1.4 owners with `file:line`; the L x2 units; the `SAGUARO_MM3_*` classification; the P9/P3/P4 risks) |

Each commit is a named-path `git add` of `DESIGN-p7-mm3-hy4.md` (never `git add -A`); no `Co-Authored-By`,
`Claude-Session` or `Assisted-by` lines.

## Files

- `DESIGN-p7-mm3-hy4.md` - new, the deliverable (committed).
- `REPORT-p7-prep-mm3-hy4.md` - this file (committed; see "Deviation" below).
- No other file touched. No source, no build file, no test, no `ref/` file changed.

## What the design found (the load-bearing points)

- **The CPU-lane merge is the one cross-engine unit.** `src/hy4/ds4/` is a diverged copy of DS4's CPU
  i-quants rows (924 diff lines from `src/ds4/ds4_iq_cpu.cpp`) that **three** engines link: Hy4
  (`hy4_lane.cpp`), Ling (`src/ling/ds4_gguf_cpu.hpp` redirects its include) and IK2 (`CMakeLists.txt:1540-1542`
  links `hy4::Lane` + `src/hy4/ds4`'s rows). The P7 Hy4 unit "CPU-lane copy merge (A9 2.3)" converges it into
  the shared `src/kernels/cpu` rows with the activation a parameter, and it is a hard prerequisite for IK2-2
  and Ling-1's lane halves. Its G2 bit-parity + CPU parity tests cover all three consumers.
- **IK2's "SYCL target deleted" is already done.** `ARCH-saguaro.md:1101` lists it under IK2, but the SYCL
  `maya-ik2` target and its private CPU-lane copy were deleted in P1 item 2 (D-016; `246f15fe56` /
  `849edb421f` are ancestors of this base; `include/maya/sycl_compat` is gone, no SYCL CMake target remains).
  The 19 `MAYA_USE_SYCL` hooks in `src/ik2` are the kept port seam (D-016 "keep the door open"). The P7 IK2
  units do not redo it; the dead `#ifdef` branches stay. IK2's Metal (`src/ik2/metal`, `SAGUARO_IK2_METAL_*`)
  stays on 1.3.x code through 1.4 until P10 (S-22).
- **IK2's `kParMax = 8` is at `ik2_main.cu:8639`** (the plan's `:8653` is close; this tree's line is 8639),
  with the `--parallel` clamp at `:12210` and the fixed `[kParMax]` step buffers at `:8774-8788`. "kParMax
  gone" means the row count comes from `sched::Scheduler` (SCHED-3) and those fixed buffers become
  scheduler-managed - which needs the scheduler (P3/P4) first.
- **Three hand-rolled TPs, one plan (P9).** MM3 (`TpEngine`, `mm3_tp.cu`), Hy4 (`Crew`/`Summer`,
  `hy4_tp.cpp`) and IK2 (`--tp`/`SAGUARO_IK2_EP`) each hand-roll a host-sum / pinned-partial TP; all become
  `exec::Plan` + `exec::Comm` (P9). Ling has no TP (one GPU for now). `exec::Comm` does not exist yet, so the
  TP G3 is the gate for each (ARCH 6: a engine's peer code is replaced only when its P9 step's G3 is at least
  today's).
- **Four save implementations, one store (A9 2.4).** MM3 (`SlotStore` + park pool), Hy4 (conv2 + `BgWriter`),
  IK2 (conv table + `session_cap`/`bg_writer`) and Ling (`.lingrp` + `bg_writer`) each have an engine save;
  all become `conv::Store`, and the `SAGUARO_*_SLOT_DIR` / `restore_dir` names become the `session_dir`
  setting. IK2 and Ling are already on the shared `session_cap`/`bg_writer`/`exit_save` and are closest.
- **The runtime libraries the ports wire into are mostly not built yet.** As of this base only `runtime/mem`
  (the observe-only `Ledger`, the pure `Planner`) and `runtime/wire` exist, plus `src/gpu/fake`. The
  `mem::DeviceArena`/`HostArena`/`Broker`/claims (P3), `conv::Store` (P3/P4), `sched::Scheduler` (P3/P4),
  `experts::Residency` (P3), `exec::Plan`/`Comm` (P9), `sample::Sampler` (P8), `artifact::Source` (P8) and
  `model::Model`/`ModelSpec` (P4) are targets. The tuning TOMLs (`tuning/{mm3,hy4,ik2,ling}.toml`) carry the
  CFG-5 class tree and policy but **no `[[row]]` values** - the engines read no tuning table yet, and the
  per-name `SAGUARO_*` classification is P6 item 5's `names.csv` (not yet written; this design seeds it).

## Units planned (matching the P7 rows)

| Engine | Row | Units | Headline dependency |
|---|---|---|---|
| MM3 | L x2 | MM3-1 (memory/K-V/admission + the TP plan), MM3-2 (saves under TP from the store + the state owners) | `exec::Plan`/`Comm` (P9), `mem` arena/Broker (P3), `conv::Store` (P3/P4) |
| Hy4 | L + M | Hy4-1 (CPU-lane copy merge, A9 2.3), Hy4-2 (AVX1 parity + memory runtime wiring) | Hy4-1 before IK2-2/Ling-1; `exec::Comm` (P9), `mem` arena (P3) |
| IK2 | L + M | IK2-1 (`kParMax` gone: rows/admission/memory), IK2-2 (expert residency + TP/EP + K-V + saves) | `sched` rows (P3/P4), `experts::Residency` (P3), `exec::Comm` (P9), Hy4-1 |
| Ling | L | Ling-1 (the whole port, last) | every library above; Hy4-1; no TP dependency |

Dependency-aware order within the prep: MM3-1, MM3-2; **Hy4-1** (pull early - IK2-2 and Ling-1 depend on the
merged lane); Hy4-2; IK2-1, IK2-2; Ling-1. Each engine ships as its own release (1.4.4 .. 1.4.10).

## Tests run and their results

**None.** The brief's plan is design-only ("No code changes", `PLAN-p7-prep-mm3-hy4.md:11`) and names no test
module, and the run rule is to run only the test modules the plan names. No source changed, so there was
nothing to build or test; no GPU, no engine, no `nvidia-smi` was run. The verification this task could do was
reading: every `file:line` cited in the design was checked against this tree (the `kParMax` line, the TP/save/
lane/elastic entries, the allocation counts, the env-switch counts, the SYCL-deletion ancestry, the runtime
library state). The switch counts were corrected against the source (MM3 reads via the `mm3_env.hpp` `env()`
helper - ~60 distinct; Hy4 ~190; IK2 ~231; Ling 7).

## GPU / card tests owed to the manager (listed, not run)

None of these were run here (design only). They are owed to the manager when the ports are implemented:

- **G2 (KL)** for MM3, Hy4, IK2 and Ling - all E1 (`SPEC-saguaro.md:151`), KL <= 1.5x the base-vs-base floor,
  on the card hosts (mangonel T4, mortar 9070 XT, Paul P40).
- **G3 (speed)** the PERF-3 rows per engine: decode 1/2/4 conversations, 8K/32K reads, TTFT under load, the
  long-context step; the layer-split, TP/EP and CPU-lane arms, clock-locked, interleaved, 2 loads per arm, on
  clean stamped builds (PERF-6/PERF-8). The TP G3 is the gate for replacing each engine's hand-rolled TP.
- **G4 (feature)** save -> restart -> restore (including MM3's TP <-> layer-split cross-restore and Ling's
  `.lingrp`/YaRN 1M smoke), the exit budget, pictures, drafting, give-way, ranks, Turbo per chat.
- **GM (VER-4)** the memory step per engine on each host's production config (200K + max_context + restores +
  two long + the impossible config; the 1M from the per-release saved file).
- **GS** the stamp / clean-build gate on every card number.
- **AVX1 parity** for the Hy4 CPU lane on mangonel's E5-2660 v2 (AVX1, no AVX2) - a CPU-host test on the card
  host: bit-identical vs AVX2/GPU and at parity speed.
- **Windows (clang-cl) builds** for each engine (PLAT-7, D-015/D-021), and the Windows support level in docs.

## Open questions (for the manager / Ken)

1. **Do the P7 engine ports wait for the runtime libraries, or land with documented exceptions?** Each unit's
   real width exceeds its row's L/M estimate if the libraries it wires into (`mem` arenas/Broker, `conv::Store`,
   `sched`, `experts`, `exec`, `sample`, `artifact`) are not built and tested first. The design flags this per
   engine (section N.4). The alternative - landing an engine with its own sampler/pack/TP until P8/P9 - needs
   those exceptions recorded, not silent.
2. **The `names.csv` classification review (P6 item 5).** This design seeds the `SAGUARO_*` classification
   (tuning row / capability / deleted). The behaviour-changing deletions - MM3 `ELASTIC`/`KV_HOST_ELASTIC`/
   `VISION_LEND`; Hy4 `LEND*`/`HOT*`/`FETCH`/`KV_VRAM_ELASTIC`; IK2 `EP`/`TP`/`PEER`/`CPU`/`LANE`/`FORCE`/
   `SLOT_*`; Ling `ELASTIC`/`GIVE_BACK` - are the rows Ken reviews per CFG-3. Is that review scheduled before
   the P7 ports delete them?
3. **The A9 list is not in this worktree.** `ARCH-saguaro.md` cites A9 2.1/2.3/2.4/2.6/2.9/2.14/2.15 but the
   A9 document itself is not here; I referenced the items by number from ARCH's descriptions. Is there an A9
   document the P7 ports should conform to (especially A9 2.3, the CPU-lane merge, and A9 2.4, the seven saves)?
4. **Hy4 AVX1 parity completeness.** Is the AVX1 path (`src/kernels/cpu/iq_avx1.cpp` / `iq_avx1_kern.inc`)
   complete for every row type the merged lane needs (IQ2s / IQ4_XS included), or does the A9 2.3 merge have
   to finish the AVX1 fallback? Flagged as a Hy4-2 risk.
5. **Ling multi-GPU.** Ling's `--parallel` (L9) is "one GPU for now" (`serve/models.py:17-19`); I designed
   Ling-1 with no TP dependency (layer split with peer copies only). Does Ling's P7 port stay single-GPU, or
   does it take a TP/EP dependency like MM3/Hy4/IK2?
6. **Unit-count calibration.** The P7 row counts (L x2 / L+M / L) are the manager's calibrated estimates of
   the characteristic work. My units fit them, but MM3's full port (25,684 lines) and IK2's (~40,808) are
   wide; if a runtime library is missing at a port's turn, the unit overruns (R13) - flag rather than absorb.

## Deviation disclosed

The plan says "REPORT-p7-prep-mm3-hy4.md untracked" (`PLAN-p7-prep-mm3-hy4.md:11`); the run instruction says
to write and commit it. I committed it, following the house precedent this repo's history records repeatedly
("the report committed against the plan's untracked note (house precedent; tracking status only)" - e.g.
`8c3a6e0f65`, `9e355faa83`). The shared `info/exclude` names this report file (the mechanism the history's
"force-added past the shared info/exclude that names REPORT-*.md, the house way" refers to), so the commit is
a `git add -f` of the named path - the exclude file itself was not read or modified (git reported the rule's
location; nothing outside the worktree was touched). `DESIGN-p7-mm3-hy4.md` is not ignored and was added
normally. The deviation is tracking status only; the content is the plan's report.

## Rules checked

No SPEC rule was changed (this diff adds two markdown files and touches no code). The rules the design
implements / cites: MEM-1/6/7/9 (`SPEC-saguaro.md:49,54,55,57`), CTX-3/4/7 (`:37,39,42`), SCHED-3/7
(`:124,128`), LIFE-I5 / PERS-1..5 (`:86,193-197`), DRAFT-1/3 (`:142,144`), DET E1 (`:151`), CFG-2/3/4/5
(`:251-254`), PLAT-4/7/8 (`:245,248,249`), VER-4 (`:291`), and the P7 rows + per-engine exit
(`ref/PLAN-migration.md:273-290`). The gates G2/G3/G4/GM/GS are as `ref/PLAN-migration.md:63-72` defines them.